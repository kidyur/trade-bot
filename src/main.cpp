#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "client.hpp"
#include "types.hpp"
#include "tbank_market.hpp"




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
        std::string token =
            getEnvOrThrow("TINVEST_TOKEN");

        std::string accountId =
            getEnvOrThrow("TINVEST_ACCOUNT_ID");

        const std::shared_ptr<TBankMarket> market_ptr = std::make_shared<TBankMarket>(token); 

        
        Client client(
            market_ptr,
            accountId,
            token
        );
        
        const InstrumentInfo instrument = market_ptr->getInstrument("LQDT");
        
        std::cout
        << "Instrument: " << instrument.name << '\n'
            << "Ticker:     " << instrument.ticker << '\n'
            << "UID:        " << instrument.uid << '\n'
            << "Lot size:   " << instrument.lot << '\n'
            << "Best ask:   " << instrument.bestAsk << '\n'
            << '\n';


            std::cout
            << "WARNING: sending REAL BUY order for 1 lot of LQDT\n";
            
        market_ptr->debugLqdt();

        const OrderResult result = client.buyLots(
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