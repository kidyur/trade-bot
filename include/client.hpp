#ifndef TRADE_BOT_CLIENT_HPP
#define TRADE_BOT_CLIENT_HPP

#include <string>
#include <memory>
#include "types.hpp"
#include "itransport.hpp"


class Client {
public:
    explicit Client(std::unique_ptr<ITransport> transport);


    SecurityInfo getSecurity(const std::string& ticker);


    BuyResult buy(const SecurityInfo& security,
                  long long lots,
                  double limitPrice);

private:
    std::unique_ptr<ITransport> transport_;
};


#endif /*TRADE_BOT_CLIENT_HPP*/