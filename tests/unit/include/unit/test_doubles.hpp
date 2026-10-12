#ifndef TRADE_TEST_DOUBLES_HPP
#define TRADE_TEST_DOUBLES_HPP

#include <gmock/gmock.h>

#include <core/client.hpp>
#include <core/imarket.hpp>
#include <core/trading_strategy.hpp>
#include <core/types.hpp>

#include <cstdint>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>


class MockMarket : public IMarket {
public:
    MOCK_METHOD(
        InstrumentInfo,
        getInstrument,
        (const std::string& ticker),
        (override)
    );

    MOCK_METHOD(
        InstrumentInfo,
        getInstrument,
        (const std::string& ticker, const std::string& classCode),
        (override)
    );

    MOCK_METHOD(
        std::vector<Candle>,
        getCandles,
        (
            const InstrumentInfo& instrument,
            std::chrono::system_clock::time_point from,
            std::chrono::system_clock::time_point to,
            CandleInterval interval
        ),
        (override)
    );

    MOCK_METHOD(
        OrderResult,
        buy,
        (
            const Client& client,
            const InstrumentInfo& instrument,
            std::int64_t lots,
            double limitPrice
        ),
        (override)
    );

    MOCK_METHOD(
        OrderResult,
        sell,
        (
            const Client& client,
            const InstrumentInfo& instrument,
            std::int64_t lots,
            double limitPrice
        ),
        (override)
    );

    MOCK_METHOD(
        AccountInfo,
        getAccountInfo,
        (const Client& client),
        (override)
    );
};


class ControlledStrategy final : public TradingStrategy {
public:
    explicit ControlledStrategy(
        StrategyAdvice advice,
        std::chrono::milliseconds delay =
            std::chrono::milliseconds(5)
    )
        : advice_(std::move(advice))
        , delay_(delay)
    {
    }

    StrategyAdvice getAdvice(
        const std::shared_ptr<Client> client,
        const std::string& ticker
    ) override
    {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            ++calls_;
            lastClient_ = client;
            lastTicker_ = ticker;
        }

        callsChanged_.notify_all();
        std::this_thread::sleep_for(delay_);
        return advice_;
    }

    bool waitForCalls(
        std::size_t expected,
        std::chrono::milliseconds timeout
    )
    {
        std::unique_lock<std::mutex> lock(mutex_);

        return callsChanged_.wait_for(lock, timeout, [&] {
            return calls_ >= expected;
        });
    }

    std::size_t calls() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return calls_;
    }

    std::shared_ptr<Client> lastClient() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastClient_;
    }

    std::string lastTicker() const
    {
        std::lock_guard<std::mutex> lock(mutex_);
        return lastTicker_;
    }

private:
    StrategyAdvice advice_;
    std::chrono::milliseconds delay_;

    mutable std::mutex mutex_;
    std::condition_variable callsChanged_;
    std::size_t calls_ = 0;
    std::shared_ptr<Client> lastClient_;
    std::string lastTicker_;
};


inline InstrumentInfo makeInstrument()
{
    InstrumentInfo instrument;
    instrument.ticker = "LQDT";
    instrument.uid = "test-uid";
    instrument.lotSize = 1;
    instrument.bestBid = 100.0;
    instrument.bestAsk = 101.0;
    return instrument;
}


inline StrategyAdvice makeAdvice(
    OrderType orderType,
    std::int64_t lotsToExecute
)
{
    StrategyAdvice advice;
    advice.orderType = orderType;
    advice.ticker = "LQDT";
    advice.lotsToExecute = lotsToExecute;
    return advice;
}


inline OrderResult makeOrderResult(
    std::string orderId,
    std::int64_t lotsRequested,
    std::int64_t lotsExecuted
)
{
    OrderResult result;
    result.orderId = std::move(orderId);
    result.lotsRequested = lotsRequested;
    result.lotsExecuted = lotsExecuted;
    return result;
}

#endif
