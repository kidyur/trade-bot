#ifndef TRADE_BOT_TRADING_THREAD
#define TRADE_BOT_TRADING_THREAD


#include <core/trading_strategy.hpp>
#include <core/client.hpp>
#include <core/types.hpp>

#include <memory>
#include <future>
#include <chrono>
#include <string>
#include <atomic>

class TradingThread {
public:
    TradingThread(
        std::shared_ptr<TradingStrategy> strg,
        std::shared_ptr<Client> client,
        const std::string& ticker,
        const int intervalSec
    );

    TradingThread(const TradingThread&) = delete;
    TradingThread& operator=(const TradingThread&) = delete;

    void stop();

    void resume();

    int getTimeLiving() const {
        using namespace std::chrono;
        return duration_cast<seconds>(steady_clock::now() - birthTime_).count();
    };
    int getTimeRunning() const { return runningTimeSeconds_; }
    int getLotsExecuted() const { return lotsExecuted_; }
    int getProfitPercentage() const; 
    long long getProfitRub() const;

private:
    std::chrono::steady_clock::time_point birthTime_ =
        std::chrono::steady_clock::now();
    int runningTimeSeconds_ = 0; 
    int lotsExecuted_ = 0;
    std::shared_ptr<TradingStrategy> strg_;
    std::shared_ptr<Client> client_;
    std::thread thread_;
    std::string ticker_;
    std::atomic<bool> isRunning_ = false;
    int intervalSec_ = TradingThread::INTERVAL_UNSET;  

    void loopSeconds_(const int seconds);

public:
    const static int INTERVAL_UNSET = -1;
};

#endif