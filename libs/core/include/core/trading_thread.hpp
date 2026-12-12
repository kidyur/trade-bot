#ifndef TRADE_BOT_TRADING_THREAD
#define TRADE_BOT_TRADING_THREAD


#include <core/trading_strategy.hpp>
#include <core/client.hpp>
#include <core/types.hpp>

#include <cstdint>
#include <memory>
#include <condition_variable>
#include <chrono>
#include <mutex>
#include <string>
#include <atomic>
#include <thread>

enum class SessionState { Stopped, Running, Failed };

class TradingThread {
public:
    TradingThread(
        std::shared_ptr<TradingStrategy> strg,
        std::shared_ptr<Client> client,
        const std::string& ticker,
        const std::int32_t intervalSec
    );

    ~TradingThread() { stop(); }

    TradingThread(const TradingThread&) = delete;
    TradingThread& operator=(const TradingThread&) = delete;

    void stop();

    void resume();

    SessionState state() const { return state_.load(); }
    bool isRunning() const { return state() == SessionState::Running; }
    bool failed() const { return state() == SessionState::Failed; }

    std::int32_t getTimeLiving() const {
        using namespace std::chrono;
        return duration_cast<seconds>(steady_clock::now() - birthTime_).count();
    };
    std::int32_t getTimeRunning() const { return runningTimeSeconds_.load(); }
    std::int64_t getLotsExecuted() const { return lotsExecuted_.load(); }
    std::int32_t getProfitPercentage() const { return 0; }; 
    std::int64_t getProfitRub() const { return 0; };

private:
    std::chrono::steady_clock::time_point birthTime_ =
        std::chrono::steady_clock::now();
    std::atomic<std::int32_t> runningTimeSeconds_{0};
    std::atomic<std::int64_t> lotsExecuted_{0};
    std::shared_ptr<TradingStrategy> strg_;
    std::shared_ptr<Client> client_;
    std::string ticker_;
    std::atomic<SessionState> state_ = SessionState::Stopped;
    std::int32_t intervalSec_ = TradingThread::INTERVAL_UNSET;
    std::mutex lifecycleMutex_;
    std::mutex waitMutex_;
    std::condition_variable_any wake_;
    std::jthread thread_;

    void loop(std::stop_token stopToken);

public:
    const static std::int32_t INTERVAL_UNSET = -1;
};

#endif
