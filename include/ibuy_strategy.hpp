#ifndef TRADE_BOT_GRPC_I_BUY_STRATEGY_HPP
#define TRADE_BOT_GRPC_I_BUY_STRATEGY_HPP

#include "types.hpp"


class IBuyStrategy {
public:
    virtual ~IBuyStrategy() = default;

    virtual BuyRequest makeBuyRequest(
        const InstrumentInfo& instrument
    ) = 0;
};


#endif /*TRADE_BOT_GRPC_I_BUY_STRATEGY_HPP*/
