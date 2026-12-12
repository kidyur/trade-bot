
#include <core/trading_strategy.hpp>
#include <core/engine.hpp>
#include <core/trading_thread.hpp>

#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <string>
#include <cstdint>
#include <thread>


void Engine::start(
    const std::string& strgName,
    std::shared_ptr<TradingStrategy> strategy, 
    const std::string& ticker,
    std::shared_ptr<Client> client,
    const std::int32_t intervalSec)
{
    if (strgName.size() == 0) 
        throw std::invalid_argument("strategy's name must be non-empty");

    if (tradingThreads_.find(strgName) != tradingThreads_.cend()) 
        throw std::invalid_argument("strategy with this name already exists");
        
    std::unique_ptr<TradingThread> thrd = std::make_unique<TradingThread>(
        strategy,
        client,
        ticker,
        intervalSec
    );

    tradingThreads_[strgName] = std::move(thrd); 
}


void Engine::kill(const std::string& strategyName) 
{
    stop(strategyName);
    tradingThreads_.erase(tradingThreads_.find(strategyName));
}


void Engine::stop(const std::string& strategyName) 
{
    if (tradingThreads_.find(strategyName) == tradingThreads_.cend()) {
        throw std::invalid_argument("Trading thread with this name does not exist");
    }
    tradingThreads_[strategyName]->stop();
}

void Engine::resume(const std::string& strategyName) 
{
    if (tradingThreads_.find(strategyName) == tradingThreads_.cend()) {
        throw std::invalid_argument("Trading thread with this name does not exist");
    }
    tradingThreads_[strategyName]->resume();
}

SessionState Engine::state(const std::string& name) const
{
    const auto it = tradingThreads_.find(name);
    if (it == tradingThreads_.end()) {
        return SessionState::Stopped;
    }
    return it->second->state();
}

void Engine::info(const std::string& strgName)  
{
    if (tradingThreads_.find(strgName) != tradingThreads_.cend()) {
        std::cout 
            << "Trading strategy name: " << strgName << '\n'
            << "Running (seconds): " << tradingThreads_[strgName]->getTimeRunning() << '\n'
            << "Lots executed: " << tradingThreads_[strgName]->getLotsExecuted()
            << std::endl;
    } else {
        std::cout 
            << "There is no trading thread with this name (" << strgName << ")." << std::endl;
    }
}


void Engine::list() {
    for (auto& [threadName, thread] : tradingThreads_) 
        info(threadName);
};
