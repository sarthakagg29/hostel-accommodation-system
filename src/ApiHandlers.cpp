#include "ApiHandlers.hpp"

#include <cstdio>
#include <vector>

#include "json_out.hpp"
#include "util.hpp"

static ApiResult error(int status, const std::string& msg) {
    return {status, errorJson(msg)};
}

// Get the named fields out of the request. Fills `values` in the same order.
// Returns an error result if one is missing or empty, otherwise status 0.
static ApiResult needFields(const Fields& f, const std::vector<std::string>& names,
                            std::vector<std::string>& values) {
    for (const auto& name : names) {
        auto it = f.find(name);
        std::string v = (it == f.end()) ? "" : trim(it->second);
        if (v.empty()) return error(400, "Missing field: " + name);
        values.push_back(v);
    }
    return {0, ""};
}

// Run an action. A broken hostel rule becomes a 400 with the reason,
// anything unexpected becomes a 500 without leaking details.
template <typename Action>
static ApiResult run(Action action) {
    try {
        return action();
    } catch (const AllotmentError& e) {
        return error(400, e.what());
    } catch (const std::exception& e) {
        std::fprintf(stderr, "Internal error: %s\n", e.what());
        return error(500, "Something went wrong on the server");
    }
}

ApiResult listRooms(HostelService& svc) {
    return run([&] { return ApiResult{200, toJsonArray(svc.rooms())}; });
}

ApiResult listStudents(HostelService& svc) {
    return run([&] { return ApiResult{200, toJsonArray(svc.students())}; });
}

ApiResult listAllotments(HostelService& svc) {
    return run([&] { return ApiResult{200, toJsonArray(svc.allotments())}; });
}

ApiResult addStudent(HostelService& svc, const Fields& f) {
    std::vector<std::string> v;
    ApiResult bad = needFields(f, {"rollNo", "name", "gender"}, v);
    if (bad.status) return bad;
    return run([&] {
        svc.addStudent(v[0], v[1], v[2]);
        return ApiResult{201, messageJson("Student added")};
    });
}

ApiResult allot(HostelService& svc, const Fields& f) {
    std::vector<std::string> v;
    ApiResult bad = needFields(f, {"rollNo", "hostel", "roomNo"}, v);
    if (bad.status) return bad;
    return run([&] {
        svc.allot(v[0], v[1], v[2]);
        return ApiResult{201, messageJson("Room allotted")};
    });
}

ApiResult vacate(HostelService& svc, const Fields& f) {
    std::vector<std::string> v;
    ApiResult bad = needFields(f, {"rollNo"}, v);
    if (bad.status) return bad;
    return run([&] {
        svc.vacate(v[0]);
        return ApiResult{200, messageJson("Room vacated")};
    });
}

ApiResult addRoom(HostelService& svc, const Fields& f) {
    std::vector<std::string> v;
    ApiResult bad = needFields(f, {"hostel", "roomNo", "capacity"}, v);
    if (bad.status) return bad;

    // the description may be left out
    auto it = f.find("description");
    std::string description = (it == f.end()) ? "" : it->second;

    return run([&] {
        svc.addRoom(v[0], v[1], v[2], description);
        return ApiResult{201, messageJson("Room added")};
    });
}

static std::string countText(int n, const std::string& what) {
    return std::to_string(n) + (n == 1 ? " student " : " students ") + what;
}

ApiResult allotBatch(HostelService& svc, const Fields& f) {
    std::vector<std::string> v;
    ApiResult bad = needFields(f, {"hostel", "roomNo", "rollNos"}, v);
    if (bad.status) return bad;
    return run([&] {
        int n = svc.allotMany(splitList(v[2]), v[0], v[1]);
        return ApiResult{201, messageJson(countText(n, "allotted to ") + v[0] + " " + v[1])};
    });
}

ApiResult vacateBatch(HostelService& svc, const Fields& f) {
    std::vector<std::string> v;
    ApiResult bad = needFields(f, {"rollNos"}, v);
    if (bad.status) return bad;
    return run([&] {
        int n = svc.vacateMany(splitList(v[0]));
        return ApiResult{200, messageJson(countText(n, "vacated"))};
    });
}

ApiResult vacateRoom(HostelService& svc, const Fields& f) {
    std::vector<std::string> v;
    ApiResult bad = needFields(f, {"hostel", "roomNo"}, v);
    if (bad.status) return bad;
    return run([&] {
        int n = svc.vacateRoom(v[0], v[1]);
        return ApiResult{200, messageJson(countText(n, "left ") + v[0] + " " + v[1])};
    });
}

// Cookie for the browser. HttpOnly: JavaScript on the page can't read it.
// SameSite=Strict: the browser won't send it along with requests that
// start on other websites, which blocks cross-site request forgery.
static std::string sessionCookie(const std::string& value, int seconds) {
    return "session=" + value + "; HttpOnly; SameSite=Strict; Path=/; Max-Age=" +
           std::to_string(seconds);
}

ApiResult login(AuthService& auth, const Fields& f) {
    std::vector<std::string> v;
    ApiResult bad = needFields(f, {"username", "password"}, v);
    if (bad.status) return bad;

    return run([&] {
        std::string token = auth.login(v[0], v[1]);
        if (token.empty()) {
            // same message whether the username or the password was wrong
            return error(401, "Wrong username or password");
        }
        return ApiResult{200, "{\"loggedIn\":true,\"username\":" + jsonString(v[0]) + "}",
                         sessionCookie(token, auth.sessionSeconds())};
    });
}

ApiResult logout(AuthService& auth, const std::string& token) {
    auth.logout(token);
    // Max-Age=0 tells the browser to delete the cookie
    return ApiResult{200, messageJson("Logged out"), sessionCookie("", 0)};
}

ApiResult whoAmI(AuthService& auth, const std::string& token) {
    std::string name = auth.usernameOf(token);
    if (name.empty()) return ApiResult{200, "{\"loggedIn\":false}"};
    return ApiResult{200, "{\"loggedIn\":true,\"username\":" + jsonString(name) + "}"};
}

ApiResult unauthorized() {
    return error(401, "Please log in as warden first");
}

ApiResult badJson() {
    return error(400, "Request body must be valid JSON");
}
