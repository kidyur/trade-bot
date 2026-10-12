#ifndef TRADE_APP_CONFIG_MANAGER_HPP
#define TRADE_APP_CONFIG_MANAGER_HPP

#include <filesystem>
#include <istream>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

struct IniSection {
    std::string name;
    std::unordered_map<std::string, std::string> values;
};

using IniFile = std::vector<IniSection>;

class ConfigManager {
public:
    IniFile load(const std::filesystem::path& path) const;

    IniFile parse(const std::string& text) const;

    void save(
        const std::filesystem::path& path,
        const IniFile& ini
    ) const;

    std::string serialize(const IniFile& ini) const;

    std::optional<std::string> value(
        const IniSection& section,
        const std::string& key
    ) const;

private:
    IniFile parseStream(std::istream& input) const;

    static std::string trim(std::string value);

    static std::string stripQuotes(std::string value);
};

#endif
