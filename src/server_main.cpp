#include <iostream>
#include <mutex>
#include <string>

#include "ApiHandlers.hpp"
#include "Database.hpp"
#include "HostelService.hpp"
#include "crow_all.h"
#include "util.hpp"

// turn our ApiResult into a Crow response
static crow::response toResponse(const ApiResult& r) {
    crow::response res(r.status);
    res.set_header("Content-Type", "application/json");
    res.write(r.body);
    return res;
}

// Read the JSON body and keep the fields we know about (only string values).
// Returns false if the body is not valid JSON.
static bool parseFields(const std::string& text, Fields& out) {
    auto body = crow::json::load(text);
    if (!body) return false;
    if (body.t() != crow::json::type::Object) return false;

    for (const char* name : {"rollNo", "name", "gender", "hostel", "roomNo"}) {
        std::string key = name;
        if (body.has(name) && body[key].t() == crow::json::type::String) {
            out[key] = std::string(body[key].s());
        }
    }
    return true;
}

int main(int argc, char* argv[]) {
    // usage: ./hostel_server [db_file] [schema_file] [port]
    std::string dbPath = argc > 1 ? argv[1] : "hostel.db";
    std::string schemaPath = argc > 2 ? argv[2] : "schema.sql";
    int port = argc > 3 ? std::stoi(argv[3]) : 18080;

    try {
        Database db(dbPath);
        db.exec(readFile(schemaPath));
        HostelService svc(db);

        // Crow handles requests on several threads but we have one database
        // connection, so only one request may use it at a time.
        std::mutex mu;

        crow::SimpleApp app;

        CROW_ROUTE(app, "/")([] { return "Hostel API is running. Try /api/rooms"; });

        CROW_ROUTE(app, "/api/rooms")([&] {
            std::lock_guard<std::mutex> lock(mu);
            return toResponse(listRooms(svc));
        });

        CROW_ROUTE(app, "/api/allotments")([&] {
            std::lock_guard<std::mutex> lock(mu);
            return toResponse(listAllotments(svc));
        });

        // one route for both GET (list) and POST (add), we check which one it is
        CROW_ROUTE(app, "/api/students")
            .methods(crow::HTTPMethod::Get, crow::HTTPMethod::Post)(
                [&](const crow::request& req) {
                    if (req.method == crow::HTTPMethod::Post) {
                        Fields f;
                        if (!parseFields(req.body, f)) return toResponse(badJson());
                        std::lock_guard<std::mutex> lock(mu);
                        return toResponse(addStudent(svc, f));
                    }
                    std::lock_guard<std::mutex> lock(mu);
                    return toResponse(listStudents(svc));
                });

        CROW_ROUTE(app, "/api/allot")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                Fields f;
                if (!parseFields(req.body, f)) return toResponse(badJson());
                std::lock_guard<std::mutex> lock(mu);
                return toResponse(allot(svc, f));
            });

        CROW_ROUTE(app, "/api/vacate")
            .methods(crow::HTTPMethod::Post)([&](const crow::request& req) {
                Fields f;
                if (!parseFields(req.body, f)) return toResponse(badJson());
                std::lock_guard<std::mutex> lock(mu);
                return toResponse(vacate(svc, f));
            });

        app.port(port).multithreaded().run();
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
