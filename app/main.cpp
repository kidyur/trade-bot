#include <core/client.hpp>
#include <core/engine.hpp>
#include <core/imarket.hpp>
#include <core/trading_strategy.hpp>
#include <strategies/simple_strategy.hpp>
#include <tbank/tbank_market.hpp>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <termios.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <climits>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

const std::filesystem::path ACCOUNTS_PATH = "config/accounts.enc";
const std::filesystem::path SESSIONS_PATH = "config/sessions.ini";
constexpr std::string_view CREDENTIALS_MAGIC = "TRADEAC1";

constexpr int PBKDF2_ITERATIONS = 300000;
constexpr std::size_t SALT_SIZE = 16;
constexpr std::size_t IV_SIZE = 12;
constexpr std::size_t TAG_SIZE = 16;
constexpr std::size_t KEY_SIZE = 32;

enum class Broker {
    TBank,
};

enum class StrategyKind {
    Simple,
};

enum class SessionState {
    Stopped,
    Running,
};

struct BrokerCredentials {
    std::string accountId;
    std::string readToken;
    std::string tradingToken;
};

struct AccountProfile {
    std::string name;
    Broker broker;
    BrokerCredentials credentials;
    std::shared_ptr<Client> client;
    bool persisted = false;
};

struct TradingSession {
    std::string name;
    std::string accountName;
    StrategyKind strategy;
    std::string ticker;
    int intervalSec = 0;
    SessionState state = SessionState::Stopped;
    bool registeredInEngine = false;
    bool persisted = false;
};

struct StrategyOption {
    StrategyKind kind;
    std::string name;
};

struct IniSection {
    std::string name;
    std::unordered_map<std::string, std::string> values;
};

struct SessionLoadResult {
    std::size_t loaded = 0;
    bool pruned = false;
};

struct StartupStats {
    std::size_t accounts = 0;
    std::size_t sessions = 0;
};

using IniFile = std::vector<IniSection>;
using AccountRegistry = std::map<std::string, AccountProfile>;
using SessionRegistry = std::vector<TradingSession>;
using ByteVector = std::vector<unsigned char>;

using CipherContext = std::unique_ptr<
    EVP_CIPHER_CTX,
    decltype(&EVP_CIPHER_CTX_free)
>;

class TerminalSecretGuard {
public:
    TerminalSecretGuard()
    {
        if (tcgetattr(STDIN_FILENO, &old_) != 0) {
            throw std::runtime_error("failed to read terminal settings");
        }

        termios settings = old_;
        settings.c_lflag &= static_cast<tcflag_t>(~ECHO);
        settings.c_lflag &= static_cast<tcflag_t>(~ICANON);

        if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) != 0) {
            throw std::runtime_error("failed to configure terminal");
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

void clearScreen()
{
    std::cout << "\033[2J\033[H" << std::flush;
}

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

std::string stripQuotes(std::string value)
{
    if (value.size() < 2) {
        return value;
    }

    const bool doubleQuoted =
        value.front() == '"' && value.back() == '"';
    const bool singleQuoted =
        value.front() == '\'' && value.back() == '\'';

    if (doubleQuoted || singleQuoted) {
        return value.substr(1, value.size() - 2);
    }

    return value;
}

IniFile parseIni(std::istream& input)
{
    IniFile result;
    IniSection* current = nullptr;
    std::string line;

    while (std::getline(input, line)) {
        line = trim(std::move(line));

        if (line.empty() || line.front() == '#' || line.front() == ';') {
            continue;
        }

        if (line.front() == '[' && line.back() == ']') {
            std::string name = trim(line.substr(1, line.size() - 2));

            if (name.empty()) {
                current = nullptr;
                continue;
            }

            result.push_back({std::move(name), {}});
            current = &result.back();
            continue;
        }

        if (current == nullptr) {
            continue;
        }

        const std::size_t pos = line.find('=');
        if (pos == std::string::npos) {
            continue;
        }

        std::string key = trim(line.substr(0, pos));
        std::string value = trim(line.substr(pos + 1));

        if (!key.empty()) {
            current->values[std::move(key)] = stripQuotes(std::move(value));
        }
    }

    return result;
}

IniFile parseIniText(const std::string& text)
{
    std::istringstream input(text);
    return parseIni(input);
}

IniFile loadIni(const std::filesystem::path& path)
{
    std::ifstream input(path);

    if (!input.is_open()) {
        return {};
    }

    return parseIni(input);
}

std::optional<std::string> iniValue(
    const IniSection& section,
    const std::string& key
)
{
    const auto it = section.values.find(key);

    if (it == section.values.end() || it->second.empty()) {
        return std::nullopt;
    }

    return it->second;
}

std::string readLine(std::string_view prompt)
{
    std::cout << prompt << std::flush;

    std::string value;
    if (!std::getline(std::cin, value)) {
        throw std::runtime_error("input stream was closed");
    }

    return value;
}

std::string readNonEmpty(std::string_view prompt)
{
    while (true) {
        std::string value = readLine(prompt);

        if (!value.empty()) {
            return value;
        }

        std::cout << "Value must not be empty.\n";
    }
}

std::string readSecret(std::string_view prompt)
{
    std::cout << prompt << std::flush;

    TerminalSecretGuard guard;
    std::string value;

    while (true) {
        char ch = '\0';
        const ssize_t count = ::read(STDIN_FILENO, &ch, 1);

        if (count != 1) {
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

        if (std::iscntrl(static_cast<unsigned char>(ch))) {
            continue;
        }

        value.push_back(ch);
        std::cout << '*' << std::flush;
    }

    std::cout << '\n';

    if (value.empty()) {
        throw std::invalid_argument("secret must not be empty");
    }

    return value;
}

bool askYesNo(std::string_view prompt)
{
    const std::string answer = trim(readLine(prompt));

    return answer == "y" || answer == "Y" ||
           answer == "yes" || answer == "YES";
}

int readPositiveInt(std::string_view prompt)
{
    while (true) {
        const std::string text = readLine(prompt);

        try {
            std::size_t pos = 0;
            const int value = std::stoi(text, &pos);

            if (pos == text.size() && value > 0) {
                return value;
            }
        } catch (const std::exception&) {
        }

        std::cout << "Enter a positive integer.\n";
    }
}

std::optional<std::size_t> parseIndex(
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

void waitForEnter()
{
    std::cout << "\nPress Enter to continue..." << std::flush;

    std::string unused;
    std::getline(std::cin, unused);
}

void ensureParentDirectory(const std::filesystem::path& path)
{
    const auto parent = path.parent_path();

    if (!parent.empty()) {
        std::filesystem::create_directories(parent);
    }
}

ByteVector readBinaryFile(const std::filesystem::path& path)
{
    std::ifstream input(path, std::ios::binary);

    if (!input.is_open()) {
        throw std::runtime_error("failed to open encrypted file");
    }

    return {
        std::istreambuf_iterator<char>(input),
        std::istreambuf_iterator<char>()
    };
}

void writeBinaryFile(
    const std::filesystem::path& path,
    const ByteVector& data
)
{
    ensureParentDirectory(path);

    std::ofstream output(path, std::ios::binary | std::ios::trunc);

    if (!output.is_open()) {
        throw std::runtime_error("failed to open encrypted file");
    }

    output.write(
        reinterpret_cast<const char*>(data.data()),
        static_cast<std::streamsize>(data.size())
    );

    if (!output) {
        throw std::runtime_error("failed to write encrypted file");
    }

    output.close();

    std::filesystem::permissions(
        path,
        std::filesystem::perms::owner_read |
            std::filesystem::perms::owner_write,
        std::filesystem::perm_options::replace
    );
}

std::array<unsigned char, KEY_SIZE> deriveKey(
    const std::string& password,
    const std::array<unsigned char, SALT_SIZE>& salt
)
{
    std::array<unsigned char, KEY_SIZE> key{};

    const int result = PKCS5_PBKDF2_HMAC(
        password.data(),
        static_cast<int>(password.size()),
        salt.data(),
        static_cast<int>(salt.size()),
        PBKDF2_ITERATIONS,
        EVP_sha256(),
        static_cast<int>(key.size()),
        key.data()
    );

    if (result != 1) {
        throw std::runtime_error("failed to derive encryption key");
    }

    return key;
}

ByteVector encryptText(
    const std::string& plaintext,
    const std::string& password
)
{
    if (plaintext.size() > static_cast<std::size_t>(INT_MAX)) {
        throw std::runtime_error("credentials file is too large");
    }

    std::array<unsigned char, SALT_SIZE> salt{};
    std::array<unsigned char, IV_SIZE> iv{};
    std::array<unsigned char, TAG_SIZE> tag{};

    if (RAND_bytes(salt.data(), static_cast<int>(salt.size())) != 1 ||
        RAND_bytes(iv.data(), static_cast<int>(iv.size())) != 1) {
        throw std::runtime_error("failed to generate random bytes");
    }

    auto key = deriveKey(password, salt);
    CipherContext context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);

    if (!context) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to create cipher context");
    }

    const bool initOk =
        EVP_EncryptInit_ex(
            context.get(),
            EVP_aes_256_gcm(),
            nullptr,
            nullptr,
            nullptr
        ) == 1 &&
        EVP_CIPHER_CTX_ctrl(
            context.get(),
            EVP_CTRL_GCM_SET_IVLEN,
            static_cast<int>(iv.size()),
            nullptr
        ) == 1 &&
        EVP_EncryptInit_ex(
            context.get(),
            nullptr,
            nullptr,
            key.data(),
            iv.data()
        ) == 1;

    if (!initOk) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to initialize encryption");
    }

    ByteVector ciphertext(plaintext.size() + 16);
    int written = 0;
    int total = 0;

    if (EVP_EncryptUpdate(
            context.get(),
            ciphertext.data(),
            &written,
            reinterpret_cast<const unsigned char*>(plaintext.data()),
            static_cast<int>(plaintext.size())
        ) != 1) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to encrypt credentials");
    }

    total += written;

    if (EVP_EncryptFinal_ex(
            context.get(),
            ciphertext.data() + total,
            &written
        ) != 1) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to finalize encryption");
    }

    total += written;
    ciphertext.resize(static_cast<std::size_t>(total));

    if (EVP_CIPHER_CTX_ctrl(
            context.get(),
            EVP_CTRL_GCM_GET_TAG,
            static_cast<int>(tag.size()),
            tag.data()
        ) != 1) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to obtain authentication tag");
    }

    OPENSSL_cleanse(key.data(), key.size());

    ByteVector output;
    output.reserve(
        CREDENTIALS_MAGIC.size() + salt.size() + iv.size() +
        tag.size() + ciphertext.size()
    );

    output.insert(
        output.end(),
        CREDENTIALS_MAGIC.begin(),
        CREDENTIALS_MAGIC.end()
    );
    output.insert(output.end(), salt.begin(), salt.end());
    output.insert(output.end(), iv.begin(), iv.end());
    output.insert(output.end(), tag.begin(), tag.end());
    output.insert(output.end(), ciphertext.begin(), ciphertext.end());

    return output;
}

std::string decryptText(
    const ByteVector& input,
    const std::string& password
)
{
    const std::size_t headerSize =
        CREDENTIALS_MAGIC.size() + SALT_SIZE + IV_SIZE + TAG_SIZE;

    if (input.size() < headerSize) {
        throw std::runtime_error("invalid credentials file");
    }

    const std::string magic(
        input.begin(),
        input.begin() + CREDENTIALS_MAGIC.size()
    );

    if (magic != CREDENTIALS_MAGIC) {
        throw std::runtime_error("unsupported credentials file");
    }

    std::size_t offset = CREDENTIALS_MAGIC.size();

    std::array<unsigned char, SALT_SIZE> salt{};
    std::copy_n(input.begin() + offset, SALT_SIZE, salt.begin());
    offset += SALT_SIZE;

    std::array<unsigned char, IV_SIZE> iv{};
    std::copy_n(input.begin() + offset, IV_SIZE, iv.begin());
    offset += IV_SIZE;

    std::array<unsigned char, TAG_SIZE> tag{};
    std::copy_n(input.begin() + offset, TAG_SIZE, tag.begin());
    offset += TAG_SIZE;

    const std::size_t ciphertextSize = input.size() - offset;

    if (ciphertextSize > static_cast<std::size_t>(INT_MAX)) {
        throw std::runtime_error("credentials file is too large");
    }

    auto key = deriveKey(password, salt);
    CipherContext context(EVP_CIPHER_CTX_new(), EVP_CIPHER_CTX_free);

    if (!context) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to create cipher context");
    }

    const bool initOk =
        EVP_DecryptInit_ex(
            context.get(),
            EVP_aes_256_gcm(),
            nullptr,
            nullptr,
            nullptr
        ) == 1 &&
        EVP_CIPHER_CTX_ctrl(
            context.get(),
            EVP_CTRL_GCM_SET_IVLEN,
            static_cast<int>(iv.size()),
            nullptr
        ) == 1 &&
        EVP_DecryptInit_ex(
            context.get(),
            nullptr,
            nullptr,
            key.data(),
            iv.data()
        ) == 1;

    if (!initOk) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to initialize decryption");
    }

    ByteVector plaintext(ciphertextSize + 16);
    int written = 0;
    int total = 0;

    if (EVP_DecryptUpdate(
            context.get(),
            plaintext.data(),
            &written,
            input.data() + offset,
            static_cast<int>(ciphertextSize)
        ) != 1) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to decrypt credentials");
    }

    total += written;

    if (EVP_CIPHER_CTX_ctrl(
            context.get(),
            EVP_CTRL_GCM_SET_TAG,
            static_cast<int>(tag.size()),
            tag.data()
        ) != 1) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to set authentication tag");
    }

    const int finalResult = EVP_DecryptFinal_ex(
        context.get(),
        plaintext.data() + total,
        &written
    );

    OPENSSL_cleanse(key.data(), key.size());

    if (finalResult != 1) {
        OPENSSL_cleanse(plaintext.data(), plaintext.size());
        throw std::runtime_error(
            "wrong password or corrupted credentials file"
        );
    }

    total += written;

    std::string result(
        reinterpret_cast<const char*>(plaintext.data()),
        static_cast<std::size_t>(total)
    );

    OPENSSL_cleanse(plaintext.data(), plaintext.size());
    return result;
}

std::string brokerConfigName(Broker broker)
{
    switch (broker) {
    case Broker::TBank:
        return "tbank";
    }

    throw std::logic_error("unknown broker");
}

std::string brokerName(Broker broker)
{
    switch (broker) {
    case Broker::TBank:
        return "T-Bank Invest";
    }

    throw std::logic_error("unknown broker");
}

std::optional<Broker> parseBroker(const std::string& value)
{
    if (value == "tbank" || value == "TBank") {
        return Broker::TBank;
    }

    return std::nullopt;
}

const std::vector<StrategyOption>& availableStrategies()
{
    static const std::vector<StrategyOption> strategies{
        {
            .kind = StrategyKind::Simple,
            .name = "SimpleStrategy",
        },
    };

    return strategies;
}

std::string strategyName(StrategyKind kind)
{
    for (const auto& option : availableStrategies()) {
        if (option.kind == kind) {
            return option.name;
        }
    }

    throw std::logic_error("unknown strategy");
}

std::optional<StrategyKind> parseStrategy(const std::string& value)
{
    for (const auto& option : availableStrategies()) {
        if (option.name == value) {
            return option.kind;
        }
    }

    return std::nullopt;
}

std::shared_ptr<Client> createClient(
    Broker broker,
    const BrokerCredentials& credentials
)
{
    switch (broker) {
    case Broker::TBank: {
        std::shared_ptr<IMarket> market =
            std::make_shared<TBankMarket>(credentials.readToken);

        return std::make_shared<Client>(
            std::move(market),
            credentials.accountId,
            credentials.tradingToken
        );
    }
    }

    throw std::logic_error("unknown broker");
}

std::shared_ptr<TradingStrategy> createStrategy(StrategyKind kind)
{
    switch (kind) {
    case StrategyKind::Simple:
        return std::make_shared<SimpleStrategy>();
    }

    throw std::logic_error("unknown strategy");
}

std::optional<Broker> chooseBroker()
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

std::optional<StrategyKind> chooseStrategy()
{
    const auto& strategies = availableStrategies();

    std::cout << "Choose strategy:\n";

    for (std::size_t i = 0; i < strategies.size(); ++i) {
        std::cout << "  " << i + 1 << ". " << strategies[i].name << '\n';
    }

    std::cout << "  0. Cancel\n";

    while (true) {
        const auto choice = parseIndex(readLine("> "), strategies.size());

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

std::string serializeAccounts(const AccountRegistry& accounts)
{
    std::ostringstream output;

    for (const auto& [name, account] : accounts) {
        if (!account.persisted) {
            continue;
        }

        output
            << '[' << name << "]\n"
            << "BROKER=" << brokerConfigName(account.broker) << '\n'
            << "ID=" << account.credentials.accountId << '\n'
            << "READ_TOKEN=" << account.credentials.readToken << '\n'
            << "TRADING_TOKEN=" << account.credentials.tradingToken
            << "\n\n";
    }

    return output.str();
}

void saveAccounts(
    const AccountRegistry& accounts,
    const std::string& password
)
{
    std::string plaintext = serializeAccounts(accounts);
    const ByteVector encrypted = encryptText(plaintext, password);

    if (!plaintext.empty()) {
        OPENSSL_cleanse(plaintext.data(), plaintext.size());
    }

    writeBinaryFile(ACCOUNTS_PATH, encrypted);
}

std::size_t loadAccountsFromText(
    AccountRegistry& accounts,
    const std::string& plaintext
)
{
    const IniFile ini = parseIniText(plaintext);
    std::size_t loaded = 0;

    for (const auto& section : ini) {
        const auto brokerText = iniValue(section, "BROKER");
        const auto accountId = iniValue(section, "ID");
        const auto readToken = iniValue(section, "READ_TOKEN");
        const auto tradingToken = iniValue(section, "TRADING_TOKEN");

        if (!brokerText || !accountId || !readToken || !tradingToken) {
            continue;
        }

        const auto broker = parseBroker(*brokerText);
        if (!broker.has_value()) {
            continue;
        }

        BrokerCredentials credentials{
            .accountId = *accountId,
            .readToken = *readToken,
            .tradingToken = *tradingToken,
        };

        AccountProfile profile{
            .name = section.name,
            .broker = *broker,
            .credentials = std::move(credentials),
            .client = nullptr,
            .persisted = true,
        };

        profile.client = createClient(profile.broker, profile.credentials);

        const auto [it, inserted] =
            accounts.emplace(profile.name, std::move(profile));

        if (inserted) {
            ++loaded;
        }
    }

    return loaded;
}

std::size_t loadEncryptedAccounts(
    AccountRegistry& accounts,
    std::string& storagePassword
)
{
    if (!std::filesystem::exists(ACCOUNTS_PATH)) {
        return 0;
    }

    const ByteVector encrypted = readBinaryFile(ACCOUNTS_PATH);
    std::string plaintext;

    while (true) {
        clearScreen();
        std::string password = readSecret("Credentials password: ");

        try {
            plaintext = decryptText(encrypted, password);
            storagePassword = std::move(password);
            break;
        } catch (const std::runtime_error&) {
            if (!password.empty()) {
                OPENSSL_cleanse(password.data(), password.size());
            }

            std::cout
                << "\nWrong password or corrupted credentials file.\n";
            waitForEnter();
        }
    }

    const std::size_t loaded = loadAccountsFromText(accounts, plaintext);

    if (!plaintext.empty()) {
        OPENSSL_cleanse(plaintext.data(), plaintext.size());
    }

    return loaded;
}

void ensureStoragePassword(std::string& storagePassword)
{
    if (!storagePassword.empty()) {
        return;
    }

    while (true) {
        std::string first = readSecret("Create credentials password: ");
        std::string second = readSecret("Repeat credentials password: ");

        if (first == second) {
            storagePassword = first;

            OPENSSL_cleanse(first.data(), first.size());
            OPENSSL_cleanse(second.data(), second.size());
            return;
        }

        OPENSSL_cleanse(first.data(), first.size());
        OPENSSL_cleanse(second.data(), second.size());

        std::cout << "Passwords do not match.\n";
    }
}

void saveSessions(const SessionRegistry& sessions)
{
    ensureParentDirectory(SESSIONS_PATH);

    std::ofstream output(SESSIONS_PATH, std::ios::trunc);

    if (!output.is_open()) {
        throw std::runtime_error("failed to open sessions file");
    }

    for (const auto& session : sessions) {
        if (!session.persisted) {
            continue;
        }

        output
            << '[' << session.name << "]\n"
            << "ACCOUNT=" << session.accountName << '\n'
            << "STRATEGY=" << strategyName(session.strategy) << '\n'
            << "TICKER=" << session.ticker << '\n'
            << "INTERVAL_SEC=" << session.intervalSec << "\n\n";
    }

    if (!output) {
        throw std::runtime_error("failed to write sessions file");
    }
}

bool sessionExists(
    const SessionRegistry& sessions,
    const std::string& name
)
{
    return std::any_of(
        sessions.begin(),
        sessions.end(),
        [&](const TradingSession& session) {
            return session.name == name;
        }
    );
}

TradingSession* findSession(
    SessionRegistry& sessions,
    const std::string& name
)
{
    const auto it = std::find_if(
        sessions.begin(),
        sessions.end(),
        [&](const TradingSession& session) {
            return session.name == name;
        }
    );

    return it == sessions.end() ? nullptr : &*it;
}

SessionLoadResult loadSessions(
    SessionRegistry& sessions,
    const AccountRegistry& accounts
)
{
    const IniFile ini = loadIni(SESSIONS_PATH);
    SessionLoadResult result;

    for (const auto& section : ini) {
        const auto accountName = iniValue(section, "ACCOUNT");
        const auto strategyText = iniValue(section, "STRATEGY");
        const auto ticker = iniValue(section, "TICKER");
        const auto intervalText = iniValue(section, "INTERVAL_SEC");

        if (!accountName || !strategyText || !ticker || !intervalText) {
            result.pruned = true;
            continue;
        }

        if (!accounts.contains(*accountName)) {
            result.pruned = true;
            continue;
        }

        const auto strategy = parseStrategy(*strategyText);

        if (!strategy.has_value()) {
            result.pruned = true;
            continue;
        }

        int intervalSec = 0;

        try {
            std::size_t pos = 0;
            intervalSec = std::stoi(*intervalText, &pos);

            if (pos != intervalText->size() || intervalSec <= 0) {
                throw std::invalid_argument("invalid interval");
            }
        } catch (const std::exception&) {
            result.pruned = true;
            continue;
        }

        if (sessionExists(sessions, section.name)) {
            result.pruned = true;
            continue;
        }

        sessions.push_back({
            .name = section.name,
            .accountName = *accountName,
            .strategy = *strategy,
            .ticker = *ticker,
            .intervalSec = intervalSec,
            .state = SessionState::Stopped,
            .registeredInEngine = false,
            .persisted = true,
        });

        ++result.loaded;
    }

    if (result.pruned) {
        saveSessions(sessions);
    }

    return result;
}

std::optional<std::string> addAccount(
    AccountRegistry& accounts,
    Broker broker,
    std::string& storagePassword
)
{
    std::cout << "Add broker account\n\n";

    const std::string profileName = readNonEmpty("Profile name: ");

    if (accounts.contains(profileName)) {
        std::cout << "Profile with this name already exists.\n";
        return std::nullopt;
    }

    BrokerCredentials credentials;

    switch (broker) {
    case Broker::TBank:
        credentials.accountId = readNonEmpty("T-Bank account ID: ");
        credentials.readToken = readSecret("Read token: ");
        credentials.tradingToken = readSecret("Trading token: ");
        break;
    }

    AccountProfile profile{
        .name = profileName,
        .broker = broker,
        .credentials = std::move(credentials),
        .client = nullptr,
        .persisted = false,
    };

    profile.client = createClient(profile.broker, profile.credentials);

    auto [it, inserted] =
        accounts.emplace(profileName, std::move(profile));

    if (!inserted) {
        throw std::runtime_error("failed to add account");
    }

    const bool shouldSave =
        askYesNo("Save account credentials? [y/N]: ");

    if (shouldSave) {
        ensureStoragePassword(storagePassword);
        it->second.persisted = true;

        try {
            saveAccounts(accounts, storagePassword);
        } catch (...) {
            it->second.persisted = false;
            throw;
        }
    }

    std::cout << "\nAccount profile added: " << profileName << '\n';
    return profileName;
}

std::optional<std::string> chooseAccount(
    const AccountRegistry& accounts
)
{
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
            << "  " << names.size() << ". " << profile.name << " ["
            << brokerName(profile.broker) << ", "
            << profile.credentials.accountId << "]\n";
    }

    std::cout << "  0. Cancel\n";

    while (true) {
        const auto choice = parseIndex(readLine("> "), names.size());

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

void addSession(
    SessionRegistry& sessions,
    const AccountRegistry& accounts
)
{
    clearScreen();
    std::cout << "Add trading session\n\n";

    if (accounts.empty()) {
        std::cout
            << "No accounts configured.\n"
            << "Add an account first.\n";
        return;
    }

    const std::string name = readNonEmpty("Session name: ");

    if (sessionExists(sessions, name)) {
        std::cout << "Session with this name already exists.\n";
        return;
    }

    const auto accountName = chooseAccount(accounts);
    if (!accountName.has_value()) {
        return;
    }

    const auto strategy = chooseStrategy();
    if (!strategy.has_value()) {
        return;
    }

    TradingSession session{
        .name = name,
        .accountName = *accountName,
        .strategy = *strategy,
        .ticker = readNonEmpty("Ticker: "),
        .intervalSec = readPositiveInt("Interval, seconds: "),
        .state = SessionState::Stopped,
        .registeredInEngine = false,
        .persisted = false,
    };

    session.persisted = askYesNo("Save session? [y/N]: ");
    sessions.push_back(std::move(session));

    if (sessions.back().persisted) {
        try {
            saveSessions(sessions);
        } catch (...) {
            sessions.back().persisted = false;
            throw;
        }
    }

    std::cout << "\nSession added in stopped state: " << name << '\n';
}

void printSessionDetails(
    const TradingSession& session,
    const AccountRegistry& accounts
)
{
    const auto accountIt = accounts.find(session.accountName);

    std::cout
        << "Session:  " << session.name << '\n'
        << "Status:   "
        << (session.state == SessionState::Running ? "running" : "stopped")
        << '\n'
        << "Account:  " << session.accountName;

    if (accountIt != accounts.end()) {
        std::cout << " [" << brokerName(accountIt->second.broker) << "]";
    }

    std::cout
        << '\n'
        << "Strategy: " << strategyName(session.strategy) << '\n'
        << "Ticker:   " << session.ticker << '\n'
        << "Interval: " << session.intervalSec << " s\n";
}

void startSession(
    Engine& engine,
    TradingSession& session,
    const AccountRegistry& accounts
)
{
    if (session.state == SessionState::Running) {
        return;
    }

    const auto accountIt = accounts.find(session.accountName);

    if (accountIt == accounts.end()) {
        throw std::invalid_argument("session references unknown account");
    }

    clearScreen();
    printSessionDetails(session, accounts);

    std::cout
        << "\nWARNING: this session can send real orders.\n"
        << "Type START to confirm: ";

    std::string answer;

    if (!std::getline(std::cin, answer) || answer != "START") {
        std::cout << "Session start cancelled.\n";
        return;
    }

    if (session.registeredInEngine) {
        engine.resume(session.name);
    } else {
        auto strategy = createStrategy(session.strategy);

        engine.start(
            session.name,
            std::move(strategy),
            session.ticker,
            accountIt->second.client,
            session.intervalSec
        );

        session.registeredInEngine = true;
    }

    session.state = SessionState::Running;
    std::cout << "Session started: " << session.name << '\n';
}

void stopSession(
    Engine& engine,
    TradingSession& session
)
{
    if (session.state == SessionState::Stopped) {
        return;
    }

    engine.stop(session.name);
    session.state = SessionState::Stopped;

    std::cout << "Session stopped: " << session.name << '\n';
}

void killSession(
    Engine& engine,
    SessionRegistry& sessions,
    const std::string& name
)
{
    const auto it = std::find_if(
        sessions.begin(),
        sessions.end(),
        [&](const TradingSession& session) {
            return session.name == name;
        }
    );

    if (it == sessions.end()) {
        return;
    }

    const bool wasPersisted = it->persisted;

    if (it->registeredInEngine) {
        engine.kill(name);
    }

    sessions.erase(it);

    if (wasPersisted) {
        saveSessions(sessions);
    }

    std::cout << "Session removed: " << name << '\n';
}

void manageSession(
    Engine& engine,
    SessionRegistry& sessions,
    const AccountRegistry& accounts,
    const std::string& name
)
{
    while (true) {
        TradingSession* session = findSession(sessions, name);

        if (session == nullptr) {
            return;
        }

        clearScreen();
        printSessionDetails(*session, accounts);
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
            clearScreen();

            if (session->state == SessionState::Running) {
                stopSession(engine, *session);
            } else {
                startSession(engine, *session, accounts);
            }

            waitForEnter();
            continue;
        }

        if (command == "2") {
            clearScreen();

            const std::string answer =
                readLine("Type KILL to remove session: ");

            if (answer == "KILL") {
                killSession(engine, sessions, name);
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

std::vector<std::size_t> sessionDisplayOrder(
    const SessionRegistry& sessions
)
{
    std::vector<std::size_t> result;
    result.reserve(sessions.size());

    for (std::size_t i = 0; i < sessions.size(); ++i) {
        if (sessions[i].state == SessionState::Running) {
            result.push_back(i);
        }
    }

    for (std::size_t i = 0; i < sessions.size(); ++i) {
        if (sessions[i].state == SessionState::Stopped) {
            result.push_back(i);
        }
    }

    return result;
}

void printSessions(
    const SessionRegistry& sessions,
    const std::vector<std::size_t>& order
)
{
    std::cout << "Trading sessions:\n\n";

    std::size_t displayIndex = 1;
    bool hasRunning = false;

    std::cout << "[running]\n\n";

    for (const std::size_t index : order) {
        const auto& session = sessions[index];

        if (session.state != SessionState::Running) {
            continue;
        }

        hasRunning = true;
        std::cout << "  " << displayIndex++ << ". " << session.name << '\n';
    }

    if (!hasRunning) {
        std::cout << "  -\n";
    }

    bool hasStopped = false;
    std::cout << "\n[stopped]\n\n";

    for (const std::size_t index : order) {
        const auto& session = sessions[index];

        if (session.state != SessionState::Stopped) {
            continue;
        }

        hasStopped = true;
        std::cout << "  " << displayIndex++ << ". " << session.name << '\n';
    }

    if (!hasStopped) {
        std::cout << "  -\n";
    }

    std::cout
        << "\n"
        << "  a. Add session\n"
        << "  0. Back\n";
}

void sessionsScreen(
    Engine& engine,
    SessionRegistry& sessions,
    const AccountRegistry& accounts
)
{
    while (true) {
        clearScreen();

        const auto order = sessionDisplayOrder(sessions);
        printSessions(sessions, order);

        const std::string command = readLine("\n> ");

        if (command == "0") {
            return;
        }

        if (command == "a" || command == "A") {
            addSession(sessions, accounts);
            waitForEnter();
            continue;
        }

        const auto selected = parseIndex(command, order.size());

        if (!selected.has_value() || *selected == 0) {
            clearScreen();
            std::cout << "Unknown session selection.\n";
            waitForEnter();
            continue;
        }

        const std::size_t index = order[*selected - 1];
        const std::string name = sessions[index].name;

        manageSession(engine, sessions, accounts, name);
    }
}

void addAccountCommand(
    AccountRegistry& accounts,
    std::string& storagePassword
)
{
    const auto broker = chooseBroker();

    if (!broker.has_value()) {
        return;
    }

    addAccount(accounts, *broker, storagePassword);
}

void listAccounts(const AccountRegistry& accounts)
{
    std::cout << "Broker accounts\n\n";

    if (accounts.empty()) {
        std::cout << "No account profiles configured.\n";
        return;
    }

    for (const auto& [name, profile] : accounts) {
        std::cout
            << "  " << name << '\n'
            << "    Broker: " << brokerName(profile.broker) << '\n'
            << "    ID:     " << profile.credentials.accountId << '\n'
            << "    Saved:  " << (profile.persisted ? "yes" : "no")
            << '\n';
    }
}

void stopAllSessions(
    Engine& engine,
    SessionRegistry& sessions
)
{
    for (auto& session : sessions) {
        if (!session.registeredInEngine) {
            continue;
        }

        try {
            engine.kill(session.name);
        } catch (const std::exception&) {
        }

        session.registeredInEngine = false;
        session.state = SessionState::Stopped;
    }
}

void printMainMenu(const std::optional<StartupStats>& stats)
{
    std::cout
        << "Trading Engine\n\n"
        << "  1. Trading sessions\n"
        << "\nBroker accounts:\n\n"
        << "  2. Add account\n"
        << "  3. List accounts\n"
        << "  0. Exit\n";

    if (stats.has_value()) {
        std::cout
            << "\n"
            << "--------------------------\n"
            << "Loaded accounts: " << stats->accounts << '\n'
            << "Loaded sessions: " << stats->sessions << '\n';
    }

    std::cout << '\n';
}

} // namespace

int main()
{
    Engine& engine = Engine::getInstance();

    AccountRegistry accounts;
    SessionRegistry sessions;
    std::string storagePassword;

    std::size_t loadedAccounts = 0;

    try {
        loadedAccounts =
            loadEncryptedAccounts(accounts, storagePassword);
    } catch (const std::exception& e) {
        clearScreen();
        std::cerr << "Failed to load accounts: " << e.what() << '\n';
        waitForEnter();
    }

    SessionLoadResult sessionLoad;

    try {
        sessionLoad = loadSessions(sessions, accounts);
    } catch (const std::exception& e) {
        clearScreen();
        std::cerr << "Failed to load sessions: " << e.what() << '\n';
        waitForEnter();
    }

    const StartupStats startupStats{
        .accounts = loadedAccounts,
        .sessions = sessionLoad.loaded,
    };

    bool showStartupStats =
        startupStats.accounts > 0 || startupStats.sessions > 0;

    while (true) {
        clearScreen();

        printMainMenu(
            showStartupStats
                ? std::optional<StartupStats>(startupStats)
                : std::nullopt
        );

        try {
            const std::string command = readLine("> ");
            showStartupStats = false;

            if (command == "1") {
                sessionsScreen(engine, sessions, accounts);
            } else if (command == "2") {
                clearScreen();
                addAccountCommand(accounts, storagePassword);
                waitForEnter();
            } else if (command == "3") {
                clearScreen();
                listAccounts(accounts);
                waitForEnter();
            } else if (command == "0") {
                clearScreen();
                stopAllSessions(engine, sessions);

                if (!storagePassword.empty()) {
                    OPENSSL_cleanse(
                        storagePassword.data(),
                        storagePassword.size()
                    );
                }

                return 0;
            } else {
                clearScreen();
                std::cout << "Unknown command.\n";
                waitForEnter();
            }
        } catch (const std::exception& e) {
            showStartupStats = false;
            clearScreen();
            std::cerr << "Error: " << e.what() << '\n';
            waitForEnter();
        }
    }
}
