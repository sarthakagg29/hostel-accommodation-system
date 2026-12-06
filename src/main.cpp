#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>

#include "Database.hpp"
#include "HostelService.hpp"

// read a whole text file into a string
static std::string readFile(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot read file: " + path);
    std::stringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

// remove spaces at both ends of what the user typed
static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static std::string ask(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return trim(line);
}

static void showRooms(HostelService& svc) {
    std::cout << "\n" << std::left << std::setw(10) << "Hostel" << std::setw(8)
              << "Room" << std::setw(8) << "For" << std::setw(10) << "Capacity"
              << "Occupied\n";
    for (const auto& r : svc.rooms()) {
        std::cout << std::setw(10) << r.hostel << std::setw(8) << r.roomNo
                  << std::setw(8) << r.kind << std::setw(10) << r.capacity
                  << r.occupied << (r.isFull() ? "  (FULL)" : "") << "\n";
    }
}

static void showStudents(HostelService& svc) {
    std::cout << "\n" << std::left << std::setw(8) << "Roll" << std::setw(12)
              << "Name" << "Gender\n";
    for (const auto& s : svc.students()) {
        std::cout << std::setw(8) << s.rollNo << std::setw(12) << s.name
                  << s.gender << "\n";
    }
}

static void showAllotments(HostelService& svc) {
    auto list = svc.allotments();
    if (list.empty()) {
        std::cout << "\nNo rooms allotted yet.\n";
        return;
    }
    std::cout << "\n" << std::left << std::setw(8) << "Roll" << std::setw(12)
              << "Name" << std::setw(10) << "Hostel" << std::setw(8) << "Room"
              << "Since\n";
    for (const auto& a : list) {
        std::cout << std::setw(8) << a.rollNo << std::setw(12) << a.name
                  << std::setw(10) << a.hostel << std::setw(8) << a.roomNo
                  << a.date << "\n";
    }
}

static void menu(HostelService& svc) {
    while (true) {
        std::cout << "\n===== Hostel Management =====\n"
                  << "1. Show rooms\n"
                  << "2. Show students\n"
                  << "3. Show who lives where\n"
                  << "4. Allot a room\n"
                  << "5. Vacate a room\n"
                  << "0. Exit\n";
        std::string choice = ask("Choice: ");
        if (!std::cin) return;  // input ended (Ctrl+D)

        try {
            if (choice == "1") {
                showRooms(svc);
            } else if (choice == "2") {
                showStudents(svc);
            } else if (choice == "3") {
                showAllotments(svc);
            } else if (choice == "4") {
                std::string roll = ask("Roll number: ");
                std::string hostel = ask("Hostel name: ");
                std::string room = ask("Room number: ");
                svc.allot(roll, hostel, room);
                std::cout << "Done. Room allotted.\n";
            } else if (choice == "5") {
                std::string roll = ask("Roll number: ");
                svc.vacate(roll);
                std::cout << "Done. Room vacated.\n";
            } else if (choice == "0") {
                return;
            } else {
                std::cout << "Please enter 0 to 5.\n";
            }
        } catch (const AllotmentError& e) {
            // a rule was broken, tell the user and carry on
            std::cout << "Cannot do that: " << e.what() << "\n";
        }
    }
}

int main(int argc, char* argv[]) {
    // usage: ./hostel [db_file] [schema_file]
    std::string dbPath = argc > 1 ? argv[1] : "hostel.db";
    std::string schemaPath = argc > 2 ? argv[2] : "schema.sql";

    try {
        Database db(dbPath);
        db.exec(readFile(schemaPath));

        HostelService svc(db);
        menu(svc);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
