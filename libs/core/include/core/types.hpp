
#ifndef TRADE_BOT_TYPES_HPP
#define TRADE_BOT_TYPES_HPP

#include <string>
#include <chrono>

#include <string>
#include <unordered_map>

enum class OrderType {
    Buy = 0,
    Sell
};

struct StrategyAdvice {
    OrderType orderType = OrderType::Buy;
    int lotsToExecute = 0;
    std::string ticker = "";
};

struct AccountPosition {
    long long lots = 0;
    long long quantity = 0;

    double currentPrice = 0.0;
    double value = 0.0;
};

struct AccountInfo {
    double portfolioValue = 0.0;
    double cash = 0.0;

    std::unordered_map<std::string, AccountPosition> positions;
};

struct BuyRequest {
    long long lots;
    double limitPrice;
};

struct InstrumentInfo {
    std::string ticker;
    std::string name;
    std::string uid;
    std::string figi;
    std::string classCode;
    std::string currency;
    int lotSize = 0;

    double lastPrice = 0.0;
    double bestBid = 0.0;
    double bestAsk = 0.0;
};

struct OrderResult {
    std::string orderId = "";
    std::string executionStatus = "";
    long long lotsRequested = 0;
    long long lotsExecuted = 0;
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

    long long volume;

    std::chrono::system_clock::time_point time;
};


#endif /*TRADE_BOT_TYPES_HPP*/