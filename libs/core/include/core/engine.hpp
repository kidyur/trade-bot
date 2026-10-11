#ifndef TRADE_BOT_ENGINE_HPP
#define TRADE_BOT_ENGINE_HPP

#include <core/trading_strategy.hpp>
#include <core/trading_thread.hpp>
#include <memory>


class Engine {
public:
    Engine(const Engine&) = delete;
    Engine(const Engine&&) = delete; 
    Engine& operator=(const Engine&) = delete;
    Engine& operator=(const Engine&&) = delete;

    void start(const TradeStrategy strategy, const int intervalMs);

    void kill(const std::string& strgName);

    void stop(const std::string& strgName);
    
    void info(const std::string& strgName) const noexcept;

    void list() const noexcept;

    static Engine& getInstance() {
        static Engine instance;
        return instance;
    }

private:
    Engine() = default;
    std::vector<std::unique_ptr<TradingThread>> tradingThreads_;
}

#endif // TRADE_BOT_ENGINE_HPP