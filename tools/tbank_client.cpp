#include <cstdlib>
#include <exception>
#include <iomanip>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <cstdint>

#include "core/client.hpp"
#include "core/imarket.hpp"
#include "tbank/tbank_market.hpp"
#include "core/types.hpp"


namespace
{

struct Config
{
    std::string readToken;
    std::string tradingToken;
    std::string accountId;
};


void printHelp()
{
    std::cout <<
R"(Usage:
  tbank_client buy  <ticker> --lots <number>
  tbank_client buy  <ticker> --cash <rubles>

  tbank_client sell <ticker> --lots <number>
  tbank_client sell <ticker> --cash <rubles>

  tbank_client info

  tbank_client -h
  tbank_client --help

Examples:
  tbank_client buy LQDT --lots 1
  tbank_client buy SBER --cash 10000

  tbank_client sell LQDT --lots 10
  tbank_client sell LQDT --cash 100

  tbank_client info

Environment variables:
  TBANK_READ_TOKEN
  TBANK_TRADING_TOKEN
  TBANK_ACCOUNT_ID

WARNING:
  buy and sell commands send REAL orders.
)";
}


std::string getRequiredEnv(
    const char* name
)
{
    const char* value =
        std::getenv(name);

    if (
        value == nullptr ||
        *value == '\0'
    ) {
        throw std::runtime_error(
            std::string(
                "environment variable is not set: "
            ) +
            name
        );
    }

    return value;
}


Config loadConfig()
{
    Config config;

    config.readToken =
        getRequiredEnv(
            "TBANK_READ_TOKEN"
        );

    config.tradingToken =
        getRequiredEnv(
            "TBANK_TRADING_TOKEN"
        );

    config.accountId =
        getRequiredEnv(
            "TBANK_ACCOUNT_ID"
        );

    return config;
}


std::int64_t parseLots(
    const std::string& value
)
{
    std::size_t parsed = 0;

    std::int64_t result;

    try {
        result =
            std::stoll(
                value,
                &parsed
            );
    }
    catch (...) {
        throw std::invalid_argument(
            "invalid lots value: " +
            value
        );
    }

    if (parsed != value.size()) {
        throw std::invalid_argument(
            "invalid lots value: " +
            value
        );
    }

    if (result <= 0) {
        throw std::invalid_argument(
            "lots must be greater than zero"
        );
    }

    return result;
}


double parseCash(
    const std::string& value
)
{
    std::size_t parsed = 0;

    double result;

    try {
        result =
            std::stod(
                value,
                &parsed
            );
    }
    catch (...) {
        throw std::invalid_argument(
            "invalid cash value: " +
            value
        );
    }

    if (parsed != value.size()) {
        throw std::invalid_argument(
            "invalid cash value: " +
            value
        );
    }

    if (result <= 0.0) {
        throw std::invalid_argument(
            "cash must be greater than zero"
        );
    }

    return result;
}


void printOrderResult(
    const OrderResult& result
)
{
    std::cout
        << "Order ID:       "
        << result.orderId
        << '\n'

        << "Status:         "
        << result.executionStatus
        << '\n'

        << "Lots requested: "
        << result.lotsRequested
        << '\n'

        << "Lots executed:  "
        << result.lotsExecuted
        << '\n';
}


void printAccountInfo(
    const AccountInfo& info
)
{
    std::cout
        << std::fixed
        << std::setprecision(2);

    std::cout
        << "Portfolio value: "
        << info.portfolioValue
        << " RUB\n";

    std::cout
        << "Cash:            "
        << info.cash
        << " RUB\n";

    std::cout
        << "\nPositions: "
        << info.positions.size()
        << '\n';

    if (info.positions.empty()) {
        return;
    }

    std::cout
        << '\n'
        << std::left
        << std::setw(12) << "Ticker"
        << std::right
        << std::setw(12) << "Lots"
        << std::setw(14) << "Quantity"
        << std::setw(18) << "Price"
        << std::setw(18) << "Value"
        << '\n';

    std::cout
        << std::string(
            74,
            '-'
        )
        << '\n';

    for (const auto& [ticker, position] :
         info.positions)
    {
        std::cout
            << std::left
            << std::setw(12)
            << ticker

            << std::right
            << std::setw(12)
            << position.lots

            << std::setw(14)
            << position.quantity

            << std::setw(18)
            << position.currentPrice

            << std::setw(18)
            << position.value

            << '\n';
    }
}


void handleBuy(
    Client& client,
    int argc,
    char** argv
)
{
    if (argc != 5) {
        throw std::invalid_argument(
            "usage: tbank_client buy "
            "<ticker> --lots <number> "
            "or --cash <rubles>"
        );
    }

    const std::string ticker =
        argv[2];

    const std::string option =
        argv[3];

    const std::string value =
        argv[4];

    OrderResult result;

    if (option == "--lots") {
        const std::int64_t lots =
            parseLots(value);

        std::cerr
            << "WARNING: sending REAL BUY order for "
            << lots
            << " lot(s) of "
            << ticker
            << '\n';

        result =
            client.buyLots(
                ticker,
                lots
            );
    }
    else if (option == "--cash") {
        const double cash =
            parseCash(value);

        std::cerr
            << "WARNING: sending REAL BUY order for "
            << ticker
            << " with cash limit "
            << cash
            << " RUB\n";

        result =
            client.buyForBudget(
                ticker,
                cash
            );
    }
    else {
        throw std::invalid_argument(
            "unknown buy option: " +
            option +
            ". Expected --lots or --cash"
        );
    }

    printOrderResult(result);
}


void handleSell(
    Client& client,
    int argc,
    char** argv
)
{
    if (argc != 5) {
        throw std::invalid_argument(
            "usage: tbank_client sell "
            "<ticker> --lots <number> "
            "or --cash <rubles>"
        );
    }

    const std::string ticker =
        argv[2];

    const std::string option =
        argv[3];

    const std::string value =
        argv[4];

    OrderResult result;

    if (option == "--lots") {
        const std::int64_t lots =
            parseLots(value);

        std::cerr
            << "WARNING: sending REAL SELL order for "
            << lots
            << " lot(s) of "
            << ticker
            << '\n';

        result =
            client.sellLots(
                ticker,
                lots
            );
    }
    else if (option == "--cash") {
        const double cash =
            parseCash(value);

        std::cerr
            << "WARNING: sending REAL SELL order for "
            << ticker
            << " with value limit "
            << cash
            << " RUB\n";

        result =
            client.sellForBudget(
                ticker,
                cash
            );
    }
    else {
        throw std::invalid_argument(
            "unknown sell option: " +
            option +
            ". Expected --lots or --cash"
        );
    }

    printOrderResult(result);
}


void handleInfo(
    Client& client,
    int argc
)
{
    if (argc != 2) {
        throw std::invalid_argument(
            "usage: tbank_client info"
        );
    }

    const AccountInfo info =
        client.info();

    printAccountInfo(info);
}

} // namespace


int main(
    int argc,
    char** argv
)
{
    try {
        if (argc < 2) {
            printHelp();
            return 1;
        }

        const std::string_view command =
            argv[1];

        if (
            command == "-h" ||
            command == "--help"
        ) {
            printHelp();
            return 0;
        }

        if (
            command != "buy" &&
            command != "sell" &&
            command != "info"
        ) {
            throw std::invalid_argument(
                "unknown command: " +
                std::string(command)
            );
        }

        /*
         * We load credentials only after handling -h,
         * so `tbank_client -h` works without configured tokens.
         */
        const Config config =
            loadConfig();

        std::unique_ptr<IMarket> market =
            std::make_unique<TBankMarket>(
                config.readToken
            );

        /*
         * This assumes the current Client constructor:
         *
         * Client(
         *     std::unique_ptr<IMarket>,
         *     std::string accountId,
         *     std::string tradingToken
         * );
         */
        Client client(
            std::move(market),
            config.accountId,
            config.tradingToken
        );

        if (command == "buy") {
            handleBuy(
                client,
                argc,
                argv
            );

            return 0;
        }

        if (command == "sell") {
            handleSell(
                client,
                argc,
                argv
            );

            return 0;
        }

        if (command == "info") {
            handleInfo(
                client,
                argc
            );

            return 0;
        }

        return 0;
    }
    catch (const std::exception& e) {
        std::cerr
            << "Error: "
            << e.what()
            << '\n';

        return 1;
    }
}