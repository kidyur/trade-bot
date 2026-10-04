
#include <nlohmann/json.hpp>
#include <random>
#include <ctime>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include "tbank_rest_transport.hpp"


using json = nlohmann::json;


TBankRestTransport::TBankRestTransport(std::string token,
                std::string accountId,
                std::string baseUrl)
    : token_(std::move(token)),
        accountId_(std::move(accountId)),
        baseUrl_(std::move(baseUrl)) {
    if (token_.empty()) {
        throw std::invalid_argument("T-Invest token must not be empty");
    }

    const CURLcode rc = curl_global_init(CURL_GLOBAL_DEFAULT);
    if (rc != CURLE_OK) {
        throw std::runtime_error(
            std::string("curl_global_init failed: ") +
            curl_easy_strerror(rc));
    }
}


InstrumentInfo TBankRestTransport::getInstrument(const std::string& ticker) {
    // 1. Search by ticker/name.
    const json found = post(
        "/tinkoff.public.invest.api.contract.v1.InstrumentsService/"
        "FindInstrument",
        {
            {"query", ticker},
            {"instrumentKind", "INSTRUMENT_TYPE_UNSPECIFIED"},
            {"apiTradeAvailableFlag", true}
        });

    if (!found.contains("instruments") ||
        !found["instruments"].is_array()) {
        throw std::runtime_error(
            "FindInstrument returned no instruments array");
    }

    const json* exact = nullptr;
    for (const auto& item : found["instruments"]) {
        if (item.value("ticker", "") == ticker) {
            exact = &item;
            break;
        }
    }

    if (exact == nullptr) {
        throw std::runtime_error(
            "Instrument with ticker " + ticker + " was not found");
    }

    const std::string uid = exact->value("uid", "");
    if (uid.empty()) {
        throw std::runtime_error(
            "FindInstrument returned instrument without UID");
    }

    // 2. Request full instrument data. This gives us lot size, currency,
    //    class code, etc.
    const json details = post(
        "/tinkoff.public.invest.api.contract.v1.InstrumentsService/"
        "GetInstrumentBy",
        {
            {"idType", "INSTRUMENT_ID_TYPE_UID"},
            {"id", uid}
        });

    if (!details.contains("instrument")) {
        throw std::runtime_error(
            "GetInstrumentBy returned no instrument");
    }

    const auto& i = details["instrument"];

    InstrumentInfo result;
    result.ticker = i.value("ticker", ticker);
    result.name = i.value("name", "");
    result.uid = i.value("uid", uid);
    result.figi = i.value("figi", "");
    result.classCode = i.value("classCode", "");
    result.currency = i.value("currency", "");
    result.lot = i.value("lot", 0);

    // 3. Read current order book.
    const json book = post(
        "/tinkoff.public.invest.api.contract.v1.MarketDataService/"
        "GetOrderBook",
        {
            {"depth", 1},
            {"instrumentId", result.uid}
        });

    if (book.contains("lastPrice")) {
        result.lastPrice = quotationToDouble(book["lastPrice"]);
    }

    if (book.contains("bids") && book["bids"].is_array() &&
        !book["bids"].empty()) {
        result.bestBid =
            quotationToDouble(book["bids"][0].at("price"));
    }

    if (book.contains("asks") && book["asks"].is_array() &&
        !book["asks"].empty()) {
        result.bestAsk =
            quotationToDouble(book["asks"][0].at("price"));
    }

    return result;
}

BuyResult TBankRestTransport::buy(
    const InstrumentInfo& instrument,
    long long lots,
    double limitPrice
)
{
    if (lots <= 0) {
        throw std::invalid_argument(
            "lots must be greater than zero"
        );
    }

    if (limitPrice <= 0.0) {
        throw std::invalid_argument(
            "limitPrice must be greater than zero"
        );
    }

    if (instrument.uid.empty()) {
        throw std::invalid_argument(
            "instrument uid is empty"
        );
    }

    const std::string requestId =
        generateOrderId();

    const nlohmann::json request = {
        {
            "quantity",
            std::to_string(lots)
        },
        {
            "price",
            doubleToQuotation(limitPrice)
        },
        {
            "direction",
            "ORDER_DIRECTION_BUY"
        },
        {
            "accountId",
            accountId_
        },
        {
            "orderType",
            "ORDER_TYPE_LIMIT"
        },
        {
            "orderId",
            requestId
        },
        {
            "instrumentId",
            instrument.uid
        },
        {
            "timeInForce",
            "TIME_IN_FORCE_FILL_OR_KILL"
        },
        {
            "priceType",
            "PRICE_TYPE_CURRENCY"
        },
        {
            "confirmMarginTrade",
            false
        }
    };

    const nlohmann::json response = post(
        "/tinkoff.public.invest.api.contract.v1."
        "OrdersService/PostOrder",
        request
    );

    BuyResult result;

    result.orderId =
        response.value("orderId", "");

    result.executionStatus =
        response.value(
            "executionReportStatus",
            ""
        );

    result.lotsRequested =
        parseInt64(
            response,
            "lotsRequested"
        );

    result.lotsExecuted =
        parseInt64(
            response,
            "lotsExecuted"
        );

    return result;
}


size_t TBankRestTransport::writeCallback(char* ptr,
                            size_t size,
                            size_t nmemb,
                            void* userdata) {
    const size_t bytes = size * nmemb;
    auto* output = static_cast<std::string*>(userdata);
    output->append(ptr, bytes);
    return bytes;
}

json TBankRestTransport::post(const std::string& path, const json& body) const {
    CURL* curl = curl_easy_init();
    if (!curl) {
        throw std::runtime_error("curl_easy_init failed");
    }

    std::string response;
    const std::string payload = body.dump();
    const std::string url = baseUrl_ + path;

    curl_slist* headers = nullptr;
    headers = curl_slist_append(
        headers, "Content-Type: application/json");
    headers = curl_slist_append(
        headers, "Accept: application/json");

    const std::string auth =
        "Authorization: Bearer " + token_;
    headers = curl_slist_append(headers, auth.c_str());

    // Optional client tag. It is useful when inspecting API traffic.
    headers = curl_slist_append(
        headers, "x-app-name: kopilka-cpp-example");

    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);
    curl_easy_setopt(
        curl, CURLOPT_POSTFIELDS, payload.c_str());
    curl_easy_setopt(
        curl, CURLOPT_POSTFIELDSIZE,
        static_cast<long>(payload.size()));

    curl_easy_setopt(
        curl, CURLOPT_WRITEFUNCTION, &writeCallback);
    curl_easy_setopt(
        curl, CURLOPT_WRITEDATA, &response);

    // Keep TLS certificate and hostname verification enabled.
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);

    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, 20L);

    const CURLcode rc = curl_easy_perform(curl);

    long httpCode = 0;
    curl_easy_getinfo(
        curl, CURLINFO_RESPONSE_CODE, &httpCode);

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if (rc != CURLE_OK) {
        throw std::runtime_error(
            std::string("HTTP transport error: ") +
            curl_easy_strerror(rc));
    }

    json parsed;
    try {
        parsed = json::parse(response);
    } catch (const std::exception&) {
        throw std::runtime_error(
            "T-Invest returned non-JSON response. HTTP " +
            std::to_string(httpCode) + ": " + response);
    }

    if (httpCode < 200 || httpCode >= 300) {
        std::ostringstream out;
        out << "T-Invest API error. HTTP "
            << httpCode << ": " << parsed.dump(2);
        throw std::runtime_error(out.str());
    }

    return parsed;
}

long long TBankRestTransport::parseInt64(const json& obj,
                            const std::string& key) {
    if (!obj.contains(key)) {
        return 0;
    }

    const auto& v = obj.at(key);
    if (v.is_string()) {
        return std::stoll(v.get<std::string>());
    }
    if (v.is_number_integer()) {
        return v.get<long long>();
    }
    return 0;
}

double TBankRestTransport::quotationToDouble(const json& quotation) {
    const long long units =
        parseInt64(quotation, "units");

    long long nano = 0;
    if (quotation.contains("nano")) {
        if (quotation["nano"].is_number_integer()) {
            nano = quotation["nano"].get<long long>();
        } else if (quotation["nano"].is_string()) {
            nano =
                std::stoll(
                    quotation["nano"].get<std::string>());
        }
    }

    return static_cast<double>(units) +
            static_cast<double>(nano) / 1'000'000'000.0;
}

json TBankRestTransport::doubleToQuotation(double value) {
    const double integerPart = std::trunc(value);
    long long units =
        static_cast<long long>(integerPart);

    long long nano = static_cast<long long>(
        std::llround(
            (value - integerPart) * 1'000'000'000.0));

    // Normalize rounding overflow.
    if (nano >= 1'000'000'000LL) {
        ++units;
        nano -= 1'000'000'000LL;
    } else if (nano <= -1'000'000'000LL) {
        --units;
        nano += 1'000'000'000LL;
    }

    return {
        {"units", std::to_string(units)},
        {"nano", nano}
    };
}

std::string TBankRestTransport::uuidV4() {
    std::random_device rd;
    std::mt19937_64 gen(rd());
    std::uniform_int_distribution<unsigned int> byte(0, 255);

    unsigned char b[16];
    for (auto& x : b) {
        x = static_cast<unsigned char>(byte(gen));
    }

    // RFC 4122 version 4 + variant.
    b[6] = static_cast<unsigned char>(
        (b[6] & 0x0F) | 0x40);
    b[8] = static_cast<unsigned char>(
        (b[8] & 0x3F) | 0x80);

    std::ostringstream out;
    out << std::hex << std::setfill('0');

    for (int i = 0; i < 16; ++i) {
        out << std::setw(2)
            << static_cast<int>(b[i]);

        if (i == 3 || i == 5 ||
            i == 7 || i == 9) {
            out << '-';
        }
    }

    return out.str();
}


std::vector<Candle> TBankRestTransport::getCandles(
    const InstrumentInfo& instrument,
    std::chrono::system_clock::time_point from,
    std::chrono::system_clock::time_point to,
    CandleInterval interval
)
{
    if (from >= to) {
        throw std::invalid_argument(
            "from must be earlier than to"
        );
    }

    if (instrument.uid.empty()) {
        throw std::invalid_argument(
            "instrument uid is empty"
        );
    }

    const nlohmann::json request = {
        {"from", toIso8601(from)},
        {"to", toIso8601(to)},
        {"interval", candleIntervalToString(interval)},
        {"instrumentId", instrument.uid}
    };

    const nlohmann::json response = post(
        "/tinkoff.public.invest.api.contract.v1."
        "MarketDataService/GetCandles",
        request
    );

    if (!response.contains("candles")) {
        throw std::runtime_error(
            "GetCandles response does not contain candles"
        );
    }

    std::vector<Candle> candles;

    const auto& jsonCandles =
        response.at("candles");

    candles.reserve(jsonCandles.size());

    for (const auto& item : jsonCandles) {
        Candle candle{
            .open = quotationToDouble(
                item.at("open")
            ),

            .high = quotationToDouble(
                item.at("high")
            ),

            .low = quotationToDouble(
                item.at("low")
            ),

            .close = quotationToDouble(
                item.at("close")
            ),

            .volume = parseInt64(
                item,
                "volume"
            ),

            .time = parseIso8601(
                item.at("time").get<std::string>()
            )
        };

        candles.push_back(
            std::move(candle)
        );
    }

    return candles;
}

std::string TBankRestTransport::candleIntervalToString(
    CandleInterval interval
)
{
    switch (interval) {
        case CandleInterval::Minute1:
            return "CANDLE_INTERVAL_1_MIN";

        case CandleInterval::Minute5:
            return "CANDLE_INTERVAL_5_MIN";

        case CandleInterval::Minute15:
            return "CANDLE_INTERVAL_15_MIN";

        case CandleInterval::Hour1:
            return "CANDLE_INTERVAL_HOUR";

        case CandleInterval::Day1:
            return "CANDLE_INTERVAL_DAY";
    }

    throw std::invalid_argument(
        "unsupported candle interval"
    );
}

std::string TBankRestTransport::toIso8601(
    std::chrono::system_clock::time_point time
)
{
    const std::time_t rawTime =
        std::chrono::system_clock::to_time_t(time);

    std::tm utcTime{};

    gmtime_r(
        &rawTime,
        &utcTime
    );

    std::ostringstream stream;

    stream
        << std::put_time(
            &utcTime,
            "%Y-%m-%dT%H:%M:%SZ"
        );

    return stream.str();
}

std::chrono::system_clock::time_point
TBankRestTransport::parseIso8601(
    const std::string& value
)
{
    std::tm time{};

    std::istringstream stream(value);

    stream >> std::get_time(
        &time,
        "%Y-%m-%dT%H:%M:%S"
    );

    if (stream.fail()) {
        throw std::runtime_error(
            "invalid ISO8601 timestamp: " + value
        );
    }

    const std::time_t rawTime =
        timegm(&time);

    return std::chrono::system_clock::from_time_t(
        rawTime
    );
}


std::string
TBankRestTransport::generateOrderId()
{
    static std::random_device rd;
    static std::mt19937_64 gen(rd());

    std::uniform_int_distribution<
        unsigned long long
    > dist;

    const auto a = dist(gen);
    const auto b = dist(gen);

    std::ostringstream stream;

    stream
        << std::hex
        << std::setfill('0')
        << std::setw(8)
        << ((a >> 32) & 0xffffffff)
        << '-'
        << std::setw(4)
        << ((a >> 16) & 0xffff)
        << '-'
        << std::setw(4)
        << ((a & 0x0fff) | 0x4000)
        << '-'
        << std::setw(4)
        << (((b >> 48) & 0x3fff) | 0x8000)
        << '-'
        << std::setw(12)
        << (b & 0xffffffffffffULL);

    return stream.str();
}