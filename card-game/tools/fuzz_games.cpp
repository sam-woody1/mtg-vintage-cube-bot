// Random-play fuzzer: plays seeded games between two uniformly random policies over
// legal_game_actions, with random 40-card decks of implemented cube cards and basic lands.
//
//   fuzz_games [--games N] [--first K] [--seed S] [--turns T] [--actions A] [--out DIR] [--db PATH]
//              [--policy uniform|kinds|builder] [--decks random|pairs] [--compare N]
//   fuzz_games --replay FILE
//
// Game g (K <= g < K + N) uses seed S + g for its decks, its shuffles and both policies, so a
// game is reproduced by its number alone. A failure (an exception, a crash, a hang, a decision
// with no legal action, a listed action the engine refuses, no progress, or a broken invariant)
// is written to DIR/fail-<seed>.txt with the setup and every action taken; --replay feeds that
// file to replay_game and checks the final state again. Exit status: 0 if every game was clean.
#include "game_actions.h"
#include "auras.h"
#include "continuous_effects.h"
#include "endless_loops.h"
#include "move_builder.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <sstream>
#include <thread>

#include <unistd.h>

namespace {
struct options {
    int games = 100;
    int first = 0;
    unsigned seed = 1;
    int turn_cap = 60;
    // uniform: every listed action equally likely. kinds: first an action kind (pass, play, mana,
    // activate, ...) uniformly, then an action of that kind; it casts and activates far more often.
    // builder: every move is built part by part with a move_builder, each option equally likely.
    std::string policy = "uniform";
    // At one decision in this many (0: none), if the move_builder's moves can all be listed, legal_game_actions must
    // offer none that isn't among them.
    int compare = 0;
    // pairs: both decks hold eight copies of the same two cube cards and the mana for them. Game S + g plays
    // pair (S + g) modulo the number of pairs, so N consecutive games cover N pairs.
    bool pairs = false;
    int action_cap = 20000;
    int stall_cap = 3000;   // actions in one turn before the game counts as stuck
    std::string out = ".";
    std::string db = "cards.db";
    std::string replay;
};

const char* const decision_names[] = {
    "finished", "opening_hand", "advance", "replacement", "library_search", "library_look", "trigger",
    "priority", "attackers", "blockers", "combat_damage", "discard", "game_event", "hand_choice",
    "optional_choice", "color_choice", "mana_payment", "permanent_choice", "copy_targets"};

// The cards decks are built from: the implemented cube cards and the five basic lands.
struct card_pool {
    std::vector<card> cube;
    std::map<std::string, card> by_name;
    std::array<card, 5> basics;   // WUBRG
};

std::vector<std::string> implemented_names(const std::string& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("can't read " + path);
    std::vector<std::string> names;
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (!line.empty() && line.front() != '#') names.push_back(line);
    }
    return names;
}

card_pool load_pool(const options& opts, const std::string& implemented_path) {
    card_pool pool;
    const auto all = load_all_cards(opts.db);
    for (const auto& each : all)
        if (!each.is_face && !each.token) pool.by_name.emplace(each.card_name, each);
    for (const auto& name : implemented_names(implemented_path)) {
        // A faced card listed as "A // B" is A in the database.
        auto found = pool.by_name.find(name);
        if (found == pool.by_name.end()) found = pool.by_name.find(name.substr(0, name.find(" // ")));
        if (found == pool.by_name.end()) throw std::runtime_error("cube card not in the database: " + name);
        pool.cube.push_back(found->second);
    }
    // Plains, Island and Swamp aren't in the database: they are Forest with another land type.
    const auto forest = pool.by_name.find("Forest");
    if (forest == pool.by_name.end()) throw std::runtime_error("no Forest in the database");
    const char* names[] = {"Plains", "Island", "Swamp", "Mountain", "Forest"};
    const char* symbols[] = {"{W}", "{U}", "{B}", "{R}", "{G}"};
    for (int color = 0; color < 5; ++color) {
        const auto found = pool.by_name.find(names[color]);
        if (found != pool.by_name.end()) {
            pool.basics[static_cast<std::size_t>(color)] = found->second;
            continue;
        }
        card basic = forest->second;
        basic.id = -1 - color;
        basic.card_name = names[color];
        basic.subtypes = {names[color]};
        basic.produces = parse_mana_cost(symbols[color]);
        pool.basics[static_cast<std::size_t>(color)] = basic;
        pool.by_name[names[color]] = basic;
    }
    return pool;
}

// Two colors; 23 different cube cards within them (colorless ones too) and 17 of their basics.
std::vector<std::string> random_deck(const card_pool& pool, std::mt19937& rng) {
    std::array<int, 5> colors{0, 1, 2, 3, 4};
    std::shuffle(colors.begin(), colors.end(), rng);
    const color_mask allowed = (1u << colors[0]) | (1u << colors[1]);   // card_color bits are 1 << WUBRG index
    std::vector<const card*> candidates;
    for (const auto& each : pool.cube)
        if ((printed_colors(each) & ~allowed) == 0) candidates.push_back(&each);
    std::shuffle(candidates.begin(), candidates.end(), rng);
    std::vector<std::string> deck;
    for (std::size_t i = 0; i < candidates.size() && deck.size() < 23; ++i) deck.push_back(candidates[i]->card_name);
    const int first_basics = 8 + static_cast<int>(rng() % 2);
    while (deck.size() < 40) {
        const int color = static_cast<int>(deck.size()) < 23 + first_basics ? colors[0] : colors[1];
        deck.push_back(pool.basics[static_cast<std::size_t>(color)].card_name);
    }
    return deck;
}

// Eight copies each of the two cards of pair `number` (a card is also paired with itself), fast mana, and
// the basics of their colors.
std::vector<std::string> pair_deck(const card_pool& pool, unsigned number) {
    const std::size_t cards = pool.cube.size();
    std::size_t pair = number % (cards * (cards + 1) / 2), first = 0;
    while (pair >= cards - first) pair -= cards - first++;
    const card& a = pool.cube[first];
    const card& b = pool.cube[first + pair];
    std::vector<std::string> deck;
    for (const card* each : {&a, &b}) deck.insert(deck.end(), 8, each->card_name);
    if (pool.by_name.count("Black Lotus")) deck.insert(deck.end(), 4, "Black Lotus");
    if (pool.by_name.count("Sol Ring")) deck.insert(deck.end(), 3, "Sol Ring");
    std::vector<int> colors;
    for (int color = 0; color < 5; ++color)
        if ((printed_colors(a) | printed_colors(b)) & (1u << color)) colors.push_back(color);
    if (colors.empty()) colors = {0, 1, 2, 3, 4};
    for (std::size_t i = 0; deck.size() < 40; ++i)
        deck.push_back(pool.basics[static_cast<std::size_t>(colors[i % colors.size()])].card_name);
    return deck;
}

// A companion of the deck's colors, whenever one may go with the deck (each of them now and then).
std::string random_companion(const card_pool& pool, const std::vector<std::string>& deck, std::mt19937& rng) {
    std::vector<card> cards;
    color_mask colors = 0;
    for (const auto& name : deck) {
        cards.push_back(pool.by_name.at(name));
        colors |= printed_colors(cards.back());
    }
    std::vector<std::string> able{""};
    for (const auto& each : pool.cube)
        if (each.companion != card::companion_condition::none && (printed_colors(each) & ~colors) == 0 &&
            std::find(deck.begin(), deck.end(), each.card_name) == deck.end() && companion_problem(each, cards).empty())
            able.push_back(each.card_name);
    return able[rng() % able.size()];
}

companion_choices companion_cards(const card_pool& pool, const std::array<std::string, 2>& names) {
    companion_choices result;
    for (std::size_t seat = 0; seat < 2; ++seat)
        if (!names[seat].empty()) result[seat] = pool.by_name.at(names[seat]);
    return result;
}

std::vector<card> deck_cards(const card_pool& pool, const std::vector<std::string>& names) {
    std::vector<card> result;
    for (const auto& name : names) {
        const auto found = pool.by_name.find(name);
        if (found == pool.by_name.end()) throw std::runtime_error("unknown card in replay: " + name);
        result.push_back(found->second);
    }
    return result;
}

// Which state-based action is pending (for the failure message).
std::string pending_state_action(const Battle& b) {
    for (int seat = 0; seat < 2; ++seat) {
        const auto& p = b.players[seat];
        if (p.life <= 0) return "player " + std::to_string(seat) + " at " + std::to_string(p.life) + " life";
        if (p.drew_from_empty) return "player " + std::to_string(seat) + " drew from an empty library";
        for (const auto* zone : {&p.hand, &p.graveyard, &p.library})
            for (const auto& each : *zone)
                if (each.source->token) return "token " + each.source->card_name + " off the battlefield";
        for (const auto& each : p.battlefield) {
            const auto name = each.source->card_name + " (" + std::to_string(each.id) + ")";
            if (each.counter_count("+1/+1") > 0 && each.counter_count("-1/-1") > 0) return name + " has +1/+1 and -1/-1 counters";
            if (each.attached_to != 0) {
                const permanent* attached = find_permanent(b, each.attached_to);
                if (!attached || !current_has_type(b, *attached, card_type::creature) ||
                    current_has_type(b, each, card_type::creature))
                    return name + " is attached to " + std::to_string(each.attached_to) + ", which it can't be";
            }
            if (is_aura(b, each) && !aura_legally_attached(b, each))   // 704.5m
                return name + " is an Aura that enchants nothing it legally can";
            if (current_has_type(b, each, card_type::creature)) {
                const int toughness = current_toughness(b, each);
                if (toughness <= 0 || each.damage_marked >= toughness || each.hit_by_deathtouch)
                    return name + " should die: toughness " + std::to_string(toughness) + ", damage " +
                           std::to_string(each.damage_marked);
            }
            if (current_has_type(b, each, card_type::planeswalker) && each.counter_count("loyalty") <= 0)
                return name + " has no loyalty";
        }
    }
    return "legend rule";
}

// Broken invariants of a game state, or empty.
std::string check_state(const Battle& b, const std::set<int>& starting_cards) {
    if ((b.step == turn_step::game_over) != (b.winner != -1)) return "winner and game_over disagree";
    std::map<int, int> card_seen;   // card_identity::id -> times seen
    std::set<int> object_ids;
    std::string problem;
    const auto object = [&](int id, const card_identity& identity, const char* zone) {
        if (!object_ids.insert(id).second) problem = std::string("object ID ") + std::to_string(id) + " twice (" + zone + ")";
        ++card_seen[identity.id];
    };
    for (int seat = 0; seat < 2; ++seat) {
        const auto& p = b.players[seat];
        for (const auto& each : p.library) object(each.id, each.identity, "library");
        for (const auto& each : p.hand) object(each.id, each.identity, "hand");
        for (const auto& each : p.graveyard) object(each.id, each.identity, "graveyard");
        if (p.companion) object(p.companion->id, p.companion->identity, "companion");
        for (const auto& each : p.phased_out) object(each.id, each.identity, "phased out");
        for (const auto& each : p.battlefield) {
            object(each.id, each.identity, "battlefield");
            if (each.controller != seat) problem = each.source->card_name + " controlled by the wrong seat";
            if (each.damage_marked < 0) problem = each.source->card_name + " has negative damage";
            for (const auto& [kind, count] : each.counters)
                if (count < 0) problem = each.source->card_name + " has negative " + kind + " counters";
        }
        const auto& m = p.mana;
        if (m.white < 0 || m.blue < 0 || m.black < 0 || m.red < 0 || m.green < 0 || m.colorless < 0)
            problem = "negative mana in player " + std::to_string(seat) + "'s pool";
    }
    for (const auto& each : b.exile) object(each.id, each.identity, "exile");
    for (const auto& entry : b.priority.stack)
        if (entry.physical_card) ++card_seen[entry.physical_card->id];
    if (!problem.empty()) return problem;
    for (int id : starting_cards) {
        const int seen = card_seen.count(id) ? card_seen[id] : 0;
        if (seen != 1) return "card " + std::to_string(id) + " is in " + std::to_string(seen) + " places";
    }
    // When a player gets priority, state-based actions have already been checked (rule 117.5).
    if (current_decision(b).kind == decision_kind::priority) {
        Battle copy = b;
        if (check_state_based_actions(copy))
            return "a player has priority while state-based actions are pending: " + pending_state_action(b);
    }
    return {};
}

// A digest of the game state: what a replay must reach, and what listing actions must not change.
std::string digest(const Battle& b) {
    std::ostringstream out;
    out << b.turn_number << ' ' << b.active_player << ' ' << b.winner << ' ' << static_cast<int>(b.step) << ' '
        << b.next_object_id << ' ' << b.next_card_id << ' ' << b.priority.holder << ' ' << b.priority.one_pass << ' '
        << b.priority.recipient << ' ' << b.priority.pending.size() << ' ' << b.priority.resolving.has_value() << ' '
        << b.combat_declared << ' ' << b.continuous_effects.size() << ' ' << b.cast_permissions.size() << ' '
        << b.monarch;
    const auto objects = [&](const std::vector<card_instance>& zone) {
        out << '|';
        for (const auto& each : zone) out << ' ' << each.id << ':' << each.identity.id;
    };
    for (const auto& p : b.players) {
        out << '#' << p.life << ' ' << p.drew_from_empty << ' ' << p.lands_played_this_turn << ' ' << p.mana.white
            << p.mana.blue << p.mana.black << p.mana.red << p.mana.green << p.mana.colorless;
        objects(p.library);
        objects(p.hand);
        objects(p.graveyard);
        out << '|';
        for (const auto& each : p.battlefield) {
            out << ' ' << each.id << ':' << each.tapped << each.attacking << each.blocking_id << ':' << each.damage_marked
                << ':' << each.attached_to << ':' << each.transformed << each.prepared << ':' << each.enchanted_card
                << ':' << each.became_aura << each.returned_creature;
            for (const auto& [kind, count] : each.counters) out << kind << count;
        }
    }
    objects(b.exile);
    for (const auto& entry : b.priority.stack) out << '|' << entry.id << ' ' << entry.controller << ' ' << entry.targets.size();
    auto rng = b.rng;   // the generator's next outputs stand for its state
    out << '|' << rng() << ' ' << rng();
    return out.str();
}

struct game_record {
    unsigned seed = 0;
    std::array<std::vector<std::string>, 2> decks;
    std::array<std::string, 2> companions;   // empty: none
    game_setup setup;
    std::vector<game_action> log;
};

std::string replay_header(const game_record& game, const std::string& reason) {
    std::ostringstream out;
    out << "# fuzz_games failure: " << reason << "\n";
    out << "seed " << game.setup.seed << "\nstarting_player " << game.setup.starting_player << "\n";
    for (int seat = 0; seat < 2; ++seat) {
        out << "deck" << seat << ' ' << game.decks[static_cast<std::size_t>(seat)].size() << "\n";
        for (const auto& name : game.decks[static_cast<std::size_t>(seat)]) out << name << "\n";
    }
    for (std::size_t seat = 0; seat < 2; ++seat)
        if (!game.companions[seat].empty()) out << "companion" << seat << ' ' << game.companions[seat] << "\n";
    out << "actions\n";   // one per line, to the end of the file
    return out.str();
}

void write_replay(const std::string& path, const game_record& game, const std::string& reason) {
    std::ofstream out(path);
    out << replay_header(game, reason);
    for (const auto& action : game.log) out << format_game_action(action) << "\n";
}

std::optional<game_record> read_replay(const std::string& path, std::string& reason) {
    std::ifstream in(path);
    if (!in) return std::nullopt;
    game_record game;
    std::string line, word;
    std::getline(in, line);
    reason = line;
    int count = 0;
    if (!(in >> word >> game.setup.seed) || word != "seed") return std::nullopt;
    if (!(in >> word >> game.setup.starting_player) || word != "starting_player") return std::nullopt;
    for (int seat = 0; seat < 2; ++seat) {
        if (!(in >> word >> count) || word != "deck" + std::to_string(seat)) return std::nullopt;
        std::getline(in, line);
        for (int i = 0; i < count && std::getline(in, line); ++i) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            game.decks[static_cast<std::size_t>(seat)].push_back(line);
        }
    }
    while (in >> word && (word == "companion0" || word == "companion1")) {
        std::getline(in >> std::ws, line);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        game.companions[word == "companion1"] = line;
    }
    if (word != "actions") return std::nullopt;
    std::getline(in, line);
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        const auto action = parse_game_action(line);
        if (!action) return std::nullopt;
        game.log.push_back(*action);
    }
    return game;
}

std::set<int> card_identities(const Battle& b) {
    std::set<int> ids;
    for (const auto& p : b.players) {
        for (const auto& each : p.library) ids.insert(each.identity.id);
        for (const auto& each : p.hand) ids.insert(each.identity.id);
        if (p.companion) ids.insert(p.companion->identity.id);
    }
    return ids;
}

// The game being played, for the watchdog. Its actions are also appended to a journal file as
// they are chosen (flushed each time), so a crash that kills the process still leaves
// DIR/running-<seed>.txt to replay. current_mutex guards the game, the journal and its path
// between the main thread and the watchdog; the crash handler takes no lock and only writes
// crash_message, prepared when the journal opens.
std::mutex current_mutex;
const game_record* current_game = nullptr;
std::FILE* journal = nullptr;
std::string journal_path;
std::string current_out;
std::atomic<long long> heartbeat{0};
char crash_message[1024] = "\ncrash: fatal signal outside a game\n";
volatile std::sig_atomic_t crash_message_length = 0;

std::string failure_path(unsigned seed) { return current_out + "/fail-" + std::to_string(seed) + ".txt"; }

void open_journal(const game_record& game) {
    journal_path = current_out + "/running-" + std::to_string(game.seed) + ".txt";
    const auto message = "\ncrash: fatal signal in game seed " + std::to_string(game.seed) + "; replay with --replay " +
                         journal_path + "\n";
    crash_message_length = 0;
    const std::size_t length = std::min(message.size(), sizeof crash_message - 1);
    message.copy(crash_message, length);
    crash_message[length] = '\0';
    crash_message_length = static_cast<std::sig_atomic_t>(length);
    journal = std::fopen(journal_path.c_str(), "w");
    if (!journal) return;
    const auto header = replay_header(game, "crash: the process died during this game");
    std::fputs(header.c_str(), journal);
    std::fflush(journal);
}

void journal_action(const game_action& action) {
    const auto line = format_game_action(action) + "\n";
    std::lock_guard<std::mutex> lock(current_mutex);
    if (!journal) return;
    std::fputs(line.c_str(), journal);
    std::fflush(journal);
}

void close_journal() {
    if (!journal) return;
    std::fclose(journal);
    journal = nullptr;
    std::remove(journal_path.c_str());
}

// Keeps the journal as the game's failure file.
void keep_journal(const char* reason) {
    if (!current_game || !journal) return;
    std::fclose(journal);
    journal = nullptr;
    const auto path = failure_path(current_game->seed);
    std::remove(path.c_str());
    std::rename(journal_path.c_str(), path.c_str());
    std::cerr << "\n" << reason << " in game seed " << current_game->seed << "; replay written to " << path << "\n";
}

// Only async-signal-safe work: write a message prepared in advance, then leave. The journal
// (DIR/running-<seed>.txt) has every action so far and is kept as the replay.
void on_crash(int) {
    const auto length = crash_message_length;
    if (length > 0) {
        [[maybe_unused]] const auto written = write(2, crash_message, static_cast<unsigned>(length));
    } else {
        static const char fallback[] = "\ncrash: fatal signal outside a game\n";
        [[maybe_unused]] const auto written = write(2, fallback, sizeof fallback - 1);
    }
    _exit(3);
}

long compared = 0, too_many = 0;

struct outcome {
    std::string failure;   // empty if the game was clean
    enum { won, drawn, turn_capped, action_capped, failed } kind = failed;
    std::size_t actions = 0;
    int turns = 0;
};

// Moves are the same if they lead to the same game.
std::string compare_lists(const Battle& b, const std::vector<game_action>& listed) {
    const auto built = engine_detail::every_built_move(b, false, 1500);
    if (!built) { ++too_many; return {}; }
    const auto after = [&](const game_action& action) {
        Battle next = b;
        if (!apply_game_action(next, action)) return std::string();
        return engine_detail::loop_state(next);
    };
    std::set<std::string> reached;
    for (const auto& each : *built) reached.insert(after(each));
    ++compared;
    for (const auto& each : listed)
        if (!reached.count(after(each))) return "not built: " + format_game_action(each) + " (of " + std::to_string(built->size()) + " built)";
    return {};
}

outcome play(const card_pool& pool, const options& opts, unsigned seed, std::map<std::string, long>& decisions) {
    game_record game;
    game.seed = seed;
    std::mt19937 rng(seed * 2654435761u + 17u);
    game.decks[0] = opts.pairs ? pair_deck(pool, seed) : random_deck(pool, rng);
    game.decks[1] = opts.pairs ? game.decks[0] : random_deck(pool, rng);
    game.setup = {{deck_cards(pool, game.decks[0]), deck_cards(pool, game.decks[1])}, seed, static_cast<int>(seed % 2)};
    if (!opts.pairs)
        for (std::size_t seat = 0; seat < 2; ++seat) game.companions[seat] = random_companion(pool, game.decks[seat], rng);
    game.setup.companions = companion_cards(pool, game.companions);
    {
        std::lock_guard<std::mutex> lock(current_mutex);
        current_game = &game;
        open_journal(game);
    }
    outcome result;
    const auto fail = [&](const std::string& reason) {
        result.failure = reason;
        result.kind = outcome::failed;
        write_replay(failure_path(seed), game, reason);
    };
    Battle b;
    try {
        start_battle(b, game.setup.decks[0], game.setup.decks[1], game.setup.seed, game.setup.starting_player, game.setup.companions);
        const auto starting_cards = card_identities(b);
        int turn = b.turn_number;
        int actions_this_turn = 0;
        while (b.step != turn_step::game_over) {
            if (b.turn_number > opts.turn_cap) { result.kind = outcome::turn_capped; break; }
            if (static_cast<int>(game.log.size()) >= opts.action_cap) { result.kind = outcome::action_capped; break; }
            if (b.turn_number != turn) { turn = b.turn_number; actions_this_turn = 0; }
            if (++actions_this_turn > opts.stall_cap) {
                fail("no progress: " + std::to_string(opts.stall_cap) + " actions in turn " + std::to_string(turn));
                break;
            }
            const auto decision = current_decision(b);
            ++decisions[decision_names[static_cast<int>(decision.kind)]];
            const auto before = digest(b);
            const auto choices = legal_game_actions(b);
            if (digest(b) != before) {
                fail("illegal state: listing the legal actions changed the game");
                break;
            }
            if (choices.empty()) {
                fail(std::string("stuck: no legal action for decision ") + decision_names[static_cast<int>(decision.kind)] +
                     " of player " + std::to_string(decision.player));
                break;
            }
            std::size_t pick = rng() % choices.size();
            if (opts.policy == "kinds") {
                std::vector<std::size_t> kinds;
                for (const auto& each : choices)
                    if (std::find(kinds.begin(), kinds.end(), each.payload.index()) == kinds.end())
                        kinds.push_back(each.payload.index());
                const auto kind = kinds[rng() % kinds.size()];
                std::vector<std::size_t> of_kind;
                for (std::size_t i = 0; i < choices.size(); ++i)
                    if (choices[i].payload.index() == kind) of_kind.push_back(i);
                pick = of_kind[rng() % of_kind.size()];
            }
            if (opts.compare > 0 && rng() % static_cast<unsigned>(opts.compare) == 0)
                if (const auto problem = compare_lists(b, choices); !problem.empty()) {
                    fail(problem);
                    break;
                }
            game_action built{};
            if (opts.policy == "builder") {
                move_builder build(b);
                while (!build.finished()) {
                    std::size_t option = rng() % build.options().size();
                    const auto& whole = build.options()[option].whole;   // pass less often
                    if (whole && std::holds_alternative<pass_action>(whole->payload)) option = rng() % build.options().size();
                    build.choose(option);
                }
                built = build.action();
                if (digest(b) != before) {
                    fail("illegal state: building a move changed the game");
                    break;
                }
            }
            const auto& chosen = opts.policy == "builder" ? built : choices[pick];
            game.log.push_back(chosen);
            journal_action(chosen);
            ++heartbeat;
            if (!apply_game_action(b, chosen)) {
                fail("listed action refused: " + format_game_action(chosen));
                break;
            }
            if (const auto problem = check_state(b, starting_cards); !problem.empty()) {
                fail("illegal state: " + problem);
                break;
            }
        }
        if (b.step == turn_step::game_over) result.kind = b.winner == draw_result ? outcome::drawn : outcome::won;
        if (result.failure.empty()) {   // the log, as written to a replay file, replays to the same game
            std::vector<game_action> logged;
            std::string unparsed;
            for (std::size_t i = 0; i < game.log.size() && unparsed.empty(); ++i) {
                const auto line = format_game_action(game.log[i]);
                if (const auto parsed = parse_game_action(line)) logged.push_back(*parsed);
                else unparsed = "action text: action " + std::to_string(i) + " doesn't parse back: " + line;
            }
            if (!unparsed.empty()) {
                fail(unparsed);
            } else {
                Battle replayed;
                const auto rejected = replay_game(replayed, game.setup, logged);
                if (rejected) fail("replay_game refused action " + std::to_string(*rejected) + " of its own log");
                else if (digest(replayed) != digest(b)) fail("illegal state: the replay reached a different game");
            }
        }
    } catch (const std::exception& error) {
        fail(std::string("exception: ") + error.what());
    }
    result.actions = game.log.size();
    result.turns = b.turn_number;
    std::lock_guard<std::mutex> lock(current_mutex);
    close_journal();
    current_game = nullptr;
    return result;
}

int replay(const card_pool& pool, const options& opts) {
    std::string reason;
    const auto game = read_replay(opts.replay, reason);
    if (!game) {
        std::cerr << "can't read replay " << opts.replay << "\n";
        return 2;
    }
    std::cout << reason << "\n";
    game_setup setup = game->setup;
    setup.decks = {deck_cards(pool, game->decks[0]), deck_cards(pool, game->decks[1])};
    setup.companions = companion_cards(pool, game->companions);
    Battle b;
    try {
        const auto rejected = replay_game(b, setup, game->log);
        if (rejected) {
            std::cout << "replay_game refused action " << *rejected << ": " << format_game_action(game->log[*rejected]) << "\n";
            return 1;
        }
        Battle start;
        start_battle(start, setup.decks[0], setup.decks[1], setup.seed, setup.starting_player, setup.companions);
        if (const auto problem = check_state(b, card_identities(start)); !problem.empty()) {
            std::cout << "reproduced: illegal state: " << problem << "\n";
            return 1;
        }
        const auto decision = current_decision(b);
        if (decision.kind != decision_kind::finished && legal_game_actions(b).empty()) {
            std::cout << "reproduced: no legal action for decision " << decision_names[static_cast<int>(decision.kind)]
                      << " of player " << decision.player << "\n";
            return 1;
        }
        std::cout << "replayed " << game->log.size() << " actions to turn " << b.turn_number << " with no failure\n";
        return 0;
    } catch (const std::exception& error) {
        std::cout << "reproduced: exception: " << error.what() << "\n";
        return 1;
    }
}

bool parse_args(int argc, char* argv[], options& opts) {
    for (int i = 1; i < argc; ++i) {
        const std::string flag = argv[i];
        if (i + 1 >= argc) return false;
        const std::string value = argv[++i];
        if (flag == "--games") opts.games = std::stoi(value);
        else if (flag == "--first") opts.first = std::stoi(value);
        else if (flag == "--seed") opts.seed = static_cast<unsigned>(std::stoul(value));
        else if (flag == "--turns") opts.turn_cap = std::stoi(value);
        else if (flag == "--actions") opts.action_cap = std::stoi(value);
        else if (flag == "--out") opts.out = value;
        else if (flag == "--db") opts.db = value;
        else if (flag == "--replay") opts.replay = value;
        else if (flag == "--decks" && (value == "random" || value == "pairs")) opts.pairs = value == "pairs";
        else if (flag == "--policy" && (value == "uniform" || value == "kinds" || value == "builder")) opts.policy = value;
        else if (flag == "--compare") opts.compare = std::stoi(value);
        else return false;
    }
    return true;
}
}

int main(int argc, char* argv[]) {
    options opts;
    try {
        if (!parse_args(argc, argv, opts)) {
            std::cerr << "usage: fuzz_games [--games N] [--first K] [--seed S] [--turns T] [--actions A] "
                         "[--out DIR] [--db PATH] [--policy uniform|kinds|builder] [--decks random|pairs] [--compare N] | --replay FILE\n";
            return 2;
        }
        // cube_implemented.txt sits in the source directory, next to the build directory.
        const char* implemented = std::getenv("CUBE_IMPLEMENTED");
        const auto pool = load_pool(opts, implemented ? implemented : "../cube_implemented.txt");
        if (!opts.replay.empty()) return replay(pool, opts);

        current_out = opts.out;
        std::signal(SIGSEGV, on_crash);
        std::signal(SIGABRT, on_crash);
        std::signal(SIGFPE, on_crash);
        std::signal(SIGILL, on_crash);
        std::atomic<bool> done{false};
        std::thread watchdog([&] {   // one action or listing taking two minutes is a hang
            long long last = -1;
            int quiet = 0;
            while (!done) {
                std::this_thread::sleep_for(std::chrono::seconds(1));
                const long long now = heartbeat;
                quiet = now == last ? quiet + 1 : 0;
                last = now;
                if (quiet >= 120) {
                    std::lock_guard<std::mutex> lock(current_mutex);
                    keep_journal("hang: no action for two minutes");
                    std::_Exit(4);
                }
            }
        });

        std::map<std::string, long> decisions;
        std::map<std::string, int> failures;
        int counts[5] = {};
        std::size_t total_actions = 0;
        const auto started = std::chrono::steady_clock::now();
        for (int g = opts.first; g < opts.first + opts.games; ++g) {
            const unsigned seed = opts.seed + static_cast<unsigned>(g);
            const auto result = play(pool, opts, seed, decisions);
            ++counts[result.kind];
            total_actions += result.actions;
            if (!result.failure.empty()) {
                std::cout << "FAIL seed " << seed << ": " << result.failure << "\n";
                ++failures[result.failure.substr(0, result.failure.find(':'))];
            }
        }
        done = true;
        watchdog.join();
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
        std::cout << "games " << opts.games << " (seeds " << opts.seed + static_cast<unsigned>(opts.first) << ".."
                  << opts.seed + static_cast<unsigned>(opts.first + opts.games - 1) << "): " << counts[outcome::won]
                  << " won, " << counts[outcome::drawn] << " drawn, " << counts[outcome::turn_capped]
                  << " turn-capped, " << counts[outcome::action_capped] << " action-capped, "
                  << counts[outcome::failed] << " failed; " << total_actions << " actions in " << seconds << " s\n";
        std::cout << "decisions:";
        for (const auto& [kind, count] : decisions) std::cout << ' ' << kind << '=' << count;
        std::cout << "\n";
        if (opts.compare > 0) std::cout << "decisions compared: " << compared << ", with too many moves: " << too_many << "\n";
        for (const auto& [kind, count] : failures) std::cout << "failures " << kind << ": " << count << "\n";
        return counts[outcome::failed] == 0 ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << "\n";
        return 2;
    }
}
