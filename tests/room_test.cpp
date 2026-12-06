// Tests for adding rooms, batch allot / vacate, upgrading an old database
// and two people asking for the last bed at the same time.
// Each test uses a fresh database, so tests don't affect each other.

#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#include "ApiHandlers.hpp"
#include "Database.hpp"
#include "HostelService.hpp"
#include "Setup.hpp"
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

// fresh in-memory database with the sample data from schema.sql
struct Fixture {
    Database db{":memory:"};
    HostelService svc{db};
    Fixture() { setupDatabase(db, readFile(SCHEMA_PATH)); }
};

static Fields room(const std::string& hostel, const std::string& no,
                   const std::string& cap, const std::string& note = "") {
    return {{"hostel", hostel}, {"roomNo", no}, {"capacity", cap}, {"description", note}};
}

// how many beds are taken in a room right now
static int occupied(Fixture& t, const std::string& hostel, const std::string& no) {
    auto r = t.svc.findRoom(hostel, no);
    return r ? r->occupied : -1;
}

static bool hasRoom(Fixture& t, const std::string& roll) {
    for (const auto& a : t.svc.allotments()) {
        if (a.rollNo == roll) return true;
    }
    return false;
}

// ---------- add room ----------

static void test_add_room() {
    std::cout << "add room\n";
    Fixture t;

    ApiResult r = addRoom(t.svc, room("Block A", "103", "4", "Top floor"));
    CHECK(r.status == 201);
    r = listRooms(t.svc);
    CHECK(has(r.body, "\"roomNo\":\"103\""));
    CHECK(has(r.body, "\"description\":\"Top floor\""));
    CHECK(has(r.body, "\"capacity\":4"));

    // the sample rooms come with descriptions
    CHECK(has(r.body, "Ground floor, next to the common room"));

    // description is optional
    r = addRoom(t.svc, {{"hostel", "Block A"}, {"roomNo", "104"}, {"capacity", "2"}});
    CHECK(r.status == 201);
    CHECK(has(listRooms(t.svc).body, "\"roomNo\":\"104\",\"capacity\":2,\"description\":\"\""));

    // spaces around the room number are removed
    r = addRoom(t.svc, room("Block A", "  105  ", "1"));
    CHECK(r.status == 201 && t.svc.findRoom("Block A", "105").has_value());

    // same room number twice in one hostel
    r = addRoom(t.svc, room("Block A", "103", "2"));
    CHECK(r.status == 400 && has(r.body, "already exists"));

    // same room number in the other hostel is fine
    r = addRoom(t.svc, room("Block B", "103", "2"));
    CHECK(r.status == 201);

    // the new room can be used
    r = allot(t.svc, {{"rollNo", "S001"}, {"hostel", "Block A"}, {"roomNo", "103"}});
    CHECK(r.status == 201);
    CHECK(occupied(t, "Block A", "103") == 1);
}

static void test_add_room_bad_input() {
    std::cout << "add room, bad input\n";
    Fixture t;

    ApiResult r = addRoom(t.svc, room("Block Z", "1", "2"));
    CHECK(r.status == 400 && has(r.body, "No hostel named"));

    // capacity must be a whole number from 1 to 20
    for (const char* bad : {"0", "-1", "abc", "21", "3.5", "100", "1e1", " 3x"}) {
        r = addRoom(t.svc, room("Block A", "900", bad));
        CHECK(r.status == 400);
    }
    CHECK(!t.svc.findRoom("Block A", "900").has_value());
    CHECK(addRoom(t.svc, room("Block A", "901", "20")).status == 201);
    CHECK(addRoom(t.svc, room("Block A", "902", "1")).status == 201);

    // missing fields
    r = addRoom(t.svc, {{"hostel", "Block A"}, {"capacity", "2"}});
    CHECK(r.status == 400 && has(r.body, "Missing field: roomNo"));
    r = addRoom(t.svc, {{"hostel", "Block A"}, {"roomNo", "5"}});
    CHECK(r.status == 400 && has(r.body, "Missing field: capacity"));
    r = addRoom(t.svc, {{"roomNo", "5"}, {"capacity", "2"}});
    CHECK(r.status == 400 && has(r.body, "Missing field: hostel"));

    // length limits: room number 10, description 200
    r = addRoom(t.svc, room("Block A", "12345678901", "2"));
    CHECK(r.status == 400 && has(r.body, "at most 10"));
    r = addRoom(t.svc, room("Block A", "903", "2", std::string(201, 'x')));
    CHECK(r.status == 400 && has(r.body, "at most 200"));
    r = addRoom(t.svc, room("Block A", "904", "2", std::string(200, 'x')));
    CHECK(r.status == 201);

    // line breaks are not allowed
    r = addRoom(t.svc, room("Block A", "905", "2", "line one\nline two"));
    CHECK(r.status == 400 && has(r.body, "line breaks"));
}

static void test_add_room_safe_text() {
    std::cout << "add room, tricky text\n";
    Fixture t;

    // quotes and HTML are stored as plain text and escaped in the JSON
    ApiResult r = addRoom(t.svc, room("Block A", "110", "2", "<b>\"quiet\"</b> \\ room"));
    CHECK(r.status == 201);
    r = listRooms(t.svc);
    CHECK(has(r.body, "<b>\\\"quiet\\\"</b> \\\\ room"));

    // SQL in a field is just text
    r = addRoom(t.svc, room("Block A' OR '1'='1", "111", "2"));
    CHECK(r.status == 400 && has(r.body, "No hostel named"));
    r = addRoom(t.svc, room("Block A", "x'); DROP TABLE rooms;--", "2"));
    CHECK(r.status == 400);  // longer than 10 characters
    r = addRoom(t.svc, room("Block A", "a');--", "2"));
    CHECK(r.status == 201);
    CHECK(listRooms(t.svc).status == 200);  // table still there
}

// ---------- batch allot ----------

static void test_allot_batch() {
    std::cout << "batch allot\n";
    Fixture t;

    ApiResult r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "102"},
                                     {"rollNos", "S001, S002,"}});  // spaces, trailing comma
    CHECK(r.status == 201);
    CHECK(has(r.body, "2 students allotted to Block A 102"));
    CHECK(occupied(t, "Block A", "102") == 2);

    r = allotBatch(t.svc, {{"hostel", "Block B"}, {"roomNo", "201"}, {"rollNos", "S003"}});
    CHECK(r.status == 201 && has(r.body, "1 student allotted"));
}

static void test_allot_batch_all_or_nothing() {
    std::cout << "batch allot, all or nothing\n";
    Fixture t;

    // 3 boys, room 101 has only 2 beds: the third one fails, the first two are undone
    ApiResult r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"},
                                     {"rollNos", "S001,S002,S005"}});
    CHECK(r.status == 400);
    CHECK(has(r.body, "Nothing was changed"));
    CHECK(has(r.body, "S005"));
    CHECK(has(r.body, "is full"));
    CHECK(occupied(t, "Block A", "101") == 0);
    CHECK(!hasRoom(t, "S001") && !hasRoom(t, "S002"));

    // a boy in the list for the girls' hostel
    r = allotBatch(t.svc, {{"hostel", "Block B"}, {"roomNo", "201"},
                           {"rollNos", "S003,S004,S001"}});
    CHECK(r.status == 400 && has(r.body, "S001") && has(r.body, "girls hostel"));
    CHECK(occupied(t, "Block B", "201") == 0);

    // someone already has a room
    allot(t.svc, {{"rollNo", "S001"}, {"hostel", "Block A"}, {"roomNo", "102"}});
    r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"},
                           {"rollNos", "S002,S001"}});
    CHECK(r.status == 400 && has(r.body, "already has room"));
    CHECK(!hasRoom(t, "S002"));
    CHECK(hasRoom(t, "S001"));  // their old room is untouched

    // unknown student and unknown room
    r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"}, {"rollNos", "S002,S999"}});
    CHECK(r.status == 400 && has(r.body, "No student"));
    CHECK(!hasRoom(t, "S002"));
    r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "999"}, {"rollNos", "S002"}});
    CHECK(r.status == 400 && has(r.body, "No room"));
}

static void test_batch_list_rules() {
    std::cout << "batch list rules\n";
    Fixture t;

    ApiResult r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"},
                                     {"rollNos", "S001,S001"}});
    CHECK(r.status == 400 && has(r.body, "listed twice"));
    CHECK(!hasRoom(t, "S001"));

    r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"}, {"rollNos", " , ,"}});
    CHECK(r.status == 400 && has(r.body, "at least one"));

    r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"}});
    CHECK(r.status == 400 && has(r.body, "Missing field: rollNos"));

    std::string many;
    for (int i = 0; i < 51; ++i) many += "R" + std::to_string(i) + ",";
    r = allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"}, {"rollNos", many}});
    CHECK(r.status == 400 && has(r.body, "At most 50"));

    r = vacateBatch(t.svc, {{"rollNos", "S001,S001"}});
    CHECK(r.status == 400 && has(r.body, "listed twice"));

    // splitList on its own
    auto parts = splitList(" a, b ,,c,");
    CHECK(parts.size() == 3 && parts[0] == "a" && parts[1] == "b" && parts[2] == "c");
    CHECK(splitList("").empty());
}

// ---------- batch vacate ----------

static void test_vacate_batch() {
    std::cout << "batch vacate\n";
    Fixture t;
    allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"}, {"rollNos", "S001,S002"}});

    ApiResult r = vacateBatch(t.svc, {{"rollNos", "S001,S002"}});
    CHECK(r.status == 200 && has(r.body, "2 students vacated"));
    CHECK(occupied(t, "Block A", "101") == 0);

    // S002 has no room, so S001 must keep theirs
    allot(t.svc, {{"rollNo", "S001"}, {"hostel", "Block A"}, {"roomNo", "101"}});
    r = vacateBatch(t.svc, {{"rollNos", "S001,S002"}});
    CHECK(r.status == 400 && has(r.body, "Nothing was changed") && has(r.body, "S002"));
    CHECK(hasRoom(t, "S001"));

    r = vacateBatch(t.svc, {{"rollNos", "S001,S999"}});
    CHECK(r.status == 400 && has(r.body, "No student"));
    CHECK(hasRoom(t, "S001"));
}

static void test_vacate_room() {
    std::cout << "vacate a whole room\n";
    Fixture t;
    allotBatch(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"}, {"rollNos", "S001,S002"}});
    allot(t.svc, {{"rollNo", "S005"}, {"hostel", "Block A"}, {"roomNo", "102"}});

    ApiResult r = vacateRoom(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"}});
    CHECK(r.status == 200 && has(r.body, "2 students left Block A 101"));
    CHECK(occupied(t, "Block A", "101") == 0);
    CHECK(hasRoom(t, "S005"));  // other rooms are not touched

    r = vacateRoom(t.svc, {{"hostel", "Block A"}, {"roomNo", "101"}});
    CHECK(r.status == 400 && has(r.body, "Nobody lives"));
    r = vacateRoom(t.svc, {{"hostel", "Block A"}, {"roomNo", "999"}});
    CHECK(r.status == 400 && has(r.body, "No room"));
    r = vacateRoom(t.svc, {{"hostel", "Block A"}});
    CHECK(r.status == 400 && has(r.body, "Missing field"));
}

// ---------- old database file ----------

static void test_upgrade_old_database() {
    std::cout << "upgrade an old database\n";
    Database db(":memory:");

    // the tables as they were before rooms had a description
    db.exec(
        "CREATE TABLE hostels (id INTEGER PRIMARY KEY AUTOINCREMENT, name TEXT NOT NULL UNIQUE,"
        " kind TEXT NOT NULL CHECK (kind IN ('boys','girls')));"
        "CREATE TABLE rooms (id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " hostel_id INTEGER NOT NULL REFERENCES hostels(id), room_no TEXT NOT NULL,"
        " capacity INTEGER NOT NULL CHECK (capacity > 0), UNIQUE (hostel_id, room_no));"
        "CREATE TABLE students (id INTEGER PRIMARY KEY AUTOINCREMENT, roll_no TEXT NOT NULL UNIQUE,"
        " name TEXT NOT NULL, gender TEXT NOT NULL CHECK (gender IN ('M','F')));"
        "CREATE TABLE allotments (id INTEGER PRIMARY KEY AUTOINCREMENT,"
        " student_id INTEGER NOT NULL UNIQUE REFERENCES students(id),"
        " room_id INTEGER NOT NULL REFERENCES rooms(id),"
        " allotted_on TEXT NOT NULL DEFAULT (date('now')));"
        "INSERT INTO hostels (name, kind) VALUES ('Block A', 'boys');"
        "INSERT INTO rooms (hostel_id, room_no, capacity) VALUES (1, '101', 2);"
        "INSERT INTO rooms (hostel_id, room_no, capacity) VALUES (1, '777', 5);"
        "INSERT INTO students (roll_no, name, gender) VALUES ('S001', 'Vishnu', 'M');"
        "INSERT INTO allotments (student_id, room_id) VALUES (1, 1);");

    setupDatabase(db, readFile(SCHEMA_PATH));
    HostelService svc(db);

    // data survived
    CHECK(svc.findRoom("Block A", "101").has_value());
    CHECK(svc.findRoom("Block A", "101")->occupied == 1);
    CHECK(svc.findRoom("Block A", "777")->capacity == 5);
    CHECK(svc.allotments().size() == 1);

    // sample room got its description, the user's own room has none
    CHECK(svc.findRoom("Block A", "101")->description == "Ground floor, next to the common room");
    CHECK(svc.findRoom("Block A", "777")->description.empty());

    // the new feature works on the old file
    svc.addRoom("Block A", "800", "3", "Added after the upgrade");
    CHECK(svc.findRoom("Block A", "800")->description == "Added after the upgrade");

    // running setup again changes nothing and does not fail
    setupDatabase(db, readFile(SCHEMA_PATH));
    CHECK(svc.rooms().size() == 6);  // 101, 777, 800 and the sample rooms 102, 201, 202
}

// ---------- two people, last bed ----------

static void test_last_bed_race() {
    std::cout << "last bed race (6 connections at once)\n";

    // a real file, because every connection needs to see the same data
    std::string path = "/tmp/hostel_race_" + std::to_string(getpid()) + ".db";
    std::remove(path.c_str());

    {
        Database db(path);
        setupDatabase(db, readFile(SCHEMA_PATH));
    }

    // 6 boys, room 101 has 2 beds
    const std::vector<std::string> boys = {"S001", "S002", "S005", "S006", "S007", "S008"};
    std::atomic<bool> go{false};
    std::atomic<int> won{0}, full{0}, other{0};

    std::vector<std::thread> threads;
    for (const auto& roll : boys) {
        threads.emplace_back([&, roll] {
            try {
                Database db(path);  // each thread has its own connection
                HostelService svc(db);
                while (!go) std::this_thread::yield();
                try {
                    svc.allot(roll, "Block A", "101");
                    ++won;
                } catch (const AllotmentError&) {
                    ++full;
                }
            } catch (const std::exception&) {
                ++other;  // for example "database is locked"
            }
        });
    }
    go = true;
    for (auto& th : threads) th.join();

    Database db(path);
    HostelService svc(db);
    CHECK(won == 2);
    CHECK(full == 4);
    CHECK(other == 0);
    CHECK(svc.findRoom("Block A", "101")->occupied == 2);

    std::remove(path.c_str());
}

int main() {
    test_add_room();
    test_add_room_bad_input();
    test_add_room_safe_text();
    test_allot_batch();
    test_allot_batch_all_or_nothing();
    test_batch_list_rules();
    test_vacate_batch();
    test_vacate_room();
    test_upgrade_old_database();
    test_last_bed_race();

    if (failures) {
        std::cout << "\n" << failures << " check(s) FAILED\n";
        return 1;
    }
    std::cout << "\nAll tests passed\n";
    return 0;
}
