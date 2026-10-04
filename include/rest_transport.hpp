#ifndef TRADE_BOT_REST_TRANSPORT_HPP
#define TRADE_BOT_REST_TRANSPORT_HPP


#include <nlohmann/json.hpp>
#include <curl/curl.h>
#include <string>
#include "itransport.hpp"
#include "types.hpp"

using json = nlohmann::json;

class RestTransport final : public ITransport {
public:
    RestTransport(std::string token,
                  std::string accountId = {},
                  std::string baseUrl =
                      "https://invest-public-api.tbank.ru/rest");


    ~RestTransport() override {
        curl_global_cleanup();
    }


    InstrumentInfo getInstrument(const std::string& ticker);


    BuyResult buy(const InstrumentInfo& instrument,
                  long long lots,
                  double limitPrice);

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
};

#endif /*TRADE_BOT_REST_TRANSPORT_HPP*/
