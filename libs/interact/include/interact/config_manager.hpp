#ifndef TRADE_APP_CONFIG_MANAGER_HPP
#define TRADE_APP_CONFIG_MANAGER_HPP

#include <filesystem>
#include <istream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <interact/encryption_manager.hpp>

struct IniSection {
    std::string name;
    std::unordered_map<std::string, std::string> values;
};

using IniFile = std::vector<IniSection>;

class AccountRegistry;

class ConfigManager {
public:
    ConfigManager(const std::filesystem::path& storageDir) : storageDir_(storageDir) {};

    ~ConfigManager() { EncryptionManager::wipe(storagePassword_); };

    IniFile load(const std::filesystem::path& path) const;

    IniFile parse(const std::string& text) const;

    void save(
        const std::filesystem::path& path,
        const IniFile& ini
    ) const;

    bool hasStoragePassword() const;

    void setStoragePassword(std::string&& password);

    void removeStorage();

    bool storageExists() const;

    std::string serialize(const IniFile& ini) const;

    std::optional<std::string> value(
        const IniSection& section,
        const std::string& key
    ) const;
protected:
    friend class AccountRegistry;
    std::string storagePassword_;

private:
    const std::filesystem::path& storageDir_;

    IniFile parseStream(std::istream& input) const;

    static std::string trim(std::string value);

    static std::string stripQuotes(std::string value);
};

#endif
