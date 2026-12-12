#include <core/trading_thread.hpp>

#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <syncstream>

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
    
    resume();
};


void TradingThread::stop() 
{
    const std::lock_guard lock(lifecycleMutex_);
    if (thread_.joinable()) {
        thread_.request_stop();
        thread_.join();
    }
}


void TradingThread::resume()
{
    const std::lock_guard lock(lifecycleMutex_);
    if (isRunning()) {
        return;
    }
    if (thread_.joinable()) {
        thread_.join();
    }
    state_.store(SessionState::Running);
    try {
        thread_ = std::jthread([this](std::stop_token stopToken) {
            loop(stopToken);
        });
    } catch (...) {
        state_.store(SessionState::Stopped);
        throw;
    }
}


void TradingThread::loop(std::stop_token stopToken)
{
    using Clock = std::chrono::steady_clock;
    const auto started = Clock::now();
    const auto previousSeconds = runningTimeSeconds_.load();
    const auto interval = std::chrono::seconds(intervalSec_);
    auto finalState = SessionState::Stopped;
    try {
        while (!stopToken.stop_requested()) {
            const auto deadline = Clock::now() + interval;
            const auto advice = strg_->getAdvice(client_, ticker_);
            if (stopToken.stop_requested()) {
                break;
            }
            const auto result = client_->listenToAdvice(advice, stopToken);
            lotsExecuted_ += result.lotsExecuted;
            if (!result.orderId.empty()) {
                std::osyncstream(std::cout)
                    << '[' << ticker_ << "] order=" << result.orderId
                    << " status=" << result.executionStatus
                    << " filled=" << result.lotsExecuted << '\n';
            }

            std::unique_lock lock(waitMutex_);
            wake_.wait_until(lock, stopToken, deadline, [] { return false; });
            runningTimeSeconds_.store(previousSeconds +
                std::chrono::duration_cast<std::chrono::seconds>(
                    Clock::now() - started).count());
        }
    } catch (const std::exception& error) {
        finalState = SessionState::Failed;
        std::osyncstream(std::cerr)
            << '[' << ticker_ << "] trading stopped: " << error.what() << '\n';
    } catch (...) {
        finalState = SessionState::Failed;
        std::osyncstream(std::cerr)
            << '[' << ticker_ << "] trading stopped: unknown error\n";
    }
    runningTimeSeconds_.store(previousSeconds +
        std::chrono::duration_cast<std::chrono::seconds>(
            Clock::now() - started).count());
    state_.store(finalState);
}
