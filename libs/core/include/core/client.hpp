#ifndef TRADE_BOT_CLIENT_HPP
#define TRADE_BOT_CLIENT_HPP

#include <string>
#include <memory>
#include <core/types.hpp>
#include <core/imarket.hpp>


class Client {
public:
    explicit Client(
        const std::shared_ptr<IMarket> market,
        const std::string& accountId,
        const std::string& tradingToken
    ) noexcept
    : tradingToken_(tradingToken)
    , accountId_(accountId)
    , market_(market) {};

    Client(const Client& cl) = delete;

    Client& operator=(const Client& cl) = delete;

    OrderResult buyLots(const std::string& ticker, long long lots) const;

    OrderResult buyForBudget(const std::string& ticker, double maxBudget) const;

    OrderResult sellLots(const std::string& ticker, long long lots) const;

    OrderResult sellForBudget(const std::string& ticker, double maxBudget) const;

    OrderResult listenToAdvice(const StrategyAdvice&) const;

    AccountInfo info() const;

    long long info(const std::string& ticker) const;

    const std::string& getTradingToken() const noexcept 
    { 
        return tradingToken_;
    };

    const std::string& getAccountId() const noexcept
    {
        return accountId_;
    }

private:
    std::shared_ptr<IMarket> market_ = nullptr;
    std::string accountId_ = "";
    std::string tradingToken_ = "";
};


#endif /*TRADE_BOT_CLIENT_HPP*/