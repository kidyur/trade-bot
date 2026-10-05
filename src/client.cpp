
#include <stdexcept>
#include <utility>

#include "client.hpp"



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
        market_->getInstrument(ticker);

    if (instrument.bestAsk <= 0.0) {
        throw std::runtime_error(
            "invalid best ask price"
        );
    }

    BuyRequest request{
        .lots = lots,
        .limitPrice = instrument.bestAsk
    };

    return market_->buy(
        *this,
        instrument,
        request.lots,
        request.limitPrice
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
        market_->getInstrument(ticker);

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

    return market_->buy(
        *this,
        instrument,
        request.lots,
        request.limitPrice
    );
}