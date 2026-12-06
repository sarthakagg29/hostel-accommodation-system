#include "Database.hpp"

#include <sqlite3.h>

#include <stdexcept>

Database::Database(const std::string& path) {
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) {
        std::string msg = sqlite3_errmsg(db_);
        sqlite3_close(db_);
        throw std::runtime_error("Cannot open database: " + msg);
    }
    // if another program holds the write lock, wait up to 3 seconds
    // instead of failing straight away with "database is locked"
    sqlite3_busy_timeout(db_, 3000);
    // SQLite ignores foreign keys unless we turn them on
    exec("PRAGMA foreign_keys = ON;");
}

Database::~Database() {
    if (db_) sqlite3_close(db_);
}

void Database::exec(const std::string& sql) {
    char* err = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &err) != SQLITE_OK) {
        std::string msg = err ? err : "unknown error";
        sqlite3_free(err);
        throw std::runtime_error("SQL error: " + msg);
    }
}

std::vector<Row> Database::query(const std::string& sql,
                                 const std::vector<std::string>& params) {
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql.c_str(), -1, &stmt, nullptr) != SQLITE_OK) {
        throw std::runtime_error(std::string("SQL error: ") + sqlite3_errmsg(db_));
    }

    // bind values to the ? marks (SQLite counts from 1)
    for (size_t i = 0; i < params.size(); ++i) {
        sqlite3_bind_text(stmt, static_cast<int>(i) + 1, params[i].c_str(), -1,
                          SQLITE_TRANSIENT);
    }

    std::vector<Row> rows;
    int rc;
    while ((rc = sqlite3_step(stmt)) == SQLITE_ROW) {
        Row row;
        int cols = sqlite3_column_count(stmt);
        for (int c = 0; c < cols; ++c) {
            const unsigned char* text = sqlite3_column_text(stmt, c);
            row[sqlite3_column_name(stmt, c)] =
                text ? reinterpret_cast<const char*>(text) : "";
        }
        rows.push_back(std::move(row));
    }

    if (rc != SQLITE_DONE) {
        std::string msg = sqlite3_errmsg(db_);
        sqlite3_finalize(stmt);
        throw std::runtime_error("SQL error: " + msg);
    }
    sqlite3_finalize(stmt);
    return rows;
}

long long Database::lastInsertId() const {
    return sqlite3_last_insert_rowid(db_);
}
