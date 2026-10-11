#ifndef TRADE_BOT_SIMPLE_STRATEGY_HPP
#define TRADE_BOT_SIMPLE_STRATEGY_HPP

#include <core/trading_strategy.hpp>
#include <core/client.hpp>
#include <core/types.hpp>
#include <memory>



class SimpleStrategy final : public TradingStrategy {
public:
    SimpleStrategy(
        std::shared_ptr<Client> client,
        std::string ticker
    )
        : client_(std::move(client))
        , ticker_(std::move(ticker))
    { }
    ~SimpleStrategy() = default;

    StrategyDecision getAdvice(const Client& client, const std::string& ticker) override;
private:
    int orderCounter_ = 0;
};


#endif 