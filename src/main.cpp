
#include <string>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <memory>
#include "client.hpp"
#include "types.hpp"
#include "tbank_rest_transport.hpp"
#include "best_ask_buy_strategy.hpp"
#include "pandas_bridge.hpp"


static std::string envOrEmpty(const char* name) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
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
            std::make_unique<TBankRestTransport>(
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

            return 0;
        } catch (const std::exception& e) {
            std::cerr << "Error: "
            << e.what() << '\n';
            return 1;
        }
        
}

