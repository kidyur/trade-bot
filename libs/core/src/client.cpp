
#include <stdexcept>
#include <utility>

#include <core/client.hpp>



OrderResult Client::buyLots(
    const std::string& ticker,
    long long lots
) const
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


OrderResult Client::buyForBudget(
    const std::string& ticker,
    double maxBudget
) const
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

OrderResult Client::sellLots(
    const std::string& ticker,
    long long lots
) const
{
    if (lots <= 0) {
        throw std::invalid_argument(
            "lots must be positive"
        );
    }

    InstrumentInfo instrument =
        market_->getInstrument(ticker);

    if (instrument.bestBid <= 0.0) {
        throw std::runtime_error(
            "invalid best bid price"
        );
    }

    return market_->sell(
        *this,
        instrument,
        lots,
        instrument.bestBid
    );
}

OrderResult Client::sellForBudget(
    const std::string& ticker,
    double maxBudget
) const
{
    if (maxBudget <= 0.0) {
        throw std::invalid_argument(
            "maxBudget must be positive"
        );
    }

    InstrumentInfo instrument =
        market_->getInstrument(ticker);

    if (instrument.bestBid <= 0.0) {
        throw std::runtime_error(
            "invalid best bid price"
        );
    }

    if (instrument.lot <= 0) {
        throw std::runtime_error(
            "invalid instrument lot size"
        );
    }

    const double lotPrice =
        instrument.bestBid * instrument.lot;

    const long long lots =
        static_cast<long long>(
            maxBudget / lotPrice
        );

    if (lots <= 0) {
        throw std::runtime_error(
            "budget is too small to sell one lot"
        );
    }

    return market_->sell(
        *this,
        instrument,
        lots,
        instrument.bestBid
    );
}

AccountInfo Client::info() const
{
    return market_->getAccountInfo(*this);
}

long long Client::info(
    const std::string& ticker
) const
{
    AccountInfo accountInfo =
        market_->getAccountInfo(*this);

    auto it =
        accountInfo.positions.find(ticker);

    if (it == accountInfo.positions.end()) {
        return 0;
    }

    return it->second.lots;
}