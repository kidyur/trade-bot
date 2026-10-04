// main.cpp
//
// T-Invest API example.
// - Client owns a replaceable transport via composition.
// - RestTransport is a working REST implementation.
// - GrpcTransport keeps the same interface and is the extension point for gRPC.
// - main() finds the ETF "ВИМ Ликвидность" (ticker LQDT), reads its order book
//   and prints the current quote.
//
// Dependencies:
//   libcurl
//   nlohmann/json
//
// Build (Debian/Ubuntu):
//   g++ -std=c++20 -O2 -Wall -Wextra main.cpp -lcurl -o tinvest_example
//
// Run:
//   export TINVEST_TOKEN='your_read_or_trade_token'
//   ./tinvest_example
//
// To actually call buy(), also set:
//   export TINVEST_ACCOUNT_ID='your_account_id'
//
// NOTE: main() DOES NOT place an order.


#include <string>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <memory>
#include "client.hpp"
#include "types.hpp"
#include "rest_transport.hpp"
#include "best_ask_buy_strategy.hpp"
#include "pandas_bridge.hpp"


static std::string envOrEmpty(const char* name) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
}


void getCandles() 
{
    try {
        const std::string accountId =
            envOrEmpty("TINVEST_ACCOUNT_ID");

        const std::string token = std::getenv("TINVEST_TOKEN");

        if (token.empty()) {
            std::cerr
                << "Set TINVEST_TOKEN first.\n"
                << "Example:\n"
                << "  export TINVEST_TOKEN='...'\n";
            return;
        }

        auto transport =
            std::make_unique<RestTransport>(
                token, accountId);

        auto buyStrategy = 
            std::make_unique<BestAskBuyStrategy>();

        Client client(std::move(transport), std::move(buyStrategy));

        const InstrumentInfo instrument =
            client.getInstrument("LQDT");

        const auto to =
            std::chrono::system_clock::now();

        const auto from =
            to - std::chrono::hours(3);

        const auto candles =
            client.getCandles(
                instrument,
                from,
                to,
                CandleInterval::Minute1
            );

        candlesToCsv(
            candles,
            "lqdt.csv"
        );

        std::cout
            << "Received candles: "
            << candles.size()
            << "\n\n";

        for (const auto& candle : candles) {
            const std::time_t time =
                std::chrono::system_clock::to_time_t(
                    candle.time
                );

            std::cout
                << std::put_time(
                    std::gmtime(&time),
                    "%Y-%m-%d %H:%M"
                )
                << " | O: " << candle.open
                << " H: " << candle.high
                << " L: " << candle.low
                << " C: " << candle.close
                << " V: " << candle.volume
                << '\n';
        }
    } catch (const std::exception& e) {
        std::cerr 
            << "Error: "
            << e.what() << '\n';
        return;
    }
}

int main() {
    try {
        const std::string token =
            envOrEmpty("TINVEST_TOKEN");

        if (token.empty()) {
            std::cerr
                << "Set TINVEST_TOKEN first.\n"
                << "Example:\n"
                << "  export TINVEST_TOKEN='...'\n";
            return 2;
        }

        const std::string accountId =
            envOrEmpty("TINVEST_ACCOUNT_ID");

        auto transport =
            std::make_unique<RestTransport>(
                token, accountId);

        auto buyStrategy = 
            std::make_unique<BestAskBuyStrategy>();

        Client client(std::move(transport), std::move(buyStrategy));

        const InstrumentInfo lqdt =
            client.getInstrument("LQDT");

        std::cout
            << "Instrument: "
            << lqdt.name << '\n'
            << "Ticker:     "
            << lqdt.ticker << '\n'
            << "UID:        "
            << lqdt.uid << '\n'
            << "FIGI:       "
            << lqdt.figi << '\n'
            << "ClassCode:  "
            << lqdt.classCode << '\n'
            << "Lot:        "
            << lqdt.lot << '\n'
            << "Currency:   "
            << lqdt.currency << '\n'
            << "Last:       "
            << lqdt.lastPrice << '\n'
            << "Best bid:   "
            << lqdt.bestBid << '\n'
            << "Best ask:   "
            << lqdt.bestAsk << '\n';

            getCandles();

            return 0;
        } catch (const std::exception& e) {
            std::cerr << "Error: "
            << e.what() << '\n';
            return 1;
        }
        
}

