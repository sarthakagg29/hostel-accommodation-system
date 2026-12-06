#include "HostelService.hpp"

#include <set>

#include "Transaction.hpp"
#include "util.hpp"

static Room toRoom(const Row& r) {
    return Room{std::stoi(r.at("id")),   r.at("hostel"),
                r.at("kind"),            r.at("room_no"),
                std::stoi(r.at("capacity")), std::stoi(r.at("occupied")),
                r.at("description")};
}

// same SELECT for all rooms, optionally filtered by the caller
static const char* kRoomSelect =
    "SELECT r.id, h.name AS hostel, h.kind, r.room_no, r.capacity, r.description, "
    "       (SELECT COUNT(*) FROM allotments a WHERE a.room_id = r.id) AS occupied "
    "FROM rooms r JOIN hostels h ON h.id = r.hostel_id ";

std::vector<Room> HostelService::rooms() {
    std::vector<Room> out;
    for (const auto& r : db_.query(std::string(kRoomSelect) +
                                   "ORDER BY h.name, r.room_no")) {
        out.push_back(toRoom(r));
    }
    return out;
}

std::vector<Student> HostelService::students() {
    std::vector<Student> out;
    for (const auto& r :
         db_.query("SELECT id, roll_no, name, gender FROM students ORDER BY roll_no")) {
        out.push_back(Student{std::stoi(r.at("id")), r.at("roll_no"), r.at("name"),
                              r.at("gender")[0]});
    }
    return out;
}

std::vector<Allotment> HostelService::allotments() {
    std::vector<Allotment> out;
    for (const auto& r : db_.query(
             "SELECT s.roll_no, s.name, h.name AS hostel, r.room_no, a.allotted_on "
             "FROM allotments a "
             "JOIN students s ON s.id = a.student_id "
             "JOIN rooms r ON r.id = a.room_id "
             "JOIN hostels h ON h.id = r.hostel_id "
             "ORDER BY h.name, r.room_no, s.roll_no")) {
        out.push_back(Allotment{r.at("roll_no"), r.at("name"), r.at("hostel"),
                                r.at("room_no"), r.at("allotted_on")});
    }
    return out;
}

std::optional<Student> HostelService::findStudent(const std::string& rollNo) {
    auto rows = db_.query(
        "SELECT id, roll_no, name, gender FROM students WHERE roll_no = ?", {rollNo});
    if (rows.empty()) return std::nullopt;
    const Row& r = rows[0];
    return Student{std::stoi(r.at("id")), r.at("roll_no"), r.at("name"),
                   r.at("gender")[0]};
}

std::optional<Room> HostelService::findRoom(const std::string& hostel,
                                            const std::string& roomNo) {
    auto rows = db_.query(
        std::string(kRoomSelect) + "WHERE h.name = ? AND r.room_no = ?",
        {hostel, roomNo});
    if (rows.empty()) return std::nullopt;
    return toRoom(rows[0]);
}

void HostelService::addStudent(const std::string& rollNo, const std::string& name,
                               const std::string& gender) {
    if (rollNo.empty() || name.empty()) {
        throw AllotmentError("Roll number and name are required");
    }
    if (gender != "M" && gender != "F") {
        throw AllotmentError("Gender must be M or F");
    }

    Transaction tx(db_);
    if (findStudent(rollNo)) {
        throw AllotmentError("Roll number " + rollNo + " already exists");
    }
    db_.query("INSERT INTO students (roll_no, name, gender) VALUES (?, ?, ?)",
              {rollNo, name, gender});
    tx.commit();
}

void HostelService::allot(const std::string& rollNo, const std::string& hostel,
                          const std::string& roomNo) {
    // take the lock first, then check, then insert.
    // This is what stops two people getting the last bed.
    Transaction tx(db_);
    allotInTransaction(rollNo, hostel, roomNo);
    tx.commit();
}

void HostelService::allotInTransaction(const std::string& rollNo,
                                       const std::string& hostel,
                                       const std::string& roomNo) {
    auto student = findStudent(rollNo);
    if (!student) throw AllotmentError("No student with roll number " + rollNo);

    auto current = db_.query(
        "SELECT h.name AS hostel, r.room_no FROM allotments a "
        "JOIN rooms r ON r.id = a.room_id JOIN hostels h ON h.id = r.hostel_id "
        "WHERE a.student_id = ?",
        {std::to_string(student->id)});
    if (!current.empty()) {
        throw AllotmentError(student->name + " already has room " +
                             current[0].at("hostel") + " " + current[0].at("room_no"));
    }

    auto room = findRoom(hostel, roomNo);
    if (!room) throw AllotmentError("No room " + roomNo + " in " + hostel);

    if (!room->accepts(student->gender)) {
        throw AllotmentError(hostel + " is a " + room->kind + " hostel, " +
                             student->name + " cannot stay there");
    }
    if (room->isFull()) {
        throw AllotmentError("Room " + roomNo + " in " + hostel + " is full");
    }

    db_.query("INSERT INTO allotments (student_id, room_id) VALUES (?, ?)",
              {std::to_string(student->id), std::to_string(room->id)});
}

void HostelService::vacate(const std::string& rollNo) {
    Transaction tx(db_);
    vacateInTransaction(rollNo);
    tx.commit();
}

void HostelService::vacateInTransaction(const std::string& rollNo) {
    auto student = findStudent(rollNo);
    if (!student) throw AllotmentError("No student with roll number " + rollNo);

    auto current = db_.query("SELECT id FROM allotments WHERE student_id = ?",
                             {std::to_string(student->id)});
    if (current.empty()) throw AllotmentError(student->name + " has no room");

    db_.query("DELETE FROM allotments WHERE student_id = ?",
              {std::to_string(student->id)});
}

// ---------- adding rooms ----------

static bool hasControlChar(const std::string& s) {
    for (unsigned char c : s) {
        if (c < 0x20 || c == 0x7f) return true;
    }
    return false;
}

void HostelService::addRoom(const std::string& hostel, const std::string& roomNo,
                            const std::string& capacity, const std::string& description) {
    const std::string room = trim(roomNo);
    const std::string note = trim(description);

    if (hostel.empty() || room.empty()) {
        throw AllotmentError("Hostel and room number are required");
    }
    if (room.size() > 10) {
        throw AllotmentError("Room number can be at most 10 characters");
    }
    if (note.size() > 200) {
        throw AllotmentError("Description can be at most 200 characters");
    }
    if (hasControlChar(room) || hasControlChar(note)) {
        throw AllotmentError("Room number and description cannot contain line breaks");
    }

    // digits only, one or two of them, value 1 to 20
    bool digits = !capacity.empty() && capacity.size() <= 2 &&
                  capacity.find_first_not_of("0123456789") == std::string::npos;
    int beds = digits ? std::stoi(capacity) : 0;
    if (beds < 1 || beds > 20) {
        throw AllotmentError("Capacity must be a whole number from 1 to 20");
    }

    Transaction tx(db_);
    auto hostels = db_.query("SELECT id FROM hostels WHERE name = ?", {hostel});
    if (hostels.empty()) throw AllotmentError("No hostel named " + hostel);

    if (findRoom(hostel, room)) {
        throw AllotmentError("Room " + room + " already exists in " + hostel);
    }
    db_.query(
        "INSERT INTO rooms (hostel_id, room_no, capacity, description) VALUES (?, ?, ?, ?)",
        {hostels[0].at("id"), room, std::to_string(beds), note});
    tx.commit();
}

// ---------- batch actions ----------

// the list must have 1 to kMaxBatch roll numbers, none repeated
static void checkBatchList(const std::vector<std::string>& rollNos) {
    if (rollNos.empty()) throw AllotmentError("Choose at least one student");
    if (rollNos.size() > HostelService::kMaxBatch) {
        throw AllotmentError("At most " + std::to_string(HostelService::kMaxBatch) +
                             " students at a time");
    }
    std::set<std::string> seen;
    for (const auto& roll : rollNos) {
        if (!seen.insert(roll).second) {
            throw AllotmentError("Roll number " + roll + " is listed twice");
        }
    }
}

int HostelService::allotMany(const std::vector<std::string>& rollNos,
                             const std::string& hostel, const std::string& roomNo) {
    checkBatchList(rollNos);

    // one transaction for the whole batch. If any student fails we throw,
    // the destructor rolls back, and the students before them are undone too.
    Transaction tx(db_);
    for (const auto& roll : rollNos) {
        try {
            allotInTransaction(roll, hostel, roomNo);
        } catch (const AllotmentError& e) {
            throw AllotmentError("Nothing was changed. " + roll + ": " + e.what());
        }
    }
    tx.commit();
    return static_cast<int>(rollNos.size());
}

int HostelService::vacateMany(const std::vector<std::string>& rollNos) {
    checkBatchList(rollNos);

    Transaction tx(db_);
    for (const auto& roll : rollNos) {
        try {
            vacateInTransaction(roll);
        } catch (const AllotmentError& e) {
            throw AllotmentError("Nothing was changed. " + roll + ": " + e.what());
        }
    }
    tx.commit();
    return static_cast<int>(rollNos.size());
}

int HostelService::vacateRoom(const std::string& hostel, const std::string& roomNo) {
    Transaction tx(db_);
    auto room = findRoom(hostel, roomNo);
    if (!room) throw AllotmentError("No room " + roomNo + " in " + hostel);
    if (room->occupied == 0) {
        throw AllotmentError("Nobody lives in room " + roomNo + " of " + hostel);
    }
    db_.query("DELETE FROM allotments WHERE room_id = ?", {std::to_string(room->id)});
    tx.commit();
    return room->occupied;
}
