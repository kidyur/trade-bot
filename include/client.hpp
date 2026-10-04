#ifndef TRADE_BOT_CLIENT_HPP
#define TRADE_BOT_CLIENT_HPP

#include <string>
#include <memory>
#include "types.hpp"
#include "itransport.hpp"
#include "ibuy_strategy.hpp"


class Client {
public:
    explicit Client(
        std::unique_ptr<ITransport> transport,
        std::unique_ptr<IBuyStrategy> buyStrategy
    );


    InstrumentInfo getInstrument(const std::string& ticker);


    BuyResult buyLots(
        const std::string& ticker,
        long long lots
    );


    BuyResult buyForBudget(
        const std::string& ticker,
        double maxBudget
    );


    BuyResult buyWithStrategy(
        const std::string& ticker
    );


    BuyResult executeBuy(
        const InstrumentInfo& instrument,
        const BuyRequest& request
    );


    void setBuyStrategy(
        std::unique_ptr<IBuyStrategy> strategy
    );

    
    std::vector<Candle> getCandles(
        const InstrumentInfo& instrument,
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to,
        CandleInterval interval
    );

private:
    std::unique_ptr<ITransport> transport_;
    std::unique_ptr<IBuyStrategy> buyStrategy_;
};


#endif /*TRADE_BOT_CLIENT_HPP*/