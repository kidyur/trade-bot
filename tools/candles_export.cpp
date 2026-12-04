#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <cstdint>
#include <vector>

#include "core/client.hpp"
#include "utils/pandas_bridge.hpp"
#include "tbank/tbank_market.hpp"

namespace {

std::chrono::system_clock::duration parseRange(
    const std::string& value
)
{
    if (value.size() < 2) {
        throw std::invalid_argument("invalid range");
    }

    const std::int64_t count =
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

    if (value == "1h") {
        return CandleInterval::Hour1;
    }

    if (value == "1d") {
        return CandleInterval::Day1;
    }

    throw std::invalid_argument(
        "unsupported candle interval"
    );
}


/*
 * T-Invest API limits the length of a single GetCandles
 * request. Fetching a longer period requires splitting
 * it into chunks and merging the result.
 *
 * Limits (see T-Invest API docs):
 *   1m / 5m / 15m  -> up to 1 day
 *   1h             -> up to 1 week
 *   1d             -> up to 1 year
 */
std::chrono::hours maxChunkPerRequest(
    CandleInterval interval
)
{
    switch (interval) {
        case CandleInterval::Minute1:
        case CandleInterval::Minute5:
        case CandleInterval::Minute15:
            return std::chrono::hours(24);

        case CandleInterval::Hour1:
            return std::chrono::hours(24 * 7);

        case CandleInterval::Day1:
            return std::chrono::hours(24 * 365);
    }

    throw std::invalid_argument(
        "unsupported candle interval"
    );
}


TBankMarket createMarket(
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

        return TBankMarket(
            token
        );
    }

    throw std::invalid_argument(
        "unsupported broker: " + broker
    );
}


std::vector<Candle> fetchCandles(
    TBankMarket& market,
    const InstrumentInfo& instrument,
    std::chrono::system_clock::time_point from,
    std::chrono::system_clock::time_point to,
    CandleInterval interval
)
{
    const auto chunk = maxChunkPerRequest(interval);

    std::vector<Candle> result;

    auto cursor = from;
    std::size_t requestNumber = 0;

    while (cursor < to) {
        auto chunkEnd = cursor + chunk;

        if (chunkEnd > to) {
            chunkEnd = to;
        }

        ++requestNumber;

        std::cerr
            << "Request " << requestNumber
            << ": fetching candles... "
            << std::flush;

        const auto part =
            market.getCandles(
                instrument,
                cursor,
                chunkEnd,
                interval
            );

        std::cerr
            << part.size()
            << " candle(s)\n";

        result.insert(
            result.end(),
            part.begin(),
            part.end()
        );

        cursor = chunkEnd;
    }

    return result;
}

} // namespace


int main(int argc, char** argv)
{
    if (argc != 5) {
        std::cerr
            << "Name:\n"
            << "  " << "candles_export - export the market data to .csv\n\n"
            << "Usage:\n"
            << "  " << argv[0] << " <ticker> <range> <interval> <broker>\n\n"
            << "  " << "<ticker>    - Instrument's name (e.g. SBER)\n"
            << "  " << "<range>     - How far back, format: 'NU'\n"
            << "  " << "              N - number, U - unit ('m', 'h' or 'd'), e.g. '30d'\n"
            << "  " << "<interval>  - Candle interval: '1m', '5m', '15m', '1h', '1d'\n"
            << "  " << "<broker>    - Supported: 'tinvest'\n\n"
            << "Example:\n"
            << "  " << argv[0] << " SBER 30d 1m tinvest\n";

        return 1;
    }

    try {
        const std::string ticker = argv[1];
        const std::string rangeString = argv[2];
        const std::string intervalString = argv[3];
        const std::string broker = argv[4];

        TBankMarket market = createMarket(broker);

        const InstrumentInfo instrument =
            market.getInstrument(ticker);

        const auto to =
            std::chrono::system_clock::now();

        const auto from =
            to - parseRange(rangeString);

        const CandleInterval interval =
            parseInterval(intervalString);

        const auto candles =
            fetchCandles(
                market,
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
