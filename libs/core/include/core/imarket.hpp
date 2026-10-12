#ifndef TRADE_BOT_I_MARKET_HPP
#define TRADE_BOT_I_MARKET_HPP


#include <string>
#include <vector>
#include <chrono>
#include <core/types.hpp>
#include <cstdint>

class Client;


// RestAPI implementation
class IMarket {
public:
    virtual ~IMarket() = default;
    virtual InstrumentInfo getInstrument(const std::string& ticker) = 0;


    virtual InstrumentInfo getInstrument(
        const std::string& ticker,
        const std::string& classCode
    ) = 0;

    
    virtual std::vector<Candle> getCandles(
        const InstrumentInfo& instrument,
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to,
        CandleInterval interval) = 0;

protected:
    friend class Client;

    virtual OrderResult buy(
        const Client& client,
        const InstrumentInfo& instrument,
        std::int64_t lots,
        double limitPrice
    ) = 0;

    virtual OrderResult sell(
        const Client& client,
        const InstrumentInfo& instrument,
        std::int64_t lots,
        double limitPrice
    ) = 0;

    virtual AccountInfo getAccountInfo(
        const Client& client
    ) = 0;
};


#endif /*TRADE_BOT_I_MARKET_HPP*/
