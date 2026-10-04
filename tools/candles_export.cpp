#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>

#include "client.hpp"
#include "pandas_bridge.hpp"
#include "tbank_rest_transport.hpp"
#include "best_ask_buy_strategy.hpp"

std::chrono::system_clock::duration parseRange(
    const std::string& value
)
{
    if (value.size() < 2) {
        throw std::invalid_argument("invalid range");
    }

    const long long count =
        std::stoll(value.substr(0, value.size() - 1));

    const char unit = value.back();

    switch (unit) {
        case 'm':
            return std::chrono::minutes(count);

        case 'h':
            return std::chrono::hours(count);

        case 'd':
            return std::chrono::hours(24 * count);

        default:
            throw std::invalid_argument(
                "unsupported range unit"
            );
    }
}


CandleInterval parseInterval(
    const std::string& value
)
{
    if (value == "1m") {
        return CandleInterval::Minute1;
    }

    if (value == "5m") {
        return CandleInterval::Minute5;
    }

    if (value == "15m") {
        return CandleInterval::Minute15;
    }

    throw std::invalid_argument(
        "unsupported candle interval"
    );
}


std::unique_ptr<ITransport> createTransport(
    const std::string& broker
)
{
    if (broker == "tinvest") {
        const char* token =
            std::getenv("TINVEST_TOKEN");

        if (token == nullptr) {
            throw std::runtime_error(
                "TINVEST_TOKEN is not set"
            );
        }

        return std::make_unique<TBankRestTransport>(
            token
        );
    }

    throw std::invalid_argument(
        "unsupported broker: " + broker
    );
}


int main(int argc, char** argv)
{
    if (argc != 5) {
        std::cerr
            << "Name:\n"
            << "  " << "candles_export - export the market data to .csv\n\n" 
            << "Usage:\n"
            << "  " << argv[0] << " <ticker> <range> <interval> <broker>\n\n"
            << "  " << "<ticker>    - Instrument's name (e.g. LQDT)\n"
            << "  " << "<range>     - Scale interval ('1m', '5m', '15m')\n"
            << "  " << "<interval>  - Interval, format: 'NU'\n"
            << "  " << "              N - number, U - unit ('m', 'h' or 'd')\n"
            << "  " << "<broker>    - Supported: 'tinvest'\n\n"
            << "Example:\n"
            << "  " << argv[0] << " LQDT 3h 1m tinvest\n";

        return 1;
    }

    try {
        const std::string ticker = argv[1];
        const std::string rangeString = argv[2];
        const std::string intervalString = argv[3];
        const std::string broker = argv[4];

        auto transport =
            createTransport(broker);

        Client client(
            std::move(transport),
            std::make_unique<BestAskBuyStrategy>()
        );

        const InstrumentInfo instrument =
            client.getInstrument(ticker);

        const auto to =
            std::chrono::system_clock::now();

        const auto from =
            to - parseRange(rangeString);

        const CandleInterval interval =
            parseInterval(intervalString);

        const auto candles =
            client.getCandles(
                instrument,
                from,
                to,
                interval
            );

        const std::string outputFile =
            ticker
            + "_"
            + rangeString
            + "_"
            + intervalString
            + ".csv";

        candlesToCsv(
            candles,
            outputFile
        );

        std::cout
            << "Ticker:   " << ticker << '\n'
            << "Broker:   " << broker << '\n'
            << "Candles:  " << candles.size() << '\n'
            << "Output:   " << outputFile << '\n';

        return 0;
    }
    catch (const std::exception& exception) {
        std::cerr
            << "Error: "
            << exception.what()
            << '\n';

        return 1;
    }
}