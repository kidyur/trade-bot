// main.cpp
//
// T-Invest API example.
// - TradingClient owns a replaceable transport via composition.
// - RestTransport is a working REST implementation.
// - GrpcTransport keeps the same interface and is the extension point for gRPC.
// - main() finds the ETF "ВИМ Ликвидность" (ticker LQDT), reads its order book
//   and prints the current quote.
//
// Dependencies:
//   libcurl
//   nlohmann/json
//
// Build (Debian/Ubuntu):
//   g++ -std=c++20 -O2 -Wall -Wextra main.cpp -lcurl -o tinvest_example
//
// Run:
//   export TINVEST_TOKEN='your_read_or_trade_token'
//   ./tinvest_example
//
// To actually call buy(), also set:
//   export TINVEST_ACCOUNT_ID='your_account_id'
//
// NOTE: main() DOES NOT place an order.

#include <curl/curl.h>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

using json = nlohmann::json;

struct SecurityInfo {
    std::string ticker;
    std::string name;
    std::string uid;
    std::string figi;
    std::string classCode;
    std::string currency;
    int lot = 0;

    double lastPrice = 0.0;
    double bestBid = 0.0;
    double bestAsk = 0.0;
};

struct BuyResult {
    std::string orderId;
    std::string executionStatus;
    long long lotsRequested = 0;
    long long lotsExecuted = 0;
};

// Protocol-independent API used by the trading layer.
class IInvestTransport {
public:
    virtual ~IInvestTransport() = default;

    virtual SecurityInfo getSecurity(const std::string& ticker) = 0;

    // Places a BUY LIMIT order.
    // lots is the number of lots, NOT the number of individual securities.
    virtual BuyResult buy(const SecurityInfo& security,
                          long long lots,
                          double limitPrice) = 0;
};

// High-level trading class. It does not know whether communication happens
// over REST, gRPC, or another protocol.
class TradingClient {
public:
    explicit TradingClient(std::unique_ptr<IInvestTransport> transport)
        : transport_(std::move(transport)) {
        if (!transport_) {
            throw std::invalid_argument("transport must not be null");
        }
    }

    SecurityInfo getSecurity(const std::string& ticker) {
        return transport_->getSecurity(ticker);
    }

    BuyResult buy(const SecurityInfo& security,
                  long long lots,
                  double limitPrice) {
        if (lots <= 0) {
            throw std::invalid_argument("lots must be > 0");
        }
        if (limitPrice <= 0.0) {
            throw std::invalid_argument("limitPrice must be > 0");
        }
        return transport_->buy(security, lots, limitPrice);
    }

private:
    std::unique_ptr<IInvestTransport> transport_;
};

class RestTransport final : public IInvestTransport {
public:
    RestTransport(std::string token,
                  std::string accountId = {},
                  std::string baseUrl =
                      "https://invest-public-api.tbank.ru/rest")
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

    ~RestTransport() override {
        curl_global_cleanup();
    }

    SecurityInfo getSecurity(const std::string& ticker) override {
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

        SecurityInfo result;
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

    BuyResult buy(const SecurityInfo& security,
                  long long lots,
                  double limitPrice) override {
        if (accountId_.empty()) {
            throw std::runtime_error(
                "TINVEST_ACCOUNT_ID is required for buy()");
        }

        if (security.uid.empty()) {
            throw std::invalid_argument(
                "security UID must not be empty");
        }

        const json response = post(
            "/tinkoff.public.invest.api.contract.v1.OrdersService/"
            "PostOrder",
            {
                {"quantity", std::to_string(lots)},
                {"price", doubleToQuotation(limitPrice)},
                {"direction", "ORDER_DIRECTION_BUY"},
                {"accountId", accountId_},
                {"orderType", "ORDER_TYPE_LIMIT"},
                {"orderId", uuidV4()},
                {"instrumentId", security.uid},
                {"timeInForce", "TIME_IN_FORCE_FILL_OR_KILL"},
                {"priceType", "PRICE_TYPE_CURRENCY"},
                {"confirmMarginTrade", false}
            });

        BuyResult result;
        result.orderId = response.value("orderId", "");
        result.executionStatus =
            response.value("executionReportStatus", "");
        result.lotsRequested =
            parseInt64(response, "lotsRequested");
        result.lotsExecuted =
            parseInt64(response, "lotsExecuted");

        return result;
    }

private:
    std::string token_;
    std::string accountId_;
    std::string baseUrl_;

    static size_t writeCallback(char* ptr,
                                size_t size,
                                size_t nmemb,
                                void* userdata) {
        const size_t bytes = size * nmemb;
        auto* output = static_cast<std::string*>(userdata);
        output->append(ptr, bytes);
        return bytes;
    }

    json post(const std::string& path, const json& body) const {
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

    static long long parseInt64(const json& obj,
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

    static double quotationToDouble(const json& quotation) {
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

    static json doubleToQuotation(double value) {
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

    static std::string uuidV4() {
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
};

// Same protocol-independent contract as RestTransport.
//
// A real C++ gRPC implementation of T-Invest needs the C++ classes generated
// from T-Invest .proto files (plus grpc++/protobuf). Those generated classes
// cannot honestly be embedded into this single source file without copying a
// large amount of generated code.
//
// TradingClient itself does not need to change. Replace the body of these two
// methods with calls to InstrumentsService/MarketDataService/OrdersService
// stubs and then construct:
//
//   TradingClient client(
//       std::make_unique<GrpcTransport>(token, accountId));
//
class GrpcTransport final : public IInvestTransport {
public:
    GrpcTransport(std::string token,
                  std::string accountId = {})
        : token_(std::move(token)),
          accountId_(std::move(accountId)) {}

    SecurityInfo getSecurity(
        const std::string& /*ticker*/) override {
        throw std::runtime_error(
            "GrpcTransport requires T-Invest generated protobuf/"
            "gRPC C++ stubs. RestTransport is fully functional in "
            "this one-file example.");
    }

    BuyResult buy(const SecurityInfo& /*security*/,
                  long long /*lots*/,
                  double /*limitPrice*/) override {
        throw std::runtime_error(
            "GrpcTransport requires T-Invest generated protobuf/"
            "gRPC C++ stubs. RestTransport is fully functional in "
            "this one-file example.");
    }

private:
    std::string token_;
    std::string accountId_;
};

static std::string envOrEmpty(const char* name) {
    const char* value = std::getenv(name);
    return value ? std::string(value) : std::string();
}

int main() {
    try {
        const std::string token =
            envOrEmpty("TINVEST_TOKEN");

        if (token.empty()) {
            std::cerr
                << "Set TINVEST_TOKEN first.\n"
                << "Example:\n"
                << "  export TINVEST_TOKEN='...'\n";
            return 2;
        }

        const std::string accountId =
            envOrEmpty("TINVEST_ACCOUNT_ID");

        // Protocol can be swapped here without changing TradingClient.
        auto transport =
            std::make_unique<RestTransport>(
                token, accountId);

        TradingClient client(std::move(transport));

        // "ВИМ Ликвидность"
        const SecurityInfo lqdt =
            client.getSecurity("LQDT");

        std::cout << std::fixed
                  << std::setprecision(6);

        std::cout
            << "Instrument: "
            << lqdt.name << '\n'
            << "Ticker:     "
            << lqdt.ticker << '\n'
            << "UID:        "
            << lqdt.uid << '\n'
            << "FIGI:       "
            << lqdt.figi << '\n'
            << "ClassCode:  "
            << lqdt.classCode << '\n'
            << "Lot:        "
            << lqdt.lot << '\n'
            << "Currency:   "
            << lqdt.currency << '\n'
            << "Last:       "
            << lqdt.lastPrice << '\n'
            << "Best bid:   "
            << lqdt.bestBid << '\n'
            << "Best ask:   "
            << lqdt.bestAsk << '\n';

        // Example of an actual purchase.
        // Intentionally NOT executed by this demo.
        //
        // if (lqdt.bestAsk > 0.0) {
        //     BuyResult order =
        //         client.buy(lqdt, 1, lqdt.bestAsk);
        //
        //     std::cout
        //         << "Order ID: " << order.orderId << '\n'
        //         << "Status:   "
        //         << order.executionStatus << '\n';
        // }

        return 0;
    } catch (const std::exception& e) {
        std::cerr << "Error: "
                  << e.what() << '\n';
        return 1;
    }
}
