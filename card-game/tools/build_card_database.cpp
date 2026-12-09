#include "sqlite3.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

int main(int argc, char* argv[]) {
    if (argc != 3) return 1;
    std::ifstream input(argv[1], std::ios::binary);
    if (!input) {
        std::cerr << "Could not read " << argv[1] << '\n';
        return 1;
    }
    const std::string sql((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    sqlite3* db = nullptr;
    int result = sqlite3_open(argv[2], &db);
    if (result == SQLITE_OK) result = sqlite3_exec(db, "PRAGMA foreign_keys=ON;", nullptr, nullptr, nullptr);
    if (result == SQLITE_OK) result = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr);
    if (result != SQLITE_OK) std::cerr << (db ? sqlite3_errmsg(db) : "Could not allocate database handle") << '\n';
    sqlite3_close(db);
    return result == SQLITE_OK ? 0 : 1;
}
