#include <unit/test_doubles.hpp>

#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>


using ::testing::_;
using ::testing::Field;
using ::testing::Ref;
using ::testing::Return;
using ::testing::StrictMock;


class ClientTest : public ::testing::Test {
protected:
    std::shared_ptr<StrictMock<MockMarket>> market_ =
        std::make_shared<StrictMock<MockMarket>>();

    Client client_{market_, "account", "token"};
};


TEST_F(ClientTest, StoresCredentials)
{
    EXPECT_EQ(client_.getAccountId(), "account");
    EXPECT_EQ(client_.getTradingToken(), "token");
}


TEST_F(ClientTest, BuyLotsRejectsZeroLots)
{
    EXPECT_THROW(client_.buyLots("LQDT", 0), std::invalid_argument);
}


TEST_F(ClientTest, BuyLotsRejectsNegativeLots)
{
    EXPECT_THROW(client_.buyLots("LQDT", -1), std::invalid_argument);
}


TEST_F(ClientTest, BuyLotsRejectsInvalidBestAsk)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.bestAsk = 0.0;

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_THROW(client_.buyLots("LQDT", 1), std::runtime_error);
}


TEST_F(ClientTest, BuyLotsUsesBestAskAndReturnsMarketResult)
{
    const InstrumentInfo instrument = makeInstrument();
    const OrderResult expected = makeOrderResult("buy-order", 2, 2);

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_CALL(
        *market_,
        buy(
            Ref(client_),
            Field(&InstrumentInfo::uid, instrument.uid),
            2,
            instrument.bestAsk
        )
    )
        .WillOnce(Return(expected));

    const OrderResult actual = client_.buyLots("LQDT", 2);

    EXPECT_EQ(actual.orderId, expected.orderId);
    EXPECT_EQ(actual.lotsRequested, expected.lotsRequested);
    EXPECT_EQ(actual.lotsExecuted, expected.lotsExecuted);
}


TEST_F(ClientTest, BuyForBudgetRejectsNonPositiveBudget)
{
    EXPECT_THROW(client_.buyForBudget("LQDT", 0.0), std::invalid_argument);
    EXPECT_THROW(client_.buyForBudget("LQDT", -1.0), std::invalid_argument);
}


TEST_F(ClientTest, BuyForBudgetRejectsInvalidBestAsk)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.bestAsk = 0.0;

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_THROW(client_.buyForBudget("LQDT", 1000.0), std::runtime_error);
}


TEST_F(ClientTest, BuyForBudgetRejectsInvalidLotSize)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.lotSize = 0;

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_THROW(client_.buyForBudget("LQDT", 1000.0), std::runtime_error);
}


TEST_F(ClientTest, BuyForBudgetRejectsBudgetBelowOneLot)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.lotSize = 10;
    instrument.bestAsk = 101.0;

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_THROW(client_.buyForBudget("LQDT", 1000.0), std::runtime_error);
}


TEST_F(ClientTest, BuyForBudgetRoundsDownToWholeLots)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.lotSize = 10;
    instrument.bestAsk = 100.0;

    const OrderResult expected = makeOrderResult("budget-buy", 2, 2);

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_CALL(
        *market_,
        buy(Ref(client_), _, 2, instrument.bestAsk)
    )
        .WillOnce(Return(expected));

    const OrderResult actual = client_.buyForBudget("LQDT", 2999.0);

    EXPECT_EQ(actual.orderId, expected.orderId);
    EXPECT_EQ(actual.lotsRequested, 2);
    EXPECT_EQ(actual.lotsExecuted, 2);
}


TEST_F(ClientTest, SellLotsRejectsNonPositiveLots)
{
    EXPECT_THROW(client_.sellLots("LQDT", 0), std::invalid_argument);
    EXPECT_THROW(client_.sellLots("LQDT", -1), std::invalid_argument);
}


TEST_F(ClientTest, SellLotsRejectsInvalidBestBid)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.bestBid = 0.0;

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_THROW(client_.sellLots("LQDT", 1), std::runtime_error);
}


TEST_F(ClientTest, SellLotsUsesBestBidAndReturnsMarketResult)
{
    const InstrumentInfo instrument = makeInstrument();
    const OrderResult expected = makeOrderResult("sell-order", 3, 3);

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_CALL(
        *market_,
        sell(
            Ref(client_),
            Field(&InstrumentInfo::uid, instrument.uid),
            3,
            instrument.bestBid
        )
    )
        .WillOnce(Return(expected));

    const OrderResult actual = client_.sellLots("LQDT", 3);

    EXPECT_EQ(actual.orderId, expected.orderId);
    EXPECT_EQ(actual.lotsRequested, expected.lotsRequested);
    EXPECT_EQ(actual.lotsExecuted, expected.lotsExecuted);
}


TEST_F(ClientTest, SellForBudgetRejectsNonPositiveBudget)
{
    EXPECT_THROW(client_.sellForBudget("LQDT", 0.0), std::invalid_argument);
    EXPECT_THROW(client_.sellForBudget("LQDT", -1.0), std::invalid_argument);
}


TEST_F(ClientTest, SellForBudgetRejectsInvalidBestBid)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.bestBid = 0.0;

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_THROW(client_.sellForBudget("LQDT", 1000.0), std::runtime_error);
}


TEST_F(ClientTest, SellForBudgetRejectsInvalidLotSize)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.lotSize = 0;

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_THROW(client_.sellForBudget("LQDT", 1000.0), std::runtime_error);
}


TEST_F(ClientTest, SellForBudgetRejectsBudgetBelowOneLot)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.lotSize = 10;
    instrument.bestBid = 100.0;

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_THROW(client_.sellForBudget("LQDT", 999.0), std::runtime_error);
}


TEST_F(ClientTest, SellForBudgetRoundsDownToWholeLots)
{
    InstrumentInfo instrument = makeInstrument();
    instrument.lotSize = 10;
    instrument.bestBid = 100.0;

    const OrderResult expected = makeOrderResult("budget-sell", 2, 2);

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_CALL(
        *market_,
        sell(Ref(client_), _, 2, instrument.bestBid)
    )
        .WillOnce(Return(expected));

    const OrderResult actual = client_.sellForBudget("LQDT", 2999.0);

    EXPECT_EQ(actual.orderId, expected.orderId);
    EXPECT_EQ(actual.lotsRequested, 2);
    EXPECT_EQ(actual.lotsExecuted, 2);
}


TEST_F(ClientTest, ZeroLotsAdviceDoesNothing)
{
    const StrategyAdvice advice = makeAdvice(OrderType::Buy, 0);

    const OrderResult result = client_.listenToAdvice(advice);

    EXPECT_TRUE(result.orderId.empty());
    EXPECT_EQ(result.lotsRequested, 0);
    EXPECT_EQ(result.lotsExecuted, 0);
}


TEST_F(ClientTest, NegativeLotsAdviceDoesNothing)
{
    const StrategyAdvice advice = makeAdvice(OrderType::Sell, -3);

    const OrderResult result = client_.listenToAdvice(advice);

    EXPECT_TRUE(result.orderId.empty());
    EXPECT_EQ(result.lotsRequested, 0);
    EXPECT_EQ(result.lotsExecuted, 0);
}


TEST_F(ClientTest, BuyAdviceDelegatesToBuyLots)
{
    const InstrumentInfo instrument = makeInstrument();
    const OrderResult expected = makeOrderResult("advice-buy", 2, 2);
    const StrategyAdvice advice = makeAdvice(OrderType::Buy, 2);

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_CALL(
        *market_,
        buy(Ref(client_), _, 2, instrument.bestAsk)
    )
        .WillOnce(Return(expected));

    const OrderResult actual = client_.listenToAdvice(advice);

    EXPECT_EQ(actual.orderId, expected.orderId);
    EXPECT_EQ(actual.lotsExecuted, 2);
}


TEST_F(ClientTest, SellAdviceDelegatesToSellLots)
{
    const InstrumentInfo instrument = makeInstrument();
    const OrderResult expected = makeOrderResult("advice-sell", 3, 3);
    const StrategyAdvice advice = makeAdvice(OrderType::Sell, 3);

    EXPECT_CALL(*market_, getInstrument("LQDT"))
        .WillOnce(Return(instrument));

    EXPECT_CALL(
        *market_,
        sell(Ref(client_), _, 3, instrument.bestBid)
    )
        .WillOnce(Return(expected));

    const OrderResult actual = client_.listenToAdvice(advice);

    EXPECT_EQ(actual.orderId, expected.orderId);
    EXPECT_EQ(actual.lotsExecuted, 3);
}


TEST_F(ClientTest, InfoReturnsAccountInfo)
{
    AccountInfo account;
    account.portfolioValue = 12345.0;
    account.cash = 678.0;

    EXPECT_CALL(*market_, getAccountInfo(Ref(client_)))
        .WillOnce(Return(account));

    const AccountInfo actual = client_.info();

    EXPECT_DOUBLE_EQ(actual.portfolioValue, account.portfolioValue);
    EXPECT_DOUBLE_EQ(actual.cash, account.cash);
}


TEST_F(ClientTest, InfoByTickerReturnsPositionLots)
{
    AccountInfo account;
    account.positions["LQDT"].lots = 17;

    EXPECT_CALL(*market_, getAccountInfo(Ref(client_)))
        .WillOnce(Return(account));

    EXPECT_EQ(client_.info("LQDT"), 17);
}


TEST_F(ClientTest, InfoByTickerReturnsZeroForMissingPosition)
{
    AccountInfo account;

    EXPECT_CALL(*market_, getAccountInfo(Ref(client_)))
        .WillOnce(Return(account));

    EXPECT_EQ(client_.info("LQDT"), 0);
}
