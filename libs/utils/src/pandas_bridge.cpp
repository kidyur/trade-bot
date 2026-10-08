#include <chrono>
#include <fstream>
#include <iomanip>
#include <stdexcept>
#include <string>
#include <vector>

#include <core/types.hpp>
#include <utils/pandas_bridge.hpp>


void candlesToCsv(
    const std::vector<Candle>& candles,
    const std::string& filePath
)
{
    std::ofstream file(filePath);

    if (!file.is_open()) {
        throw std::runtime_error(
            "failed to open csv file: " + filePath
        );
    }

    file << "time,open,high,low,close,volume\n";

    file << std::fixed << std::setprecision(9);

    for (const auto& candle : candles) {
        const std::time_t rawTime =
            std::chrono::system_clock::to_time_t(
                candle.time
            );

        std::tm utcTime{};

        gmtime_r(
            &rawTime,
            &utcTime
        );

        file
            << std::put_time(
                &utcTime,
                "%Y-%m-%dT%H:%M:%SZ"
            )
            << ','
            << candle.open
            << ','
            << candle.high
            << ','
            << candle.low
            << ','
            << candle.close
            << ','
            << candle.volume
            << '\n';
    }
}