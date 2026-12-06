#pragma once
#include <chrono>
#include <map>
#include <optional>
#include <string>

#include "Database.hpp"

// Warden login and sessions. Knows nothing about the web library.
//
// After a correct login the client gets a random token, stored in a cookie.
// We remember the token in memory. Every protected request must bring a
// token we still remember, and it stops working after some hours.
class AuthService {
public:
    explicit AuthService(Database& db,
                         std::chrono::seconds sessionLength = std::chrono::hours(4));

    // Make sure the warden account exists.
    //  - password given: it becomes the warden's password (set or reset)
    //  - no password and no warden yet: a random password is made and returned
    //  - otherwise: nothing changes and nothing is returned
    std::optional<std::string> ensureWarden(const std::string& password);

    // Returns a new session token if the username and password are right,
    // an empty string if not. The caller can't tell which of the two was wrong.
    std::string login(const std::string& username, const std::string& password);

    bool isLoggedIn(const std::string& token);
    std::string usernameOf(const std::string& token);  // "" if not logged in
    void logout(const std::string& token);

    int sessionSeconds() const { return static_cast<int>(sessionLength_.count()); }

    // pull the value of the "session" cookie out of a Cookie header
    static std::string tokenFromCookie(const std::string& cookieHeader);

private:
    struct Session {
        std::string username;
        std::chrono::steady_clock::time_point expires;
    };

    void removeExpired();

    Database& db_;
    std::chrono::seconds sessionLength_;
    std::map<std::string, Session> sessions_;
    std::string dummyHash_;  // checked when the username doesn't exist (see login)
};
