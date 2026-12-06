#include <iomanip>
#include <iostream>

#include "Database.hpp"
#include "HostelService.hpp"
#include "Setup.hpp"
#include "util.hpp"

static std::string ask(const std::string& prompt) {
    std::cout << prompt;
    std::string line;
    std::getline(std::cin, line);
    return trim(line);
}

static void showRooms(HostelService& svc) {
    std::cout << "\n" << std::left << std::setw(10) << "Hostel" << std::setw(8)
              << "Room" << std::setw(8) << "For" << std::setw(10) << "Capacity"
              << std::setw(10) << "Occupied" << "Description\n";
    for (const auto& r : svc.rooms()) {
        std::cout << std::setw(10) << r.hostel << std::setw(8) << r.roomNo
                  << std::setw(8) << r.kind << std::setw(10) << r.capacity
                  << std::setw(10) << r.occupied << r.description
                  << (r.isFull() ? "  (FULL)" : "") << "\n";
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
                  << "6. Add a student\n"
                  << "7. Add a room\n"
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
            } else if (choice == "6") {
                std::string roll = ask("Roll number: ");
                std::string name = ask("Name: ");
                std::string gender = ask("Gender (M/F): ");
                svc.addStudent(roll, name, gender);
                std::cout << "Done. Student added.\n";
            } else if (choice == "7") {
                std::string hostel = ask("Hostel name: ");
                std::string room = ask("Room number: ");
                std::string capacity = ask("Capacity (1-20): ");
                std::string note = ask("Description (optional): ");
                svc.addRoom(hostel, room, capacity, note);
                std::cout << "Done. Room added.\n";
            } else if (choice == "0") {
                return;
            } else {
                std::cout << "Please enter 0 to 7.\n";
            }
        } catch (const AllotmentError& e) {
            // a rule was broken, tell the user and carry on
            std::cout << "Cannot do that: " << e.what() << "\n";
        }
    }
}

int main(int argc, char* argv[]) {
    // usage: ./hostel_cli [db_file] [schema_file]
    std::string dbPath = argc > 1 ? argv[1] : "hostel.db";
    std::string schemaPath = argc > 2 ? argv[2] : "schema.sql";

    try {
        Database db(dbPath);
        setupDatabase(db, readFile(schemaPath));

        HostelService svc(db);
        menu(svc);
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
