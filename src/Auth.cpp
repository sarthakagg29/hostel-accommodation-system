#include "Auth.hpp"

#include <stdexcept>

#include "Password.hpp"

AuthService::AuthService(Database& db, std::chrono::seconds sessionLength)
    : db_(db), sessionLength_(sessionLength), dummyHash_(hashPassword("not a real password")) {}

std::optional<std::string> AuthService::ensureWarden(const std::string& password) {
    if (!password.empty() && password.size() < 8) {
        throw std::runtime_error("Warden password must be at least 8 characters");
    }

    auto rows = db_.query("SELECT id FROM users WHERE username = 'warden'");

    if (rows.empty()) {
        std::string chosen = password.empty() ? randomPassword(12) : password;
        db_.query("INSERT INTO users (username, password_hash, role) "
                  "VALUES ('warden', ?, 'warden')",
                  {hashPassword(chosen)});
        if (password.empty()) return chosen;  // the caller shows it once
        return std::nullopt;
    }

    if (!password.empty()) {
        db_.query("UPDATE users SET password_hash = ? WHERE username = 'warden'",
                  {hashPassword(password)});
    }
    return std::nullopt;
}

std::string AuthService::login(const std::string& username, const std::string& password) {
    auto rows = db_.query("SELECT password_hash FROM users WHERE username = ?", {username});

    // Always do one hash check, even for an unknown username. Otherwise a
    // wrong username would answer much faster than a wrong password and
    // anyone could use that to find out which usernames exist.
    bool match = verifyPassword(password, rows.empty() ? dummyHash_ : rows[0].at("password_hash"));
    if (rows.empty() || !match) return "";

    removeExpired();
    std::string token = randomHex(32);  // 256 random bits, can't be guessed
    sessions_[token] = Session{username, std::chrono::steady_clock::now() + sessionLength_};
    return token;
}

bool AuthService::isLoggedIn(const std::string& token) {
    return !usernameOf(token).empty();
}

std::string AuthService::usernameOf(const std::string& token) {
    if (token.empty()) return "";
    auto it = sessions_.find(token);
    if (it == sessions_.end()) return "";
    if (it->second.expires <= std::chrono::steady_clock::now()) {
        sessions_.erase(it);
        return "";
    }
    return it->second.username;
}

void AuthService::logout(const std::string& token) {
    sessions_.erase(token);
}

void AuthService::removeExpired() {
    auto now = std::chrono::steady_clock::now();
    for (auto it = sessions_.begin(); it != sessions_.end();) {
        it = (it->second.expires <= now) ? sessions_.erase(it) : std::next(it);
    }
}

std::string AuthService::tokenFromCookie(const std::string& cookieHeader) {
    // header looks like:  a=1; session=abc123; b=2
    const std::string name = "session=";
    size_t pos = 0;
    while (pos < cookieHeader.size()) {
        size_t end = cookieHeader.find(';', pos);
        if (end == std::string::npos) end = cookieHeader.size();

        size_t start = cookieHeader.find_first_not_of(' ', pos);
        if (start != std::string::npos && start < end &&
            cookieHeader.compare(start, name.size(), name) == 0) {
            return cookieHeader.substr(start + name.size(), end - start - name.size());
        }
        pos = end + 1;
    }
    return "";
}
