
#include "client.hpp"
#include <stdexcept>


Client::Client(std::unique_ptr<ITransport> transport)
    : transport_(std::move(transport)) {
    if (!transport_) {
        throw std::invalid_argument("transport must not be null");
    }
}


SecurityInfo Client::getSecurity(const std::string& ticker) {
    return transport_->getSecurity(ticker);
}


BuyResult Client::buy(const SecurityInfo& security,
                long long lots,
                double limitPrice) {
    if (lots <= 0) {
        throw std::invalid_argument("lots must be > 0");
    }
    if (limitPrice <= 0.0) {
        throw std::invalid_argument("limitPrice must be > 0");
    }
    return transport_->buy(security, lots, limitPrice);
}
