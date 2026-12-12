#ifndef TRADE_BOT_TBANK_MARKET_HPP
#define TRADE_BOT_TBANK_MARKET_HPP


#include <string>
#include <vector>
#include <chrono>
#include <memory>
#include <cstdint>

#include <grpcpp/grpcpp.h>
#include <core/types.hpp>
#include <core/imarket.hpp>


// Generated from T-Invest .proto files
#include <tbank_proto/marketdata.grpc.pb.h>
#include <tbank_proto/instruments.grpc.pb.h>
#include <tbank_proto/orders.grpc.pb.h>
#include <tbank_proto/operations.grpc.pb.h>


class TBankMarket final : public IMarket {
public:
    enum class Environment { Live, Sandbox };

    static constexpr auto SandboxEndpoint =
        "sandbox-invest-public-api.tbank.ru:443";

    TBankMarket(
        const std::string& readOnlyToken,
        Environment environment = Environment::Live
    );


    InstrumentInfo getInstrument(const std::string& ticker) override;


    InstrumentInfo getInstrument(const std::string& ticker, const std::string& classCode) override;


    std::vector<Candle> getCandles(
        const InstrumentInfo& instrument,
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to,
        CandleInterval interval) override;

protected:
    OrderResult buy(
        const Client& client,
        const InstrumentInfo& instrument,
        std::int64_t lots,
        double limitPrice) override;


    OrderResult sell(
        const Client& client,
        const InstrumentInfo& instrument,
        std::int64_t lots,
        double limitPrice) override;

    AccountInfo getAccountInfo(
        const Client& client
    ) override;

private:
    std::string readOnlyToken_ = "";
    Environment environment_;
    std::unique_ptr<
        tinkoff::public_::invest::api::contract::v1::OperationsService::Stub
    > operationsStub_;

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

    static double moneyValueToDouble(
        const tinkoff::public_::invest::api::contract::v1::MoneyValue& value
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
