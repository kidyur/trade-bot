#include <strategies/simple_strategy.hpp>
#include <core/types.hpp>
#include <core/client.hpp>

#include <iostream>


StrategyAdvice SimpleStrategy::getAdvice(const std::shared_ptr<Client> client, const std::string& ticker) {
    StrategyAdvice advice = {
        .lotsToExecute = 0,
        .ticker = ticker,
    };

    if (orderCounter_ > 1) {
        return advice;
    }

    advice.lotsToExecute = 1;

    if (orderCounter_ == 0) {
        advice.orderType = OrderType::Buy;
    } else {
        advice.orderType = OrderType::Sell;
    } 

    return advice;
}