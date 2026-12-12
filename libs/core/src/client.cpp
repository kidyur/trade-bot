
#include <stdexcept>
#include <utility>
#include <cstdint>

#include <core/client.hpp>

std::vector<Candle> Client::getCandles(
    const std::string& ticker,
    std::chrono::system_clock::time_point from,
    std::chrono::system_clock::time_point to,
    CandleInterval interval
) const
{
    return market_->getCandles(market_->getInstrument(ticker), from, to, interval);
}

// TODO: buyLots and buyOnCash are duplicates of each other
OrderResult Client::buyLots(
    const std::string& ticker,
    std::int64_t lots,
    std::stop_token stopToken
) const
{
    if (lots <= 0) {
        throw std::invalid_argument(
            "lots must be greater than zero"
        );
    }

    InstrumentInfo instrument =
        market_->getInstrument(ticker);

    if (stopToken.stop_requested()) {
        return {};
    }

    if (instrument.bestAsk <= 0.0) {
        throw std::runtime_error(
            "invalid best ask price"
        );
    }

    return market_->buy(
        *this,
        instrument,
        lots,
        instrument.bestAsk
    );
}


// TODO: do we always want to take an advice???
OrderResult Client::listenToAdvice(
    const StrategyAdvice& advice,
    std::stop_token stopToken
) const
{
    OrderResult result;

    if (stopToken.stop_requested() || advice.lotsToExecute <= 0)
        return result;

    if (advice.orderType == OrderType::Buy) {
        result = buyLots(advice.ticker, advice.lotsToExecute, stopToken);
    } else if (advice.orderType == OrderType::Sell) {
        result = sellLots(advice.ticker, advice.lotsToExecute, stopToken);
    }
    return result;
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

    if (instrument.lotSize <= 0) {
        throw std::runtime_error(
            "invalid lot size"
        );
    }

    const double lotPrice =
        instrument.bestAsk * instrument.lotSize;

    const std::int64_t lots =
        static_cast<std::int64_t>(
            maxBudget / lotPrice
        );

    if (lots <= 0) {
        throw std::runtime_error(
            "budget is too small to buy one lot"
        );
    }

    return market_->buy(
        *this,
        instrument,
        lots,
        instrument.bestAsk
    );
}

OrderResult Client::sellLots(
    const std::string& ticker,
    std::int64_t lots,
    std::stop_token stopToken
) const
{
    if (lots <= 0) {
        throw std::invalid_argument(
            "lots must be positive"
        );
    }

    InstrumentInfo instrument =
        market_->getInstrument(ticker);

    if (stopToken.stop_requested()) {
        return {};
    }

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

    if (instrument.lotSize <= 0) {
        throw std::runtime_error(
            "invalid instrument lot size"
        );
    }

    const double lotPrice =
        instrument.bestBid * instrument.lotSize;

    const std::int64_t lots =
        static_cast<std::int64_t>(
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

std::int64_t Client::info(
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
