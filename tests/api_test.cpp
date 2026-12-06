// Tests for the API logic (no web server needed).
// Each test uses a fresh in-memory database, so tests don't affect each other.

#include <iostream>
#include <string>

#include "ApiHandlers.hpp"
#include "Database.hpp"
#include "HostelService.hpp"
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

// fresh database with the sample data from schema.sql
struct Fixture {
    Database db{":memory:"};
    HostelService svc{db};
    Fixture() { db.exec(readFile(SCHEMA_PATH)); }
};

static void test_list_rooms() {
    std::cout << "list rooms\n";
    Fixture t;
    ApiResult r = listRooms(t.svc);
    CHECK(r.status == 200);
    CHECK(r.body.front() == '[' && r.body.back() == ']');
    CHECK(has(r.body, "\"hostel\":\"Block A\""));
    CHECK(has(r.body, "\"capacity\":2"));
    CHECK(has(r.body, "\"occupied\":0"));
}

static void test_allot_and_rules() {
    std::cout << "allot and rules\n";
    Fixture t;
    ApiResult r = allot(t.svc, {{"rollNo", "S001"}, {"hostel", "Block A"}, {"roomNo", "101"}});
    CHECK(r.status == 201);

    // same student again
    r = allot(t.svc, {{"rollNo", "S001"}, {"hostel", "Block A"}, {"roomNo", "102"}});
    CHECK(r.status == 400);
    CHECK(has(r.body, "already has room"));

    // girl into boys' hostel
    r = allot(t.svc, {{"rollNo", "S003"}, {"hostel", "Block A"}, {"roomNo", "101"}});
    CHECK(r.status == 400);
    CHECK(has(r.body, "boys hostel"));

    // fill the room (capacity 2), then a third boy
    r = allot(t.svc, {{"rollNo", "S002"}, {"hostel", "Block A"}, {"roomNo", "101"}});
    CHECK(r.status == 201);
    r = allot(t.svc, {{"rollNo", "S005"}, {"hostel", "Block A"}, {"roomNo", "101"}});
    CHECK(r.status == 400);
    CHECK(has(r.body, "is full"));

    // unknown student and unknown room
    r = allot(t.svc, {{"rollNo", "S999"}, {"hostel", "Block A"}, {"roomNo", "102"}});
    CHECK(r.status == 400 && has(r.body, "No student"));
    r = allot(t.svc, {{"rollNo", "S005"}, {"hostel", "Block A"}, {"roomNo", "999"}});
    CHECK(r.status == 400 && has(r.body, "No room"));

    // the list now shows the room as full
    r = listRooms(t.svc);
    CHECK(has(r.body, "\"occupied\":2"));
    CHECK(has(r.body, "\"full\":true"));
    r = listAllotments(t.svc);
    CHECK(r.status == 200 && has(r.body, "\"name\":\"Vishnu\""));
}

static void test_missing_fields() {
    std::cout << "missing fields\n";
    Fixture t;
    ApiResult r = allot(t.svc, {{"rollNo", "S001"}, {"hostel", "Block A"}});
    CHECK(r.status == 400);
    CHECK(has(r.body, "Missing field: roomNo"));

    // spaces only counts as empty
    r = vacate(t.svc, {{"rollNo", "   "}});
    CHECK(r.status == 400 && has(r.body, "Missing field"));

    r = badJson();
    CHECK(r.status == 400 && has(r.body, "valid JSON"));
}

static void test_vacate() {
    std::cout << "vacate\n";
    Fixture t;
    allot(t.svc, {{"rollNo", "S001"}, {"hostel", "Block A"}, {"roomNo", "101"}});
    ApiResult r = vacate(t.svc, {{"rollNo", "S001"}});
    CHECK(r.status == 200);
    r = vacate(t.svc, {{"rollNo", "S001"}});
    CHECK(r.status == 400 && has(r.body, "has no room"));
}

static void test_add_student() {
    std::cout << "add student\n";
    Fixture t;
    ApiResult r = addStudent(t.svc, {{"rollNo", "S100"}, {"name", "Meera"}, {"gender", "F"}});
    CHECK(r.status == 201);

    r = addStudent(t.svc, {{"rollNo", "S100"}, {"name", "Other"}, {"gender", "F"}});
    CHECK(r.status == 400 && has(r.body, "already exists"));

    r = addStudent(t.svc, {{"rollNo", "S101"}, {"name", "Kim"}, {"gender", "X"}});
    CHECK(r.status == 400 && has(r.body, "M or F"));

    // the new student can get a room in the girls' hostel
    r = allot(t.svc, {{"rollNo", "S100"}, {"hostel", "Block B"}, {"roomNo", "201"}});
    CHECK(r.status == 201);
}

static void test_json_escaping() {
    std::cout << "json escaping\n";
    Fixture t;
    // quote, backslash and a real newline inside the name
    addStudent(t.svc, {{"rollNo", "S200"}, {"name", "Qu\"o\\te\nX"}, {"gender", "M"}});
    ApiResult r = listStudents(t.svc);
    CHECK(has(r.body, "Qu\\\"o\\\\te\\nX"));
}

static void test_sql_injection() {
    std::cout << "sql injection\n";
    Fixture t;
    ApiResult r = allot(t.svc,
                        {{"rollNo", "S001' OR '1'='1"}, {"hostel", "Block A"}, {"roomNo", "101"}});
    CHECK(r.status == 400 && has(r.body, "No student"));

    r = addStudent(t.svc, {{"rollNo", "x'); DROP TABLE students;--"}, {"name", "Bob"}, {"gender", "M"}});
    CHECK(r.status == 201);          // stored as plain text
    r = listStudents(t.svc);
    CHECK(r.status == 200 && has(r.body, "\"name\":\"Vishnu\""));  // table still there
}

int main() {
    test_list_rooms();
    test_allot_and_rules();
    test_missing_fields();
    test_vacate();
    test_add_student();
    test_json_escaping();
    test_sql_injection();

    if (failures) {
        std::cout << "\n" << failures << " check(s) FAILED\n";
        return 1;
    }
    std::cout << "\nAll tests passed\n";
    return 0;
}
