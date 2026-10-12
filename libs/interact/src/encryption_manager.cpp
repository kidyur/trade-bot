#include <interact/encryption_manager.hpp>

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <algorithm>
#include <climits>
#include <fstream>
#include <iterator>
#include <cstdint>
#include <memory>
#include <stdexcept>

namespace {

using CipherContext = std::unique_ptr<
    EVP_CIPHER_CTX,
    decltype(&EVP_CIPHER_CTX_free)
>;

} // namespace

void EncryptionManager::wipe(std::string& value)
{
    if (!value.empty()) {
        OPENSSL_cleanse(value.data(), value.size());
    }

    value.clear();
}

EncryptionManager::ByteVector EncryptionManager::readFile(
    const std::filesystem::path& path
) const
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

void EncryptionManager::writeFile(
    const std::filesystem::path& path,
    const ByteVector& data
) const
{
    const auto parent = path.parent_path();

    if (!parent.empty()) {
        std::filesystem::create_directories(parent);
    }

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

std::array<unsigned char, EncryptionManager::KEY_SIZE>
EncryptionManager::deriveKey(
    const std::string& password,
    const std::array<unsigned char, SALT_SIZE>& salt
) const
{
    std::array<unsigned char, KEY_SIZE> key{};

    const std::int32_t result = PKCS5_PBKDF2_HMAC(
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

EncryptionManager::ByteVector EncryptionManager::encrypt(
    const std::string& plaintext,
    const std::string& password
) const
{
    if (plaintext.size() > static_cast<std::size_t>(INT_MAX)) {
        throw std::runtime_error("credentials file is too large");
    }

    std::array<unsigned char, SALT_SIZE> salt{};
    std::array<unsigned char, IV_SIZE> iv{};
    std::array<unsigned char, TAG_SIZE> tag{};

    if (RAND_bytes(
            salt.data(),
            static_cast<int>(salt.size())
        ) != 1 ||
        RAND_bytes(
            iv.data(),
            static_cast<int>(iv.size())
        ) != 1) {
        throw std::runtime_error("failed to generate random bytes");
    }

    auto key = deriveKey(password, salt);

    CipherContext context(
        EVP_CIPHER_CTX_new(),
        EVP_CIPHER_CTX_free
    );

    if (!context) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to create cipher context");
    }

    const bool initialized =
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

    if (!initialized) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to initialize encryption");
    }

    ByteVector ciphertext(plaintext.size() + 16);
    std::int32_t written = 0;
    std::int32_t total = 0;

    if (EVP_EncryptUpdate(
            context.get(),
            ciphertext.data(),
            &written,
            reinterpret_cast<const unsigned char*>(
                plaintext.data()
            ),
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
        throw std::runtime_error(
            "failed to obtain authentication tag"
        );
    }

    OPENSSL_cleanse(key.data(), key.size());

    ByteVector output;

    output.reserve(
        MAGIC.size() + salt.size() + iv.size() +
        tag.size() + ciphertext.size()
    );

    output.insert(output.end(), MAGIC.begin(), MAGIC.end());
    output.insert(output.end(), salt.begin(), salt.end());
    output.insert(output.end(), iv.begin(), iv.end());
    output.insert(output.end(), tag.begin(), tag.end());

    output.insert(
        output.end(),
        ciphertext.begin(),
        ciphertext.end()
    );

    return output;
}

std::string EncryptionManager::decrypt(
    const ByteVector& input,
    const std::string& password
) const
{
    const std::size_t headerSize =
        MAGIC.size() + SALT_SIZE + IV_SIZE + TAG_SIZE;

    if (input.size() < headerSize) {
        throw std::runtime_error("invalid credentials file");
    }

    const std::string magic(
        input.begin(),
        input.begin() + MAGIC.size()
    );

    if (magic != MAGIC) {
        throw std::runtime_error("unsupported credentials file");
    }

    std::size_t offset = MAGIC.size();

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

    CipherContext context(
        EVP_CIPHER_CTX_new(),
        EVP_CIPHER_CTX_free
    );

    if (!context) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to create cipher context");
    }

    const bool initialized =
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

    if (!initialized) {
        OPENSSL_cleanse(key.data(), key.size());
        throw std::runtime_error("failed to initialize decryption");
    }

    ByteVector plaintext(ciphertextSize + 16);
    std::int32_t written = 0;
    std::int32_t total = 0;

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
        throw std::runtime_error(
            "failed to set authentication tag"
        );
    }

    const std::int32_t finalResult = EVP_DecryptFinal_ex(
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
