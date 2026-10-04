#include <benchmark/benchmark.h>

#include "best_ask_buy_strategy.hpp"
#include "types.hpp"


static void BM_BestAskBuyStrategy(
    benchmark::State& state
)
{
    InstrumentInfo instrument{
        .ticker = "LQDT",
        .name = "VIM Liquidity",
        .lot = 1,
        .bestAsk = 1500.0
    };

    BestAskBuyStrategy strategy;

    for (auto _ : state) {
        BuyRequest request =
            strategy.makeBuyRequest(instrument);

        benchmark::DoNotOptimize(request);
    }
}

BENCHMARK(BM_BestAskBuyStrategy);