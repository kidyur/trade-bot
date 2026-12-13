#include <strategies/ml_strategy.hpp>

#include "prediction.grpc.pb.h"

#include <grpcpp/grpcpp.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <syncstream>
#include <utility>

namespace {
using namespace std::chrono_literals;
constexpr std::size_t WindowSize = 60;
constexpr auto CandleDuration = 1min;
constexpr auto PredictionTimeout = 1s;
constexpr auto MaxCandleAge = 3min;
constexpr auto BuyThreshold = 0.45;
constexpr auto SellThreshold = 0.28;
constexpr std::int32_t OrderLots = 1;
constexpr std::int32_t DefaultMaxPositionLots = 3;

std::int32_t sandboxMaxPositionLots()
{
    const char* configured = std::getenv("ML_SANDBOX_MAX_LOTS");
    if (!configured || !*configured) {
        return DefaultMaxPositionLots;
    }

    const std::string_view value(configured);
    std::int32_t lots = 0;
    const auto [end, error] = std::from_chars(value.begin(), value.end(), lots);
    if (error != std::errc{} || end != value.end() || lots < 0) {
        throw std::invalid_argument("ML_SANDBOX_MAX_LOTS must be a nonnegative integer (0 disables the cap)");
    }
    return lots;
}
}

class MlStrategy::PredictorClient {
public:
    PredictorClient()
    {
        const char* port = std::getenv("ML_PREDICTOR_PORT");
        const auto address = std::string("127.0.0.1:") +
            (port && *port ? port : "50051");
        stub = tradebot::ml::Predictor::NewStub(
            grpc::CreateChannel(address, grpc::InsecureChannelCredentials())
        );
    }

    std::unique_ptr<tradebot::ml::Predictor::Stub> stub;
};

MlStrategy::MlStrategy(std::string modelId, Mode mode)
    : modelId_(std::move(modelId))
    , mode_(mode)
    , maxPositionLots_(mode == Mode::Sandbox ? sandboxMaxPositionLots() : DefaultMaxPositionLots)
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
        if (mode_ == Mode::Sandbox) {
            std::osyncstream(std::cout)
                << "MlStrategy [" << ticker << "]: requesting minute candles\n";
        }
        auto candles = client->getCandles(ticker, now - 2h, now, CandleInterval::Minute1);
        std::erase_if(candles, [](const Candle& candle) { return !candle.isComplete; });
        std::ranges::sort(candles, {}, &Candle::time);
        if (candles.size() < WindowSize) {
            if (mode_ == Mode::Sandbox) {
                std::osyncstream(std::cout)
                    << "MlStrategy [" << ticker << "]: skip, closed candles="
                    << candles.size() << ", required=" << WindowSize << '\n';
            }
            return advice;
        }

        const auto latest = candles.back().time;
        if (mode_ == Mode::Sandbox && now - latest > MaxCandleAge) {
            std::osyncstream(std::cout)
                << "MlStrategy [" << ticker << "]: skip, last candle age="
                << std::chrono::duration_cast<std::chrono::seconds>(now - latest).count()
                << "s\n";
            return advice;
        }
        if (lastPredictedCandle_ && latest <= *lastPredictedCandle_) {
            if (mode_ == Mode::Sandbox) {
                std::osyncstream(std::cout)
                    << "MlStrategy [" << ticker << "]: skip, no new closed candle\n";
            }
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
        if (mode_ == Mode::Sandbox) {
            std::osyncstream(std::cout)
                << "MlStrategy [" << ticker << "]: requesting prediction, model="
                << (modelId_.empty() ? ticker : modelId_) << '\n';
        }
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
            std::osyncstream(std::cout)
                    << "MlStrategy [" << ticker << "]: held lots=" << lots
                    << " max_position_lots="
                    << (maxPositionLots_ == 0 ? "unlimited" : std::to_string(maxPositionLots_))
                    << '\n';
            if (pUp >= BuyThreshold && lots >= 0 &&
                (maxPositionLots_ == 0 || lots <= maxPositionLots_ - OrderLots)) {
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
