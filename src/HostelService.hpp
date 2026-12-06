#pragma once
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "Database.hpp"
#include "models.hpp"

// Thrown when a hostel rule is broken. The message is safe to show the user.
class AllotmentError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// All the hostel rules live here, not in main() and not in the SQL file.
class HostelService {
public:
    explicit HostelService(Database& db) : db_(db) {}

    std::vector<Room> rooms();
    std::vector<Student> students();
    std::vector<Allotment> allotments();

    std::optional<Student> findStudent(const std::string& rollNo);
    std::optional<Room> findRoom(const std::string& hostel, const std::string& roomNo);

    // register a new student, gender must be "M" or "F"
    // throws AllotmentError if a field is bad or the roll number is taken
    void addStudent(const std::string& rollNo, const std::string& name,
                    const std::string& gender);

    // give a student a bed, throws AllotmentError if a rule is broken
    void allot(const std::string& rollNo, const std::string& hostel,
               const std::string& roomNo);

    // free the student's bed, throws AllotmentError if they have none
    void vacate(const std::string& rollNo);

private:
    Database& db_;
};
