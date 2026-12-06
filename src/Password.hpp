#pragma once
#include <string>

// Password hashing with PBKDF2-HMAC-SHA256 from OpenSSL.
// We never store the password itself, only a salted hash of it.

// Returns "pbkdf2-sha256$<rounds>$<salt hex>$<hash hex>".
// A new random salt is used every time, so hashing the same password
// twice gives two different strings.
std::string hashPassword(const std::string& password);

// True if `password` matches a string made by hashPassword().
// A broken or unknown format simply gives false.
bool verifyPassword(const std::string& password, const std::string& stored);

// `bytes` random bytes from OpenSSL, written as hex (2 characters per byte)
std::string randomHex(size_t bytes);

// A readable random password (no 0/O/1/l/I to avoid mix-ups)
std::string randomPassword(size_t length);
