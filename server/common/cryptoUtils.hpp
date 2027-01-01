#pragma once

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <iomanip>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>
#include <charconv>

namespace crypto {

inline int randomRange(int min, int max) {
    uint32_t range = static_cast<uint32_t>(max - min + 1);
    uint32_t random_val = 0;
    RAND_bytes(reinterpret_cast<unsigned char*>(&random_val), sizeof(random_val));

    return min + static_cast<int>(random_val % range);
}

inline std::string bytesToHex(const std::vector<unsigned char>& bytes) {
    std::ostringstream oss;
    oss << std::hex << std::setfill('0');
    for (unsigned char b : bytes) {
        oss << std::setw(2) << static_cast<int>(b);
    }
    return oss.str();
}

inline std::vector<unsigned char> hexToBytes(std::string_view hex) {
    if (hex.size() % 2 != 0) {
        printf("Invalid hex size\n");
        return {};
    }

    std::vector<unsigned char> bytes;
    bytes.reserve(hex.size() / 2);

    for (std::size_t i = 0; i < hex.size(); i += 2) {
        unsigned char byte = 0;
        auto [ptr, ec] = std::from_chars(hex.data() + i, hex.data() + i + 2, byte, 16);
        
        if (ec != std::errc{} || ptr != hex.data() + i + 2) {
            printf("Invalid character\n");
            return {};
        }
        bytes.push_back(byte);
    }

    return bytes;
}

inline std::vector<unsigned char> generateRandomBytes(size_t length) {
    std::vector<unsigned char> buffer(length);
    if (RAND_bytes(buffer.data(), static_cast<int>(length)) != 1) {
        return {};
    }
    return buffer;
}

inline std::vector<unsigned char> generateSalt(size_t length = 16) {
    return generateRandomBytes(length);
}

inline std::string generateSessionToken(size_t length = 32) {
    auto bytes = generateRandomBytes(length);
    if (bytes.empty()) {
        return {};
    }
    return bytesToHex(bytes);
}

inline std::vector<unsigned char> hashPassword(
    std::string_view password,
    const std::vector<unsigned char>& salt,
    int iterations = 100000,
    size_t keyLength = 32
) {
    std::vector<unsigned char> hash(keyLength);

    int ok = PKCS5_PBKDF2_HMAC(
        password.data(),
        static_cast<int>(password.size()),
        salt.data(),
        static_cast<int>(salt.size()),
        iterations,
        EVP_sha256(),
        static_cast<int>(keyLength),
        hash.data()
    );

    if (ok != 1) {
        return {};
    }
    return hash;
}

inline bool verifyPassword(
    std::string_view inputPassword,
    const std::vector<unsigned char>& storedSalt,
    const std::vector<unsigned char>& storedHash,
    int iterations = 100000
) {
    auto computedHash = hashPassword(inputPassword, storedSalt, iterations, storedHash.size());
    if (computedHash.empty() || computedHash.size() != storedHash.size()) {
        return false;
    }
    return CRYPTO_memcmp(computedHash.data(), storedHash.data(), storedHash.size()) == 0;
}

}