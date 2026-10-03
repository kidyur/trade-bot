#ifndef TRADE_BOT_ITRANSPORT_HPP
#define TRADE_BOT_ITRANSPORT_HPP

#include <string>
#include "types.hpp"


class ITransport {
public:
    virtual ~ITransport() = default;


    virtual SecurityInfo getSecurity(const std::string& ticker) = 0;


    virtual BuyResult buy(const SecurityInfo& security,
                          long long lots,
                          double limitPrice) = 0;
};


#endif /*TRADE_BOT_ITRANSPORT_HPP*/
