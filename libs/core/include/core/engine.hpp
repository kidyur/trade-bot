#ifndef TRADE_BOT_ENGINE_HPP
#define TRADE_BOT_ENGINE_HPP

#include <core/trading_strategy.hpp>
#include <core/trading_thread.hpp>
#include <memory>
#include <cstdint>
#include <unordered_map>

class Engine {
public:
    Engine(const Engine&) = delete;
    Engine(const Engine&&) = delete; 
    Engine& operator=(const Engine&) = delete;
    Engine& operator=(const Engine&&) = delete;

    void start(
        const std::string& strgName,
        std::shared_ptr<TradingStrategy> strategy, 
        const std::string& ticker,
        std::shared_ptr<Client> client,
        const std::int32_t intervalSec
    );

    void kill(const std::string& strgName);

    void stop(const std::string& strgName);

    void resume(const std::string& strategyName);

    SessionState state(const std::string& name) const;

    void info(const std::string& strgName);

    void list();

    static Engine& getInstance() {
        static Engine instance;
        return instance;
    }

private:
    Engine() = default;
    std::unordered_map<std::string, std::unique_ptr<TradingThread>> tradingThreads_;
};

#endif // TRADE_BOT_ENGINE_HPP
