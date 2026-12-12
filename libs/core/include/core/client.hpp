#ifndef TRADE_BOT_CLIENT_HPP
#define TRADE_BOT_CLIENT_HPP

#include <string>
#include <memory>
#include <stop_token>
#include <core/types.hpp>
#include <core/imarket.hpp>
#include <cstdint>


class Client {
public:
    explicit Client(
        const std::shared_ptr<IMarket> market,
        const std::string& accountId,
        const std::string& tradingToken
    ) 
    : tradingToken_(tradingToken)
    , accountId_(accountId)
    , market_(market) {};

    OrderResult buyLots(const std::string& ticker, std::int64_t lots,
                        std::stop_token stopToken = {}) const;

    OrderResult buyForBudget(const std::string& ticker, double maxBudget) const;

    OrderResult sellLots(const std::string& ticker, std::int64_t lots,
                         std::stop_token stopToken = {}) const;

    OrderResult sellForBudget(const std::string& ticker, double maxBudget) const;

    OrderResult listenToAdvice(const StrategyAdvice& advice,
                               std::stop_token stopToken = {}) const;

    std::vector<Candle> getCandles(
        const std::string& ticker,
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to,
        CandleInterval interval
    ) const;

    AccountInfo info() const;

    std::int64_t info(const std::string& ticker) const;

    const std::string& getTradingToken() const 
    { 
        return tradingToken_;
    };

    const std::string& getAccountId() const 
    {
        return accountId_;
    }

private:
    std::shared_ptr<IMarket> market_ = nullptr;
    std::string accountId_ = "";
    std::string tradingToken_ = "";
};


#endif /*TRADE_BOT_CLIENT_HPP*/
