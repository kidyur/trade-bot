#ifndef TRADE_BOT_TBANK_REST_TRANSPORT_HPP
#define TRADE_BOT_TBANK_REST_TRANSPORT_HPP


#include <nlohmann/json.hpp>
#include <curl/curl.h>
#include <string>
#include <vector>
#include <chrono>
#include "itransport.hpp"
#include "types.hpp"

using json = nlohmann::json;

class TBankRestTransport final : public ITransport {
public:
    TBankRestTransport(std::string token,
                  std::string accountId = {},
                  std::string baseUrl =
                      "https://invest-public-api.tbank.ru/rest");


    ~TBankRestTransport() override {
        curl_global_cleanup();
    }


    InstrumentInfo getInstrument(const std::string& ticker) override;


    BuyResult buy(const InstrumentInfo& instrument,
                  long long lots,
                  double limitPrice) override;


    std::vector<Candle> getCandles(
                const InstrumentInfo& instrument,
                std::chrono::system_clock::time_point from,
                std::chrono::system_clock::time_point to,
                CandleInterval interval) override;
private:
    std::string token_;
    std::string accountId_;
    std::string baseUrl_;


    static size_t writeCallback(char* ptr,
                                size_t size,
                                size_t nmemb,
                                void* userdata);


    json post(const std::string& path, const json& body) const;


    static long long parseInt64(const json& obj,
                                const std::string& key);


    static double quotationToDouble(const json& quotation);


    static json doubleToQuotation(double value);


    static std::string uuidV4();


    static std::string generateOrderId();
    
 
    std::string candleIntervalToString(CandleInterval interval);


    std::string toIso8601(std::chrono::system_clock::time_point time);


    std::chrono::system_clock::time_point parseIso8601(
        const std::string& value
    );
};

#endif /*TRADE_BOT_TBANK_REST_TRANSPORT_HPP*/
