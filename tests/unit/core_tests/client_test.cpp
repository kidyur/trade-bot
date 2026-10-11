#include <gtest/gtest.h>
#include <gmock/gmock.h>

#include <chrono>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <core/client.hpp>
#include <core/imarket.hpp>
#include <core/types.hpp>

#include <mocks/market.hpp>


using ::testing::_;
using ::testing::Return;


// ============================================================
// Constructor / getters
// ============================================================

TEST(ClientTest, StoresAccountIdAndTradingToken)
{
    auto market = std::make_shared<MockMarket>();

    Client client(
        market,
        "account-123",
        "token-456"
    );

    EXPECT_EQ(client.getAccountId(), "account-123");
    EXPECT_EQ(client.getTradingToken(), "token-456");
}


// ============================================================
// buyLots
// ============================================================

TEST(ClientTest, BuyLotsRejectsZeroLots)
{
    auto market = std::make_shared<MockMarket>();

    Client client(
        market,
        "account",
        "token"
    );

    EXPECT_THROW(
        client.buyLots("LQDT", 0),
        std::invalid_argument
    );
}


TEST(ClientTest, BuyLotsRejectsNegativeLots)
{
    auto market = std::make_shared<MockMarket>();

    Client client(
        market,
        "account",
        "token"
    );

    EXPECT_THROW(
        client.buyLots("LQDT", -1),
        std::invalid_argument
    );
}


TEST(ClientTest, BuyLotsUsesBestAsk)
{
    auto market = std::make_shared<MockMarket>();

    InstrumentInfo instrument;
    instrument.ticker = "LQDT";
    instrument.uid = "test-uid";
    instrument.lotSize = 1;
    instrument.bestBid = 101.20;
    instrument.bestAsk = 101.25;

    EXPECT_CALL(
        *market,
        getInstrument("LQDT")
    )
    .WillOnce(
        Return(instrument)
    );

    OrderResult expectedResult;
    expectedResult.orderId = "buy-order";
    expectedResult.lotsRequested = 2;
    expectedResult.lotsExecuted = 2;

    EXPECT_CALL(
        *market,
        buy(
            _,
            _,
            2,
            101.25
        )
    )
    .WillOnce(
        Return(expectedResult)
    );

    Client client(
        market,
        "account",
        "token"
    );

    const OrderResult result =
        client.buyLots("LQDT", 2);

    EXPECT_EQ(result.orderId, "buy-order");
    EXPECT_EQ(result.lotsRequested, 2);
    EXPECT_EQ(result.lotsExecuted, 2);
}


// ============================================================
// buyForBudget
// ============================================================

TEST(ClientTest, BuyForBudgetCalculatesWholeLots)
{
    auto market = std::make_shared<MockMarket>();

    InstrumentInfo instrument;
    instrument.ticker = "TEST";
    instrument.lotSize = 2;
    instrument.bestAsk = 100.0;

    EXPECT_CALL(
        *market,
        getInstrument("TEST")
    )
    .WillOnce(
        Return(instrument)
    );

    // One lot costs:
    //
    // 2 * 100 = 200
    //
    // 1000 / 200 = 5 lots.

    EXPECT_CALL(
        *market,
        buy(
            _,
            _,
            5,
            100.0
        )
    )
    .WillOnce(
        Return(OrderResult{})
    );

    Client client(
        market,
        "account",
        "token"
    );

    client.buyForBudget("TEST", 1000.0);
}


TEST(ClientTest, BuyForBudgetRoundsLotsDown)
{
    auto market = std::make_shared<MockMarket>();

    InstrumentInfo instrument;
    instrument.ticker = "TEST";
    instrument.lotSize = 2;
    instrument.bestAsk = 100.0;

    EXPECT_CALL(
        *market,
        getInstrument("TEST")
    )
    .WillOnce(
        Return(instrument)
    );

    // One lot costs 200.
    //
    // 999 / 200 = 4 whole lots.

    EXPECT_CALL(
        *market,
        buy(
            _,
            _,
            4,
            100.0
        )
    )
    .WillOnce(
        Return(OrderResult{})
    );

    Client client(
        market,
        "account",
        "token"
    );

    client.buyForBudget("TEST", 999.0);
}


// ============================================================
// sellLots
// ============================================================

TEST(ClientTest, SellLotsRejectsZeroLots)
{
    auto market = std::make_shared<MockMarket>();

    Client client(
        market,
        "account",
        "token"
    );

    EXPECT_THROW(
        client.sellLots("LQDT", 0),
        std::invalid_argument
    );
}


TEST(ClientTest, SellLotsRejectsNegativeLots)
{
    auto market = std::make_shared<MockMarket>();

    Client client(
        market,
        "account",
        "token"
    );

    EXPECT_THROW(
        client.sellLots("LQDT", -1),
        std::invalid_argument
    );
}


TEST(ClientTest, SellLotsUsesBestBid)
{
    auto market = std::make_shared<MockMarket>();

    InstrumentInfo instrument;
    instrument.ticker = "LQDT";
    instrument.uid = "test-uid";
    instrument.lotSize = 1;
    instrument.bestBid = 99.50;
    instrument.bestAsk = 99.70;

    EXPECT_CALL(
        *market,
        getInstrument("LQDT")
    )
    .WillOnce(
        Return(instrument)
    );

    OrderResult expectedResult;
    expectedResult.orderId = "sell-order";
    expectedResult.lotsRequested = 3;
    expectedResult.lotsExecuted = 3;

    EXPECT_CALL(
        *market,
        sell(
            _,
            _,
            3,
            99.50
        )
    )
    .WillOnce(
        Return(expectedResult)
    );

    Client client(
        market,
        "account",
        "token"
    );

    const OrderResult result =
        client.sellLots("LQDT", 3);

    EXPECT_EQ(result.orderId, "sell-order");
    EXPECT_EQ(result.lotsRequested, 3);
    EXPECT_EQ(result.lotsExecuted, 3);
}


// ============================================================
// sellForBudget
// ============================================================

TEST(ClientTest, SellForBudgetCalculatesWholeLots)
{
    auto market = std::make_shared<MockMarket>();

    InstrumentInfo instrument;
    instrument.ticker = "TEST";
    instrument.lotSize = 2;
    instrument.bestBid = 100.0;

    EXPECT_CALL(
        *market,
        getInstrument("TEST")
    )
    .WillOnce(
        Return(instrument)
    );

    // One lot is worth 200.
    //
    // 1000 / 200 = 5 lots.

    EXPECT_CALL(
        *market,
        sell(
            _,
            _,
            5,
            100.0
        )
    )
    .WillOnce(
        Return(OrderResult{})
    );

    Client client(
        market,
        "account",
        "token"
    );

    client.sellForBudget("TEST", 1000.0);
}


// ============================================================
// info()
// ============================================================

TEST(ClientTest, InfoReturnsAccountInfoFromMarket)
{
    auto market = std::make_shared<MockMarket>();

    AccountInfo account;
    account.portfolioValue = 150000.0;
    account.cash = 25000.0;

    EXPECT_CALL(
        *market,
        getAccountInfo(_)
    )
    .WillOnce(
        Return(account)
    );

    Client client(
        market,
        "account",
        "token"
    );

    const AccountInfo result =
        client.info();

    EXPECT_DOUBLE_EQ(
        result.portfolioValue,
        150000.0
    );

    EXPECT_DOUBLE_EQ(
        result.cash,
        25000.0
    );
}


// ============================================================
// info(ticker)
// ============================================================

TEST(ClientTest, InfoByTickerReturnsPositionLots)
{
    auto market = std::make_shared<MockMarket>();

    AccountInfo account;

    AccountPosition position;
    position.lots = 42;

    account.positions["LQDT"] = position;

    EXPECT_CALL(
        *market,
        getAccountInfo(_)
    )
    .WillOnce(
        Return(account)
    );

    Client client(
        market,
        "account",
        "token"
    );

    EXPECT_EQ(
        client.info("LQDT"),
        42
    );
}


TEST(ClientTest, InfoByTickerReturnsZeroWhenPositionDoesNotExist)
{
    auto market = std::make_shared<MockMarket>();

    AccountInfo account;

    EXPECT_CALL(
        *market,
        getAccountInfo(_)
    )
    .WillOnce(
        Return(account)
    );

    Client client(
        market,
        "account",
        "token"
    );

    EXPECT_EQ(
        client.info("LQDT"),
        0
    );
}