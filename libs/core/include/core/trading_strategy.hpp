#ifndef TRADE_BOT_TRADE_STRATEGY_HPP
#define TRADE_BOT_TRADE_STRATEGY_HPP

#include <core/types.hpp>
#include <core/client.hpp>

#include <string>

class TradingStrategy {
public:
    virtual ~TradingStrategy() = default;
 
    StrategyAdvice getAdvice(const Client&, const std::string& ticker) = 0;
};

#endif // TRADE_BOT_TRADE_STRATEGY_HPP