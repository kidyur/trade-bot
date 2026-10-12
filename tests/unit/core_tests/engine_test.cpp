#include <unit/test_doubles.hpp>

#include <gtest/gtest.h>

#include <core/engine.hpp>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <thread>


using namespace std::chrono_literals;


class EngineTest : public ::testing::Test {
protected:
    Engine& engine_ = Engine::getInstance();

    std::shared_ptr<testing::StrictMock<MockMarket>> makeMarket()
    {
        return std::make_shared<testing::StrictMock<MockMarket>>();
    }

    std::shared_ptr<Client> makeClient(
        const std::shared_ptr<IMarket>& market
    )
    {
        return std::make_shared<Client>(market, "account", "token");
    }

    std::shared_ptr<ControlledStrategy> makeQuietStrategy()
    {
        return std::make_shared<ControlledStrategy>(
            makeAdvice(OrderType::Buy, 0)
        );
    }
};


TEST_F(EngineTest, GetInstanceAlwaysReturnsSameObject)
{
    Engine& first = Engine::getInstance();
    Engine& second = Engine::getInstance();

    EXPECT_EQ(&first, &second);
}


TEST_F(EngineTest, StartRejectsEmptyName)
{
    auto market = makeMarket();
    auto client = makeClient(market);
    auto strategy = makeQuietStrategy();

    EXPECT_THROW(
        engine_.start("", strategy, "LQDT", client, 1),
        std::invalid_argument
    );
}


TEST_F(EngineTest, StartAcceptsNewStrategyName)
{
    auto market = makeMarket();
    auto client = makeClient(market);
    auto strategy = makeQuietStrategy();

    EXPECT_NO_THROW(
        engine_.start(
            "engine-start-new",
            strategy,
            "LQDT",
            client,
            1
        )
    );

    EXPECT_NO_THROW(engine_.kill("engine-start-new"));
}


TEST_F(EngineTest, StartRejectsDuplicateName)
{
    auto firstMarket = makeMarket();
    auto firstClient = makeClient(firstMarket);
    auto firstStrategy = makeQuietStrategy();

    auto secondMarket = makeMarket();
    auto secondClient = makeClient(secondMarket);
    auto secondStrategy = makeQuietStrategy();

    engine_.start(
        "engine-duplicate",
        firstStrategy,
        "LQDT",
        firstClient,
        1
    );

    EXPECT_THROW(
        engine_.start(
            "engine-duplicate",
            secondStrategy,
            "LQDT",
            secondClient,
            1
        ),
        std::invalid_argument
    );

    engine_.kill("engine-duplicate");
}


TEST_F(EngineTest, UnknownNameCannotBeStopped)
{
    EXPECT_THROW(
        engine_.stop("engine-missing-stop"),
        std::invalid_argument
    );
}


TEST_F(EngineTest, UnknownNameCannotBeResumed)
{
    EXPECT_THROW(
        engine_.resume("engine-missing-resume"),
        std::invalid_argument
    );
}


TEST_F(EngineTest, UnknownNameCannotBeKilled)
{
    EXPECT_THROW(
        engine_.kill("engine-missing-kill"),
        std::invalid_argument
    );
}


TEST_F(EngineTest, KillRemovesStrategy)
{
    auto market = makeMarket();
    auto client = makeClient(market);
    auto strategy = makeQuietStrategy();

    engine_.start(
        "engine-kill",
        strategy,
        "LQDT",
        client,
        1
    );

    engine_.kill("engine-kill");

    EXPECT_THROW(
        engine_.stop("engine-kill"),
        std::invalid_argument
    );
}


TEST_F(EngineTest, StoppedStrategyCanBeResumed)
{
    auto market = makeMarket();
    auto client = makeClient(market);
    auto strategy = makeQuietStrategy();

    engine_.start(
        "engine-resume",
        strategy,
        "LQDT",
        client,
        1
    );

    const bool firstCall = strategy->waitForCalls(1, 500ms);
    engine_.stop("engine-resume");

    const std::size_t callsBeforeResume = strategy->calls();

    engine_.resume("engine-resume");

    const bool resumed = strategy->waitForCalls(
        callsBeforeResume + 1,
        500ms
    );

    engine_.kill("engine-resume");

    EXPECT_TRUE(firstCall);
    EXPECT_TRUE(resumed);
}


TEST_F(EngineTest, CanRunTwoStrategiesWithDifferentNames)
{
    auto firstMarket = makeMarket();
    auto firstClient = makeClient(firstMarket);
    auto firstStrategy = makeQuietStrategy();

    auto secondMarket = makeMarket();
    auto secondClient = makeClient(secondMarket);
    auto secondStrategy = makeQuietStrategy();

    engine_.start(
        "engine-first",
        firstStrategy,
        "LQDT",
        firstClient,
        1
    );

    engine_.start(
        "engine-second",
        secondStrategy,
        "SBER",
        secondClient,
        1
    );

    const bool firstCalled = firstStrategy->waitForCalls(1, 500ms);
    const bool secondCalled = secondStrategy->waitForCalls(1, 500ms);

    engine_.kill("engine-first");
    engine_.kill("engine-second");

    EXPECT_TRUE(firstCalled);
    EXPECT_TRUE(secondCalled);
}


TEST_F(EngineTest, NameCanBeReusedAfterKill)
{
    auto firstMarket = makeMarket();
    auto firstClient = makeClient(firstMarket);
    auto firstStrategy = makeQuietStrategy();

    engine_.start(
        "engine-reuse",
        firstStrategy,
        "LQDT",
        firstClient,
        1
    );

    engine_.kill("engine-reuse");

    auto secondMarket = makeMarket();
    auto secondClient = makeClient(secondMarket);
    auto secondStrategy = makeQuietStrategy();

    EXPECT_NO_THROW(
        engine_.start(
            "engine-reuse",
            secondStrategy,
            "SBER",
            secondClient,
            1
        )
    );

    engine_.kill("engine-reuse");
}
