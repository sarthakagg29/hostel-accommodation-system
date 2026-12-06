#pragma once
#include <string>

// Plain data classes. They only hold data and answer simple questions
// about themselves. The rules (who may stay where) live in HostelService.

struct Student {
    int id;
    std::string rollNo;
    std::string name;
    char gender;  // 'M' or 'F'
};

struct Room {
    int id;
    std::string hostel;
    std::string kind;  // "boys" or "girls"
    std::string roomNo;
    int capacity;
    int occupied;
    std::string description;  // optional, e.g. "Ground floor, near the entrance"

    int freeBeds() const { return capacity - occupied; }
    bool isFull() const { return occupied >= capacity; }

    // a boys' hostel takes M, a girls' hostel takes F
    bool accepts(char gender) const { return (kind == "boys") == (gender == 'M'); }
};

// one line of "who lives where"
struct Allotment {
    std::string rollNo;
    std::string name;
    std::string hostel;
    std::string roomNo;
    std::string date;
};
