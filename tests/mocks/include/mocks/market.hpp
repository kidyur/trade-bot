#include <core/imarket.hpp>
#include <core/client.hpp>
#include <core/types.hpp>

#include <gmock/gmock.h>

#include <vector>
#include <chrono>
#include <string>


class MockMarket : public IMarket {
public:
    MOCK_METHOD(
        InstrumentInfo,
        getInstrument,
        (const std::string& ticker),
        (override)
    );

    MOCK_METHOD(
        InstrumentInfo,
        getInstrument,
        (
            const std::string& ticker,
            const std::string& classCode
        ),
        (override)
    );

    MOCK_METHOD(
        std::vector<Candle>,
        getCandles,
        (
            const InstrumentInfo& instrument,
            std::chrono::system_clock::time_point from,
            std::chrono::system_clock::time_point to,
            CandleInterval interval
        ),
        (override)
    );

    MOCK_METHOD(
        OrderResult,
        buy,
        (
            const Client& client,
            const InstrumentInfo& instrument,
            long long lots,
            double limitPrice
        ),
        (override)
    );

    MOCK_METHOD(
        OrderResult,
        sell,
        (
            const Client& client,
            const InstrumentInfo& instrument,
            long long lots,
            double limitPrice
        ),
        (override)
    );

    MOCK_METHOD(
        AccountInfo,
        getAccountInfo,
        (const Client& client),
        (override)
    );
};
