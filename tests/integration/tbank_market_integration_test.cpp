#include <core/client.hpp>
#include <tbank/tbank_market.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <cmath>
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

namespace {

std::optional<std::string> env(const char* name)
{
    const char* value = std::getenv(name);

    if (value == nullptr || *value == '\0') {
        return std::nullopt;
    }

    return std::string(value);
}

class TBankMarketIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        readToken_ = env("TBANK_IT_READ_TOKEN");

        if (!readToken_.has_value()) {
            GTEST_SKIP()
                << "TBANK_IT_READ_TOKEN is not set";
        }

        market_ = std::make_shared<TBankMarket>(*readToken_);
    }

    std::optional<std::string> readToken_;
    std::shared_ptr<TBankMarket> market_;
};

TEST_F(
    TBankMarketIntegrationTest,
    FindsSberByTickerAndClassCode
)
{
    const InstrumentInfo instrument =
        market_->getInstrument("SBER", "TQBR");

    EXPECT_EQ(instrument.ticker, "SBER");
    EXPECT_EQ(instrument.classCode, "TQBR");
    EXPECT_FALSE(instrument.uid.empty());
    EXPECT_FALSE(instrument.name.empty());
    EXPECT_GT(instrument.lotSize, 0);
}

TEST_F(
    TBankMarketIntegrationTest,
    InstrumentUidIsStableAcrossRequests
)
{
    const InstrumentInfo first =
        market_->getInstrument("SBER", "TQBR");

    const InstrumentInfo second =
        market_->getInstrument("SBER", "TQBR");

    ASSERT_FALSE(first.uid.empty());
    ASSERT_FALSE(second.uid.empty());

    EXPECT_EQ(first.uid, second.uid);
}

TEST_F(
    TBankMarketIntegrationTest,
    RejectsUnknownTicker
)
{
    EXPECT_ANY_THROW(
        market_->getInstrument(
            "THIS_TICKER_MUST_NOT_EXIST_987654321"
        )
    );
}

TEST_F(
    TBankMarketIntegrationTest,
    RejectsWrongClassCode
)
{
    EXPECT_ANY_THROW(
        market_->getInstrument(
            "SBER",
            "THIS_CLASS_MUST_NOT_EXIST"
        )
    );
}

TEST(
    TBankMarketAuthenticationIntegrationTest,
    RejectsInvalidReadToken
)
{
    TBankMarket market(
        "definitely-invalid-token"
    );

    EXPECT_ANY_THROW(
        market.getInstrument("SBER", "TQBR")
    );
}

class TBankAccountIntegrationTest : public ::testing::Test {
protected:
    void SetUp() override
    {
        readToken_ = env("TBANK_IT_READ_TOKEN");
        accountId_ = env("TBANK_IT_ACCOUNT_ID");
        tradingToken_ = env("TBANK_IT_TRADING_TOKEN");

        if (!readToken_.has_value() ||
            !accountId_.has_value() ||
            !tradingToken_.has_value()) {
            GTEST_SKIP()
                << "TBANK_IT_READ_TOKEN, "
                << "TBANK_IT_ACCOUNT_ID and "
                << "TBANK_IT_TRADING_TOKEN are required";
        }

        market_ = std::make_shared<TBankMarket>(*readToken_);

        client_ = std::make_unique<Client>(
            market_,
            *accountId_,
            *tradingToken_
        );
    }

    std::optional<std::string> readToken_;
    std::optional<std::string> accountId_;
    std::optional<std::string> tradingToken_;

    std::shared_ptr<TBankMarket> market_;
    std::unique_ptr<Client> client_;
};

TEST_F(
    TBankAccountIntegrationTest,
    ReadsRealAccountInfo
)
{
    const AccountInfo info = client_->info();

    EXPECT_TRUE(std::isfinite(info.portfolioValue));
    EXPECT_TRUE(std::isfinite(info.cash));

    for (const auto& [ticker, position] : info.positions) {
        EXPECT_FALSE(ticker.empty());
        EXPECT_TRUE(std::isfinite(position.currentPrice));
        EXPECT_TRUE(std::isfinite(position.value));
    }
}

TEST_F(
    TBankAccountIntegrationTest,
    CanQueryPositionForKnownTicker
)
{
    EXPECT_NO_THROW({
        const std::int64_t lots = client_->info("SBER");
        static_cast<void>(lots);
    });
}

} // namespace
