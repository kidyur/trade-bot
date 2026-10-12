#ifndef TRADE_BOT_SIMPLE_STRATEGY_HPP
#define TRADE_BOT_SIMPLE_STRATEGY_HPP

#include <core/trading_strategy.hpp>
#include <core/client.hpp>
#include <core/types.hpp>

#include <memory>
#include <cstdint>



class SimpleStrategy final : public TradingStrategy {
public:
    SimpleStrategy() = default;
    ~SimpleStrategy() = default;

    StrategyAdvice getAdvice(const std::shared_ptr<Client> client, const std::string& ticker) override;
private:
    std::int32_t orderCounter_ = 0;
};


#endif 