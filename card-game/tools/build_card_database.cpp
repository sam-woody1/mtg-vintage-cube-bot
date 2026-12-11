#include "sqlite3.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

static int execute_sql(sqlite3* db, const char* path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        std::cerr << "Could not read " << path << '\n';
        return SQLITE_CANTOPEN;
    }
    const std::string sql((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
    return sqlite3_exec(db, sql.c_str(), nullptr, nullptr, nullptr);
}

int main(int argc, char* argv[]) {
    if (argc < 3) return 1;
    sqlite3* db = nullptr;
    int result = sqlite3_open(argv[2], &db);
    if (result == SQLITE_OK) result = sqlite3_exec(db, "PRAGMA foreign_keys=ON;", nullptr, nullptr, nullptr);
    if (result == SQLITE_OK) result = execute_sql(db, argv[1]);
    for (int i = 3; i < argc && result == SQLITE_OK; ++i) result = execute_sql(db, argv[i]);
    if (result != SQLITE_OK) std::cerr << (db ? sqlite3_errmsg(db) : "Could not allocate database handle") << '\n';
    sqlite3_close(db);
    return result == SQLITE_OK ? 0 : 1;
}
