#ifndef TRADE_BOT_SIMPLE_STRATEGY_HPP
#define TRADE_BOT_SIMPLE_STRATEGY_HPP

#include <core/trade_strategy.hpp>
#include <core/client.hpp>
#include <memory>


class SimpleStrategy final : public TradeStrategy {
public:
    SimpleStrategy(
        std::shared_ptr<Client> client,
        std::string ticker
    )
        : client_(std::move(client))
        , ticker_(std::move(ticker))
    { }
    ~SimpleStrategy() = default;

    void step() override;
private:
    int orderCounter_ = 0;
    std::shared_ptr<Client> client_;
    std::string ticker_;
};


#endif 