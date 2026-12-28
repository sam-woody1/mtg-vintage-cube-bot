#pragma once
// The database of everything that happened (its tables are in schema.sql). Only the simulator writes it; no agent is
// ever given anything from it. Safe to use from several threads.
#include "agent.h"

#include <mutex>

struct sqlite3;
struct sqlite3_stmt;

namespace draft {
struct seat_setup { std::string name; json settings; };

struct decision_record {
    int seat = 0, game = 0, number = 0, turn = 0;
    std::string key, phase, kind, step, state, events, hidden, chosen;
    std::vector<std::string> options{};
    std::vector<model_call> calls{};
    double seconds = 0;
};
struct saved_answer { answer given; int options = 0; };
struct move_record { int seat, turn; std::string step, code, text; bool automatic; };

class recorder {
public:
    explicit recorder(const std::string& path);   // creates it if it isn't there
    ~recorder();
    recorder(const recorder&) = delete;
    recorder& operator=(const recorder&) = delete;

    int new_run(unsigned seed, const draft_rules& rules, const std::vector<seat_setup>& seats, const json& settings);
    void save_settings(const json& settings);
    // The run's settings, to go on with it. Throws if there is no such run or it is finished.
    void open_run(int run, unsigned& seed, draft_rules& rules, std::vector<seat_setup>& seats, json& settings);
    int latest_unfinished();   // 0: none
    void finish_run(const std::string& status, const std::string& note);

    std::optional<saved_answer> saved(int seat, const std::string& key);
    void decision(const decision_record& what, const answer& given, bool full);
    void failed_calls(int seat, const std::string& key, const std::vector<model_call>& calls);
    void pick(int seat, int pack, int pick, const std::vector<std::string>& cards, const std::string& chosen);
    void deck(int seat, const std::vector<std::string>& main, const std::vector<std::string>& sideboard);
    void notebook(int seat, const std::string& notes);
    int match(int round, int number, int seat_a, int seat_b);
    void match_result(int match, int wins_a, int wins_b, int winner);
    int game(int match, int number, unsigned seed, int first_seat);
    void game_result(int game, int winner, int turns, const std::string& end, int life_a, int life_b, const std::vector<move_record>& moves);
    std::string list_runs();

private:
    std::mutex mutex_;
    sqlite3* db_ = nullptr;
    int run_ = 0;
    std::map<std::string, sqlite3_stmt*> prepared_;
    template <class... T> std::vector<std::vector<json>> query(const std::string& sql, const T&... values);
    void execute(const std::string& sql);
};
}
