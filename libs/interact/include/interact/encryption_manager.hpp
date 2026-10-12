#ifndef TRADE_APP_ENCRYPTION_MANAGER_HPP
#define TRADE_APP_ENCRYPTION_MANAGER_HPP

#include <array>
#include <cstddef>
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include <cstdint>

class EncryptionManager {
public:
    using ByteVector = std::vector<unsigned char>;

    ByteVector encrypt(
        const std::string& plaintext,
        const std::string& password
    ) const;

    std::string decrypt(
        const ByteVector& input,
        const std::string& password
    ) const;

    ByteVector readFile(
        const std::filesystem::path& path
    ) const;

    void writeFile(
        const std::filesystem::path& path,
        const ByteVector& data
    ) const;

    static void wipe(std::string& value);

private:
    static constexpr std::string_view MAGIC = "TRADEAC1";
    static constexpr std::int32_t PBKDF2_ITERATIONS = 300000;

    static constexpr std::size_t SALT_SIZE = 16;
    static constexpr std::size_t IV_SIZE = 12;
    static constexpr std::size_t TAG_SIZE = 16;
    static constexpr std::size_t KEY_SIZE = 32;

    std::array<unsigned char, KEY_SIZE> deriveKey(
        const std::string& password,
        const std::array<unsigned char, SALT_SIZE>& salt
    ) const;
};

#endif
