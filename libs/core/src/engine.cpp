
#include <core/trade_strategy.hpp>
#include <core/engine.hpp>

#include <iostream>
#include <stdexcept>
#include <unordered_map>
#include <string>
#include <thread>


void Engine::start(
    const std::string& strgName,
    const TradeStrategy strategy, 
    const int intervalMs)
{
    if (strgName.size() == 0) 
        throw new std::invalid_argument("strategy's name must be non-empty");

    if (tradingThreads_.find(strgName) == tradingThreads_::cend()) 
        throw new std::invalid_argument("strategy's name must be non-empty");
        
    std::unique_ptr<std::thread> strgThreadPtr 
        = std::make_unique<std::thread(trade_, strategy, intervalMs)>();

    tradingThreads_[strgName] = std::move(strgThreadPtr); 
}


void Engine::kill(const std::string& strategyName) 
{
    stop(strategyName);
    tradingThreads_.erase(strategyName);
}


void Engine::stop(const std::string& strategyName) 
{
    tradingThreads_[strategyName].join();
}


void Engine::info(const std::string& strgName) const noexcept 
{
    if (tradingThreads_.find(strgName) != tradingThreads_::cend()) {
        const auto thread = tradingThreads_[strgName]; 
        std::cout 
            << "Trading strategy name: " << strgName << '\n'
            << "Running (seconds): " << thread.getTimeInSec() << '\n'
            << "Lots executed: " << thread.getLotsExecuted() << '\n'
            << "Total profit (%): " << thread.getProfitPercentage() << '\n'
            << "Total Profit (RUB):" << thread.getProfitRub() << std::endl;
    } else {
        std::cout 
            << "There is no trading thread with this name (" << strgName << ")." << std::endl;
    }
}


void Engine::list() const noexcept {
    for (auto& [threadName, thread] : tradingThreads_) 
        info(threadName);
};


void Engine::trade_(const TradeStrategy strg, const int intervalMs) 
{

}