#include <strategies/simple_strategy.hpp>
#include <core/types.hpp>
#include <iostream>

void SimpleStrategy::step() {
    if (orderCounter_ > 1) {
        return;
    }

    OrderResult result;
    if (orderCounter_ == 0) {
        result = client_->buyLots(ticker_, 1);
    } else {
        result = client_->sellLots(ticker_, 1);
    } 

    if (result.lotsExecuted != 0) {
        std::cout << "Order executed successfully" << std::endl;
        orderCounter_++;
    } else {
        std::cout << "Order execution failed" << std::endl;
    }
}