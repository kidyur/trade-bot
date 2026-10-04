
#include <stdexcept>
#include <utility>

#include "client.hpp"


Client::Client(
    std::unique_ptr<ITransport> transport,
    std::unique_ptr<IBuyStrategy> buyStrategy
) : transport_(std::move(transport))
  , buyStrategy_(std::move(buyStrategy))
{
    if (!transport_) {
        throw std::invalid_argument("transport must not be null");
    } else if (!buyStrategy_) {
        throw std::invalid_argument("buyStrategy must not be null");
    }
}


InstrumentInfo Client::getInstrument(const std::string& ticker) {
    return transport_->getInstrument(ticker);
}


BuyResult Client::buyLots(
    const std::string& ticker,
    long long lots
)
{
    if (lots <= 0) {
        throw std::invalid_argument(
            "lots must be greater than zero"
        );
    }

    InstrumentInfo instrument =
        transport_->getInstrument(ticker);

    if (instrument.bestAsk <= 0.0) {
        throw std::runtime_error(
            "invalid best ask price"
        );
    }

    BuyRequest request{
        .lots = lots,
        .limitPrice = instrument.bestAsk
    };

    return executeBuy(
        instrument,
        request
    );
}


BuyResult Client::buyForBudget(
    const std::string& ticker,
    double maxBudget
)
{
    if (maxBudget <= 0.0) {
        throw std::invalid_argument(
            "maxBudget must be greater than zero"
        );
    }

    InstrumentInfo instrument =
        transport_->getInstrument(ticker);

    if (instrument.bestAsk <= 0.0) {
        throw std::runtime_error(
            "invalid best ask price"
        );
    }

    if (instrument.lot <= 0) {
        throw std::runtime_error(
            "invalid lot size"
        );
    }

    const double lotPrice =
        instrument.bestAsk * instrument.lot;

    const long long lots =
        static_cast<long long>(
            maxBudget / lotPrice
        );

    if (lots <= 0) {
        throw std::runtime_error(
            "budget is too small to buy one lot"
        );
    }

    BuyRequest request{
        .lots = lots,
        .limitPrice = instrument.bestAsk
    };

    return executeBuy(
        instrument,
        request
    );
}


BuyResult Client::buyWithStrategy(
    const std::string& ticker
)
{
    InstrumentInfo instrument =
        transport_->getInstrument(ticker);

    BuyRequest request =
        buyStrategy_->makeBuyRequest(instrument);

    if (request.lots <= 0) {
        throw std::runtime_error(
            "strategy returned invalid lots count"
        );
    }

    if (request.limitPrice <= 0.0) {
        throw std::runtime_error(
            "strategy returned invalid limit price"
        );
    }

    return executeBuy(
        instrument,
        request
    );
}


void Client::setBuyStrategy(
    std::unique_ptr<IBuyStrategy> buyStrategy
)
{
    if (!buyStrategy_) {
        throw std::invalid_argument(
            "buyStrategy must not be null"
        );
    }

    buyStrategy_ = std::move(buyStrategy);
}


BuyResult Client::executeBuy(
    const InstrumentInfo& instrument,
    const BuyRequest& request
)
{
    return transport_->buy(
        instrument,
        request.lots,
        request.limitPrice
    );
}


std::vector<Candle> Client::getCandles(
    const InstrumentInfo& instrument,
    std::chrono::system_clock::time_point from,
    std::chrono::system_clock::time_point to,
    CandleInterval interval
)
{
    return transport_->getCandles(
        instrument,
        from,
        to,
        interval
    );
}