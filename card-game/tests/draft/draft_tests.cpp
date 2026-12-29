// Tests of the draft simulator (draft/): what agents are told, how mana is paid for them, and that a paused draft goes on
// exactly as if it had never stopped. draft_tests PART [NODE]: hidden, hidden2, pause, side or rest; with the path of node,
// rest tests the agents that are programs too.
#include "simulator.h"
#include "zones.h"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <iostream>
#include <random>
#include <set>

using namespace draft;

namespace {
int passed = 0, failed = 0;
void check(const std::string& what, bool good) {
    good ? ++passed : ++failed;
    if (!good && failed < 40) std::cout << "FAILED: " << what << "\n";
}

const card_pool& cards() {
    static const auto pool = load_card_pool(CARDS_DATABASE, CUBE_LIST);
    return pool;
}
card_ref named(const std::string& name) {
    for (const auto& each : cards().cube) if (each->card_name == name) return each;
    for (const auto& each : cards().others) if (each->card_name == name) return each;
    for (const auto& each : cards().basics) if (each->card_name == name) return each;
    throw std::runtime_error("no card " + name);
}
std::vector<card_ref> random_cards(std::mt19937& rng) {
    std::vector<card_ref> deck;
    for (int i = 0; i < 24; ++i) deck.push_back(cards().cube[rng() % cards().cube.size()]);
    for (int i = 0; i < 16; ++i) deck.push_back(cards().basics[rng() % 5]);
    return deck;
}
bool has(const std::vector<int>& ids, int id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); }

void json_values() {
    const std::string text = R"({"a":[1,-2.5,true,null,"x\n\"\\\u00e9\ud83d\ude00"],"b":{}})";
    const auto value = json::parse(text);
    check("JSON reads", value["a"].items()[1].as_number() == -2.5 && value["a"].items()[4].as_text() == "x\n\"\\\xC3\xA9\xF0\x9F\x98\x80" && value["b"].is_object());
    check("JSON writes what it reads", json::parse(value.dump()).dump() == value.dump());
    for (const char* bad : {"", "{", "[1,]", "{\"a\":1", "\"\\x\"", "1 2", "nul", "{a:1}"}) {
        bool refused = false;
        try { json::parse(bad); } catch (const std::runtime_error&) { refused = true; }
        check(std::string("JSON refuses ") + bad, refused);
    }
}

// Every card a player can't see is changed; nothing they are told or offered may change with it.
void hidden_cards(unsigned first, unsigned last) {
    long compared = 0;
    for (unsigned seed = first; seed <= last; ++seed) {
        std::mt19937 rng(seed);
        std::vector<card> decks[2];
        for (auto& deck : decks) for (const card& each : random_cards(rng)) deck.push_back(each);
        Battle b;
        start_battle(b, decks[0], decks[1], seed, static_cast<int>(seed % 2));
        for (int n = 0; n < 260 && b.step != turn_step::game_over; ++n) {
            const auto decision = current_decision(b);
            auto listed = legal_game_actions(b);
            if (decision.player < 0) { apply_game_action(b, listed.front()); continue; }
            const int me = decision.player, other = 1 - me;
            const auto view = view_for(b, me);
            const auto options = options_for(b, me, view);
            Battle c = b;
            const auto known = known_hand_cards(b, me);
            // Cards the player is choosing among right now are known to them as well.
            std::set<int> shown(known.begin(), known.end());
            if (view.hand_choice) for (const auto& each : view.hand_choice->cards) shown.insert(each.object_id);
            if (view.look) for (const auto& each : view.look->cards) shown.insert(each.object_id);
            if (!view.search) {
                for (auto& each : c.players[static_cast<std::size_t>(other)].hand) if (!shown.count(each.id)) each.source = cards().cube[rng() % cards().cube.size()];
                const auto theirs = known_library_cards(b, me, other), mine = known_library_cards(b, me, me);
                for (auto& each : c.players[static_cast<std::size_t>(other)].library) if (!has(theirs, each.id) && !shown.count(each.id)) each.source = cards().cube[rng() % cards().cube.size()];
                std::vector<card_instance*> unknown;
                for (auto& each : c.players[static_cast<std::size_t>(me)].library) if (!has(mine, each.id) && !shown.count(each.id)) unknown.push_back(&each);
                for (std::size_t i = unknown.size(); i > 1; --i) std::swap(unknown[i - 1]->source, unknown[rng() % i]->source);
                const auto same = view_for(c, me);
                check("the text shows no hidden card", state_text(same) == state_text(view));
                check("the data shows no hidden card", state_json(same).dump() == state_json(view).dump());
                std::string one, two;
                for (const auto& each : options) one += each.text + "\n";
                for (const auto& each : options_for(c, me, same)) two += each.text + "\n";
                check("the choices show no hidden card (seed " + std::to_string(seed) + ")", one == two);
                move_builder mine_built(b), theirs_built(c);
                while (!mine_built.finished() && !theirs_built.finished()) {
                    one.clear(), two.clear();
                    for (const auto& each : options_for(b, mine_built, view)) one += each.text + "\n";
                    for (const auto& each : options_for(c, theirs_built, same)) two += each.text + "\n";
                    check("the steps of a move show no hidden card (seed " + std::to_string(seed) + ")", one == two);
                    if (one != two) break;
                    const auto next = rng() % mine_built.options().size();
                    mine_built.choose(next);
                    theirs_built.choose(next);
                }
                ++compared;
            }
            for (const auto& step : options[rng() % options.size()].steps) check("a listed choice can be made", apply_game_action(b, step));
        }
    }
    check("enough was compared", compared > 1200);
}

struct mana_table {
    Battle b;
    mana_table(const std::vector<std::string>& lands, const std::vector<std::string>& hand) {
        std::vector<card> deck(40, *cards().basics[4]);
        start_battle(b, deck, deck, 1, 0);
        while (current_decision(b).kind == decision_kind::opening_hand) apply_game_action(b, legal_game_actions(b).front());
        while (!(b.step == turn_step::main1 && current_decision(b).kind == decision_kind::priority)) apply_game_action(b, legal_game_actions(b).front());
        b.players[0].hand.clear();
        for (const auto& name : lands) {
            zone_destination to{zone::battlefield, 0};
            b.players[0].hand.push_back(engine_detail::make_card_instance(b, 0, named(name)));
            engine_detail::move_card(b, b.players[0].hand.back().id, to);
        }
        for (auto& each : b.players[0].battlefield) { each.summoning_sick = false; each.tapped = false; }
        for (const auto& name : hand) b.players[0].hand.push_back(engine_detail::make_card_instance(b, 0, named(name)));
    }
    std::string find(const std::string& start) {
        for (const auto& each : options_for(b, 0, view_for(b, 0))) if (each.text.rfind(start, 0) == 0) return each.text;
        return {};
    }
};
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

void paying() {
    {
        mana_table t({"Island", "Mountain"}, {"Lightning Bolt"});
        const auto bolt = t.find("Cast Lightning Bolt");
        check("the Mountain pays for Lightning Bolt: " + bolt, contains(bolt, "tapping Mountain") && !contains(bolt, "Island"));
    }
    {
        mana_table t({"Volcanic Island", "Mountain", "Mountain", "Mountain"}, {"Lightning Bolt", "Jace, the Mind Sculptor"});
        check("a basic is tapped before a dual land: " + t.find("Cast Lightning Bolt"), contains(t.find("Cast Lightning Bolt"), "tapping Mountain"));
        check("Jace needs a second blue source", t.find("Cast Jace").empty());
    }
    {
        mana_table t({"Volcanic Island", "Tundra", "Forest"}, {"Ancestral Recall", "Time Walk"});
        const auto walk = t.find("Cast Time Walk");
        check("Time Walk is paid with two lands, one the Forest: " + walk, contains(walk, "Forest") && contains(walk, ", "));
    }
    {
        mana_table t({"Sol Ring", "Island"}, {"Time Walk"});
        const auto walk = t.find("Cast Time Walk");
        check("Sol Ring and an Island pay for Time Walk: " + walk, contains(walk, "Sol Ring") && contains(walk, "Island"));
    }
    {
        mana_table t({"Forest"}, {"Lightning Bolt"});
        check("nothing is offered that can't be paid for", t.find("Cast Lightning Bolt").empty());
    }
    {   // each dual looks like two mana until it is tapped, so X = 14 was once looked for in every order of 12 lands
        const auto began = std::chrono::steady_clock::now();
        mana_table t({"Volcanic Island", "Tundra", "Underground Sea", "Tropical Island", "Badlands", "Taiga", "Plateau", "Savannah", "Bayou", "Scrubland", "Mountain", "Swamp"}, {"Mind Twist", "Jace, the Mind Sculptor"});
        std::string all;
        for (const auto& each : options_for(t.b, 0, view_for(t.b, 0))) all += each.text + "\n";
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
        check("X can use all twelve lands", contains(all, "X=11") && !contains(all, "X=12"));
        check("a double colored cost can be paid from duals", !t.find("Cast Jace").empty());
        check("and it is worked out quickly: " + std::to_string(seconds) + " s", seconds < 5);
    }
}

// Plays as the heuristic bot does, and notes everything it is told.
struct spy : agent {
    std::unique_ptr<agent> inner = make_heuristic_agent();
    int stop_after = -1;
    bool careless = false;
    long asked = 0;
    static inline std::mutex mutex{};
    static inline std::map<int, std::vector<std::string>> notes{};
    static inline std::map<int, std::set<std::string>> seen{};
    static inline std::atomic<long> problems{0};

    answer finish(const question& q, answer a) {
        ++asked;
        {
            std::lock_guard<std::mutex> lock(mutex);
            notes[q.seat].push_back(q.notes);
            logs[q.seat] = q.log;
            for (const auto& each : q.recent) notes[q.seat].push_back(each.thoughts);
        }
        a.notes = "notebook of seat " + std::to_string(q.seat) + ", entry " + q.key;
        a.thoughts = "thoughts of seat " + std::to_string(q.seat);
        if (careless && q.problem.empty() && asked % 3 == 0) { a.choice = 9999; a.main = {-5}; }
        if (!q.problem.empty()) ++problems;
        return a;
    }
    static inline std::map<int, std::string> logs{};
    void maybe_stop() { if (stop_after >= 0 && asked >= stop_after) throw agent_unavailable("usage limit"); }
    answer pick(const pick_question& q) override {
        maybe_stop();
        { std::lock_guard<std::mutex> lock(mutex); for (const card& each : q.pool) seen[q.seat].insert(each.card_name); }
        return finish(q, inner->pick(q));
    }
    answer build(const deck_question& q) override { maybe_stop(); return finish(q, inner->build(q)); }
    answer act(const game_question& q) override { maybe_stop(); return finish(q, inner->act(q)); }
};

run_options small(const std::vector<std::string>& kinds, unsigned seed) {
    run_options options;
    options.rules = {static_cast<int>(kinds.size()), 2, 12, 40, 2, 1};
    options.seed = seed;
    for (const auto& kind : kinds) options.seats.push_back({kind, json::object().set("kind", kind)});
    return options;
}
std::string summary(const std::vector<seat_result>& results) {
    std::string out;
    for (const auto& each : results) {
        for (const auto* list : {&each.picks, &each.deck}) for (const auto& name : *list) out += name + ",";
        out += std::to_string(each.match_wins) + "-" + std::to_string(each.match_losses) + "-" + std::to_string(each.game_wins) + "\n";
    }
    return out;
}

void separate_seats() {
    spy::notes.clear();
    spy::seen.clear();
    register_agent("spy", [](const json&) { return std::make_unique<spy>(); });
    const auto results = run_draft(cards(), small({"spy", "spy", "spy", "spy"}, 3), nullptr);
    std::set<std::string> all;
    std::size_t picks = 0;
    for (const auto& each : results) { picks += each.picks.size(); all.insert(each.picks.begin(), each.picks.end()); check("a deck of 40", each.deck.size() == 40); }
    check("every card is picked once", picks == 4u * 24u && all.size() == picks);
    for (const auto& [seat, texts] : spy::notes) {
        const auto own = "of seat " + std::to_string(seat);
        bool only_own = true, some = false;
        for (const auto& each : texts) { only_own = only_own && (each.empty() || contains(each, own)); some = some || contains(each, "notebook"); }
        check("a seat gets back its own notebook and thoughts, and nobody else's", only_own && some);
        const std::set<std::string> picked(results[static_cast<std::size_t>(seat)].picks.begin(), results[static_cast<std::size_t>(seat)].picks.end());
        const auto& log = spy::logs[seat];
        std::size_t entries = 0, reasons = 0;
        for (std::size_t p = 0; (p = log.find("\nTook: ", p)) != std::string::npos; ++p) ++entries;
        for (std::size_t p = 0; (p = log.find("\nWhy: thoughts " + own, p)) != std::string::npos; ++p) ++reasons;
        check("the draft log has the seat, the model, every pick and the deck", entries == 24 && reasons == 23 && contains(log, "Seat: " + std::to_string(seat) + " of 4") && contains(log, "Model: spy") && contains(log, "Main deck (40)"));
        bool others = false;
        for (int other = 0; other < 4; ++other) if (other != seat && contains(log, "of seat " + std::to_string(other))) others = true;
        check("it holds nothing of another seat", !others);
        for (const auto& name : results[static_cast<std::size_t>(seat)].picks) if (!contains(log, "\nTook: " + name + "\n")) others = true;
        check("it holds every card it took", !others);
        check("it says what the others took from a pack that came back", contains(log, "Seen before at pick 1; the others took: "));
        bool own_pool = true;
        for (const auto& name : spy::seen[seat]) own_pool = own_pool && picked.count(name) > 0;
        check("a seat is shown only its own picks", own_pool);
    }
}

// Takes a companion card if it can, first names one that is in its deck, and then plays with it outside the game.
struct companion_fan : spy {
    static inline std::atomic<int> refused{0}, named{0}, offered{0};
    answer pick(const pick_question& q) override {
        auto a = spy::pick(q);
        for (std::size_t i = 0; i < q.cards.size(); ++i) if (q.cards[i]->card_name == "Lurrus of the Dream-Den") a.choice = static_cast<int>(i);
        return a;
    }
    answer build(const deck_question& q) override {
        auto a = spy::build(q);
        a.companion = -1;
        for (std::size_t i = 0; i < q.pool.size(); ++i) {
            if (q.pool[i]->card_name != "Lurrus of the Dream-Den") continue;
            const auto at = std::find(a.main.begin(), a.main.end(), static_cast<int>(i));
            if (q.problem.empty()) {
                if (at == a.main.end()) a.main.push_back(static_cast<int>(i));
            } else {
                ++refused;
                if (at != a.main.end()) { a.main.erase(at); ++a.basics[0]; }
                ++named;
            }
            a.companion = static_cast<int>(i);
        }
        return a;
    }
    answer act(const game_question& q) override {
        for (const auto& each : *q.options) if (contains(each.text, "Pay {3} to put your companion")) ++offered;
        return spy::act(q);
    }
};
void whole_list() {
    std::set<std::string> names;
    for (const auto& each : cards().cube) names.insert(each->card_name);
    check("the MTGO list has 540 different cards", cards().cube.size() == 540 && names.size() == 540);
    check("a card listed under another printed name", names.count("Superior Spider-Man") == 1);
}
void companions() {
    register_agent("companion fan", [](const json&) { return std::make_unique<companion_fan>(); });
    auto options = small({"companion fan", "companion fan"}, 5);
    options.cards = {"Lurrus of the Dream-Den"};
    for (const auto& each : cards().cube) {   // only cards that Lurrus allows
        if (options.cards.size() == 48) break;
        if (each->card_name != options.cards.front() && companion_problem(named(options.cards.front()), {each}).empty()) options.cards.push_back(each->card_name);
    }
    const auto results = run_draft(cards(), options, nullptr);
    check("a companion that is also in the deck is refused", companion_fan::refused == 1);
    check("a companion outside the deck is accepted", companion_fan::named == 1);
    check("and may be put into hand during a game", companion_fan::offered > 0);
    check("the deck is played", results.size() == 2);
}

// Swaps a card before every later game, after first trying to put in one it hasn't got.
// It draws first in the second games it may choose for, and tells who went first.
struct swapper : spy {
    struct start { int seat, match, game; std::string why; bool plays; };
    static inline std::vector<start> starts{};
    static inline std::map<std::string, std::pair<int, int>> began{};   // match:game -> seat asked, and whether it goes first
    answer play_or_draw(const first_question& q) override {
        maybe_stop();
        ++asked;
        answer a;
        a.choice = q.game == 1 ? 0 : 1;
        std::lock_guard<std::mutex> lock(mutex);
        starts.push_back({q.seat, q.match, q.game, q.why, a.choice == 0});
        return a;
    }
    struct game_seen { int match, game; std::multiset<std::string> deck; std::string companion; };
    static inline std::map<int, std::vector<game_seen>> games{};
    static inline std::map<int, std::map<std::string, std::multiset<std::string>>> chosen{};
    static inline std::atomic<int> refused{0}, wrong{0};
    static std::multiset<std::string> names(const std::vector<card_ref>& cards) { std::multiset<std::string> out; for (const card& each : cards) out.insert(each.card_name); return out; }
    answer act(const game_question& q) override {
        { std::lock_guard<std::mutex> lock(mutex);
          if (q.view->turn_number == 1) began[std::to_string(q.match) + ":" + std::to_string(q.game)] = {q.seat, q.view->active_player == q.view->viewer};
          auto& mine = games[q.seat];
          if (mine.empty() || mine.back().match != q.match || mine.back().game != q.game) mine.push_back({q.match, q.game, names(q.deck), {}}); }
        return spy::act(q);
    }
    answer sideboard(const sideboard_question& q) override {
        maybe_stop();
        auto a = agent::sideboard(q);
        if (!contains(q.notes, "of seat " + std::to_string(q.seat)) || q.wins + q.losses + 1 > q.game || q.wins > 1 || q.losses > 1) ++wrong;
        ++asked;
        a.thoughts = "side of seat " + std::to_string(q.seat);
        if (q.problem.empty()) { a.main.push_back(static_cast<int>(q.pool.size())); return a; }
        ++refused;
        for (int i = 0; i < static_cast<int>(q.pool.size()); ++i)
            if (std::find(q.main.begin(), q.main.end(), i) == q.main.end() && i != q.companion) { a.main.front() = i; break; }
        ++a.basics[1];
        a.companion = -1;
        std::vector<card_ref> deck;
        for (int i : a.main) deck.push_back(q.pool[static_cast<std::size_t>(i)]);
        for (std::size_t i = 0; i < 5; ++i) deck.insert(deck.end(), static_cast<std::size_t>(a.basics[i]), cards().basics[i]);
        std::lock_guard<std::mutex> lock(mutex);
        chosen[q.seat][std::to_string(q.match) + ":" + std::to_string(q.game)] = names(deck);
        return a;
    }
};
void sideboarding() {
    auto options = small({"swapper", "heuristic", "swapper", "random"}, 11);
    options.rules.wins_needed = 2;
    register_agent("swapper", [](const json&) { return std::make_unique<swapper>(); });
    const auto results = run_draft(cards(), options, nullptr);
    int later = 0;
    bool first = true, changed = true;
    for (const auto& [seat, games] : swapper::games) {
        const auto& built = results[static_cast<std::size_t>(seat)].deck;
        const std::multiset<std::string> deck(built.begin(), built.end());
        for (const auto& each : games) {
            if (each.game == 1) first = first && each.deck == deck;
            else { ++later; changed = changed && each.deck != deck && each.deck == swapper::chosen[seat][std::to_string(each.match) + ":" + std::to_string(each.game)]; }
        }
    }
    check("every match starts with the deck as it was built", first && swapper::games.size() == 2);
    check("later games are played with the changed deck: " + std::to_string(later), changed && later >= 4);
    check("a card that isn't in the pool is refused", swapper::refused >= later);
    check("a player keeps their notes and is told the score", swapper::wrong == 0);
    for (int seat : {0, 2}) check("the log says what was changed and why", contains(spy::logs[seat], "sideboarding before game 2\n\nIn: ") && contains(spy::logs[seat], "\nWhy: side of seat " + std::to_string(seat)));

    bool right = true, reasons = true;
    int second = 0;
    for (const auto& each : swapper::starts) {
        const auto [seat, goes] = swapper::began[std::to_string(each.match) + ":" + std::to_string(each.game)];
        right = right && ((seat == each.seat) == each.plays) == (goes != 0);
        reasons = reasons && each.why == (each.game == 1 ? "you won the coin flip" : "you lost the last game");
        second += each.game > 1;
    }
    check("whoever chooses to play first does, and whoever chooses to draw doesn't", right && !swapper::starts.empty());
    check("the winner of the flip chooses, then the loser of the last game: " + std::to_string(second), reasons && second > 0);
    int flips = 0;
    for (unsigned seed = 1; seed <= 400; ++seed) flips += first_flip(seed, 101);
    check("the coin is fair: " + std::to_string(flips) + " of 400", flips > 160 && flips < 240);

    const std::string file = "draft-side-test.db";
    const auto clear = [&] { for (const char* end : {"", "-wal", "-shm"}) std::remove((file + end).c_str()); };
    clear();
    {
        recorder record(file);
        record.new_run(options.seed, options.rules, options.seats, json::object());
        std::string result;
        int pauses = 0;
        for (int stop = 24; stop < 5000 && result.empty(); stop += stop < 200 ? 57 : 400) {
            register_agent("swapper", [stop](const json&) { auto a = std::make_unique<swapper>(); a->stop_after = stop; return a; });
            try { result = summary(run_draft(cards(), options, &record)); } catch (const agent_unavailable&) { ++pauses; }
        }
        check("a match with sideboarding can be paused: " + std::to_string(pauses), pauses > 0 && result == summary(results));
    }
    clear();
}

void again_and_paused() {
    register_agent("spy", [](const json&) { return std::make_unique<spy>(); });
    const std::string file = "draft-test.db";
    const auto clear = [&] { for (const char* end : {"", "-wal", "-shm"}) std::remove((file + end).c_str()); };
    const auto whole = summary(run_draft(cards(), small({"spy", "heuristic", "random", "spy"}, 7), nullptr));
    check("the same seed gives the same draft", whole == summary(run_draft(cards(), small({"spy", "heuristic", "random", "spy"}, 7), nullptr)));
    clear();
    {
        recorder record(file);
        auto options = small({"spy", "heuristic", "random", "spy"}, 7);
        record.new_run(options.seed, options.rules, options.seats, json::object());
        int pauses = 0;
        std::string result;
        for (const int stop : {5, 21, 14, 8, -1}) {   // stopped while drafting, while building, twice while playing
            register_agent("spy", [stop](const json&) { auto a = std::make_unique<spy>(); a->stop_after = stop; return a; });
            try { result = summary(run_draft(cards(), options, &record)); } catch (const agent_unavailable&) { ++pauses; record.finish_run("paused", "limit"); }
            if (stop < 0) break;
            unsigned seed; draft_rules rules; std::vector<seat_setup> seats; json settings;
            record.open_run(1, seed, rules, seats, settings);
            check("a run's settings are kept", seed == 7 && rules.pack_size == 12 && seats.size() == 4 && seats[2].name == "random");
        }
        check("it was paused: " + std::to_string(pauses), pauses == 4);
        check("a paused draft ends as if it had never stopped", result == whole);
        record.finish_run("finished", "");
        check("nothing is left to resume", record.latest_unfinished() == 0);
    }
    clear();
    {   // drafted now, played later, by a program whose cube is in another order
        register_agent("spy", [](const json&) { return std::make_unique<spy>(); });
        recorder record(file);
        auto options = small({"spy", "heuristic", "random", "spy"}, 7);
        options.cards = deal(cards(), options.seed, options.rules);
        options.draft_only = true;
        record.new_run(options.seed, options.rules, options.seats, json::object());
        const auto drafted = run_draft(cards(), options, &record);
        bool none = true, decks = true;
        for (const auto& each : drafted) { none = none && each.game_wins + each.game_losses == 0; decks = decks && each.deck.size() == 40; }
        check("a draft can stop when the decks are built", none && decks);
        auto turned = cards();
        std::reverse(turned.cube.begin(), turned.cube.end());
        options.draft_only = false;
        check("and be played later with the same decks", summary(run_draft(turned, options, &record)) == whole);
    }
    clear();
    register_agent("spy", [](const json&) { auto a = std::make_unique<spy>(); a->careless = true; return a; });
    spy::problems = 0;
    const auto careless = summary(run_draft(cards(), small({"spy", "heuristic", "random", "spy"}, 7), nullptr));
    check("an answer that can't be used is asked for again", spy::problems > 10 && careless == whole);
    struct hopeless : agent {
        answer pick(const pick_question&) override { return {}; }
        answer build(const deck_question&) override { return {}; }
        answer act(const game_question&) override { return {}; }
    };
    register_agent("hopeless", [](const json&) { return std::make_unique<hopeless>(); });
    bool stopped = false;
    try { run_draft(cards(), small({"hopeless", "random"}, 1), nullptr); } catch (const agent_unavailable&) { stopped = true; }
    check("the draft stops rather than move for an agent", stopped);
}

// Chain of Smog may be copied for nothing, forever.
void endless_loops() {
    std::vector<card_ref> deck;
    for (int i = 0; i < 16; ++i) deck.push_back(named("Chain of Smog"));
    for (int i = 0; i < 24; ++i) deck.push_back(named("Swamp"));
    struct eager : agent {   // casts what it can and says yes to everything
        answer pick(const pick_question&) override { return {}; }
        answer build(const deck_question&) override { return {}; }
        answer act(const game_question& q) override {
            answer a;
            a.choice = 0;
            for (std::size_t i = 0; i < q.options->size(); ++i) {
                const auto& each = (*q.options)[i].main().payload;
                const auto* yes = std::get_if<optional_action>(&each);
                if (std::holds_alternative<play_action>(each) || (yes && yes->accept)) a.choice = static_cast<int>(i);
            }
            return a;
        }
    } one, two;
    auto smart = make_heuristic_agent(), smarter = make_heuristic_agent();
    const auto endless = play_one_game({{&one, &two}, {deck, deck}, 1, 0, 5000});
    check("the move limit ends an endless loop: " + std::to_string(endless.moves), endless.moves >= 5000 && endless.moves < 5010 && endless.winner == -1);
    const auto ended = play_one_game({{smart.get(), smarter.get()}, {deck, deck}, 1, 0, 20000});
    check("the heuristic bot leaves an endless loop: " + std::to_string(ended.moves), ended.moves < 20000);
}

// "Pass until ..." saves questions, and only that player's passes.
void passing_ahead() {
    struct passer : agent {
        std::string until;
        long asked = 0;
        bool wrong = false;
        answer pick(const pick_question&) override { return {}; }
        answer build(const deck_question&) override { return {}; }
        answer act(const game_question& q) override {
            answer a;
            a.choice = std::max(0, pass_index(*q.options));
            if (pass_index(*q.options) < 0) return a;
            for (std::size_t i = 0; i < q.options->size(); ++i)
                if ((*q.options)[i].text.rfind("Play land", 0) == 0) { a.choice = static_cast<int>(i); return a; }
            ++asked;
            const bool main = q.view->active_player == q.view->viewer && (q.view->step == turn_step::main1 || q.view->step == turn_step::main2);
            if (until == "my_main" && asked > 1 && !main && q.view->stack.empty()) wrong = true;
            a.until = until;
            return a;
        }
    } plain, ahead, other;
    ahead.until = "my_main";
    std::vector<card_ref> deck;
    for (int i = 0; i < 20; ++i) deck.push_back(named("Lightning Bolt"));
    for (int i = 0; i < 20; ++i) deck.push_back(named("Mountain"));
    play_one_game({{&plain, &other}, {deck, deck}, 1, 0, 20000});
    play_one_game({{&ahead, &other}, {deck, deck}, 1, 0, 20000});
    check("passing ahead asks less: " + std::to_string(ahead.asked) + " of " + std::to_string(plain.asked), ahead.asked > 5 && ahead.asked * 2 < plain.asked);
    check("it stops at the next main phase", !ahead.wrong);
}

// An agent that asks for it can build any legal move step by step, and start over.
void building_moves() {
    struct builder : agent {
        std::mt19937 rng{5};
        long steps = 0, moves = 0, restarts = 0;
        bool wrong = false;
        bool builds_moves() const override { return true; }
        answer pick(const pick_question&) override { return {}; }
        answer build(const deck_question&) override { return {}; }
        answer act(const game_question& q) override {
            answer a;
            const auto& last = q.options->back();
            const int count = static_cast<int>(q.options->size());
            if (q.building) {
                ++steps;
                wrong = wrong || !last.build || count < 3 || (q.built.empty() && !q.events.empty());
                for (int i = 0; i + 1 < count; ++i) wrong = wrong || !(*q.options)[static_cast<std::size_t>(i)].part;
                a.choice = static_cast<int>(rng() % static_cast<unsigned>(count));
                restarts += a.choice + 1 == count;
                return a;
            }
            for (const auto& each : q.recent) wrong = wrong || each.choice.rfind("Another move", 0) == 0 || each.choice.rfind("Start over", 0) == 0;
            if (last.build) { ++moves; a.choice = count - 1; }   // without it after too many fresh starts
            return a;
        }
    } one;
    auto other = make_heuristic_agent();
    std::vector<card_ref> deck;
    for (const char* name : {"Lightning Bolt", "Monastery Swiftspear", "Goblin Welder", "Lion's Eye Diamond", "Fireblast"}) for (int i = 0; i < 4; ++i) deck.push_back(named(name));
    for (int i = 0; i < 20; ++i) deck.push_back(named("Mountain"));
    long games = 0;
    for (unsigned seed = 1; seed <= 4; ++seed) games += play_one_game({{&one, other.get()}, {deck, deck}, seed, 0, 20000}).turns > 2;
    check("a game can be played with built moves: " + std::to_string(one.moves) + " moves, " + std::to_string(one.steps) + " steps, " + std::to_string(one.restarts) + " fresh starts",
          games == 4 && one.moves > 40 && one.steps > one.moves && one.restarts > 5);
    check("and is asked for each step in turn", !one.wrong);
}

void stronger_than_random() {
    int wins = 0, games = 0;
    for (unsigned seed = 1; seed <= 3; ++seed) {
        const auto results = run_draft(cards(), small({"heuristic", "random"}, seed), nullptr);
        wins += results[0].game_wins;
        games += results[0].game_wins + results[1].game_wins;
    }
    check("the heuristic bot beats the random one: " + std::to_string(wins) + " of " + std::to_string(games), games > 0 && wins * 3 >= games * 2);
}

void programs(const std::string& node) {
    auto options = small({"heuristic", "program"}, 2);
    options.seats[1].settings.set("command", json(std::vector<std::string>{node, DRAFT_TESTS "/fake_bot.mjs"}));
    options.rules.wins_needed = 2;
    const auto results = run_draft(cards(), options, nullptr);
    check("a program can draft and play", results[1].picks.size() == 24 && results[0].game_wins + results[1].game_wins >= 1);
    options.seats[1].settings.set("command", json(std::vector<std::string>{"no-such-program-anywhere"}));
    bool stopped = false;
    try { run_draft(cards(), options, nullptr); } catch (const std::runtime_error&) { stopped = true; }
    check("a program that isn't there stops the draft", stopped);
}
}

int main(int argc, char* argv[]) {
    try {
        const std::string part = argc > 1 ? argv[1] : "";
        if (part == "hidden") { hidden_cards(1, 12); }
        else if (part == "hidden2") { hidden_cards(13, 24); }
        else if (part == "pause") { again_and_paused(); }
        else if (part == "side") { sideboarding(); }
        else if (part == "rest") {
            const auto began = std::chrono::steady_clock::now();
            const auto lap = [&](const char* what) { std::cout << what << ": " << std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count() << " s\n"; };
            json_values();
            paying();
            separate_seats();
            companions();
            whole_list();
            lap("seats");
            endless_loops();
            passing_ahead();
            building_moves();
            stronger_than_random();
            lap("heuristic");
            if (argc > 2) programs(argv[2]);
            lap("programs");
        } else {
            std::cout << "usage: draft_tests hidden|hidden2|pause|side|rest [NODE]\n";
            return 2;
        }
    } catch (const std::exception& error) {
        std::cout << "FAILED: exception: " << error.what() << "\n";
        ++failed;
    }
    std::cout << passed << " passed, " << failed << " failed\n";
    return failed ? 1 : 0;
}
