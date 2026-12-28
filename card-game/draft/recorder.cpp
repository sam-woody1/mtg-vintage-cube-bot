#include "recorder.h"
#include "sqlite3.h"

#include <filesystem>
#include <sstream>

namespace draft {
namespace {
const char* const schema =
#include "schema.inc"
;
int bind(sqlite3_stmt* s, int at, int value) { return sqlite3_bind_int(s, at, value); }
int bind(sqlite3_stmt* s, int at, unsigned value) { return sqlite3_bind_int64(s, at, value); }
int bind(sqlite3_stmt* s, int at, double value) { return sqlite3_bind_double(s, at, value); }
int bind(sqlite3_stmt* s, int at, const std::string& value) { return sqlite3_bind_text(s, at, value.data(), static_cast<int>(value.size()), SQLITE_TRANSIENT); }
int bind(sqlite3_stmt* s, int at, const std::optional<std::string>& value) { return value ? bind(s, at, *value) : sqlite3_bind_null(s, at); }

json rules_json(const draft_rules& r) {
    return json::object().set("seats", r.seats).set("packs", r.packs).set("pack_size", r.pack_size).set("deck_size", r.deck_size).set("rounds", r.rounds).set("wins_needed", r.wins_needed);
}
}

recorder::recorder(const std::string& path) {
    const std::filesystem::path file(path);
    if (file.has_parent_path()) std::filesystem::create_directories(file.parent_path());
    if (sqlite3_open(path.c_str(), &db_) != SQLITE_OK) throw std::runtime_error("can't open " + path);
    sqlite3_busy_timeout(db_, 30000);
    execute("PRAGMA journal_mode = WAL; PRAGMA synchronous = NORMAL;");
    execute(schema);
}
recorder::~recorder() {
    for (auto& [sql, statement] : prepared_) sqlite3_finalize(statement);
    sqlite3_close(db_);
}
void recorder::execute(const std::string& sql) {
    char* error = nullptr;
    if (sqlite3_exec(db_, sql.c_str(), nullptr, nullptr, &error) == SQLITE_OK) return;
    const std::string text = error ? error : "unknown error";
    sqlite3_free(error);
    throw std::runtime_error("the draft database: " + text);
}
template <class... T>
std::vector<std::vector<json>> recorder::query(const std::string& sql, const T&... values) {
    auto& statement = prepared_[sql];
    if (!statement && sqlite3_prepare_v2(db_, sql.c_str(), -1, &statement, nullptr) != SQLITE_OK) throw std::runtime_error(std::string("the draft database: ") + sqlite3_errmsg(db_));
    int at = 0;
    ((void)bind(statement, ++at, values), ...);
    (void)at;
    std::vector<std::vector<json>> rows;
    int code;
    while ((code = sqlite3_step(statement)) == SQLITE_ROW) {
        rows.emplace_back();
        for (int i = 0; i < sqlite3_column_count(statement); ++i) {
            const int type = sqlite3_column_type(statement, i);
            if (type == SQLITE_NULL) rows.back().emplace_back();
            else if (type == SQLITE_TEXT) rows.back().emplace_back(std::string(reinterpret_cast<const char*>(sqlite3_column_text(statement, i)), static_cast<std::size_t>(sqlite3_column_bytes(statement, i))));
            else rows.back().emplace_back(sqlite3_column_double(statement, i));
        }
    }
    sqlite3_reset(statement);
    if (code != SQLITE_DONE) throw std::runtime_error(std::string("the draft database: ") + sqlite3_errmsg(db_));
    return rows;
}

int recorder::new_run(unsigned seed, const draft_rules& rules, const std::vector<seat_setup>& seats, const json& settings) {
    std::lock_guard<std::mutex> lock(mutex_);
    execute("BEGIN IMMEDIATE");
    run_ = query("INSERT INTO runs (seed, rules, settings) VALUES (?, ?, ?) RETURNING id", seed, rules_json(rules).dump(), settings.dump())[0][0].as_int();
    for (std::size_t i = 0; i < seats.size(); ++i)
        query("INSERT INTO seats (run_id, seat, agent, kind, settings) VALUES (?, ?, ?, ?, ?)", run_, static_cast<int>(i), seats[i].name, seats[i].settings["kind"].as_text(), seats[i].settings.dump());
    execute("COMMIT");
    return run_;
}
void recorder::open_run(int run, unsigned& seed, draft_rules& rules, std::vector<seat_setup>& seats, json& settings) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto found = query("SELECT seed, rules, settings, status FROM runs WHERE id = ?", run);
    if (found.empty()) throw std::runtime_error("there is no draft " + std::to_string(run));
    if (found[0][3].as_text() == "finished") throw std::runtime_error("draft " + std::to_string(run) + " is finished");
    run_ = run;
    seed = static_cast<unsigned>(found[0][0].as_number());
    const auto r = json::parse(found[0][1].as_text());
    rules = {r["seats"].as_int(), r["packs"].as_int(), r["pack_size"].as_int(), r["deck_size"].as_int(), r["rounds"].as_int(), r["wins_needed"].as_int()};
    settings = json::parse(found[0][2].as_text());
    seats.clear();
    for (const auto& row : query("SELECT agent, settings FROM seats WHERE run_id = ? ORDER BY seat", run)) seats.push_back({row[0].as_text(), json::parse(row[1].as_text())});
    query("UPDATE runs SET status = 'running', note = '' WHERE id = ?", run);
}
int recorder::latest_unfinished() {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto rows = query("SELECT id FROM runs WHERE status <> 'finished' ORDER BY id DESC LIMIT 1");
    return rows.empty() ? 0 : rows[0][0].as_int();
}
void recorder::finish_run(const std::string& status, const std::string& note) {
    std::lock_guard<std::mutex> lock(mutex_);
    query("UPDATE runs SET status = ?, note = ?, ended = datetime('now') WHERE id = ?", status, note, run_);
}

std::optional<saved_answer> recorder::saved(int seat, const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    const auto rows = query("SELECT answer, option_count, thoughts, notes FROM decisions WHERE run_id = ? AND seat = ? AND key = ?", run_, seat, key);
    if (rows.empty()) return std::nullopt;
    const auto a = json::parse(rows[0][0].as_text());
    saved_answer result;
    result.options = rows[0][1].as_int();
    auto& given = result.given;
    given.choice = a["choice"].as_int(-1);
    for (const auto& each : a["main"].items()) given.main.push_back(each.as_int());
    for (std::size_t i = 0; i < 5 && i < a["basics"].items().size(); ++i) given.basics[i] = a["basics"].items()[i].as_int();
    given.companion = a["companion"].as_int(-1);
    for (const auto& each : a["attackers"].items()) given.attackers.push_back(each.as_int());
    for (const auto& each : a["blocks"].items()) given.blocks.push_back({each["blocker"].as_int(), each["attacker"].as_int()});
    given.until = a["until"].as_text();
    given.thoughts = rows[0][2].as_text();
    if (rows[0][3].is_text()) given.notes = rows[0][3].as_text();
    return result;
}

void recorder::decision(const decision_record& what, const answer& given, bool full) {
    json blocks = json::array(), options = json::array();
    for (const auto& each : given.blocks) blocks.push(json::object().set("blocker", each.blocker_id).set("attacker", each.attacker_id));
    for (const auto& each : what.options) options.push(each);
    json a = json::object();
    a.set("choice", given.choice);
    if (!given.main.empty()) a.set("main", given.main).set("basics", std::vector<int>(given.basics.begin(), given.basics.end()));
    if (given.companion >= 0) a.set("companion", given.companion);
    if (!given.attackers.empty()) a.set("attackers", given.attackers);
    if (!given.blocks.empty()) a.set("blocks", blocks);
    if (!given.until.empty()) a.set("until", given.until);
    const auto text = [&](const std::string& value) { return full ? std::optional<std::string>(value) : std::nullopt; };
    std::lock_guard<std::mutex> lock(mutex_);
    execute("BEGIN IMMEDIATE");
    const int id = query("INSERT INTO decisions (run_id, seat, key, phase, game_id, number, turn, step, kind, events, state, hidden, options, option_count, answer, chosen, thoughts, notes, seconds) "
                         "VALUES (?, ?, ?, ?, nullif(?, 0), ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?) RETURNING id",
                         run_, what.seat, what.key, what.phase, what.game, what.number, what.turn, what.step, what.kind, text(what.events), text(what.state), text(what.hidden), text(options.dump()),
                         static_cast<int>(what.options.size()), a.dump(), what.chosen, given.thoughts, given.notes, what.seconds)[0][0].as_int();
    for (const auto& c : what.calls)
        query("INSERT INTO model_calls (run_id, seat, decision_id, key, model, prompt, reply, reasoning, error, input_tokens, output_tokens, cost, seconds) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
              run_, what.seat, id, what.key, c.model, c.prompt, c.reply, c.reasoning, c.error, c.input_tokens, c.output_tokens, c.cost, c.seconds);
    execute("COMMIT");
}
void recorder::notebook(int seat, const std::string& text) {
    std::lock_guard<std::mutex> lock(mutex_);
    query("UPDATE seats SET notebook = ? WHERE run_id = ? AND seat = ?", text, run_, seat);
}
void recorder::save_settings(const json& settings) {
    std::lock_guard<std::mutex> lock(mutex_);
    query("UPDATE runs SET settings = ? WHERE id = ?", settings.dump(), run_);
}
void recorder::failed_calls(int seat, const std::string& key, const std::vector<model_call>& calls) {
    std::lock_guard<std::mutex> lock(mutex_);
    for (const auto& c : calls)
        query("INSERT INTO model_calls (run_id, seat, key, model, prompt, reply, reasoning, error, input_tokens, output_tokens, cost, seconds) VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)",
              run_, seat, key, c.model, c.prompt, c.reply, c.reasoning, c.error, c.input_tokens, c.output_tokens, c.cost, c.seconds);
}
void recorder::pick(int seat, int pack, int pick, const std::vector<std::string>& cards, const std::string& chosen) {
    std::lock_guard<std::mutex> lock(mutex_);
    query("INSERT OR IGNORE INTO picks (run_id, seat, pack, pick, card, cards) VALUES (?, ?, ?, ?, ?, ?)", run_, seat, pack, pick, chosen, json(cards).dump());
}
void recorder::deck(int seat, const std::vector<std::string>& main, const std::vector<std::string>& sideboard) {
    std::lock_guard<std::mutex> lock(mutex_);
    execute("BEGIN IMMEDIATE");
    query("DELETE FROM deck_cards WHERE run_id = ? AND seat = ?", run_, seat);
    for (const auto* list : {&main, &sideboard})
        for (const auto& name : *list)
            query("INSERT INTO deck_cards (run_id, seat, card, main, copies) VALUES (?, ?, ?, ?, 1) ON CONFLICT DO UPDATE SET copies = copies + 1", run_, seat, name, list == &main ? 1 : 0);
    execute("COMMIT");
}
int recorder::match(int round, int number, int seat_a, int seat_b) {
    std::lock_guard<std::mutex> lock(mutex_);
    query("INSERT OR IGNORE INTO matches (run_id, round, number, seat_a, seat_b) VALUES (?, ?, ?, ?, ?)", run_, round, number, seat_a, seat_b);
    return query("SELECT id FROM matches WHERE run_id = ? AND round = ? AND number = ?", run_, round, number)[0][0].as_int();
}
void recorder::match_result(int match, int wins_a, int wins_b, int winner) {
    std::lock_guard<std::mutex> lock(mutex_);
    query("UPDATE matches SET wins_a = ?, wins_b = ?, winner = ? WHERE id = ?", wins_a, wins_b, winner, match);
}
int recorder::game(int match, int number, unsigned seed, int first_seat) {
    std::lock_guard<std::mutex> lock(mutex_);
    query("INSERT OR IGNORE INTO games (match_id, number, seed, first_seat) VALUES (?, ?, ?, ?)", match, number, seed, first_seat);
    return query("SELECT id FROM games WHERE match_id = ? AND number = ?", match, number)[0][0].as_int();
}
void recorder::game_result(int game, int winner, int turns, const std::string& end, int life_a, int life_b, const std::vector<move_record>& moves) {
    std::lock_guard<std::mutex> lock(mutex_);
    execute("BEGIN IMMEDIATE");
    query("UPDATE games SET winner = ?, turns = ?, ending = ?, life_a = ?, life_b = ? WHERE id = ?", winner, turns, end, life_a, life_b, game);
    int number = 0;
    for (const auto& m : moves)
        query("INSERT OR REPLACE INTO moves (game_id, number, seat, turn, step, text, code, automatic) VALUES (?, ?, ?, ?, ?, ?, ?, ?)", game, ++number, m.seat, m.turn, m.step, m.text, m.code, m.automatic ? 1 : 0);
    execute("COMMIT");
}
std::string recorder::list_runs() {
    std::lock_guard<std::mutex> lock(mutex_);
    std::ostringstream out;
    for (const auto& row : query("SELECT r.id, r.started, r.status, r.note, (SELECT group_concat(agent, ', ') FROM (SELECT agent FROM seats WHERE run_id = r.id ORDER BY seat)) FROM runs r ORDER BY r.id"))
        out << "draft " << row[0].as_int() << "  " << row[1].as_text() << " UTC  " << row[2].as_text() << (row[3].as_text().empty() ? "" : " (" + row[3].as_text() + ")") << "  " << row[4].as_text() << "\n";
    return out.str();
}
}
