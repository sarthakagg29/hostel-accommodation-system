#pragma once
#include <string>

#include "Database.hpp"

// Get a database ready to use. Call this once after opening it.
// 1. Upgrades an older database file (adds columns added in later versions).
// 2. Runs the schema text (creates missing tables, adds the sample data).
// Safe to run on every start.
void setupDatabase(Database& db, const std::string& schemaSql);
