#include <core/client.hpp>
#include <core/trading_thread.hpp>
#include <strategies/ml_strategy.hpp>
#include <tbank/tbank_market.hpp>
#include <tbank_proto/sandbox.grpc.pb.h>

#include <charconv>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace {
namespace ti = tinkoff::public_::invest::api::contract::v1;
using namespace std::chrono_literals;

constexpr auto ProvisioningTimeout = 5s;
constexpr auto StopPollInterval = 100ms;
constexpr auto TradingInterval = 10s;
volatile std::sig_atomic_t interrupted = 0;

void requestStop(int)
{
    interrupted = 1;
}

void authorize(grpc::ClientContext& context, const std::string& token)
{
    context.AddMetadata("authorization", "Bearer " + token);
    context.set_deadline(
        std::chrono::system_clock::now() + ProvisioningTimeout
    );
}

void checkRpc(const grpc::Status& status)
{
    if (!status.ok()) {
        throw std::runtime_error(status.error_message());
    }
}

int runStrategy(
    ti::SandboxService::Stub& sandbox,
    const std::string& token,
    const std::string& accountId,
    const std::string& ticker,
    const std::string& modelId
)
{
    std::signal(SIGINT, requestStop);
    std::signal(SIGTERM, requestStop);

    grpc::ClientContext ordersContext;
    authorize(ordersContext, token);
    ti::GetOrdersRequest ordersRequest;
    ti::GetOrdersResponse ordersResponse;
    ordersRequest.set_account_id(accountId);
    checkRpc(sandbox.GetSandboxOrders(
        &ordersContext, ordersRequest, &ordersResponse
    ));
    if (!ordersResponse.orders().empty()) {
        throw std::runtime_error(
            "Sandbox account has active orders; resolve them before starting"
        );
    }

    auto market = std::make_shared<TBankMarket>(
        token, TBankMarket::Environment::Sandbox
    );
    auto client = std::make_shared<Client>(market, accountId, token);
    const auto account = client->info();
    if (interrupted) {
        return EXIT_SUCCESS;
    }

    std::cout << "Sandbox account=" << accountId << " ticker=" << ticker
              << " model=" << (modelId.empty() ? ticker : modelId)
              << " cash=" << account.cash << " RUB. Ctrl+C to stop."
              << std::endl;
    auto strategy = std::make_shared<MlStrategy>(
        modelId, MlStrategy::Mode::Sandbox
    );
    TradingThread worker(strategy, client, ticker, TradingInterval.count());
    while (!interrupted && worker.isRunning()) {
        std::this_thread::sleep_for(StopPollInterval);
    }
    worker.stop();
    std::cout << "Filled lots (buys and sells): " << worker.getLotsExecuted()
              << '\n';
    try {
        const auto finalAccount = client->info();
        std::cout << std::fixed << std::setprecision(2)
                  << "Sandbox P&L: start_portfolio=" << account.portfolioValue
                  << " RUB end_portfolio=" << finalAccount.portfolioValue
                  << " RUB end_cash=" << finalAccount.cash
                  << " RUB pnl=" << std::showpos
                  << finalAccount.portfolioValue - account.portfolioValue
                  << std::noshowpos << " RUB\n";
    } catch (const std::exception& error) {
        std::cerr << "Sandbox P&L unavailable: " << error.what() << '\n';
    }
    return worker.failed() ? EXIT_FAILURE : EXIT_SUCCESS;
}
} // namespace

int main(int argc, char** argv)
{
    const auto args = std::span(argv, argc).subspan(1);
    const std::string_view command = args.empty() ? "" : args.front();
    constexpr auto OpenArgCount = 1;
    constexpr auto CloseArgCount = 2;
    constexpr auto FundArgCount = 3;
    constexpr auto RunArgCount = 3;
    constexpr auto RunWithModelArgCount = RunArgCount + 1;
    const bool open = command == "open" && args.size() == OpenArgCount;
    const bool close = command == "close" && args.size() == CloseArgCount;
    const bool fund = command == "fund" && args.size() == FundArgCount;
    const bool status = command == "status" && args.size() == FundArgCount;
    const bool run = command == "run" &&
        (args.size() == RunArgCount || args.size() == RunWithModelArgCount);
    if (!open && !close && !fund && !run && !status) {
        std::cerr << "Usage (requires TBANK_SANDBOX_TOKEN):\n"
                  << "  trade-sandbox open\n"
                  << "  trade-sandbox close ACCOUNT_ID\n"
                  << "  trade-sandbox fund ACCOUNT_ID RUB\n"
                  << "  trade-sandbox status ACCOUNT_ID REQUEST_ID\n"
                  << "  trade-sandbox run ACCOUNT_ID TICKER [MODEL_ID]\n";
        return command == "--help" ? EXIT_SUCCESS : EXIT_FAILURE;
    }

    const char* token = std::getenv("TBANK_SANDBOX_TOKEN");
    if (token == nullptr || *token == '\0') {
        std::cerr << "Set TBANK_SANDBOX_TOKEN to a sandbox API token.\n";
        return EXIT_FAILURE;
    }

    try {
        const auto channel = grpc::CreateChannel(
            TBankMarket::SandboxEndpoint,
            grpc::SslCredentials(grpc::SslCredentialsOptions{})
        );
        auto sandbox = ti::SandboxService::NewStub(channel);
        if (run) {
            return runStrategy(
                *sandbox, token, args[1], args[2],
                args.size() == RunWithModelArgCount ? args.back() : ""
            );
        }
        grpc::ClientContext context;
        authorize(context, token);
        if (open) {
            ti::OpenSandboxAccountRequest request;
            ti::OpenSandboxAccountResponse response;
            request.set_name("Trade MVP");
            checkRpc(sandbox->OpenSandboxAccount(&context, request, &response));
            std::cout << response.account_id() << '\n';
        } else if (close) {
            ti::CloseSandboxAccountRequest request;
            ti::CloseSandboxAccountResponse response;
            request.set_account_id(args[1]);
            checkRpc(sandbox->CloseSandboxAccount(&context, request, &response));
            std::cout << "Closed sandbox account: " << args[1] << '\n';
        } else if (status) {
            ti::GetOrderStateRequest request;
            ti::OrderState response;
            request.set_account_id(args[1]);
            request.set_order_id(args[2]);
            request.set_order_id_type(ti::ORDER_ID_TYPE_REQUEST);
            checkRpc(sandbox->GetSandboxOrderState(
                &context, request, &response
            ));
            std::cout << "Order=" << response.order_id()
                      << " status=" << ti::OrderExecutionReportStatus_Name(
                             response.execution_report_status()
                         )
                      << " filled=" << response.lots_executed() << '\n';
        } else {
            const std::string_view input = args.back();
            const auto end = input.data() + input.size();
            std::int64_t rubles = 0;
            const auto parsed = std::from_chars(input.data(), end, rubles);
            if (parsed.ec != std::errc{} || parsed.ptr != end || rubles <= 0) {
                throw std::invalid_argument("RUB must be a positive integer");
            }
            ti::SandboxPayInRequest request;
            ti::SandboxPayInResponse response;
            request.set_account_id(args[1]);
            request.mutable_amount()->set_currency("rub");
            request.mutable_amount()->set_units(rubles);
            checkRpc(sandbox->SandboxPayIn(&context, request, &response));
            std::cout << "Sandbox balance: " << response.balance().units()
                      << " RUB (whole rubles)\n";
        }
        return EXIT_SUCCESS;
    } catch (const std::exception& error) {
        std::cerr << "Sandbox " << command << ": " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
