#include "Password.hpp"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <stdexcept>
#include <vector>

// More rounds = slower for an attacker guessing passwords.
// 600000 is the current OWASP advice for PBKDF2 with SHA-256.
static const int kRounds = 600000;
static const size_t kSaltBytes = 16;
static const size_t kHashBytes = 32;

static std::string toHex(const unsigned char* data, size_t n) {
    static const char* digits = "0123456789abcdef";
    std::string out;
    for (size_t i = 0; i < n; ++i) {
        out += digits[data[i] >> 4];
        out += digits[data[i] & 15];
    }
    return out;
}

static int hexValue(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

// hex text -> bytes, false if the text is not valid hex
static bool fromHex(const std::string& hex, std::vector<unsigned char>& out) {
    if (hex.size() % 2 != 0) return false;
    out.clear();
    for (size_t i = 0; i < hex.size(); i += 2) {
        int hi = hexValue(hex[i]), lo = hexValue(hex[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back(static_cast<unsigned char>(hi * 16 + lo));
    }
    return true;
}

static std::vector<unsigned char> pbkdf2(const std::string& password,
                                         const std::vector<unsigned char>& salt,
                                         int rounds) {
    std::vector<unsigned char> out(kHashBytes);
    int ok = PKCS5_PBKDF2_HMAC(password.c_str(), static_cast<int>(password.size()),
                               salt.data(), static_cast<int>(salt.size()), rounds,
                               EVP_sha256(), static_cast<int>(out.size()), out.data());
    if (ok != 1) throw std::runtime_error("Password hashing failed");
    return out;
}

std::string randomHex(size_t bytes) {
    std::vector<unsigned char> buf(bytes);
    if (RAND_bytes(buf.data(), static_cast<int>(buf.size())) != 1) {
        throw std::runtime_error("Could not get random bytes");
    }
    return toHex(buf.data(), buf.size());
}

std::string randomPassword(size_t length) {
    static const std::string alphabet =
        "abcdefghjkmnpqrstuvwxyzABCDEFGHJKLMNPQRSTUVWXYZ23456789";
    // throw away bytes that would make some letters more likely than others
    const unsigned limit = 256 - (256 % alphabet.size());

    std::string out;
    while (out.size() < length) {
        unsigned char b;
        if (RAND_bytes(&b, 1) != 1) throw std::runtime_error("Could not get random bytes");
        if (b < limit) out += alphabet[b % alphabet.size()];
    }
    return out;
}

std::string hashPassword(const std::string& password) {
    std::vector<unsigned char> salt(kSaltBytes);
    if (RAND_bytes(salt.data(), static_cast<int>(salt.size())) != 1) {
        throw std::runtime_error("Could not get random bytes");
    }
    auto hash = pbkdf2(password, salt, kRounds);
    return "pbkdf2-sha256$" + std::to_string(kRounds) + "$" +
           toHex(salt.data(), salt.size()) + "$" + toHex(hash.data(), hash.size());
}

bool verifyPassword(const std::string& password, const std::string& stored) {
    // split "name$rounds$salt$hash"
    std::vector<std::string> parts;
    size_t start = 0;
    while (true) {
        size_t pos = stored.find('$', start);
        if (pos == std::string::npos) {
            parts.push_back(stored.substr(start));
            break;
        }
        parts.push_back(stored.substr(start, pos - start));
        start = pos + 1;
    }
    if (parts.size() != 4 || parts[0] != "pbkdf2-sha256") return false;

    int rounds;
    try {
        rounds = std::stoi(parts[1]);
    } catch (const std::exception&) {
        return false;
    }
    // sanity limit, so a damaged value can't make us spin for hours
    if (rounds < 1 || rounds > 10000000) return false;

    std::vector<unsigned char> salt, expected;
    if (!fromHex(parts[2], salt) || !fromHex(parts[3], expected)) return false;
    if (salt.empty() || expected.size() != kHashBytes) return false;

    auto actual = pbkdf2(password, salt, rounds);
    // constant-time compare, so the time taken doesn't leak how much matched
    return CRYPTO_memcmp(actual.data(), expected.data(), kHashBytes) == 0;
}
