#pragma once
#include <map>
#include <string>
#include <vector>

struct sqlite3;

// One result row: column name -> value (all as text)
using Row = std::map<std::string, std::string>;

// Small wrapper around SQLite. Opens the file in the constructor
// and closes it in the destructor, so we never forget to close.
class Database {
public:
    explicit Database(const std::string& path);
    ~Database();

    // not copyable, two objects must not close the same handle
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // run SQL that returns nothing (CREATE, INSERT, ...), can hold many statements
    void exec(const std::string& sql);

    // run one SELECT/INSERT/UPDATE with ? placeholders
    // values are bound, never pasted into the SQL (stops SQL injection)
    std::vector<Row> query(const std::string& sql,
                           const std::vector<std::string>& params = {});

    // id of the last inserted row
    long long lastInsertId() const;

private:
    sqlite3* db_ = nullptr;
};
