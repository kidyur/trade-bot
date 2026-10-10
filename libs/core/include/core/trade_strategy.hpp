#ifndef TRADE_BOT_TRADE_STRATEGY_HPP
#define TRADE_BOT_TRADE_STRATEGY_HPP

#include <string>
#include <core/client.hpp>

class TradeStrategy {
public:
    virtual ~TradeStrategy() = default;
 
    virtual void step() = 0;
};

#endif // TRADE_BOT_TRADE_STRATEGY_HPP