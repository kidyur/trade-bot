#include <core/trading_thread.hpp>

#include <cstdint>

TradingThread::TradingThread(
    std::shared_ptr<TradingStrategy> strg,
    std::shared_ptr<Client> client,
    const std::string& ticker,
    const std::int32_t intervalSec
) 
: client_(std::move(client))
, strg_(std::move(strg))
, ticker_(ticker)
, intervalSec_(intervalSec)
{
    if (intervalSec <= 0) 
        throw std::invalid_argument("interval must be positive integer");
    
    isRunning_.store(true);
    thread_ = std::thread(&TradingThread::loopSeconds_, this, intervalSec_);
};


void TradingThread::stop() 
{
    isRunning_.store(false);
    if (thread_.joinable())
        thread_.join();
}


void TradingThread::resume()
{
    if (isRunning_.load()) {
        return;
    }
    isRunning_.store(true);
    thread_ = std::thread(&TradingThread::loopSeconds_, this, intervalSec_);
}


void TradingThread::loopSeconds_(const std::int32_t seconds) {
    while (isRunning_) {
        StrategyAdvice advice = strg_->getAdvice(client_, ticker_); 
        OrderResult result = client_->listenToAdvice(advice);

        runningTimeSeconds_ += seconds;
        lotsExecuted_ += result.lotsExecuted;

        std::this_thread::sleep_for(std::chrono::seconds(seconds));
    }
}