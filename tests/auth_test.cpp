// Tests for password hashing, login, sessions and the login API handlers.
// Hashing is slow on purpose (that is what protects passwords), so these
// tests take a couple of seconds.

#include <chrono>
#include <iostream>
#include <string>

#include "ApiHandlers.hpp"
#include "Auth.hpp"
#include "Database.hpp"
#include "Password.hpp"
#include "util.hpp"

static int failures = 0;

#define CHECK(cond)                                                           \
    do {                                                                      \
        if (!(cond)) {                                                        \
            std::cout << "  FAIL line " << __LINE__ << ": " #cond << "\n";    \
            ++failures;                                                       \
        }                                                                     \
    } while (0)

static bool has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

struct Fixture {
    Database db{":memory:"};
    Fixture() { db.exec(readFile(SCHEMA_PATH)); }
};

static void test_password_hashing() {
    std::cout << "password hashing\n";
    std::string h = hashPassword("correct horse");
    CHECK(h.rfind("pbkdf2-sha256$600000$", 0) == 0);
    CHECK(!has(h, "correct horse"));
    CHECK(verifyPassword("correct horse", h));
    CHECK(!verifyPassword("correct horsf", h));
    CHECK(!verifyPassword("", h));

    // same password, different salt, different text
    CHECK(hashPassword("correct horse") != h);

    // damaged or foreign strings must give false, never crash
    CHECK(!verifyPassword("x", ""));
    CHECK(!verifyPassword("x", "plain text"));
    CHECK(!verifyPassword("x", "pbkdf2-sha256$abc$00$00"));
    CHECK(!verifyPassword("x", "pbkdf2-sha256$0$00ff$" + std::string(64, '0')));
    CHECK(!verifyPassword("x", "pbkdf2-sha256$600000$zz$" + std::string(64, '0')));
    CHECK(!verifyPassword("x", "pbkdf2-sha256$99999999$00ff$" + std::string(64, '0')));
    CHECK(!verifyPassword("x", "md5$600000$00ff$" + std::string(64, '0')));
}

static void test_random_values() {
    std::cout << "random values\n";
    std::string pw = randomPassword(12);
    CHECK(pw.size() == 12);
    CHECK(pw.find_first_of("0O1lI") == std::string::npos);
    CHECK(randomPassword(12) != pw);

    std::string hex = randomHex(32);
    CHECK(hex.size() == 64);
    CHECK(hex.find_first_not_of("0123456789abcdef") == std::string::npos);
    CHECK(randomHex(32) != hex);
}

static void test_cookie_parsing() {
    std::cout << "cookie parsing\n";
    CHECK(AuthService::tokenFromCookie("session=abc123") == "abc123");
    CHECK(AuthService::tokenFromCookie("a=1; session=abc123; b=2") == "abc123");
    CHECK(AuthService::tokenFromCookie("a=1;session=abc123") == "abc123");
    CHECK(AuthService::tokenFromCookie("") == "");
    CHECK(AuthService::tokenFromCookie("a=1; b=2") == "");
    CHECK(AuthService::tokenFromCookie("mysession=zzz") == "");
    CHECK(AuthService::tokenFromCookie("session=") == "");
}

static void test_warden_account() {
    std::cout << "warden account\n";
    Fixture t;
    AuthService auth(t.db);

    auto first = auth.ensureWarden("");
    CHECK(first.has_value() && first->size() == 12);

    // only the hash is stored
    auto rows = t.db.query("SELECT password_hash FROM users WHERE username = 'warden'");
    CHECK(rows.size() == 1);
    CHECK(rows[0].at("password_hash").rfind("pbkdf2-sha256$", 0) == 0);
    CHECK(!has(rows[0].at("password_hash"), *first));

    // second start: nothing new, same password still works
    CHECK(!auth.ensureWarden("").has_value());
    CHECK(!auth.login("warden", *first).empty());

    // too short
    bool threw = false;
    try { auth.ensureWarden("short"); } catch (const std::exception&) { threw = true; }
    CHECK(threw);

    // reset through the environment password
    CHECK(!auth.ensureWarden("brand-new-pass").has_value());
    CHECK(auth.login("warden", *first).empty());
    CHECK(!auth.login("warden", "brand-new-pass").empty());
}

static void test_login_and_sessions() {
    std::cout << "login and sessions\n";
    Fixture t;
    AuthService auth(t.db);
    auth.ensureWarden("warden-pass-1");

    std::string token = auth.login("warden", "warden-pass-1");
    CHECK(token.size() == 64);
    CHECK(auth.isLoggedIn(token));
    CHECK(auth.usernameOf(token) == "warden");

    // two logins get two different tokens
    std::string other = auth.login("warden", "warden-pass-1");
    CHECK(other != token && auth.isLoggedIn(other));

    CHECK(auth.login("warden", "wrong").empty());
    CHECK(auth.login("nobody", "warden-pass-1").empty());
    CHECK(auth.login("warden' OR '1'='1", "x").empty());

    CHECK(!auth.isLoggedIn(""));
    CHECK(!auth.isLoggedIn("not-a-real-token"));

    auth.logout(token);
    CHECK(!auth.isLoggedIn(token));
    CHECK(auth.isLoggedIn(other));  // the other session is untouched
}

static void test_session_expiry() {
    std::cout << "session expiry\n";
    Fixture t;
    AuthService auth(t.db, std::chrono::seconds(0));  // sessions end at once
    auth.ensureWarden("warden-pass-1");
    std::string token = auth.login("warden", "warden-pass-1");
    CHECK(!token.empty());
    CHECK(!auth.isLoggedIn(token));
}

static void test_login_api() {
    std::cout << "login api\n";
    Fixture t;
    AuthService auth(t.db);
    auth.ensureWarden("warden-pass-1");

    ApiResult r = login(auth, {{"username", "warden"}, {"password", "warden-pass-1"}});
    CHECK(r.status == 200);
    CHECK(has(r.body, "\"loggedIn\":true"));
    CHECK(has(r.setCookie, "session="));
    CHECK(has(r.setCookie, "HttpOnly"));
    CHECK(has(r.setCookie, "SameSite=Strict"));

    std::string token = AuthService::tokenFromCookie(r.setCookie);
    CHECK(token.size() == 64 && auth.isLoggedIn(token));
    CHECK(!has(r.body, token));  // the token only travels in the cookie

    // wrong password and unknown user look exactly the same
    ApiResult bad1 = login(auth, {{"username", "warden"}, {"password", "nope-nope"}});
    ApiResult bad2 = login(auth, {{"username", "ghost"}, {"password", "nope-nope"}});
    CHECK(bad1.status == 401 && bad2.status == 401);
    CHECK(bad1.body == bad2.body);
    CHECK(bad1.setCookie.empty());

    ApiResult missing = login(auth, {{"username", "warden"}});
    CHECK(missing.status == 400 && has(missing.body, "Missing field: password"));

    ApiResult me = whoAmI(auth, token);
    CHECK(me.status == 200 && has(me.body, "\"loggedIn\":true") && has(me.body, "warden"));
    CHECK(has(whoAmI(auth, "").body, "\"loggedIn\":false"));

    ApiResult out = logout(auth, token);
    CHECK(out.status == 200 && has(out.setCookie, "Max-Age=0"));
    CHECK(has(whoAmI(auth, token).body, "\"loggedIn\":false"));

    CHECK(unauthorized().status == 401);
}

int main() {
    test_password_hashing();
    test_random_values();
    test_cookie_parsing();
    test_warden_account();
    test_login_and_sessions();
    test_session_expiry();
    test_login_api();

    if (failures) {
        std::cout << "\n" << failures << " check(s) FAILED\n";
        return 1;
    }
    std::cout << "\nAll tests passed\n";
    return 0;
}
