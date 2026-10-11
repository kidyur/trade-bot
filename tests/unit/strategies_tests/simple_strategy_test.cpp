// #include <gtest/gtest.h>
// #include <gmock/gmock.h>

// #include <chrono>
// #include <memory>
// #include <string>
// #include <vector>

// #include <core/client.hpp>
// #include <core/imarket.hpp>
// #include <core/types.hpp>

// #include <strategies/simple_strategy.hpp>

// #include <mocks/market.hpp>

// using ::testing::_;
// using ::testing::InSequence;
// using ::testing::Return;
// using ::testing::StrictMock;


// // ============================================================
// // Helpers
// // ============================================================

// static InstrumentInfo makeInstrument()
// {
//     InstrumentInfo instrument;

//     instrument.ticker = "LQDT";
//     instrument.uid = "test-uid";
//     instrument.lotSize = 1;

//     instrument.bestBid = 100.0;
//     instrument.bestAsk = 101.0;

//     return instrument;
// }


// static OrderResult makeSuccessfulOrder(
//     const std::string& orderId
// )
// {
//     OrderResult result;

//     result.orderId = orderId;
//     result.lotsRequested = 1;
//     result.lotsExecuted = 1;

//     return result;
// }

// static OrderResult makeFailedOrder()
// {
//     OrderResult result;

//     result.lotsRequested = 1;
//     result.lotsExecuted = 0;

//     return result;
// }

// // ============================================================
// // Tests
// // ============================================================

// TEST(SimpleStrategyTest, FirstStepBuysOneLot)
// {
//     auto market =
//         std::make_shared<StrictMock<MockMarket>>();

//     const InstrumentInfo instrument =
//         makeInstrument();

//     EXPECT_CALL(
//         *market,
//         getInstrument("LQDT")
//     )
//     .WillOnce(
//         Return(instrument)
//     );

//     EXPECT_CALL(
//         *market,
//         buy(
//             _,
//             _,
//             1,
//             instrument.bestAsk
//         )
//     )
//     .WillOnce(
//         Return(
//             makeSuccessfulOrder("buy-order")
//         )
//     );

//     auto client =
//         std::make_shared<Client>(
//             market,
//             "account",
//             "token"
//         );

//     SimpleStrategy strategy(
//         client,
//         "LQDT"
//     );

//     //strategy.getAdvice();
// }


// TEST(SimpleStrategyTest, SecondStepSellsOneLot)
// {
//     auto market =
//         std::make_shared<StrictMock<MockMarket>>();

//     const InstrumentInfo instrument =
//         makeInstrument();

//     {
//         InSequence sequence;

//         EXPECT_CALL(
//             *market,
//             getInstrument("LQDT")
//         )
//         .WillOnce(
//             Return(instrument)
//         );

//         EXPECT_CALL(
//             *market,
//             buy(
//                 _,
//                 _,
//                 1,
//                 instrument.bestAsk
//             )
//         )
//         .WillOnce(
//             Return(
//                 makeSuccessfulOrder("buy-order")
//             )
//         );

//         EXPECT_CALL(
//             *market,
//             getInstrument("LQDT")
//         )
//         .WillOnce(
//             Return(instrument)
//         );

//         EXPECT_CALL(
//             *market,
//             sell(
//                 _,
//                 _,
//                 1,
//                 instrument.bestBid
//             )
//         )
//         .WillOnce(
//             Return(
//                 makeSuccessfulOrder("sell-order")
//             )
//         );
//     }

//     auto client =
//         std::make_shared<Client>(
//             market,
//             "account",
//             "token"
//         );

//     SimpleStrategy strategy(
//         client,
//         "LQDT"
//     );

//     //strategy.getAdvice();
//     //strategy.getAdvice();
// }


// TEST(SimpleStrategyTest, StopsAfterTwoSuccessfulOrders)
// {
//     auto market =
//         std::make_shared<StrictMock<MockMarket>>();

//     const InstrumentInfo instrument =
//         makeInstrument();

//     {
//         InSequence sequence;

//         EXPECT_CALL(
//             *market,
//             getInstrument("LQDT")
//         )
//         .WillOnce(
//             Return(instrument)
//         );

//         EXPECT_CALL(
//             *market,
//             buy(
//                 _,
//                 _,
//                 1,
//                 instrument.bestAsk
//             )
//         )
//         .WillOnce(
//             Return(
//                 makeSuccessfulOrder("buy-order")
//             )
//         );

//         EXPECT_CALL(
//             *market,
//             getInstrument("LQDT")
//         )
//         .WillOnce(
//             Return(instrument)
//         );

//         EXPECT_CALL(
//             *market,
//             sell(
//                 _,
//                 _,
//                 1,
//                 instrument.bestBid
//             )
//         )
//         .WillOnce(
//             Return(
//                 makeSuccessfulOrder("sell-order")
//             )
//         );
//     }

//     auto client =
//         std::make_shared<Client>(
//             market,
//             "account",
//             "token"
//         );

//     SimpleStrategy strategy(
//         client,
//         "LQDT"
//     );

//     //strategy.getAdvice();
//     //strategy.getAdvice();

//     // Must do nothing.
//     //strategy.getAdvice();
//     //strategy.getAdvice();
// }


// TEST(SimpleStrategyTest, RetriesBuyAfterFailedBuy)
// {
//     auto market =
//         std::make_shared<StrictMock<MockMarket>>();

//     const InstrumentInfo instrument =
//         makeInstrument();

//     EXPECT_CALL(
//         *market,
//         getInstrument("LQDT")
//     )
//     .Times(2)
//     .WillRepeatedly(
//         Return(instrument)
//     );

//     EXPECT_CALL(
//         *market,
//         buy(
//             _,
//             _,
//             1,
//             instrument.bestAsk
//         )
//     )
//     .WillOnce(
//         Return(
//             makeFailedOrder()
//         )
//     )
//     .WillOnce(
//         Return(
//             makeSuccessfulOrder("buy-order")
//         )
//     );

//     auto client =
//         std::make_shared<Client>(
//             market,
//             "account",
//             "token"
//         );

//     SimpleStrategy strategy(
//         client,
//         "LQDT"
//     );

//     // Failure must not increment orderCounter_.
//     //strategy.getAdvice();

//     // Therefore strategy must try BUY again.
//     //strategy.getAdvice();
// }


// TEST(SimpleStrategyTest, RetriesSellAfterFailedSell)
// {
//     auto market =
//         std::make_shared<StrictMock<MockMarket>>();

//     const InstrumentInfo instrument =
//         makeInstrument();

//     {
//         InSequence sequence;

//         EXPECT_CALL(
//             *market,
//             getInstrument("LQDT")
//         )
//         .WillOnce(
//             Return(instrument)
//         );

//         EXPECT_CALL(
//             *market,
//             buy(
//                 _,
//                 _,
//                 1,
//                 instrument.bestAsk
//             )
//         )
//         .WillOnce(
//             Return(
//                 makeSuccessfulOrder("buy-order")
//             )
//         );

//         EXPECT_CALL(
//             *market,
//             getInstrument("LQDT")
//         )
//         .WillOnce(
//             Return(instrument)
//         );

//         EXPECT_CALL(
//             *market,
//             sell(
//                 _,
//                 _,
//                 1,
//                 instrument.bestBid
//             )
//         )
//         .WillOnce(
//             Return(
//                 makeFailedOrder()
//             )
//         );

//         EXPECT_CALL(
//             *market,
//             getInstrument("LQDT")
//         )
//         .WillOnce(
//             Return(instrument)
//         );

//         EXPECT_CALL(
//             *market,
//             sell(
//                 _,
//                 _,
//                 1,
//                 instrument.bestBid
//             )
//         )
//         .WillOnce(
//             Return(
//                 makeSuccessfulOrder("sell-order")
//             )
//         );
//     }

//     auto client =
//         std::make_shared<Client>(
//             market,
//             "account",
//             "token"
//         );

//     SimpleStrategy strategy(
//         client,
//         "LQDT"
//     );

//     //strategy.getAdvice(); // BUY succeeds
//     //strategy.getAdvice(); // SELL fails
//     //strategy.getAdvice(); // SELL must be retried
// }