#ifndef TRADE_APP_CONSOLE_INTERFACE_HPP
#define TRADE_APP_CONSOLE_INTERFACE_HPP

#include <interact/account_registry.hpp>
#include <interact/session_registry.hpp>

#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <cstdint>

class ConsoleInterface {
public:
    ConsoleInterface(
        AccountRegistry&,
        SessionRegistry&,
        ConfigManager& 
    );

    std::int32_t run();

private:
    struct StartupStats {
        std::size_t accounts = 0;
        std::size_t sessions = 0;
    };

    ConfigManager& configManager_;
    AccountRegistry& accounts_;
    SessionRegistry& sessions_;

    StartupStats startupStats_{};
    bool showStartupStats_ = false;

    void initialize();

    void printMainMenu() const;

    void sessionsScreen();

    void printSessions(
        const std::vector<std::string>& order
    ) const;

    void manageSession(const std::string& name);

    void printSessionDetails(
        const TradingSession& session
    ) const;

    void addSession();

    void addAccount();

    void listAccounts() const;

    void ensureAccountStoragePassword();

    std::optional<Broker> chooseBroker() const;

    std::optional<std::string> chooseAccount() const;

    std::optional<StrategyKind> chooseStrategy() const;

    bool confirmSessionStart(
        const TradingSession& session
    ) const;

    static void clearScreen();

    static std::string readLine(
        std::string_view prompt
    );

    static std::string readNonEmpty(
        std::string_view prompt
    );

    static std::string readSecret(
        std::string_view prompt
    );

    static std::int32_t readPositiveInt(
        std::string_view prompt
    );

    static bool askYesNo(
        std::string_view prompt
    );

    static std::optional<std::size_t> parseIndex(
        const std::string& text,
        std::size_t maxValue
    );

    static void waitForEnter();

    static std::string brokerName(Broker broker);
};

#endif
