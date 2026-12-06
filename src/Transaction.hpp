#pragma once
#include "Database.hpp"

// Starts a transaction when created.
// If commit() is never called (for example an exception is thrown),
// the destructor rolls everything back, so no half-done changes are left.
class Transaction {
public:
    explicit Transaction(Database& db) : db_(db) {
        // IMMEDIATE takes the write lock now, so nobody else can
        // change the data between our check and our insert
        db_.exec("BEGIN IMMEDIATE;");
    }

    ~Transaction() {
        if (!done_) {
            try {
                db_.exec("ROLLBACK;");
            } catch (...) {
                // a destructor must not throw
            }
        }
    }

    Transaction(const Transaction&) = delete;
    Transaction& operator=(const Transaction&) = delete;

    void commit() {
        db_.exec("COMMIT;");
        done_ = true;
    }

private:
    Database& db_;
    bool done_ = false;
};
