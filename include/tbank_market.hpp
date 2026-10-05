#ifndef TRADE_BOT_TBANK_MARKET_HPP
#define TRADE_BOT_TBANK_MARKET_HPP


#include <nlohmann/json.hpp>
#include <curl/curl.h>
#include <string>
#include <vector>
#include <chrono>
#include "types.hpp"
#include "imarket.hpp"

using json = nlohmann::json;


// RestAPI implementation
class TBankMarket final : public IMarket {
public:
    TBankMarket(
        const std::string& readOnlyToken
    ) : readOnlyToken_(readOnlyToken) {};


    ~TBankMarket() {
        curl_global_cleanup();
    }


    BuyResult buy(
        const Client& client,
        const InstrumentInfo& instrument,
        long long lots,
        double limitPrice) override;


    InstrumentInfo getInstrument(const std::string& ticker) override;


    std::vector<Candle> getCandles(
        const InstrumentInfo& instrument,
        std::chrono::system_clock::time_point from,
        std::chrono::system_clock::time_point to,
        CandleInterval interval) override;

private:
    std::string readOnlyToken_ = "";
    const std::string baseUrl_ = "https://invest-public-api.tbank.ru/rest";


    static size_t writeCallback(char* ptr,
                                size_t size,
                                size_t nmemb,
                                void* userdata);


    json post(
        const std::string& path,
        const std::string& token, 
        const json& body
    ) const;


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


#endif /*TRADE_BOT_TBANK_MARKET_HPP*/
