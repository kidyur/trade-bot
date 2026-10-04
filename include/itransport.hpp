#ifndef TRADE_BOT_ITRANSPORT_HPP
#define TRADE_BOT_ITRANSPORT_HPP

#include <string>
#include "types.hpp"


class ITransport {
public:
    virtual ~ITransport() = default;


    virtual InstrumentInfo getInstrument(const std::string& ticker) = 0;


    virtual BuyResult buy(const InstrumentInfo& instrument,
                          long long lots,
                          double limitPrice) = 0;
    
                          
    virtual std::vector<Candle> getCandles(
        const InstrumentInfo& instrument,
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to,
        CandleInterval interval
    ) = 0;
};


#endif /*TRADE_BOT_ITRANSPORT_HPP*/
