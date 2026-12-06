#include <cstdlib>
#include <iostream>
#include <mutex>
#include <string>

#include "ApiHandlers.hpp"
#include "Auth.hpp"
#include "Database.hpp"
#include "HostelService.hpp"
#include "Setup.hpp"
#include "crow_all.h"
#include "util.hpp"

// turn our ApiResult into a Crow response
static crow::response toResponse(const ApiResult& r) {
    crow::response res(r.status);
    res.set_header("Content-Type", "application/json");
    if (!r.setCookie.empty()) res.add_header("Set-Cookie", r.setCookie);
    res.write(r.body);
    return res;
}

// Send one of our page files. The file name is fixed in the route below,
// never taken from the URL, so nobody can ask for ../../something.
static crow::response serveFile(const std::string& dir, const std::string& name,
                                const std::string& type) {
    try {
        crow::response res(200);
        res.set_header("Content-Type", type);
        res.set_header("Cache-Control", "no-cache");
        res.write(readFile(dir + "/" + name));
        return res;
    } catch (const std::exception&) {
        return crow::response(404);
    }
}

// the session token the browser sent in its cookie ("" if none)
static std::string tokenOf(const crow::request& req) {
    return AuthService::tokenFromCookie(req.get_header_value("Cookie"));
}

// Read the JSON body and keep the fields we know about (only string values).
// Returns false if the body is not valid JSON.
static bool parseFields(const std::string& text, Fields& out) {
    auto body = crow::json::load(text);
    if (!body) return false;
    if (body.t() != crow::json::type::Object) return false;

    for (const char* name :
         {"rollNo", "name", "gender", "hostel", "roomNo", "username", "password",
          "capacity", "description", "rollNos"}) {
        std::string key = name;
        if (body.has(name) && body[key].t() == crow::json::type::String) {
            out[key] = std::string(body[key].s());
        }
    }
    return true;
}

// What a warden-only POST route does: wait for our turn, check the login,
// read the JSON body, then run the handler. Every change goes through here,
// so no route can forget the login check.
using Handler = ApiResult (*)(HostelService&, const Fields&);

static crow::response wardenAction(const crow::request& req, std::mutex& mu,
                                   AuthService& auth, HostelService& svc,
                                   Handler handler) {
    std::lock_guard<std::mutex> lock(mu);
    if (!auth.isLoggedIn(tokenOf(req))) return toResponse(unauthorized());
    Fields f;
    if (!parseFields(req.body, f)) return toResponse(badJson());
    return toResponse(handler(svc, f));
}

int main(int argc, char* argv[]) {
    // usage: ./hostel_server [db_file] [schema_file] [port] [static_dir]
    std::string dbPath = argc > 1 ? argv[1] : "hostel.db";
    std::string schemaPath = argc > 2 ? argv[2] : "schema.sql";
    int port = argc > 3 ? std::stoi(argv[3]) : 18080;
    std::string staticDir = argc > 4 ? argv[4] : "static";

    try {
        Database db(dbPath);
        setupDatabase(db, readFile(schemaPath));
        HostelService svc(db);
        AuthService auth(db);

        // Warden account. If HOSTEL_WARDEN_PASSWORD is set it becomes the
        // password (also a way to reset a forgotten one). Without it, the
        // first start makes a random password and shows it once.
        const char* envPassword = std::getenv("HOSTEL_WARDEN_PASSWORD");
        auto generated = auth.ensureWarden(envPassword ? envPassword : "");
        if (generated) {
            std::cout << "\n=== Warden account created ===\n"
                      << "Username: warden\n"
                      << "Password: " << *generated << "\n"
                      << "Save it now, it is not shown again.\n"
                      << "(Forgot it later? Start the server with HOSTEL_WARDEN_PASSWORD set.)\n"
                      << "==============================\n\n";
        }

        // Crow handles requests on several threads but we have one database
        // connection and one list of sessions, so only one request at a time
        // may use them.
        std::mutex mu;

        crow::SimpleApp app;

        // the web page: three fixed files from the static folder
        CROW_ROUTE(app, "/")([&] {
            return serveFile(staticDir, "index.html", "text/html; charset=utf-8");
        });
        CROW_ROUTE(app, "/style.css")([&] {
            return serveFile(staticDir, "style.css", "text/css; charset=utf-8");
        });
        CROW_ROUTE(app, "/app.js")([&] {
            return serveFile(staticDir, "app.js", "text/javascript; charset=utf-8");
        });

        // ----- anyone can read -----
        // GET lists rooms (anyone), POST adds one (warden only)
        CROW_ROUTE(app, "/api/rooms")
            .methods(crow::HTTPMethod::Get, crow::HTTPMethod::Post)(
                [&](const crow::request& req) {
                    if (req.method == crow::HTTPMethod::Post) {
                        return wardenAction(req, mu, auth, svc, addRoom);
                    }
                    std::lock_guard<std::mutex> lock(mu);
                    return toResponse(listRooms(svc));
                });

        CROW_ROUTE(app, "/api/allotments")([&] {
            std::lock_guard<std::mutex> lock(mu);
            return toResponse(listAllotments(svc));
        });

        // ----- login -----
        CROW_ROUTE(app, "/api/me")([&](const crow::request& req) {
            std::lock_guard<std::mutex> lock(mu);
            return toResponse(whoAmI(auth, tokenOf(req)));
        });

        CROW_ROUTE(app, "/api/login")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                Fields f;
                if (!parseFields(req.body, f)) return toResponse(badJson());
                std::lock_guard<std::mutex> lock(mu);
                return toResponse(login(auth, f));
            });

        CROW_ROUTE(app, "/api/logout")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                std::lock_guard<std::mutex> lock(mu);
                return toResponse(logout(auth, tokenOf(req)));
            });

        // ----- only the warden can change things -----
        // GET lists students (anyone), POST adds one (warden only)
        CROW_ROUTE(app, "/api/students")
            .methods(crow::HTTPMethod::Get, crow::HTTPMethod::Post)(
                [&](const crow::request& req) {
                    if (req.method == crow::HTTPMethod::Post) {
                        return wardenAction(req, mu, auth, svc, addStudent);
                    }
                    std::lock_guard<std::mutex> lock(mu);
                    return toResponse(listStudents(svc));
                });

        CROW_ROUTE(app, "/api/allot")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                return wardenAction(req, mu, auth, svc, allot);
            });

        CROW_ROUTE(app, "/api/vacate")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                return wardenAction(req, mu, auth, svc, vacate);
            });

        // batch actions: all students succeed or nobody changes
        CROW_ROUTE(app, "/api/allot-batch")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                return wardenAction(req, mu, auth, svc, allotBatch);
            });

        CROW_ROUTE(app, "/api/vacate-batch")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                return wardenAction(req, mu, auth, svc, vacateBatch);
            });

        CROW_ROUTE(app, "/api/vacate-room")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                return wardenAction(req, mu, auth, svc, vacateRoom);
            });

        app.port(port).multithreaded().run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
