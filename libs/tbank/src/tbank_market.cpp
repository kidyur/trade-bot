#include <tbank/tbank_market.hpp>
#include <core/client.hpp>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <random>
#include <stdexcept>
#include <utility>


namespace ti = tinkoff::public_::invest::api::contract::v1;


namespace {

void checkStatus(
    const grpc::Status& status,
    const std::string& operation
)
{
    if (!status.ok()) {
        throw std::runtime_error(
            operation + " failed: " +
            status.error_message()
        );
    }
}

void checkSandboxOrder(const ti::PostOrderResponse& response,
                       const std::string& requestId)
{
    switch (response.execution_report_status()) {
    case ti::EXECUTION_REPORT_STATUS_FILL:
    case ti::EXECUTION_REPORT_STATUS_CANCELLED:
    case ti::EXECUTION_REPORT_STATUS_REJECTED:
        return;
    default:
        throw std::runtime_error(
            "Sandbox order is not terminal; request_id=" + requestId
        );
    }
}


google::protobuf::Timestamp toProtoTimestamp(
    std::chrono::system_clock::time_point time
)
{
    using namespace std::chrono;

    const auto duration = time.time_since_epoch();

    const auto seconds =
        duration_cast<std::chrono::seconds>(duration);

    const auto nanos =
        duration_cast<std::chrono::nanoseconds>(
            duration - seconds
        );

    google::protobuf::Timestamp result;
    result.set_seconds(seconds.count());
    result.set_nanos(
        static_cast<int32_t>(nanos.count())
    );

    return result;
}


std::chrono::system_clock::time_point fromProtoTimestamp(
    const google::protobuf::Timestamp& timestamp
)
{
    using namespace std::chrono;

    return system_clock::time_point{
        seconds(timestamp.seconds()) +
        nanoseconds(timestamp.nanos())
    };
}

} // namespace


TBankMarket::TBankMarket(
    const std::string& readOnlyToken,
    Environment environment
) : readOnlyToken_(readOnlyToken), environment_(environment)
{
    if (readOnlyToken_.empty()) {
        throw std::invalid_argument(
            "T-Invest read-only token must not be empty"
        );
    }

    grpc::SslCredentialsOptions sslOptions;

    channel_ = grpc::CreateChannel(
        environment == Environment::Sandbox
            ? SandboxEndpoint
            : "invest-public-api.tbank.ru:443",
        grpc::SslCredentials(sslOptions)
    );

    marketDataStub_ = ti::MarketDataService::NewStub(channel_);

    instrumentsStub_ = ti::InstrumentsService::NewStub(channel_);

    ordersStub_ = ti::OrdersService::NewStub(channel_);

    operationsStub_ = ti::OperationsService::NewStub(
        channel_
    );
}


void TBankMarket::addAuthorization(
    grpc::ClientContext& context,
    const std::string& token
)
{
    constexpr auto RpcTimeout = std::chrono::seconds(5);
    context.set_deadline(std::chrono::system_clock::now() + RpcTimeout);
    context.AddMetadata(
        "authorization",
        "Bearer " + token
    );
}


double TBankMarket::quotationToDouble(
    const ti::Quotation& quotation
)
{
    constexpr double nano = 1e-9;

    return static_cast<double>(quotation.units()) +
           static_cast<double>(quotation.nano()) * nano;
}


void TBankMarket::doubleToQuotation(
    double value,
    ti::Quotation* quotation
)
{
    if (quotation == nullptr) {
        throw std::invalid_argument(
            "quotation must not be null"
        );
    }

    const double unitsPart = std::trunc(value);

    const auto units =
        static_cast<std::int64_t>(unitsPart);

    const auto nano =
        static_cast<std::int32_t>(
            std::llround(
                (value - unitsPart) * 1'000'000'000.0
            )
        );

    quotation->set_units(units);
    quotation->set_nano(nano);
}


InstrumentInfo TBankMarket::getInstrument(
    const std::string& ticker
)
{
    if (ticker.empty()) {
        throw std::invalid_argument(
            "ticker must not be empty"
        );
    }

    grpc::ClientContext findContext;
    addAuthorization(findContext, readOnlyToken_);

    ti::FindInstrumentRequest findRequest;
    ti::FindInstrumentResponse findResponse;

    findRequest.set_query(ticker);

    /*
     * Критически важно:
     * T-Invest сразу отфильтрует инструменты,
     * которыми нельзя торговать через API.
     */
    findRequest.set_api_trade_available_flag(true);

    grpc::Status status =
        instrumentsStub_->FindInstrument(
            &findContext,
            findRequest,
            &findResponse
        );

    checkStatus(
        status,
        "FindInstrument"
    );

    std::vector<const ti::InstrumentShort*> candidates;

    for (const auto& candidate :
         findResponse.instruments())
    {
        /*
         * FindInstrument ищет по вхождению строки,
         * поэтому нам всё равно нужно проверить
         * точное совпадение ticker.
         */
        if (candidate.ticker() == ticker &&
            candidate.api_trade_available_flag())
        {
            candidates.push_back(
                &candidate
            );
        }
    }

    if (candidates.empty()) {
        throw std::runtime_error(
            "No API-tradable instrument found for ticker: " +
            ticker
        );
    }

    if (candidates.size() > 1) {
        std::string message =
            "Ticker is ambiguous: " +
            ticker +
            ". Available class codes:";

        for (const auto* candidate : candidates) {
            message +=
                " " +
                candidate->class_code();
        }

        throw std::runtime_error(
            message
        );
    }

    const auto& selected =
        *candidates.front();

    return getInstrument(
        selected.ticker(),
        selected.class_code()
    );
}


InstrumentInfo TBankMarket::getInstrument(
    const std::string& ticker,
    const std::string& classCode
)
{
    if (ticker.empty()) {
        throw std::invalid_argument(
            "ticker must not be empty"
        );
    }

    if (classCode.empty()) {
        throw std::invalid_argument(
            "classCode must not be empty"
        );
    }

    /*
     * --------------------------------------------------------
     * 1. Find exact API-tradable instrument
     * --------------------------------------------------------
     */

    grpc::ClientContext findContext;
    addAuthorization(findContext, readOnlyToken_);

    ti::FindInstrumentRequest findRequest;
    ti::FindInstrumentResponse findResponse;

    findRequest.set_query(ticker);
    findRequest.set_api_trade_available_flag(true);

    grpc::Status status =
        instrumentsStub_->FindInstrument(
            &findContext,
            findRequest,
            &findResponse
        );

    checkStatus(
        status,
        "FindInstrument"
    );

    const ti::InstrumentShort* found = nullptr;

    for (const auto& candidate :
         findResponse.instruments())
    {
        if (
            candidate.ticker() == ticker &&
            candidate.class_code() == classCode &&
            candidate.api_trade_available_flag()
        ) {
            found = &candidate;
            break;
        }
    }

    if (found == nullptr) {
        throw std::runtime_error(
            "API-tradable instrument not found: " +
            ticker +
            "_" +
            classCode
        );
    }

    /*
     * --------------------------------------------------------
     * 2. Get full information by UID
     * --------------------------------------------------------
     */

    grpc::ClientContext infoContext;
    addAuthorization(infoContext, readOnlyToken_);

    ti::InstrumentRequest infoRequest;
    ti::InstrumentResponse infoResponse;

    infoRequest.set_id_type(
        ti::INSTRUMENT_ID_TYPE_UID
    );

    infoRequest.set_id(
        found->uid()
    );

    status =
        instrumentsStub_->GetInstrumentBy(
            &infoContext,
            infoRequest,
            &infoResponse
        );

    checkStatus(
        status,
        "GetInstrumentBy"
    );

    const auto& grpcInstrument =
        infoResponse.instrument();

    /*
     * --------------------------------------------------------
     * 3. Get order book for this exact UID
     * --------------------------------------------------------
     */

    grpc::ClientContext orderBookContext;
    addAuthorization(
        orderBookContext,
        readOnlyToken_
    );

    ti::GetOrderBookRequest orderBookRequest;
    ti::GetOrderBookResponse orderBookResponse;

    orderBookRequest.set_instrument_id(
        grpcInstrument.uid()
    );

    orderBookRequest.set_depth(1);

    status =
        marketDataStub_->GetOrderBook(
            &orderBookContext,
            orderBookRequest,
            &orderBookResponse
        );

    checkStatus(
        status,
        "GetOrderBook"
    );

    double bestBid = 0.0;
    double bestAsk = 0.0;

    if (!orderBookResponse.bids().empty()) {
        bestBid =
            quotationToDouble(
                orderBookResponse.bids(0).price()
            );
    }

    if (!orderBookResponse.asks().empty()) {
        bestAsk =
            quotationToDouble(
                orderBookResponse.asks(0).price()
            );
    }

    /*
     * --------------------------------------------------------
     * 4. Build our internal representation
     * --------------------------------------------------------
     */

    InstrumentInfo result;

    result.ticker =
        grpcInstrument.ticker();

    result.classCode =
        grpcInstrument.class_code();

    result.name =
        grpcInstrument.name();

    result.uid =
        grpcInstrument.uid();

    result.lotSize =
        grpcInstrument.lot();

    result.bestBid =
        bestBid;

    result.bestAsk =
        bestAsk;

    return result;
}


std::vector<Candle> TBankMarket::getCandles(
    const InstrumentInfo& instrument,
    std::chrono::system_clock::time_point from,
    std::chrono::system_clock::time_point to,
    CandleInterval interval
)
{
    if (instrument.uid.empty()) {
        throw std::invalid_argument(
            "instrument UID must not be empty"
        );
    }

    if (from >= to) {
        throw std::invalid_argument(
            "from must be earlier than to"
        );
    }

    grpc::ClientContext context;

    addAuthorization(
        context,
        readOnlyToken_
    );

    ti::GetCandlesRequest request;
    ti::GetCandlesResponse response;

    request.set_instrument_id(
        instrument.uid
    );

    request.set_interval(
        toGrpcCandleInterval(interval)
    );

    *request.mutable_from() =
        toProtoTimestamp(from);

    *request.mutable_to() =
        toProtoTimestamp(to);

    grpc::Status status =
        marketDataStub_->GetCandles(
            &context,
            request,
            &response
        );

    checkStatus(
        status,
        "GetCandles"
    );

    std::vector<Candle> candles;

    candles.reserve(
        response.candles_size()
    );

    for (const auto& grpcCandle :
         response.candles())
    {
        Candle candle;

        candle.open =
            quotationToDouble(
                grpcCandle.open()
            );

        candle.high =
            quotationToDouble(
                grpcCandle.high()
            );

        candle.low =
            quotationToDouble(
                grpcCandle.low()
            );

        candle.close =
            quotationToDouble(
                grpcCandle.close()
            );

        candle.volume =
            grpcCandle.volume();

        candle.time =
            fromProtoTimestamp(
                grpcCandle.time()
            );

        candle.isComplete = grpcCandle.is_complete();
        candles.push_back(
            std::move(candle)
        );
    }

    return candles;
}

OrderResult TBankMarket::buy(
    const Client& client,
    const InstrumentInfo& instrument,
    std::int64_t lots,
    double limitPrice
)
{
    if (instrument.uid.empty()) {
        throw std::invalid_argument(
            "instrument UID must not be empty"
        );
    }

    if (lots <= 0) {
        throw std::invalid_argument(
            "lots must be positive"
        );
    }

    if (limitPrice <= 0.0) {
        throw std::invalid_argument(
            "limitPrice must be positive"
        );
    }

    if (client.getTradingToken().empty()) {
        throw std::runtime_error(
            "trading token is empty"
        );
    }

    if (client.getAccountId().empty()) {
        throw std::runtime_error(
            "account id is empty"
        );
    }

    grpc::ClientContext context;

    addAuthorization(
        context,
        client.getTradingToken()
    );

    ti::PostOrderRequest request;
    ti::PostOrderResponse response;

    request.set_instrument_id(
        instrument.uid
    );

    request.set_quantity(
        lots
    );

    request.set_direction(
        ti::ORDER_DIRECTION_BUY
    );

    request.set_account_id(
        client.getAccountId()
    );

    request.set_order_type(
        ti::ORDER_TYPE_LIMIT
    );

    request.set_order_id(
        generateOrderId()
    );

    doubleToQuotation(
        limitPrice,
        request.mutable_price()
    );

    request.set_time_in_force(
        ti::TIME_IN_FORCE_FILL_OR_KILL
    );

    request.set_price_type(
        ti::PRICE_TYPE_CURRENCY
    );

    request.set_confirm_margin_trade(
        false
    );

    grpc::Status status =
        ordersStub_->PostOrder(
            &context,
            request,
            &response
        );

    if (!status.ok()) {
        throw std::runtime_error(
            "PostOrder BUY failed: request_id=" + request.order_id() +
            ", code=" +
            std::to_string(status.error_code()) +
            ", message=" +
            status.error_message()
        );
    }

    if (environment_ == Environment::Sandbox) {
        checkSandboxOrder(response, request.order_id());
    }

    OrderResult result;

    result.orderId =
        response.order_id();

    result.executionStatus =
        ti::OrderExecutionReportStatus_Name(
            response.execution_report_status()
        );

    result.lotsRequested =
        response.lots_requested();

    result.lotsExecuted =
        response.lots_executed();

    return result;
}

ti::CandleInterval
TBankMarket::toGrpcCandleInterval(
    CandleInterval interval
)
{
    switch (interval) {
        case CandleInterval::Minute1:
            return ti::CANDLE_INTERVAL_1_MIN;

        case CandleInterval::Minute5:
            return ti::CANDLE_INTERVAL_5_MIN;

        case CandleInterval::Minute15:
            return ti::CANDLE_INTERVAL_15_MIN;

        case CandleInterval::Hour1:
            return ti::CANDLE_INTERVAL_HOUR;

        case CandleInterval::Day1:
            return ti::CANDLE_INTERVAL_DAY;
    }

    throw std::invalid_argument(
        "unsupported candle interval"
    );
}


std::string TBankMarket::generateOrderId()
{
    return uuidV4();
}


std::string TBankMarket::uuidV4()
{
    static thread_local std::mt19937_64 generator{
        std::random_device{}()
    };

    std::uniform_int_distribution<
        std::uint64_t
    > distribution;

    std::uint64_t high =
        distribution(generator);

    std::uint64_t low =
        distribution(generator);

    /*
     * UUID version 4.
     *
     * version = 0100
     */
    high &= 0xFFFFFFFFFFFF0FFFULL;
    high |= 0x0000000000004000ULL;

    /*
     * variant = 10xx
     */
    low &= 0x3FFFFFFFFFFFFFFFULL;
    low |= 0x8000000000000000ULL;

    constexpr char hex[] =
        "0123456789abcdef";

    std::string result(
        36,
        '0'
    );

    const std::int32_t dashPositions[] = {
        8, 13, 18, 23
    };

    for (std::int32_t pos : dashPositions) {
        result[pos] = '-';
    }

    std::int32_t position = 35;

    auto write = [&](std::uint64_t value) {
        for (int i = 0; i < 16; ++i) {
            while (result[position] == '-') {
                --position;
            }

            result[position] =
                hex[value & 0xF];

            value >>= 4;
            --position;
        }
    };

    write(low);
    write(high);

    return result;
}

OrderResult TBankMarket::sell(
    const Client& client,
    const InstrumentInfo& instrument,
    std::int64_t lots,
    double limitPrice
)
{
    if (instrument.uid.empty()) {
        throw std::invalid_argument(
            "instrument UID must not be empty"
        );
    }

    if (lots <= 0) {
        throw std::invalid_argument(
            "lots must be positive"
        );
    }

    if (limitPrice <= 0.0) {
        throw std::invalid_argument(
            "limitPrice must be positive"
        );
    }

    if (client.getTradingToken().empty()) {
        throw std::runtime_error(
            "trading token is empty"
        );
    }

    if (client.getAccountId().empty()) {
        throw std::runtime_error(
            "account id is empty"
        );
    }

    grpc::ClientContext context;

    addAuthorization(
        context,
        client.getTradingToken()
    );

    ti::PostOrderRequest request;
    ti::PostOrderResponse response;

    request.set_instrument_id(
        instrument.uid
    );

    request.set_quantity(
        lots
    );

    request.set_direction(
        ti::ORDER_DIRECTION_SELL
    );

    request.set_account_id(
        client.getAccountId()
    );

    request.set_order_type(
        ti::ORDER_TYPE_LIMIT
    );

    request.set_order_id(
        generateOrderId()
    );

    doubleToQuotation(
        limitPrice,
        request.mutable_price()
    );

    request.set_time_in_force(
        ti::TIME_IN_FORCE_FILL_OR_KILL
    );

    request.set_price_type(
        ti::PRICE_TYPE_CURRENCY
    );

    request.set_confirm_margin_trade(
        false
    );

    grpc::Status status =
        ordersStub_->PostOrder(
            &context,
            request,
            &response
        );

    if (!status.ok()) {
        throw std::runtime_error(
            "PostOrder SELL failed: request_id=" + request.order_id() +
            ", code=" +
            std::to_string(status.error_code()) +
            ", message=" +
            status.error_message()
        );
    }

    if (environment_ == Environment::Sandbox) {
        checkSandboxOrder(response, request.order_id());
    }

    OrderResult result;

    result.orderId =
        response.order_id();

    result.executionStatus =
        ti::OrderExecutionReportStatus_Name(
            response.execution_report_status()
        );

    result.lotsRequested =
        response.lots_requested();

    result.lotsExecuted =
        response.lots_executed();

    return result;
}


AccountInfo TBankMarket::getAccountInfo(
    const Client& client
)
{
    if (client.getAccountId().empty()) {
        throw std::runtime_error(
            "account id is empty"
        );
    }

    if (client.getTradingToken().empty()) {
        throw std::runtime_error(
            "client token is empty"
        );
    }

    AccountInfo result;

    /*
     * --------------------------------------------------------
     * 1. GetPortfolio
     * --------------------------------------------------------
     */

    grpc::ClientContext portfolioContext;

    addAuthorization(
        portfolioContext,
        client.getTradingToken()
    );

    ti::PortfolioRequest portfolioRequest;
    ti::PortfolioResponse portfolioResponse;

    portfolioRequest.set_account_id(
        client.getAccountId()
    );

    // Будем получать стоимость портфеля в рублях.
    portfolioRequest.set_currency(
        ti::PortfolioRequest::RUB
    );

    grpc::Status status =
        operationsStub_->GetPortfolio(
            &portfolioContext,
            portfolioRequest,
            &portfolioResponse
        );

    checkStatus(
        status,
        "GetPortfolio"
    );

    /*
     * total_amount_portfolio уже содержит
     * агрегированную стоимость портфеля.
     */
    result.portfolioValue =
        moneyValueToDouble(
            portfolioResponse.total_amount_portfolio()
        );

    /*
     * --------------------------------------------------------
     * 2. Portfolio positions
     * --------------------------------------------------------
     */

    for (const auto& position : portfolioResponse.positions())
    {
        if (position.instrument_uid().empty()) {
            continue;
        }

        const double quantity =
            quotationToDouble(
                position.quantity()
            );

        /*
         * Нам нужно количество лотов.
         *
         * quantity в PortfolioPosition — количество
         * инструментов в штуках.
         *
         * Для вычисления количества лотов нужно узнать
         * lot size инструмента.
         */

        grpc::ClientContext instrumentContext;

        addAuthorization(
            instrumentContext,
            readOnlyToken_
        );

        ti::InstrumentRequest instrumentRequest;
        ti::InstrumentResponse instrumentResponse;

        instrumentRequest.set_id_type(
            ti::INSTRUMENT_ID_TYPE_UID
        );

        instrumentRequest.set_id(
            position.instrument_uid()
        );

        status =
            instrumentsStub_->GetInstrumentBy(
                &instrumentContext,
                instrumentRequest,
                &instrumentResponse
            );

        checkStatus(
            status,
            "GetInstrumentBy"
        );

        const auto& instrument =
            instrumentResponse.instrument();
        
        const std::string& ticker = instrument.ticker();

        const std::int64_t lotSize =
            instrument.lot();

        if (lotSize <= 0) {
            throw std::runtime_error(
                "invalid lot size for instrument: " +
                ticker
            );
        }

        AccountPosition accountPosition;

        accountPosition.quantity =
            static_cast<std::int64_t>(
                std::llround(quantity)
            );

        accountPosition.lots =
            accountPosition.quantity / lotSize;

        accountPosition.currentPrice =
            moneyValueToDouble(
                position.current_price()
            );

        accountPosition.value =
            quantity *
            accountPosition.currentPrice;

        result.positions.emplace(
            ticker,
            std::move(accountPosition)
        );
    }

    /*
     * --------------------------------------------------------
     * 3. GetPositions
     * --------------------------------------------------------
     */

    grpc::ClientContext positionsContext;

    addAuthorization(
        positionsContext,
        client.getTradingToken()
    );

    ti::PositionsRequest positionsRequest;
    ti::PositionsResponse positionsResponse;

    positionsRequest.set_account_id(
        client.getAccountId()
    );

    status =
        operationsStub_->GetPositions(
            &positionsContext,
            positionsRequest,
            &positionsResponse
        );

    checkStatus(
        status,
        "GetPositions"
    );

    /*
     * cash здесь считаем как свободные RUB.
     *
     * GetPositions возвращает массив валютных остатков,
     * поэтому выбираем RUB.
     */
    for (const auto& money :
         positionsResponse.money())
    {
        if (money.currency() == "rub") {
            result.cash +=
                moneyValueToDouble(money);
        }
    }

    return result;
}

double TBankMarket::moneyValueToDouble(
    const ti::MoneyValue& value
)
{
    constexpr double nano = 1e-9;

    return static_cast<double>(
               value.units()
           ) +
           static_cast<double>(
               value.nano()
           ) * nano;
}
