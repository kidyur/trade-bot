#include <interact/account_registry.hpp>

#include <core/imarket.hpp>
#include <tbank/tbank_market.hpp>

#include <filesystem>
#include <stdexcept>
#include <utility>

AccountRegistry::AccountRegistry(
    ConfigManager& config,
    EncryptionManager& encryption,
    std::filesystem::path path
)
    : config_(config)
    , encryption_(encryption)
    , path_(std::move(path))
{
}

AccountRegistry::~AccountRegistry()
{
    EncryptionManager::wipe(storagePassword_);
}

bool AccountRegistry::hasStorageFile() const
{
    return std::filesystem::exists(path_);
}

bool AccountRegistry::hasStoragePassword() const
{
    return !storagePassword_.empty();
}

void AccountRegistry::setStoragePassword(std::string password)
{
    EncryptionManager::wipe(storagePassword_);
    storagePassword_ = std::move(password);
}

std::string AccountRegistry::brokerConfigName(Broker broker)
{
    switch (broker) {
    case Broker::TBank:
        return "tbank";
    }

    throw std::logic_error("unknown broker");
}

std::optional<Broker> AccountRegistry::parseBroker(
    const std::string& value
)
{
    if (value == "tbank" || value == "TBank") {
        return Broker::TBank;
    }

    return std::nullopt;
}

std::shared_ptr<Client> AccountRegistry::createClient(
    Broker broker,
    const BrokerCredentials& credentials
) const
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

IniFile AccountRegistry::persistedIni() const
{
    IniFile ini;

    for (const auto& [name, account] : accounts_) {
        if (!account.persisted) {
            continue;
        }

        IniSection section;
        section.name = name;

        section.values["BROKER"] =
            brokerConfigName(account.broker);

        section.values["ID"] =
            account.credentials.accountId;

        section.values["READ_TOKEN"] =
            account.credentials.readToken;

        section.values["TRADING_TOKEN"] =
            account.credentials.tradingToken;

        ini.push_back(std::move(section));
    }

    return ini;
}

void AccountRegistry::savePersisted() const
{
    if (storagePassword_.empty()) {
        throw std::runtime_error(
            "credentials storage password is not configured"
        );
    }

    std::string plaintext =
        config_.serialize(persistedIni());

    const auto encrypted =
        encryption_.encrypt(plaintext, storagePassword_);

    EncryptionManager::wipe(plaintext);

    encryption_.writeFile(path_, encrypted);
}

std::size_t AccountRegistry::loadFromIni(const IniFile& ini)
{
    std::size_t loaded = 0;

    for (const auto& section : ini) {
        const auto brokerText =
            config_.value(section, "BROKER");

        const auto accountId =
            config_.value(section, "ID");

        const auto readToken =
            config_.value(section, "READ_TOKEN");

        const auto tradingToken =
            config_.value(section, "TRADING_TOKEN");

        if (!brokerText || !accountId ||
            !readToken || !tradingToken) {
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

        profile.client =
            createClient(profile.broker, profile.credentials);

        const auto [it, inserted] =
            accounts_.emplace(profile.name, std::move(profile));

        if (inserted) {
            ++loaded;
        }
    }

    return loaded;
}

std::size_t AccountRegistry::load(const std::string& password)
{
    if (!hasStorageFile()) {
        return 0;
    }

    const auto encrypted = encryption_.readFile(path_);

    std::string plaintext =
        encryption_.decrypt(encrypted, password);

    const IniFile ini = config_.parse(plaintext);

    EncryptionManager::wipe(plaintext);

    const std::size_t loaded = loadFromIni(ini);

    setStoragePassword(password);

    return loaded;
}

void AccountRegistry::add(
    std::string name,
    Broker broker,
    BrokerCredentials credentials,
    bool persist
)
{
    if (accounts_.contains(name)) {
        throw std::invalid_argument(
            "account profile with this name already exists"
        );
    }

    AccountProfile profile{
        .name = name,
        .broker = broker,
        .credentials = std::move(credentials),
        .client = nullptr,
        .persisted = persist,
    };

    profile.client =
        createClient(profile.broker, profile.credentials);

    auto [it, inserted] =
        accounts_.emplace(name, std::move(profile));

    if (!inserted) {
        throw std::runtime_error("failed to add account");
    }

    if (!persist) {
        return;
    }

    try {
        savePersisted();
    } catch (...) {
        it->second.persisted = false;
        throw;
    }
}

bool AccountRegistry::contains(const std::string& name) const
{
    return accounts_.contains(name);
}

const AccountProfile* AccountRegistry::find(
    const std::string& name
) const
{
    const auto it = accounts_.find(name);

    if (it == accounts_.end()) {
        return nullptr;
    }

    return &it->second;
}

const std::map<std::string, AccountProfile>&
AccountRegistry::all() const
{
    return accounts_;
}
