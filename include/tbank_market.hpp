#ifndef TRADE_BOT_TBANK_MARKET_HPP
#define TRADE_BOT_TBANK_MARKET_HPP


#include <string>
#include <vector>
#include <chrono>
#include <memory>
#include <grpcpp/grpcpp.h>
#include "types.hpp"
#include "imarket.hpp"


// Generated from T-Invest .proto files
#include "generated/marketdata.grpc.pb.h"
#include "generated/instruments.grpc.pb.h"
#include "generated/orders.grpc.pb.h"


class TBankMarket final : public IMarket {
public:
    TBankMarket(
        const std::string& readOnlyToken
    );


    InstrumentInfo getInstrument(const std::string& ticker) override;


    std::vector<Candle> getCandles(
        const InstrumentInfo& instrument,
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to,
        CandleInterval interval) override;

protected:
    BuyResult buy(
        const Client& client,
        const InstrumentInfo& instrument,
        long long lots,
        double limitPrice) override;

private:
    std::string readOnlyToken_ = "";
    const std::string endpoint = "invest-public-api.tbank.ru:443";


    std::shared_ptr<grpc::Channel> channel_;

    std::unique_ptr<
        tinkoff::public_::invest::api::contract::v1::MarketDataService::Stub
    > marketDataStub_;

    std::unique_ptr<
        tinkoff::public_::invest::api::contract::v1::InstrumentsService::Stub
    > instrumentsStub_;

    std::unique_ptr<
        tinkoff::public_::invest::api::contract::v1::OrdersService::Stub
    > ordersStub_;

    static void addAuthorization(
        grpc::ClientContext& context,
        const std::string& token
    );

    static double quotationToDouble(
        const tinkoff::public_::invest::api::contract::v1::Quotation& quotation
    );

    static void doubleToQuotation(
        double value,
        tinkoff::public_::invest::api::contract::v1::Quotation* quotation
    );

    static std::string uuidV4();

    static std::string generateOrderId();

    static tinkoff::public_::invest::api::contract::v1::CandleInterval
    toGrpcCandleInterval(
        CandleInterval interval
    );
};


#endif /*TRADE_BOT_TBANK_MARKET_HPP*/
