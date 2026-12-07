#include <interact/console_interface.hpp>

#include <termios.h>
#include <unistd.h>

#include <cctype>
#include <iostream>
#include <stdexcept>
#include <utility>
#include <cstdint>

namespace {

class TerminalSecretGuard {
public:
    TerminalSecretGuard()
    {
        if (tcgetattr(STDIN_FILENO, &old_) != 0) {
            throw std::runtime_error(
                "failed to read terminal settings"
            );
        }

        termios settings = old_;
        settings.c_lflag &= static_cast<tcflag_t>(~ECHO);
        settings.c_lflag &= static_cast<tcflag_t>(~ICANON);

        if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) != 0) {
            throw std::runtime_error(
                "failed to configure terminal"
            );
        }

        active_ = true;
    }

    ~TerminalSecretGuard()
    {
        if (active_) {
            tcsetattr(STDIN_FILENO, TCSANOW, &old_);
        }
    }

    TerminalSecretGuard(const TerminalSecretGuard&) = delete;
    TerminalSecretGuard& operator=(const TerminalSecretGuard&) = delete;

private:
    termios old_{};
    bool active_ = false;
};

std::string trim(std::string value)
{
    const auto isSpace = [](unsigned char ch) {
        return std::isspace(ch) != 0;
    };

    while (!value.empty() && isSpace(value.front())) {
        value.erase(value.begin());
    }

    while (!value.empty() && isSpace(value.back())) {
        value.pop_back();
    }

    return value;
}

} // namespace

ConsoleInterface::ConsoleInterface(
    AccountRegistry& accounts,
    SessionRegistry& sessions,
    ConfigManager& manager
)
    : accounts_(accounts)
    , sessions_(sessions)
    , configManager_(manager) 
{ 
}

void ConsoleInterface::clearScreen()
{
    std::cout << "\033[2J\033[H" << std::flush;
}

std::string ConsoleInterface::readLine(
    std::string_view prompt
)
{
    std::cout << prompt << std::flush;

    std::string value;

    if (!std::getline(std::cin, value)) {
        throw std::runtime_error("input stream was closed");
    }

    return value;
}

std::string ConsoleInterface::readNonEmpty(
    std::string_view prompt
)
{
    while (true) {
        std::string value = readLine(prompt);

        if (!value.empty()) {
            return value;
        }

        std::cout << "Value must not be empty.\n";
    }
}

std::string ConsoleInterface::readSecret(
    std::string_view prompt
)
{
    std::cout << prompt << std::flush;

    TerminalSecretGuard guard;
    std::string value;

    while (true) {
        char ch = '\0';

        if (::read(STDIN_FILENO, &ch, 1) != 1) {
            throw std::runtime_error("failed to read secret");
        }

        if (ch == '\n' || ch == '\r') {
            break;
        }

        if (ch == 127 || ch == '\b') {
            if (!value.empty()) {
                value.pop_back();
                std::cout << "\b \b" << std::flush;
            }

            continue;
        }

        if (std::iscntrl(
                static_cast<unsigned char>(ch)
            )) {
            continue;
        }

        value.push_back(ch);
        std::cout << '*' << std::flush;
    }

    std::cout << '\n';

    if (value.empty()) {
        throw std::invalid_argument(
            "secret must not be empty"
        );
    }

    return value;
}

std::int32_t ConsoleInterface::readPositiveInt(
    std::string_view prompt
)
{
    while (true) {
        const std::string text = readLine(prompt);

        try {
            std::size_t pos = 0;
            const std::int32_t value = std::stoi(text, &pos);

            if (pos == text.size() && value > 0) {
                return value;
            }
        } catch (const std::exception&) {
        }

        std::cout << "Enter a positive integer.\n";
    }
}

bool ConsoleInterface::askYesNo(
    std::string_view prompt
)
{
    const std::string answer = trim(readLine(prompt));

    return answer == "y" || answer == "Y" ||
           answer == "yes" || answer == "YES";
}

std::optional<std::size_t> ConsoleInterface::parseIndex(
    const std::string& text,
    std::size_t maxValue
)
{
    try {
        std::size_t pos = 0;
        const unsigned long value = std::stoul(text, &pos);

        if (pos != text.size() || value > maxValue) {
            return std::nullopt;
        }

        return static_cast<std::size_t>(value);
    } catch (const std::exception&) {
        return std::nullopt;
    }
}

void ConsoleInterface::waitForEnter()
{
    std::cout << "\nPress Enter to continue..." << std::flush;

    std::string unused;
    std::getline(std::cin, unused);
}

std::string ConsoleInterface::brokerName(Broker broker)
{
    switch (broker) {
    case Broker::TBank:
        return "T-Bank Invest";
    }

    throw std::logic_error("unknown broker");
}

void ConsoleInterface::initialize()
{
    while (configManager_.storageExists()) {
        clearScreen();

        std::string password = readSecret("Credentials password: ");

        try {
            startupStats_.accounts =
                accounts_.load(password);

            EncryptionManager::wipe(password);
            break;
        } catch (const std::runtime_error&) {
            EncryptionManager::wipe(password);

            std::cout
                << "\nWrong password or corrupted credentials file.\n"
                << '\n'
                << "Hint: enter DELETE to delete your credentials file\n"
                << "or just press Enter to try log in again\n";

            std::string userChoice = readLine("> ");

            if (userChoice == "DELETE") {
                configManager_.removeStorage();
            } 
        }
    }

    startupStats_.sessions = sessions_.load();

    showStartupStats_ =
        startupStats_.accounts > 0 ||
        startupStats_.sessions > 0;
}

void ConsoleInterface::printMainMenu() const
{
    std::cout
        << "Trade Engine MVP\n\n"
        << "  1. Trading sessions\n"
        << "\nBroker accounts:\n"
        << "  2. Add account\n"
        << "  3. List accounts\n"
        << "\n"
        << "  0. Exit\n";

    if (showStartupStats_) {
        std::cout
            << "\n"
            << "--------------------------\n"
            << "Loaded accounts: "
            << startupStats_.accounts
            << '\n'
            << "Loaded sessions: "
            << startupStats_.sessions
            << '\n';
    }

    std::cout << '\n';
}

std::optional<Broker> ConsoleInterface::chooseBroker() const
{
    while (true) {
        std::cout
            << "Choose broker:\n"
            << "  1. T-Bank Invest\n"
            << "  0. Cancel\n";

        const auto choice = parseIndex(readLine("> "), 1);

        if (!choice.has_value()) {
            std::cout << "Unknown broker.\n";
            continue;
        }

        if (*choice == 0) {
            return std::nullopt;
        }

        return Broker::TBank;
    }
}

std::optional<std::string>
ConsoleInterface::chooseAccount() const
{
    const auto& accounts = accounts_.all();

    if (accounts.empty()) {
        std::cout
            << "No broker accounts configured.\n"
            << "Add an account first.\n";

        return std::nullopt;
    }

    std::vector<std::string> names;
    names.reserve(accounts.size());

    std::cout << "Choose account:\n";

    for (const auto& [name, profile] : accounts) {
        names.push_back(name);

        std::cout
            << "  " << names.size() << ". "
            << profile.name << " ["
            << brokerName(profile.broker) << ", "
            << profile.credentials.accountId << "]\n";
    }

    std::cout << "  0. Cancel\n";

    while (true) {
        const auto choice =
            parseIndex(readLine("> "), names.size());

        if (!choice.has_value()) {
            std::cout << "Unknown account selection.\n";
            continue;
        }

        if (*choice == 0) {
            return std::nullopt;
        }

        return names[*choice - 1];
    }
}

std::optional<StrategyKind>
ConsoleInterface::chooseStrategy() const
{
    const auto& strategies =
        SessionRegistry::availableStrategies();

    std::cout << "Choose strategy:\n";

    for (std::size_t i = 0; i < strategies.size(); ++i) {
        std::cout
            << "  " << i + 1 << ". "
            << strategies[i].name << '\n';
    }

    std::cout << "  0. Cancel\n";

    while (true) {
        const auto choice =
            parseIndex(readLine("> "), strategies.size());

        if (!choice.has_value()) {
            std::cout << "Unknown strategy.\n";
            continue;
        }

        if (*choice == 0) {
            return std::nullopt;
        }

        return strategies[*choice - 1].kind;
    }
}

void ConsoleInterface::ensureAccountStoragePassword()
{
    if (configManager_.hasStoragePassword()) {
        return;
    }

    while (true) {
        std::string first =
            readSecret("Create credentials password: ");

        std::string second =
            readSecret("Repeat credentials password: ");

        if (first == second) {
            configManager_.setStoragePassword(std::move(first));
            EncryptionManager::wipe(second);
            return;
        }

        EncryptionManager::wipe(first);
        EncryptionManager::wipe(second);

        std::cout << "Passwords do not match.\n";
    }
}

void ConsoleInterface::addAccount()
{
    clearScreen();
    std::cout << "Add broker account\n\n";

    const auto broker = chooseBroker();

    if (!broker.has_value()) {
        return;
    }

    const std::string name =
        readNonEmpty("Profile name: ");

    if (accounts_.contains(name)) {
        std::cout
            << "Profile with this name already exists.\n";
        return;
    }

    BrokerCredentials credentials;

    switch (*broker) {
    case Broker::TBank:
        credentials.accountId =
            readNonEmpty("T-Bank account ID: ");

        credentials.readToken =
            readSecret("Read token: ");

        credentials.tradingToken =
            readSecret("Trading token: ");

        break;
    }

    const bool persist =
        askYesNo("Save account credentials? [y/N]: ");

    if (persist) {
        ensureAccountStoragePassword();
    }

    accounts_.add(
        name,
        *broker,
        std::move(credentials),
        persist
    );

    std::cout
        << "\nAccount profile added: "
        << name << '\n';
}

void ConsoleInterface::listAccounts() const
{
    clearScreen();
    std::cout << "Broker accounts\n\n";

    if (accounts_.all().empty()) {
        std::cout << "No account profiles configured.\n";
        return;
    }

    for (const auto& [name, profile] : accounts_.all()) {
        std::cout
            << "  " << name << '\n'
            << "    Broker: "
            << brokerName(profile.broker) << '\n'
            << "    ID:     "
            << profile.credentials.accountId << '\n'
            << "    Saved:  "
            << (profile.persisted ? "yes" : "no")
            << '\n';
    }
}

void ConsoleInterface::addSession()
{
    clearScreen();
    std::cout << "Add trading session\n\n";

    if (accounts_.all().empty()) {
        std::cout
            << "No accounts configured.\n"
            << "Add an account first.\n";
        return;
    }

    const std::string name =
        readNonEmpty("Session name: ");

    if (sessions_.contains(name)) {
        std::cout
            << "Session with this name already exists.\n";
        return;
    }

    const auto accountName = chooseAccount();

    if (!accountName.has_value()) {
        return;
    }

    const auto strategy = chooseStrategy();

    if (!strategy.has_value()) {
        return;
    }

    const std::string ticker =
        readNonEmpty("Ticker: ");

    std::string modelId;
    if (*strategy == StrategyKind::Ml) {
        modelId = trim(readLine("Model ID without .cbm [Enter = " + ticker + "]: "));
    }

    const std::int32_t intervalSec =
        readPositiveInt("Interval, seconds: ");

    const bool persist =
        askYesNo("Save session? [y/N]: ");

    sessions_.add(
        name,
        *accountName,
        *strategy,
        ticker,
        intervalSec,
        persist,
        modelId
    );

    std::cout
        << "\nSession added in stopped state: "
        << name << '\n';
}

void ConsoleInterface::printSessionDetails(
    const TradingSession& session
) const
{
    const AccountProfile* account =
        accounts_.find(session.accountName);

    std::cout
        << "Session:  " << session.name << '\n'
        << "Status:   "
        << (session.state == SessionState::Running
            ? "running"
            : "stopped")
        << '\n'
        << "Account:  " << session.accountName;

    if (account != nullptr) {
        std::cout
            << " [" << brokerName(account->broker) << "]";
    }

    std::cout
        << '\n'
        << "Strategy: "
        << SessionRegistry::strategyName(session.strategy)
        << '\n'
        << "Ticker:   " << session.ticker << '\n'
        << "Interval: " << session.intervalSec << " s\n";
    if (session.strategy == StrategyKind::Ml) {
        std::cout << "Model:    "
                  << (session.modelId.empty() ? session.ticker : session.modelId) << '\n';
    }
}

bool ConsoleInterface::confirmSessionStart(
    const TradingSession& session
) const
{
    clearScreen();
    printSessionDetails(session);

    std::cout
        << "\nWARNING: this session can send real orders.\n"
        << "Type START to confirm: ";

    std::string answer;
    std::getline(std::cin, answer);

    return answer == "START";
}

void ConsoleInterface::manageSession(
    const std::string& name
)
{
    while (true) {
        TradingSession* session = sessions_.find(name);

        if (session == nullptr) {
            return;
        }

        clearScreen();
        printSessionDetails(*session);
        std::cout << '\n';

        if (session->state == SessionState::Running) {
            std::cout
                << "  1. Stop\n"
                << "  2. Kill\n"
                << "  0. Back\n";
        } else {
            std::cout
                << "  1. Start\n"
                << "  2. Kill\n"
                << "  0. Back\n";
        }

        const std::string command = readLine("\n> ");

        if (command == "0") {
            return;
        }

        if (command == "1") {
            if (session->state == SessionState::Running) {
                clearScreen();
                sessions_.stop(name);

                std::cout
                    << "Session stopped: "
                    << name << '\n';
            } else if (confirmSessionStart(*session)) {
                sessions_.start(name);

                std::cout
                    << "Session started: "
                    << name << '\n';
            } else {
                std::cout << "Session start cancelled.\n";
            }

            waitForEnter();
            continue;
        }

        if (command == "2") {
            clearScreen();

            const std::string answer =
                readLine("Type KILL to remove session: ");

            if (answer == "KILL") {
                sessions_.kill(name);

                std::cout
                    << "Session removed: "
                    << name << '\n';

                waitForEnter();
                return;
            }

            std::cout << "Kill cancelled.\n";
            waitForEnter();
            continue;
        }

        clearScreen();
        std::cout << "Unknown command.\n";
        waitForEnter();
    }
}

void ConsoleInterface::printSessions(
    const std::vector<std::string>& order
) const
{
    std::cout << "Trading sessions:\n\n";

    std::size_t displayIndex = 1;
    bool hasRunning = false;

    std::cout << "[running]\n\n";

    for (const auto& name : order) {
        const TradingSession* session =
            sessions_.find(name);

        if (session == nullptr ||
            session->state != SessionState::Running) {
            continue;
        }

        hasRunning = true;

        std::cout
            << "  " << displayIndex++ << ". "
            << session->name << '\n';
    }

    if (!hasRunning) {
        std::cout << "  -\n";
    }

    bool hasStopped = false;

    std::cout << "\n[stopped]\n\n";

    for (const auto& name : order) {
        const TradingSession* session =
            sessions_.find(name);

        if (session == nullptr ||
            session->state != SessionState::Stopped) {
            continue;
        }

        hasStopped = true;

        std::cout
            << "  " << displayIndex++ << ". "
            << session->name << '\n';
    }

    if (!hasStopped) {
        std::cout << "  -\n";
    }

    std::cout
        << "\n"
        << "  a. Add session\n"
        << "  0. Back\n";
}

void ConsoleInterface::sessionsScreen()
{
    while (true) {
        clearScreen();

        const auto order = sessions_.displayOrder();
        printSessions(order);

        const std::string command = readLine("\n> ");

        if (command == "0") {
            return;
        }

        if (command == "a" || command == "A") {
            addSession();
            waitForEnter();
            continue;
        }

        const auto selected =
            parseIndex(command, order.size());

        if (!selected.has_value() || *selected == 0) {
            clearScreen();
            std::cout << "Unknown session selection.\n";
            waitForEnter();
            continue;
        }

        manageSession(order[*selected - 1]);
    }
}

std::int32_t ConsoleInterface::run()
{
    initialize();

    while (true) {
        clearScreen();
        printMainMenu();

        try {
            const std::string command = readLine("> ");

            showStartupStats_ = false;

            if (command == "1") {
                sessionsScreen();
            } else if (command == "2") {
                addAccount();
                waitForEnter();
            } else if (command == "3") {
                listAccounts();
                waitForEnter();
            } else if (command == "0") {
                clearScreen();
                sessions_.shutdown();
                return 0;
            } else {
                clearScreen();
                std::cout << "Unknown command.\n";
                waitForEnter();
            }
        } catch (const std::exception& e) {
            showStartupStats_ = false;

            clearScreen();
            std::cerr << "Error: " << e.what() << '\n';
            waitForEnter();
        }
    }
}
