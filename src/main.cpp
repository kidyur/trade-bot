#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "client.hpp"
#include "best_ask_buy_strategy.hpp"
#include "tbank_rest_transport.hpp"


static std::string getEnvOrThrow(const char* name)
{
    const char* value = std::getenv(name);

    if (value == nullptr || *value == '\0') {
        throw std::runtime_error(
            std::string("environment variable is not set: ") + name
        );
    }

    return value;
}


int main()
{
    try {
        const std::string token =
            getEnvOrThrow("TINVEST_TOKEN");

        const std::string accountId =
            getEnvOrThrow("TINVEST_ACCOUNT_ID");


        auto transport =
            std::make_unique<TBankRestTransport>(
                token,
                accountId,
                "https://invest-public-api.tbank.ru/rest"
            );


        auto strategy =
            std::make_unique<BestAskBuyStrategy>();


        Client client(
            std::move(transport),
            std::move(strategy)
        );


        const InstrumentInfo instrument =
            client.getInstrument("LQDT");


        std::cout
            << "Instrument: " << instrument.name << '\n'
            << "Ticker:     " << instrument.ticker << '\n'
            << "UID:        " << instrument.uid << '\n'
            << "Lot size:   " << instrument.lot << '\n'
            << "Best ask:   " << instrument.bestAsk << '\n'
            << '\n';


        std::cout
            << "WARNING: sending REAL BUY order for 1 lot of LQDT\n";


        const BuyResult result =
            client.buyLots(
                "LQDT",
                1
            );


        std::cout
            << "\nOrder sent\n"
            << "Order ID:       "
            << result.orderId
            << '\n'
            << "Status:         "
            << result.executionStatus
            << '\n'
            << "Lots requested: "
            << result.lotsRequested
            << '\n'
            << "Lots executed:  "
            << result.lotsExecuted
            << '\n';


        return 0;
    }
    catch (const std::exception& exception) {
        std::cerr
            << "Error: "
            << exception.what()
            << '\n';

        return 1;
    }
}