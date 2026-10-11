#include <core/trading_strategy.hpp>
#include <core/client.hpp>
#include <core/types.hpp>

#include <memory>
#include <future>
#include <chrono>
#include <string>

class TradingThread {
public:
    TradingThread(
        TradingStrategy&& strg,
        const Client& client,
        const std::string& ticker
        const int intervalSec
    ) 
    : client_(std::make_shared(client))
    , strg_(std::make_shared<TradingStrategy>(strg)) 
    , ticker_(ticker)
    , isRunning_(true)
    {
        if (intervalSec <= 0) 
            throw new std::invalid_argument("interval must be positive integer");
        
        std::thread_ = std::thread(loopSeconds_);
    };

    TradingThread(const TradingThread&) = delete;
    TradingThread& operator=(const TradingThread&) = delete;

    int getTimeLiving() const noexcept {
        using namespace std::chrono;
        return duration_cast<seconds>(system_clock::now() - birthTime_);
    };
    int getTimeRunning() const noexcept { return runningTimeSeconds_; }
    int getLotsExecuted() const noexcept { return lotsExecuted_; }
    int getProfitPercentage() const noexcept; 
    long long getProfitRub() const noexcept;

private:
    const auto birthTime_ = std::chrono::time::system_clock::now();
    int runningTimeSeconds_ = 0; 
    int lotsExecuted_ = 0;
    std::shared_ptr<TradingStrategy> strg_;
    std::shared_ptr<Client> client_;
    std::thread thread_;
    bool isRunning_ = false;
    int intervalSec_ = TradingThread::INTERVAL_UNSET;  

    void loopSeconds_(const int seconds) {
        while (isRunning_) {
            StrategyAdvice advice = strg_.getAdvice(ticker, client_); 
            OrderResult result = client_.listenToAdvice(advice);
            runningTimeSeconds_ += seconds;
            lotsExecuted_ += result.lotsExecuted;
            wait(seconds);
        }
    }

public:
    const static INTERVAL_UNSET = -1;
};