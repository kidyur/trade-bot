#include <strategies/ml_strategy.hpp>

#include "prediction.grpc.pb.h"

#include <grpcpp/grpcpp.h>

#include <algorithm>
#include <cmath>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <syncstream>
#include <utility>

namespace {
using namespace std::chrono_literals;
constexpr std::size_t WindowSize = 60;
constexpr auto CandleDuration = 1min;
constexpr auto PredictionTimeout = 1s;
constexpr auto MaxCandleAge = 3min;
constexpr auto BuyThreshold = 0.65;
constexpr auto SellThreshold = 0.35;
constexpr std::int32_t OrderLots = 1;
}

class MlStrategy::PredictorClient {
public:
    std::unique_ptr<tradebot::ml::Predictor::Stub> stub =
        tradebot::ml::Predictor::NewStub(
            grpc::CreateChannel("127.0.0.1:50051", grpc::InsecureChannelCredentials())
        );
};

MlStrategy::MlStrategy(std::string modelId, Mode mode)
    : modelId_(std::move(modelId))
    , mode_(mode)
    , predictor_(std::make_unique<PredictorClient>())
{
}

MlStrategy::~MlStrategy() = default;

StrategyAdvice MlStrategy::getAdvice(
    std::shared_ptr<Client> client,
    const std::string& ticker
)
{
    StrategyAdvice advice{.ticker = ticker};

    try {
        const auto now = std::chrono::system_clock::now();
        auto candles = client->getCandles(ticker, now - 2h, now, CandleInterval::Minute1);
        std::erase_if(candles, [](const Candle& candle) { return !candle.isComplete; });
        std::ranges::sort(candles, {}, &Candle::time);
        if (candles.size() < WindowSize) {
            return advice;
        }

        const auto latest = candles.back().time;
        if (mode_ == Mode::Sandbox && now - latest > MaxCandleAge) {
            return advice;
        }
        if (lastPredictedCandle_ && latest <= *lastPredictedCandle_) {
            return advice;
        }

        tradebot::ml::PredictRequest request;
        request.set_ticker(ticker);
        request.set_model_id(modelId_);
        request.set_interval_seconds(
            std::chrono::duration_cast<std::chrono::seconds>(CandleDuration).count()
        );
        const auto window = std::min(candles.size(), WindowSize);
        for (std::size_t i = candles.size() - window; i < candles.size(); ++i) {
            const auto& candle = candles[i];
            auto* input = request.add_candles();
            input->set_unix_time_seconds(
                std::chrono::floor<std::chrono::seconds>(candle.time).time_since_epoch().count()
            );
            input->set_open(candle.open);
            input->set_high(candle.high);
            input->set_low(candle.low);
            input->set_close(candle.close);
            input->set_volume(candle.volume);
        }

        grpc::ClientContext context;
        context.set_deadline(std::chrono::system_clock::now() + PredictionTimeout);
        tradebot::ml::PredictResponse response;
        const auto status = predictor_->stub->Predict(&context, request, &response);
        if (!status.ok()) {
            if (mode_ == Mode::Sandbox) {
                throw std::runtime_error(
                    "prediction RPC: " + status.error_message()
                );
            }
            std::osyncstream(std::cerr)
                << "MlStrategy [" << ticker << "]: " << status.error_message() << '\n';
            return advice;
        }

        const auto pUp = response.p_up();
        if (!std::isfinite(pUp) || pUp < 0.0 || pUp > 1.0 ||
            response.last_candle_unix_time_seconds() != request.candles().rbegin()->unix_time_seconds()) {
            if (mode_ == Mode::Sandbox) {
                throw std::runtime_error("invalid prediction");
            }
            std::osyncstream(std::cerr) << "MlStrategy [" << ticker << "]: invalid prediction\n";
            return advice;
        }

        lastPredictedCandle_ = latest;
        const char* signal = "hold";
        if (pUp >= BuyThreshold) {
            signal = "buy bias";
        } else if (pUp <= SellThreshold) {
            signal = "sell bias";
        }

        if (mode_ == Mode::Sandbox &&
            (pUp >= BuyThreshold || pUp <= SellThreshold)) {
            const auto lots = client->info(ticker);
            if (pUp >= BuyThreshold && lots == 0) {
                advice.orderType = OrderType::Buy;
                advice.lotsToExecute = OrderLots;
            } else if (pUp <= SellThreshold && lots > 0) {
                advice.orderType = OrderType::Sell;
                advice.lotsToExecute = OrderLots;
            }
        }

        std::osyncstream(std::cout)
            << "MlStrategy [" << ticker << "]: candle=" << response.last_candle_unix_time_seconds()
            << " model=" << (modelId_.empty() ? ticker : modelId_)
            << " p_up=" << pUp << " signal=" << signal
            << " lots=" << advice.lotsToExecute
            << (mode_ == Mode::DryRun ? " (dry run)\n" : " (sandbox)\n");
    } catch (const std::exception& error) {
        if (mode_ == Mode::Sandbox) {
            throw;
        }
        std::osyncstream(std::cerr) << "MlStrategy [" << ticker << "]: " << error.what() << '\n';
    }

    return advice;
}
