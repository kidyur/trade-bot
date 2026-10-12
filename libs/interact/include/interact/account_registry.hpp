#ifndef TRADE_APP_ACCOUNT_REGISTRY_HPP
#define TRADE_APP_ACCOUNT_REGISTRY_HPP

#include <interact/config_manager.hpp>
#include <interact/encryption_manager.hpp>

#include <core/client.hpp>

#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <string>

enum class Broker {
    TBank,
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

class AccountRegistry {
public:
    AccountRegistry(
        ConfigManager& config,
        EncryptionManager& encryption,
        std::filesystem::path path
    );

    ~AccountRegistry();

    bool hasStorageFile() const;

    bool hasStoragePassword() const;

    void setStoragePassword(std::string password);

    std::size_t load(const std::string& password);

    void add(
        std::string name,
        Broker broker,
        BrokerCredentials credentials,
        bool persist
    );

    bool contains(const std::string& name) const;

    const AccountProfile* find(
        const std::string& name
    ) const;

    const std::map<std::string, AccountProfile>& all() const;

private:
    ConfigManager& config_;
    EncryptionManager& encryption_;
    std::filesystem::path path_;
    std::map<std::string, AccountProfile> accounts_;
    std::string storagePassword_;

    static std::string brokerConfigName(Broker broker);

    static std::optional<Broker> parseBroker(
        const std::string& value
    );

    std::shared_ptr<Client> createClient(
        Broker broker,
        const BrokerCredentials& credentials
    ) const;

    IniFile persistedIni() const;

    std::size_t loadFromIni(const IniFile& ini);

    void savePersisted() const;
};

#endif
