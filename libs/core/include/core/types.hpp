
#ifndef TRADE_BOT_TYPES_HPP
#define TRADE_BOT_TYPES_HPP

#include <string>
#include <chrono>

#include <string>
#include <unordered_map>
#include <cstdint>

enum class OrderType {
    Buy = 0,
    Sell
};

struct StrategyAdvice {
    OrderType orderType = OrderType::Buy;
    std::int32_t lotsToExecute = 0;
    std::string ticker = "";
};

struct AccountPosition {
    std::int64_t lots = 0;
    std::int64_t quantity = 0;

    double currentPrice = 0.0;
    double value = 0.0;
};

struct AccountInfo {
    double portfolioValue = 0.0;
    double cash = 0.0;

    std::unordered_map<std::string, AccountPosition> positions;
};

struct BuyRequest {
    std::int64_t lots;
    double limitPrice;
};

struct InstrumentInfo {
    std::string ticker;
    std::string name;
    std::string uid;
    std::string figi;
    std::string classCode;
    std::string currency;
    std::int32_t lotSize = 0;

    double lastPrice = 0.0;
    double bestBid = 0.0;
    double bestAsk = 0.0;
};

struct OrderResult {
    std::string orderId = "";
    std::string executionStatus = "";
    std::int64_t lotsRequested = 0;
    std::int64_t lotsExecuted = 0;
};

enum class CandleInterval {
    Minute1,
    Minute5,
    Minute15,
    Hour1,
    Day1
};

struct Candle {
    double open;
    double high;
    double low;
    double close;

    std::int64_t volume;

    std::chrono::system_clock::time_point time;
    bool isComplete = true;
};


#endif /*TRADE_BOT_TYPES_HPP*/
