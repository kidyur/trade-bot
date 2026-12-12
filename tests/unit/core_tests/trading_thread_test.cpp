#include <unit/test_doubles.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <core/trading_thread.hpp>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <cstdint>
#include <future>
#include <thread>


using namespace std::chrono_literals;

using ::testing::_;
using ::testing::Field;
using ::testing::Ref;
using ::testing::Return;
using ::testing::StrictMock;


class TradingThreadTest : public ::testing::Test {
protected:
    std::shared_ptr<StrictMock<MockMarket>> market_ =
        std::make_shared<StrictMock<MockMarket>>();

    std::shared_ptr<Client> client_ =
        std::make_shared<Client>(market_, "account", "token");
};


TEST_F(TradingThreadTest, RejectsZeroInterval)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 0)
    );

    EXPECT_THROW(
        TradingThread(strategy, client_, "LQDT", 0),
        std::invalid_argument
    );
}


TEST_F(TradingThreadTest, RejectsNegativeInterval)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 0)
    );

    EXPECT_THROW(
        TradingThread(strategy, client_, "LQDT", -1),
        std::invalid_argument
    );
}


TEST_F(TradingThreadTest, PassesClientAndTickerToStrategy)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 0)
    );

    TradingThread thread(strategy, client_, "LQDT", 1);

    const bool called = strategy->waitForCalls(1, 500ms);
    thread.stop();

    EXPECT_TRUE(called);
    EXPECT_EQ(strategy->lastClient(), client_);
    EXPECT_EQ(strategy->lastTicker(), "LQDT");
}


TEST_F(TradingThreadTest, AddsExecutedLotsToStatistics)
{
    const InstrumentInfo instrument = makeInstrument();
    const OrderResult result = makeOrderResult("order-1", 3, 3);
    std::promise<void> submitted;
    auto submission = submitted.get_future();

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_CALL(
        *market_,
        buy(
            Ref(*client_),
            Field(&InstrumentInfo::uid, instrument.uid),
            3,
            instrument.bestAsk
        )
    )
    .WillOnce([&] {
        submitted.set_value();
        return result;
    });

    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 3)
    );

    TradingThread thread(strategy, client_, "LQDT", 1);

    const auto submittedStatus = submission.wait_for(500ms);
    thread.stop();

    EXPECT_EQ(submittedStatus, std::future_status::ready);
    EXPECT_EQ(thread.getLotsExecuted(), 3);
}

TEST_F(TradingThreadTest, StopDuringPredictionSkipsOrder)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 1),
        100ms
    );
    TradingThread thread(strategy, client_, "LQDT", 60);
    ASSERT_TRUE(strategy->waitForCalls(1, 500ms));

    const auto started = std::chrono::steady_clock::now();
    thread.stop();

    EXPECT_LT(std::chrono::steady_clock::now() - started, 1s);
    EXPECT_EQ(thread.state(), SessionState::Stopped);
}

TEST_F(TradingThreadTest, BrokerExceptionFailsOnlyThisWorker)
{
    std::promise<void> failedCall;
    auto completion = failedCall.get_future();
    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce([&]() -> InstrumentInfo {
            failedCall.set_value();
            throw std::runtime_error("broker offline");
        });
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 1)
    );
    TradingThread thread(strategy, client_, "LQDT", 60);
    ASSERT_EQ(completion.wait_for(500ms), std::future_status::ready);
    thread.stop();

    EXPECT_EQ(thread.state(), SessionState::Failed);
}


TEST_F(TradingThreadTest, StopPreventsFurtherStrategyCalls)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 0)
    );

    TradingThread thread(strategy, client_, "LQDT", 1);

    const bool called = strategy->waitForCalls(1, 500ms);
    thread.stop();

    const std::size_t callsAfterStop = strategy->calls();
    std::this_thread::sleep_for(100ms);

    EXPECT_TRUE(called);
    EXPECT_EQ(strategy->calls(), callsAfterStop);
}


TEST_F(TradingThreadTest, StopCanBeCalledTwice)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 0)
    );

    TradingThread thread(strategy, client_, "LQDT", 1);

    const bool called = strategy->waitForCalls(1, 500ms);
    thread.stop();

    EXPECT_TRUE(called);
    EXPECT_NO_THROW(thread.stop());
}


TEST_F(TradingThreadTest, ResumeUsesOriginalInterval)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 0)
    );

    TradingThread thread(strategy, client_, "LQDT", 1);

    const bool firstCall = strategy->waitForCalls(1, 500ms);
    thread.stop();

    const std::size_t callsBeforeResume = strategy->calls();

    thread.resume();

    const bool resumed = strategy->waitForCalls(
        callsBeforeResume + 1,
        500ms
    );

    std::this_thread::sleep_for(100ms);
    thread.stop();

    EXPECT_TRUE(firstCall);
    EXPECT_TRUE(resumed);
    EXPECT_EQ(strategy->calls(), callsBeforeResume + 1);
}


TEST_F(TradingThreadTest, RunningTimeStopsGrowingAfterStop)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 0)
    );

    TradingThread thread(strategy, client_, "LQDT", 1);

    const bool called = strategy->waitForCalls(1, 500ms);
    thread.stop();

    const std::int32_t runningTime = thread.getTimeRunning();
    std::this_thread::sleep_for(100ms);

    EXPECT_TRUE(called);
    EXPECT_EQ(thread.getTimeRunning(), runningTime);
}


TEST_F(TradingThreadTest, LivingTimeUsesWallClockTime)
{
    auto strategy = std::make_shared<ControlledStrategy>(
        makeAdvice(OrderType::Buy, 0)
    );

    TradingThread thread(strategy, client_, "LQDT", 1);

    std::this_thread::sleep_for(1100ms);
    thread.stop();

    EXPECT_GE(thread.getTimeLiving(), 1);
}


#if GTEST_HAS_DEATH_TEST

TEST_F(TradingThreadTest, DestructorStopsRunningThread)
{
    EXPECT_EXIT(
        {
            auto strategy = std::make_shared<ControlledStrategy>(
                makeAdvice(OrderType::Buy, 0)
            );

            {
                TradingThread thread(strategy, client_, "LQDT", 1);
                strategy->waitForCalls(1, 500ms);
            }

            std::_Exit(0);
        },
        ::testing::ExitedWithCode(0),
        ""
    );
}

#endif
