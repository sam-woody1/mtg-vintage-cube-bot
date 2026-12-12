#include "test_support.h"
#include "sqlite3.h"

#include <filesystem>

void report(bool ok, const std::string& name, const char* what) {
    if (!ok) std::cout << "  " << name << ": " << what << "\n";
    CHECK(ok);
}

mana_pool pool_of(int w, int u, int b, int r, int g, int c) {
    mana_pool pool;
    pool.white = w;
    pool.blue = u;
    pool.black = b;
    pool.red = r;
    pool.green = g;
    pool.colorless = c;
    return pool;
}

void expect_rejected_rows(const bad_row* rows, std::size_t count, const char* what) {
    // Beside cards.db in the working directory, so two test runs in different folders (such as the
    // mutation runner's) never share the file.
    const std::filesystem::path copy = "cards.rejection-test.db";
    for (std::size_t i = 0; i < count; ++i) {
        std::filesystem::remove(copy);   // MinGW's copy_file can't overwrite
        std::filesystem::copy_file("cards.db", copy);
        sqlite3* db = nullptr;
        // Exactly one row must change, so a mistyped WHERE clause can't pass by accident.
        const bool edited = sqlite3_open(copy.string().c_str(), &db) == SQLITE_OK &&
                            sqlite3_exec(db, rows[i].sql, nullptr, nullptr, nullptr) == SQLITE_OK &&
                            (rows[i].schema_change || sqlite3_changes(db) == 1);
        sqlite3_close(db);
        bool rejected = false;
        try {
            load_all_cards(copy.string());
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        if (!edited || !rejected) std::cout << "  " << what << " accepted: " << rows[i].reason << "\n";
        CHECK(edited && rejected);
    }
    std::filesystem::remove(copy);
}
