#include "test_support.h"
#include "sqlite3.h"

#include <cstdlib>
#include <chrono>
#include <filesystem>
#include <thread>
#ifdef _WIN32
#include <process.h>
#define current_process_id _getpid
#else
#include <unistd.h>
#define current_process_id getpid
#endif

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

std::string scratch_database(const char* label) {
    const std::filesystem::path copy =
        std::string("cards.") + label + "." + std::to_string(current_process_id()) + ".db";
    for (int attempt = 0; attempt < 20; ++attempt) {
        std::error_code error;
        std::filesystem::remove(copy, error);   // MinGW's copy_file can't overwrite
        if (std::filesystem::copy_file("cards.db", copy, error) && !error) return copy.string();
        std::cout << "  (retrying a locked database copy: " << error.message() << ")\n";
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
    return {};
}

void remove_scratch_database(const std::string& path) {
    std::error_code error;
    std::filesystem::remove(path, error);
}

void expect_rejected_rows(const bad_row* rows, std::size_t count, const char* what) {
    // Set by tools/mutate-engine-auto.mjs, which leaves the loader alone: these checks take most of the time.
    if (std::getenv("CARD_TESTS_SKIP_REJECTIONS")) return;
    for (std::size_t i = 0; i < count; ++i) {
        const std::string copy = scratch_database("rejection-test");
        CHECK(!copy.empty());
        if (copy.empty()) return;
        sqlite3* db = nullptr;
        // Exactly one row must change, so a mistyped WHERE clause can't pass by accident.
        const bool edited = sqlite3_open(copy.c_str(), &db) == SQLITE_OK &&
                            sqlite3_exec(db, rows[i].sql, nullptr, nullptr, nullptr) == SQLITE_OK &&
                            (rows[i].schema_change || sqlite3_changes(db) == 1);
        sqlite3_close(db);
        bool rejected = false;
        try {
            load_all_cards(copy);
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        if (!edited || !rejected) std::cout << "  " << what << " accepted: " << rows[i].reason << "\n";
        CHECK(edited && rejected);
        remove_scratch_database(copy);
    }
}
