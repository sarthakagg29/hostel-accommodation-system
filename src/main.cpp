#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "Database.hpp"

// read a whole text file into a string
static std::string readFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot read file: " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

int main(int argc, char* argv[]) {
    // usage: ./hostel [db_file] [schema_file]
    std::string dbPath = argc > 1 ? argv[1] : "hostel.db";
    std::string schemaPath = argc > 2 ? argv[2] : "schema.sql";

    try {
        Database db(dbPath);
        db.exec(readFile(schemaPath));

        // quick check that the schema and the wrapper work
        auto rooms = db.query(
            "SELECT h.name AS hostel, r.room_no, r.capacity, "
            "       COUNT(a.id) AS occupied "
            "FROM rooms r "
            "JOIN hostels h ON h.id = r.hostel_id "
            "LEFT JOIN allotments a ON a.room_id = r.id "
            "GROUP BY r.id ORDER BY h.name, r.room_no");

        std::cout << std::left << std::setw(10) << "Hostel" << std::setw(8)
                  << "Room" << std::setw(10) << "Capacity" << "Occupied\n";
        for (const auto& row : rooms) {
            std::cout << std::setw(10) << row.at("hostel") << std::setw(8)
                      << row.at("room_no") << std::setw(10)
                      << row.at("capacity") << row.at("occupied") << "\n";
        }

        auto students = db.query(
            "SELECT roll_no, name, gender FROM students ORDER BY roll_no");

        std::cout << "\n" << std::setw(8) << "Roll" << std::setw(12) << "Name"
                  << "Gender\n";
        for (const auto& row : students) {
            std::cout << std::setw(8) << row.at("roll_no") << std::setw(12)
                      << row.at("name") << row.at("gender") << "\n";
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
