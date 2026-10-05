#ifndef TRADE_BOT_I_MARKET_HPP
#define TRADE_BOT_I_MARKET_HPP


#include <nlohmann/json.hpp>
#include <curl/curl.h>
#include <string>
#include <vector>
#include <chrono>
#include "types.hpp"


using json = nlohmann::json;

class Client;


// RestAPI implementation
class IMarket {
public:
    virtual InstrumentInfo getInstrument(const std::string& ticker) = 0;


    virtual std::vector<Candle> getCandles(
        const InstrumentInfo& instrument,
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to,
        CandleInterval interval) = 0;

protected:
    friend class Client;

    virtual BuyResult buy(
        const Client& client,
        const InstrumentInfo& instrument,
        long long lots,
        double limitPrice) = 0;
};


#endif /*TRADE_BOT_I_MARKET_HPP*/
