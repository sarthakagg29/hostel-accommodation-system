#pragma once
#include <cstdio>
#include <string>
#include <vector>

#include "models.hpp"

// Small helpers that turn our objects into JSON text.
// Written by hand so they work (and can be tested) without any web library.

// "text" with quotes, and special characters escaped
inline std::string jsonString(const std::string& s) {
    std::string out = "\"";
    for (unsigned char c : s) {
        switch (c) {
            case '"':  out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    // other control characters must be written as \u00XX
                    char buf[8];
                    std::snprintf(buf, sizeof buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    out += "\"";
    return out;
}

inline std::string toJson(const Room& r) {
    return "{\"hostel\":" + jsonString(r.hostel) + ",\"kind\":" + jsonString(r.kind) +
           ",\"roomNo\":" + jsonString(r.roomNo) +
           ",\"capacity\":" + std::to_string(r.capacity) +
           ",\"description\":" + jsonString(r.description) +
           ",\"occupied\":" + std::to_string(r.occupied) +
           ",\"freeBeds\":" + std::to_string(r.freeBeds()) +
           ",\"full\":" + (r.isFull() ? "true" : "false") + "}";
}

inline std::string toJson(const Student& s) {
    return "{\"rollNo\":" + jsonString(s.rollNo) + ",\"name\":" + jsonString(s.name) +
           ",\"gender\":" + jsonString(std::string(1, s.gender)) + "}";
}

inline std::string toJson(const Allotment& a) {
    return "{\"rollNo\":" + jsonString(a.rollNo) + ",\"name\":" + jsonString(a.name) +
           ",\"hostel\":" + jsonString(a.hostel) + ",\"roomNo\":" + jsonString(a.roomNo) +
           ",\"since\":" + jsonString(a.date) + "}";
}

// [ {...}, {...} ]  (an empty list gives [])
template <typename T>
std::string toJsonArray(const std::vector<T>& items) {
    std::string out = "[";
    for (size_t i = 0; i < items.size(); ++i) {
        if (i) out += ",";
        out += toJson(items[i]);
    }
    return out + "]";
}

inline std::string messageJson(const std::string& msg) {
    return "{\"message\":" + jsonString(msg) + "}";
}

inline std::string errorJson(const std::string& msg) {
    return "{\"error\":" + jsonString(msg) + "}";
}
