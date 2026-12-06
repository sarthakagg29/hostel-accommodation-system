#include "Setup.hpp"

// Older hostel.db files were made before rooms had a description.
// CREATE TABLE IF NOT EXISTS leaves such a table alone, so we add
// the missing column ourselves. Existing rows keep their data.
static void addRoomDescriptionIfMissing(Database& db) {
    auto columns = db.query("PRAGMA table_info(rooms)");
    if (columns.empty()) return;  // no rooms table yet, schema will create it

    for (const auto& col : columns) {
        if (col.at("name") == "description") return;
    }
    db.exec("ALTER TABLE rooms ADD COLUMN description TEXT NOT NULL DEFAULT ''");
}

void setupDatabase(Database& db, const std::string& schemaSql) {
    addRoomDescriptionIfMissing(db);
    db.exec(schemaSql);
}
