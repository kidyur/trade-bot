#ifndef TRADE_BOT_BEST_ASK_BUY_STRATEGY
#define TRADE_BOT_BEST_ASK_BUY_STRATEGY

#include <stdexcept>

#include "ibuy_strategy.hpp"
#include "types.hpp"


class BestAskBuyStrategy final : public IBuyStrategy {
public:
    BuyRequest makeBuyRequest(
        const SecurityInfo& security
    ) override
    {
        if (security.bestAsk <= 0.0) {
            throw std::runtime_error(
                "invalid best ask price"
            );
        }

        return BuyRequest{
            .lots = 1,
            .limitPrice = security.bestAsk
        };
    }
};


#endif /*TRADE_BOT_BEST_ASK_BUY_STRATEGY*/