#include <interact/config_manager.hpp>
#include <interact/encryption_manager.hpp>

#include <cctype>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>
#include <filesystem>

std::string ConfigManager::trim(std::string value)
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

bool ConfigManager::hasStoragePassword() const
{
    return !storagePassword_.empty();
}

void ConfigManager::setStoragePassword(std::string&& password)
{
    EncryptionManager::wipe(storagePassword_);
    storagePassword_ = std::move(password);
}

void ConfigManager::removeStorage() 
{
    const bool removed = std::filesystem::remove_all(storageDir_);

    if (removed == false) 
        throw std::runtime_error("storage path does not exist");
}


bool ConfigManager::storageExists() const 
{
    return std::filesystem::exists(storageDir_);
}


std::string ConfigManager::stripQuotes(std::string value)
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

IniFile ConfigManager::parseStream(std::istream& input) const
{
    IniFile result;
    IniSection* current = nullptr;
    std::string line;

    while (std::getline(input, line)) {
        line = trim(std::move(line));

        if (line.empty() || line.front() == '#' ||
            line.front() == ';') {
            continue;
        }

        if (line.front() == '[' && line.back() == ']') {
            std::string name =
                trim(line.substr(1, line.size() - 2));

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
            current->values[std::move(key)] =
                stripQuotes(std::move(value));
        }
    }

    return result;
}

IniFile ConfigManager::load(
    const std::filesystem::path& path
) const
{
    std::ifstream input(path);

    if (!input.is_open()) {
        return {};
    }

    return parseStream(input);
}

IniFile ConfigManager::parse(const std::string& text) const
{
    std::istringstream input(text);
    return parseStream(input);
}

std::string ConfigManager::serialize(const IniFile& ini) const
{
    std::ostringstream output;

    for (const auto& section : ini) {
        output << '[' << section.name << "]\n";

        for (const auto& [key, value] : section.values) {
            output << key << '=' << value << '\n';
        }

        output << '\n';
    }

    return output.str();
}

void ConfigManager::save(
    const std::filesystem::path& path,
    const IniFile& ini
) const
{
    const auto parent = path.parent_path();

    if (!parent.empty()) {
        std::filesystem::create_directories(parent);
    }

    std::ofstream output(path, std::ios::trunc);

    if (!output.is_open()) {
        throw std::runtime_error("failed to open config file");
    }

    output << serialize(ini);

    if (!output) {
        throw std::runtime_error("failed to write config file");
    }
}

std::optional<std::string> ConfigManager::value(
    const IniSection& section,
    const std::string& key
) const
{
    const auto it = section.values.find(key);

    if (it == section.values.end() || it->second.empty()) {
        return std::nullopt;
    }

    return it->second;
}
