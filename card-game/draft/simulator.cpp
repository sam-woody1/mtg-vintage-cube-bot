#include "simulator.h"
#include "sqlite3.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <deque>
#include <fstream>
#include <future>
#include <numeric>
#include <ostream>
#include <random>
#include <set>
#include <thread>

namespace draft {
namespace {
constexpr std::size_t remembered = 12;    // decisions an agent is reminded of
constexpr int fresh_starts = 5;           // times one decision may be spent on building a move
constexpr int attempts = 4;               // answers to one question before the draft is paused

std::uint32_t mix(std::uint32_t seed, const std::string& text) {   // FNV-1a
    std::uint32_t hash = 2166136261u ^ (seed * 2654435761u);
    for (const char c : text) hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
    return hash ^ (hash >> 15);
}
template <class T> void shuffle(std::vector<T>& items, std::uint32_t seed) {
    std::mt19937 rng(seed);
    for (std::size_t i = items.size(); i > 1; --i) std::swap(items[i - 1], items[rng() % i]);
}

struct seat_state {
    std::unique_ptr<agent> player;
    std::string log, notes;   // the two halves of its notebook
    std::map<int, std::pair<std::vector<std::string>, std::string>> packs;   // this round's packs as it saw them, and what it took, by pick
    std::deque<memory_entry> recent;
    std::vector<card_ref> pool, deck;
    std::optional<card> companion;
    answer built;             // the deck as numbers of the pool; sideboarding changes all three until the match is over
    seat_result result;
    std::set<int> met;
};

struct context {
    const run_options& options;
    recorder* record;
    std::vector<seat_state>& seats;
    std::mutex log_mutex{};

    void log(const std::string& line) {
        if (!options.log) return;
        std::lock_guard<std::mutex> lock(log_mutex);
        *options.log << line << std::endl;
    }

    // Puts a question to a seat until the answer is one it may give. `check` says what is wrong with an answer (empty:
    // nothing) and `describe` what was chosen.
    template <class Question, class Ask, class Check, class Describe>
    answer ask(int seat, Question& q, decision_record what, const std::string& when, Ask call, Check check, Describe describe, bool remember = true) {
        auto& state = seats[static_cast<std::size_t>(seat)];
        q.seat = seat;
        q.rules = options.rules;
        q.seed = mix(options.seed + 7919u * static_cast<unsigned>(seat), q.key);
        q.log = state.log;
        q.notes = state.notes;
        q.recent.assign(state.recent.begin(), state.recent.end());
        answer given;
        const auto old = record ? record->saved(seat, q.key) : std::nullopt;
        if (old) {
            given = old->given;
            if (old->options != static_cast<int>(what.options.size()) || !check(given).empty())
                throw std::runtime_error("the saved draft doesn't fit this version of the engine (seat " + std::to_string(seat) + ", " + q.key + ")");
        } else {
            const auto began = std::chrono::steady_clock::now();
            std::vector<model_call> calls;
            for (int attempt = 1;; ++attempt) {
                try {
                    given = call(*state.player, q);
                } catch (agent_unavailable& error) {
                    calls.insert(calls.end(), error.calls.begin(), error.calls.end());
                    if (record) record->failed_calls(seat, q.key, calls);
                    throw agent_unavailable("seat " + std::to_string(seat) + ": " + error.what());
                }
                calls.insert(calls.end(), std::make_move_iterator(given.calls.begin()), std::make_move_iterator(given.calls.end()));
                given.calls.clear();
                q.problem = check(given);
                if (q.problem.empty()) break;
                if (attempt == attempts) {
                    if (record) record->failed_calls(seat, q.key, calls);
                    throw agent_unavailable("seat " + std::to_string(seat) + " gave " + std::to_string(attempts) + " answers that can't be used; the last: " + q.problem);
                }
            }
            what.seat = seat;
            what.key = q.key;
            what.calls = std::move(calls);
            what.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - began).count();
            what.chosen = describe(given);
            if (record) record->decision(what, given, options.full_record);
        }
        if (given.notes) state.notes = *given.notes;
        if (remember) recall(seat, {when, describe(given), given.thoughts});
        if (record && what.phase == "game" && given.notes) save_notebook(seat);
        return given;
    }

    void recall(int seat, memory_entry entry) {
        auto& recent = seats[static_cast<std::size_t>(seat)].recent;
        recent.push_back(std::move(entry));
        if (recent.size() > remembered) recent.pop_front();
    }

    void save_notebook(int seat) {
        const auto& state = seats[static_cast<std::size_t>(seat)];
        if (record) record->notebook(seat, state.log + "\n## My notes\n\n" + (state.notes.empty() ? "(none)" : state.notes) + "\n");
    }
};

std::vector<std::string> names_of(const std::vector<card_ref>& cards) {
    std::vector<std::string> names;
    for (const card& each : cards) names.push_back(each.card_name);
    return names;
}
std::vector<std::string> texts_of(const std::vector<card_ref>& cards) {
    std::vector<std::string> texts;
    for (const card& each : cards) texts.push_back(card_text(each));
    return texts;
}
std::string joined(const std::vector<std::string>& lines, const char* between = "\n") {
    std::string out;
    for (const auto& each : lines) out += (out.empty() ? "" : between) + each;
    return out;
}

// Runs work(0) .. work(count - 1) on at most `threads` threads. All of them get to end before the first error is thrown.
template <class Work> void side_by_side(int count, int threads, Work work) {
    std::vector<std::exception_ptr> errors(static_cast<std::size_t>(count));
    std::atomic<int> next{0};
    const auto run = [&] {
        for (int i; (i = next++) < count;) {
            try { work(i); } catch (...) { errors[static_cast<std::size_t>(i)] = std::current_exception(); }
        }
    };
    std::vector<std::thread> workers;
    for (int i = 1; i < std::min(count, threads); ++i) workers.emplace_back(run);
    run();
    for (auto& each : workers) each.join();
    for (const auto& each : errors) if (each) std::rethrow_exception(each);
}

// The start of a notebook: who and where the agent is.
std::string first_page(const run_options& options, int seat) {
    const auto& settings = options.seats[static_cast<std::size_t>(seat)].settings;
    const int seats = options.rules.seats;
    const auto model = settings["model"].as_text(), effort = settings["effort"].as_text(), kind = settings["kind"].as_text();
    return "# Draft notebook of seat " + std::to_string(seat) + "\n\nSeat: " + std::to_string(seat) + " of " + std::to_string(seats) + " (counted from 0)\nModel: " +
           (model.empty() ? kind : model + " (" + kind + ")") + (effort.empty() ? "" : ", " + effort + " effort") + "\nPasses to seat " + std::to_string((seat + 1) % seats) +
           " in odd packs and to seat " + std::to_string((seat + seats - 1) % seats) + " in even packs\n";
}

// Writes a pick in the draft log: what was in the pack, what was taken and why.
void log_pick(seat_state& state, int seats, int pack, int pick, const std::vector<std::string>& cards, const std::string& taken, const std::string& thoughts) {
    if (pick == 1) state.packs.clear();
    state.log += "\n## Pack " + std::to_string(pack) + ", pick " + std::to_string(pick) + "\n\nIn the pack (" + std::to_string(cards.size()) + "): " + joined(cards, "; ") + "\n";
    if (const auto before = state.packs.find(pick - seats); before != state.packs.end()) {
        std::vector<std::string> gone;
        for (const auto& name : before->second.first)
            if (name != before->second.second && std::find(cards.begin(), cards.end(), name) == cards.end()) gone.push_back(name);
        state.log += "Seen before at pick " + std::to_string(pick - seats) + "; the others took: " + joined(gone, "; ") + "\n";
    }
    state.log += "Took: " + taken + "\nWhy: " + (thoughts.empty() ? "(nothing written)" : thoughts) + "\n";
    state.packs[pick] = {cards, taken};
}

void draft_cards(context& run, const card_pool& pool) {
    const auto& rules = run.options.rules;
    const auto needed = static_cast<std::size_t>(rules.seats * rules.packs * rules.pack_size);
    std::map<std::string, card_ref> by_name;
    for (const auto* cards : {&pool.cube, &pool.others})
        for (const auto& each : *cards) by_name.emplace(each->card_name, each);
    std::vector<card_ref> cube;
    for (const auto& name : run.options.cards.empty() ? deal(pool, run.options.seed, rules) : run.options.cards) {
        const auto found = by_name.find(name);
        if (found == by_name.end()) throw std::runtime_error("a card of this draft is no longer in the cube: " + name);
        cube.push_back(found->second);
    }
    if (cube.size() < needed) throw std::runtime_error("this draft was dealt too few cards");
    for (int seat = 0; seat < rules.seats; ++seat) { run.seats[static_cast<std::size_t>(seat)].log = first_page(run.options, seat); run.save_notebook(seat); }
    std::size_t at = 0;
    for (int pack = 1; pack <= rules.packs; ++pack) {
        std::vector<std::vector<card_ref>> packs(static_cast<std::size_t>(rules.seats));
        for (auto& each : packs) for (int i = 0; i < rules.pack_size; ++i) each.push_back(cube[at++]);
        // Everyone picks at the same time, and waits only for the neighbor who still has the next pack.
        std::mutex mutex;
        std::condition_variable passed_on;
        std::vector<int> done(static_cast<std::size_t>(rules.seats));
        bool stopped = false;
        const auto pick_all = [&](int seat) {
            const auto neighbor = static_cast<std::size_t>(((pack % 2 ? seat - 1 : seat + 1) + rules.seats) % rules.seats);
            for (int pick = 1; pick <= rules.pack_size; ++pick) {
                {
                    std::unique_lock<std::mutex> lock(mutex);
                    passed_on.wait(lock, [&] { return stopped || done[neighbor] >= pick - 1; });
                    if (stopped) return;
                }
                const auto hand_on = [&] {
                    { std::lock_guard<std::mutex> lock(mutex); ++done[static_cast<std::size_t>(seat)]; }
                    passed_on.notify_all();
                };
                // Packs go to the left, then to the right, and so on.
                const int moved = (pick - 1) % rules.seats;
                auto& cards = packs[static_cast<std::size_t>(((pack % 2 ? seat - moved : seat + moved) + rules.seats) % rules.seats)];
                auto& state = run.seats[static_cast<std::size_t>(seat)];
                if (cards.size() == 1) {   // nothing to ask
                    if (run.record) run.record->pick(seat, pack, pick, names_of(cards), cards.front()->card_name);
                    state.result.picks.push_back(cards.front()->card_name);
                    state.pool.push_back(cards.front());
                    log_pick(state, rules.seats, pack, pick, names_of(cards), cards.front()->card_name, "It was the only card left.");
                    run.save_notebook(seat);
                    cards.clear();
                    hand_on();
                    continue;
                }
                pick_question q;
                q.key = "pick:" + std::to_string(pack) + ":" + std::to_string(pick);
                q.pack = pack;
                q.pick = pick;
                q.cards = cards;
                q.pool = state.pool;
                decision_record what;
                what.phase = what.kind = "pick";
                what.number = (pack - 1) * rules.pack_size + pick;
                what.options = names_of(cards);
                what.state = "Pack " + std::to_string(pack) + ", pick " + std::to_string(pick) + "\n\nIn the pack:\n" + joined(texts_of(cards)) + "\n\nPicked so far:\n" + joined(names_of(state.pool), ", ");
                const auto given = run.ask(seat, q, std::move(what), "pack " + std::to_string(pack) + " pick " + std::to_string(pick),
                    [](agent& a, const pick_question& question) { return a.pick(question); },
                    [&](const answer& a) { return a.choice >= 0 && a.choice < static_cast<int>(cards.size()) ? std::string() : "the pick must be a number from the list"; },
                    [&](const answer& a) { return cards[static_cast<std::size_t>(a.choice)]->card_name; });
                const auto chosen = cards.begin() + given.choice;
                if (run.record) run.record->pick(seat, pack, pick, names_of(cards), (*chosen)->card_name);
                state.result.picks.push_back((*chosen)->card_name);
                state.pool.push_back(*chosen);
                log_pick(state, rules.seats, pack, pick, names_of(cards), (*chosen)->card_name, given.thoughts);
                run.save_notebook(seat);
                cards.erase(chosen);
                hand_on();
            }
        };
        side_by_side(rules.seats, rules.seats, [&](int seat) {
            try { pick_all(seat); } catch (...) {
                { std::lock_guard<std::mutex> lock(mutex); stopped = true; }
                passed_on.notify_all();
                throw;
            }
        });
        run.log("pack " + std::to_string(pack) + " of " + std::to_string(rules.packs) + " drafted");
    }
}

// A deck given as numbers of the pool and basic lands.
std::vector<card_ref> deck_of(const std::vector<card_ref>& pool, const std::array<card_ref, 5>& basics, const answer& a) {
    std::vector<card_ref> deck;
    for (int i : a.main) deck.push_back(pool[static_cast<std::size_t>(i)]);
    for (std::size_t i = 0; i < 5; ++i) deck.insert(deck.end(), static_cast<std::size_t>(a.basics[i]), basics[i]);
    return deck;
}
// What is wrong with it (empty: nothing).
std::string deck_problem(const std::vector<card_ref>& pool, const std::array<card_ref, 5>& basics, int needed, const answer& a) {
    const std::set<int> once(a.main.begin(), a.main.end());
    if (once.size() != a.main.size()) return "a card from the pool may be used only once";
    if (!once.empty() && (*once.begin() < 0 || *once.rbegin() >= static_cast<int>(pool.size()))) return "main must be numbers from the pool";
    int size = static_cast<int>(a.main.size());
    for (int each : a.basics) { if (each < 0 || each > 100) return "basic land counts must be 0 or more"; size += each; }
    if (size < needed) return "the deck has " + std::to_string(size) + " cards and needs at least " + std::to_string(needed);
    if (a.companion < 0) return {};
    if (a.companion >= static_cast<int>(pool.size()) || once.count(a.companion)) return "the companion must be a card of the pool that isn't in the deck, or -1";
    std::vector<card> deck;
    for (const card& each : deck_of(pool, basics, a)) deck.push_back(each);
    return companion_problem(pool[static_cast<std::size_t>(a.companion)], deck);
}
std::string deck_text(const std::vector<card_ref>& pool, const std::array<card_ref, 5>& basics, const answer& a) {
    std::map<std::string, int> counts;
    for (const card& each : deck_of(pool, basics, a)) ++counts[each.card_name];
    std::vector<std::string> parts;
    for (const auto& [name, count] : counts) parts.push_back((count > 1 ? std::to_string(count) + " " : "") + name);
    return joined(parts, "; ") + (a.companion < 0 ? "" : "; companion: " + pool[static_cast<std::size_t>(a.companion)]->card_name);
}
void use_deck(seat_state& state, const std::array<card_ref, 5>& basics, const answer& a) {
    state.built = {};
    state.built.main = a.main;
    state.built.basics = a.basics;
    state.built.companion = a.companion;
    state.deck = deck_of(state.pool, basics, a);
    state.companion.reset();
    if (a.companion >= 0) state.companion = state.pool[static_cast<std::size_t>(a.companion)].get();
}

void build_decks(context& run, const card_pool& pool) {
    const auto& rules = run.options.rules;
    side_by_side(rules.seats, rules.seats, [&](int seat) {
        auto& state = run.seats[static_cast<std::size_t>(seat)];
        deck_question q;
        q.key = "deck";
        q.pool = state.pool;
        decision_record what;
        what.phase = what.kind = "deck";
        what.options = names_of(state.pool);
        what.state = "Card pool:\n" + joined(texts_of(state.pool));
        const auto given = run.ask(seat, q, std::move(what), "deck building", [](agent& a, const deck_question& question) { return a.build(question); },
            [&](const answer& a) { return deck_problem(state.pool, pool.basics, rules.deck_size, a); },
            [&](const answer& a) { return deck_text(state.pool, pool.basics, a); });
        use_deck(state, pool.basics, given);
        state.result.deck = names_of(state.deck);
        std::vector<std::string> side;
        for (std::size_t i = 0; i < state.pool.size(); ++i) if (std::find(given.main.begin(), given.main.end(), static_cast<int>(i)) == given.main.end()) side.push_back(state.pool[i]->card_name);
        state.log += "\n## Deck\n\nMain deck (" + std::to_string(state.deck.size()) + "): " + state.recent.back().choice + "\nSideboard: " + joined(side, "; ") + (state.companion ? "\nCompanion (one of the sideboard): " + state.companion->card_name : "") + "\nWhy: " + (given.thoughts.empty() ? "(nothing written)" : given.thoughts) + "\n";
        if (run.record) run.record->deck(seat, state.result.deck, side);
        run.save_notebook(seat);
    });
    run.log("decks built");
}

// Whether there is more to do than the listed options show, for an agent that builds moves.
bool more_to_build(const Battle& b) {
    const move_builder build(b);
    if (build.finished()) return false;
    return std::any_of(build.options().begin(), build.options().end(), [](const move_option& each) {
        return !each.whole || !(std::holds_alternative<pass_action>(each.whole->payload) || std::holds_alternative<mana_action>(each.whole->payload));
    });
}

// "Pass until ...": what an agent asked for when it passed.
struct waiting {
    std::string until;
    int turn = 0;
    turn_step step = turn_step::untap;
    std::set<int> seen;   // what was on the stack
    bool holds(const player_view& view) const {
        if (until.empty()) return false;
        const bool moved = view.turn_number != turn || view.step != step;
        if (until == "end_of_turn" ? view.turn_number != turn : moved && view.active_player == view.viewer && (view.step == turn_step::main1 || view.step == turn_step::main2)) return false;
        return std::all_of(view.stack.begin(), view.stack.end(), [&](const auto& each) { return each.controller == view.viewer || seen.count(each.id) > 0; });
    }
};

struct table {   // one game and who sits at it
    context& run;
    std::array<int, 2> seats;   // engine seat -> draft seat
    std::string key;            // "game:MATCH:NUMBER"
    game_question base{};       // match, game, wins and losses are seat 0's
    int game_id = 0;
    std::array<std::vector<std::string>, 2> events{};   // when it is over: what each player saw since their last decision
};

played_game play(table& at, unsigned seed, int first) {
    context& run = at.run;
    played_game result;
    std::array<std::vector<card>, 2> decks;
    for (std::size_t i = 0; i < 2; ++i) for (const card& each : run.seats[static_cast<std::size_t>(at.seats[i])].deck) decks[i].push_back(each);
    Battle b;
    start_battle(b, decks[0], decks[1], seed, first, {run.seats[static_cast<std::size_t>(at.seats[0])].companion, run.seats[static_cast<std::size_t>(at.seats[1])].companion});
    std::array<player_view, 2> views{view_for(b, 0), view_for(b, 1)};
    std::array<std::vector<std::string>, 2> events;
    std::array<waiting, 2> wait;
    std::array<int, 2> asked{};
    std::vector<move_record> moves;
    const auto apply = [&](const option& chosen, int player, bool automatic) {
        for (std::size_t i = 0; i < chosen.steps.size(); ++i) {
            const auto& step = chosen.steps[i];
            if (run.record)
                moves.push_back({player < 0 ? -1 : at.seats[static_cast<std::size_t>(player)], b.turn_number, step_name(b.step), format_game_action(step),
                                 i + 1 == chosen.steps.size() ? chosen.text : "(making mana)", automatic});
            if (!apply_game_action(b, step)) throw std::logic_error("the engine refused a listed action: " + format_game_action(step));
            ++result.moves;
        }
        for (int viewer = 0; viewer < 2; ++viewer) {
            const auto v = static_cast<std::size_t>(viewer);
            auto now = view_for(b, viewer);
            for (auto& each : events_between(views[v], now)) events[v].push_back(std::move(each));
            if (events[v].size() > 300) events[v].erase(events[v].begin(), events[v].end() - 250);
            views[v] = std::move(now);
        }
    };
    while (b.step != turn_step::game_over) {
        if (run.options.max_moves > 0 && result.moves >= run.options.max_moves) {
            if (run.options.draw_at_limit) break;
            throw agent_unavailable("a game between seats " + std::to_string(at.seats[0]) + " and " + std::to_string(at.seats[1]) + " has " + std::to_string(result.moves) + " moves and may be going in circles");
        }
        const auto decision = current_decision(b);
        if (decision.player < 0) {
            const auto automatic = legal_game_actions(b);
            if (automatic.empty()) throw std::logic_error("the game is stuck");
            apply({{automatic.front()}, "(automatic)"}, -1, true);
            continue;
        }
        const auto player = static_cast<std::size_t>(decision.player);
        const auto& view = views[player];
        auto options = options_for(b, decision.player, view);
        if (options.empty()) throw std::logic_error("no legal action for a decision");
        const int pass = pass_index(options);
        const int seat = at.seats[player];
        const bool builds = run.seats[static_cast<std::size_t>(seat)].player->builds_moves();
        if (nothing_to_decide(options) && !(builds && more_to_build(b))) { apply(options[static_cast<std::size_t>(std::max(pass, 0))], decision.player, true); continue; }
        if (decision.kind == decision_kind::priority && pass >= 0) {
            if (wait[player].holds(view)) { apply(options[static_cast<std::size_t>(pass)], decision.player, true); continue; }
            wait[player].until.clear();
        }
        if (builds) options.push_back({{}, "Another move, built step by step: every legal move can be made this way", true, std::nullopt});
        game_question q = at.base;
        if (player == 1) std::swap(q.wins, q.losses);
        q.opponent = "seat " + std::to_string(at.seats[1 - player]);
        q.deck = run.seats[static_cast<std::size_t>(seat)].deck;
        q.view = &view;
        q.events = std::move(events[player]);
        events[player].clear();
        decision_record what;
        what.phase = "game";
        what.kind = decision_name(decision.kind);
        what.step = step_name(view.step);
        what.turn = view.turn_number;
        what.game = at.game_id;
        what.number = static_cast<int>(result.moves) + 1;
        if (run.record && run.options.full_record) {
            what.state = state_text(view);
            what.events = joined(q.events);
            std::vector<std::string> hand;
            for (const auto& each : b.players[1 - player].hand) hand.push_back(each.source->card_name);
            what.hidden = "The opponent's hand: " + (hand.empty() ? "empty" : joined(hand, ", "));
        }
        std::optional<option> custom;   // attackers or blocks named one by one
        const object_index objects(view);
        const auto when = "game " + std::to_string(q.game) + " turn " + std::to_string(view.turn_number) + ", " + step_name(view.step);
        const auto ask = [&](const std::vector<option>& choices, auto check, auto describe, bool remember) {
            q.key = at.key + ":" + std::to_string(++asked[player]);
            q.options = &choices;
            decision_record asking = what;
            for (const auto& each : choices) asking.options.push_back(each.text);
            ++result.decisions;
            return run.ask(seat, q, std::move(asking), when, [](agent& a, const game_question& question) { return a.act(question); }, check, describe, remember);
        };
        const auto listed = [&] {
            return ask(options, [&](const answer& a) -> std::string {
                custom.reset();
                if (a.choice >= 0 && a.choice < static_cast<int>(options.size())) return {};
                if (a.choice == -1 && ((decision.kind == decision_kind::attackers && !a.attackers.empty()) || (decision.kind == decision_kind::blockers && !a.blocks.empty()))) {
                    game_action action{decision.player, attack_action{a.attackers, {}}};
                    if (decision.kind == decision_kind::blockers) action.payload = block_action{a.blocks};
                    if (!is_legal_game_action(b, action)) return "that attack or block isn't legal";
                    custom = option{{action}, action_text(view, objects, action)};
                    return {};
                }
                return "the choice must be a number from the list";
            },
            [&](const answer& a) { return custom ? custom->text : options[static_cast<std::size_t>(a.choice)].text; }, true);
        };
        answer given = listed();
        for (int starts = 1; !custom && options[static_cast<std::size_t>(given.choice)].build; ++starts) {
            move_builder build(b);
            std::string thoughts = given.thoughts;
            run.seats[static_cast<std::size_t>(seat)].recent.pop_back();   // the move will be remembered, not its steps
            q.building = true;
            q.built.clear();
            q.events.clear();
            bool again = false;
            while (!build.finished() && !again) {
                const auto parts = options_for(b, build, view);
                const auto step = ask(parts, [&](const answer& a) {
                    return a.choice >= 0 && a.choice < static_cast<int>(parts.size()) ? std::string() : std::string("the choice must be a number from the list");
                }, [&](const answer& a) { return parts[static_cast<std::size_t>(a.choice)].text; }, false);
                if (!step.thoughts.empty()) thoughts += (thoughts.empty() ? "" : " / ") + step.thoughts;
                const auto& part = parts[static_cast<std::size_t>(step.choice)];
                again = part.build;
                if (again) break;
                q.built.push_back(part.text);
                build.choose(static_cast<std::size_t>(step.choice));
            }
            q.building = false;
            q.built.clear();
            if (!again) {
                custom = option{{build.action()}, action_text(view, objects, build.action())};
                run.recall(seat, {when, custom->text, thoughts});
                break;
            }
            if (starts == fresh_starts) options.pop_back();
            given = listed();
        }
        const option chosen = custom ? *custom : options[static_cast<std::size_t>(given.choice)];
        if (!custom && given.choice == pass && pass >= 0 && (given.until == "end_of_turn" || given.until == "my_main")) {
            wait[player] = {given.until, view.turn_number, view.step, {}};
            for (const auto& each : view.stack) wait[player].seen.insert(each.id);
        }
        apply(chosen, decision.player, false);
    }
    at.events = std::move(events);
    result.turns = b.turn_number;
    result.winner = b.step == turn_step::game_over && b.winner >= 0 ? b.winner : -1;
    if (run.record)
        run.record->game_result(at.game_id, result.winner < 0 ? -1 : at.seats[static_cast<std::size_t>(result.winner)], result.turns,
                                b.step != turn_step::game_over ? "move limit" : result.winner < 0 ? "draw" : "won", b.players[0].life, b.players[1].life, moves);
    return result;
}

// Between games each player may change their deck, without the other seeing it.
void sideboard(context& run, const card_pool& pool, table& at, int next, const std::array<int, 2>& wins, int winner) {
    side_by_side(2, 2, [&](int player) {
        const auto me = static_cast<std::size_t>(player);
        const int seat = at.seats[me];
        auto& state = run.seats[static_cast<std::size_t>(seat)];
        const std::string where = std::to_string(at.base.match) + ":" + std::to_string(next);
        sideboard_question q;
        q.key = "side:" + where;
        q.match = at.base.match;
        q.game = next;
        q.wins = wins[me];
        q.losses = wins[1 - me];
        q.last = winner < 0 ? 0 : winner == player ? 1 : -1;
        q.opponent = "seat " + std::to_string(at.seats[1 - me]);
        q.pool = state.pool;
        q.main = state.built.main;
        q.basics = state.built.basics;
        q.companion = state.built.companion;
        q.events = std::move(at.events[me]);
        decision_record what;
        what.phase = what.kind = "sideboard";
        what.number = next;
        what.options = names_of(state.pool);
        what.state = "The deck so far: " + deck_text(state.pool, pool.basics, state.built);
        what.events = joined(q.events);
        const std::set<int> before(state.built.main.begin(), state.built.main.end());
        const auto describe = [&](const answer& a) {
            const std::set<int> now(a.main.begin(), a.main.end());
            std::vector<std::string> in, out;
            const auto name = [&](int i) { return state.pool[static_cast<std::size_t>(i)]->card_name; };
            for (int i : now) if (!before.count(i)) in.push_back(name(i));
            for (int i : before) if (!now.count(i)) out.push_back(name(i));
            const char* const lands[] = {"Plains", "Island", "Swamp", "Mountain", "Forest"};
            for (std::size_t i = 0; i < 5; ++i)
                if (const int more = a.basics[i] - q.basics[i]) (more > 0 ? in : out).push_back(std::to_string(std::abs(more)) + " " + lands[i]);
            if (in.empty() && out.empty() && a.companion == q.companion) return std::string("Keeps the deck");
            return "In: " + (in.empty() ? "nothing" : joined(in, "; ")) + ". Out: " + (out.empty() ? "nothing" : joined(out, "; ")) +
                   (a.companion == q.companion ? "" : a.companion < 0 ? ". No companion" : ". Companion: " + name(a.companion)) + ". Deck: " + deck_text(state.pool, pool.basics, a);
        };
        const auto given = run.ask(seat, q, std::move(what), "sideboarding before game " + std::to_string(next), [](agent& a, const sideboard_question& question) { return a.sideboard(question); },
            [&](const answer& a) -> std::string {
                if (std::count(a.main.begin(), a.main.end(), -1)) return "only sideboard cards can go in, and only cards of the main deck can go out";
                return deck_problem(state.pool, pool.basics, run.options.rules.deck_size, a);
            }, describe);
        state.log += "\n## Match " + std::to_string(at.base.match) + ", sideboarding before game " + std::to_string(next) + "\n\n" + describe(given) + "\nWhy: " + (given.thoughts.empty() ? "(nothing written)" : given.thoughts) + "\n";
        use_deck(state, pool.basics, given);
        run.save_notebook(seat);
    });
}

// Asks one of the two players whether to play first; gives the player (0 or 1) who does.
int who_starts(context& run, const table& at, int chooser, const std::string& why) {
    const auto me = static_cast<std::size_t>(chooser);
    const int seat = at.seats[me];
    first_question q;
    q.key = "first:" + std::to_string(at.base.match) + ":" + std::to_string(at.base.game);
    q.match = at.base.match;
    q.game = at.base.game;
    q.wins = chooser ? at.base.losses : at.base.wins;
    q.losses = chooser ? at.base.wins : at.base.losses;
    q.opponent = "seat " + std::to_string(at.seats[1 - me]);
    q.why = why;
    q.deck = run.seats[static_cast<std::size_t>(seat)].deck;
    decision_record what;
    what.phase = what.kind = "play or draw";
    what.number = q.game;
    what.options = {"Play first", "Draw first"};
    what.state = "Before game " + std::to_string(q.game) + " against " + q.opponent + ": " + why;
    const auto given = run.ask(seat, q, std::move(what), "before game " + std::to_string(q.game), [](agent& a, const first_question& question) { return a.play_or_draw(question); },
        [](const answer& a) { return a.choice == 0 || a.choice == 1 ? std::string() : std::string("the choice must be 0 (play first) or 1 (draw first)"); },
        [](const answer& a) { return std::string(a.choice ? "Draw first" : "Play first"); });
    return given.choice ? 1 - chooser : chooser;
}

void play_match(context& run, const card_pool& pool, int round, int number, int seat_a, int seat_b) {
    auto& a = run.seats[static_cast<std::size_t>(seat_a)].result;
    const auto name = "round " + std::to_string(round) + ", seat " + std::to_string(seat_a) + " (" + run.options.seats[static_cast<std::size_t>(seat_a)].name + ")";
    const int id = run.record ? run.record->match(round, number, seat_a, seat_b) : 0;
    if (seat_b < 0) {
        ++a.match_wins;
        if (run.record) run.record->match_result(id, 0, 0, seat_a);
        run.log(name + " has a bye");
        return;
    }
    auto& b = run.seats[static_cast<std::size_t>(seat_b)].result;
    const int match = round * 100 + number;
    int chooser = first_flip(run.options.seed, match);
    std::string why = "you won the coin flip";
    std::array<int, 2> wins{};
    const std::array<answer, 2> decks{run.seats[static_cast<std::size_t>(seat_a)].built, run.seats[static_cast<std::size_t>(seat_b)].built};
    const int needed = run.options.rules.wins_needed;
    const auto more = [&](int game) { return game <= 2 * needed + 1 && wins[0] < needed && wins[1] < needed; };   // drawn games are played again, twice at most
    for (int game = 1; more(game); ++game) {
        const auto key = "game:" + std::to_string(match) + ":" + std::to_string(game);
        const unsigned seed = mix(run.options.seed, key);
        table at{run, {seat_a, seat_b}, key};
        at.base.match = match;
        at.base.game = game;
        at.base.wins = wins[0];
        at.base.losses = wins[1];
        const int first = who_starts(run, at, chooser, why);
        at.game_id = run.record ? run.record->game(id, game, seed, first ? seat_b : seat_a) : 0;
        const auto played = play(at, seed, first);
        if (played.winner >= 0) { ++wins[static_cast<std::size_t>(played.winner)]; chooser = 1 - played.winner; why = "you lost the last game"; }
        else why = "the last game was a draw, and you had the choice before it";
        if (more(game + 1)) sideboard(run, pool, at, game + 1, wins, played.winner);
    }
    use_deck(run.seats[static_cast<std::size_t>(seat_a)], pool.basics, decks[0]);   // the next match starts with the deck as it was built
    use_deck(run.seats[static_cast<std::size_t>(seat_b)], pool.basics, decks[1]);
    a.game_wins += wins[0]; a.game_losses += wins[1];
    b.game_wins += wins[1]; b.game_losses += wins[0];
    const int winner = wins[0] > wins[1] ? seat_a : wins[1] > wins[0] ? seat_b : -1;
    ++(winner == seat_a ? a.match_wins : winner == seat_b ? a.match_losses : a.match_ties);
    ++(winner == seat_b ? b.match_wins : winner == seat_a ? b.match_losses : b.match_ties);
    if (run.record) run.record->match_result(id, wins[0], wins[1], winner);
    run.log(name + " " + std::to_string(wins[0]) + "-" + std::to_string(wins[1]) + " seat " + std::to_string(seat_b) + " (" + run.options.seats[static_cast<std::size_t>(seat_b)].name + ")");
}

// Swiss: players with the same record meet, and nobody meets twice while that can be avoided.
std::vector<std::pair<int, int>> pair_up(const context& run, int round) {
    std::vector<int> order(run.seats.size());
    std::iota(order.begin(), order.end(), 0);
    shuffle(order, mix(run.options.seed, "round" + std::to_string(round)));
    std::stable_sort(order.begin(), order.end(), [&](int x, int y) {
        const auto& a = run.seats[static_cast<std::size_t>(x)].result;
        const auto& b = run.seats[static_cast<std::size_t>(y)].result;
        return 2 * a.match_wins + a.match_ties > 2 * b.match_wins + b.match_ties;
    });
    std::vector<std::pair<int, int>> pairs;
    if (order.size() % 2) {   // the lowest player without a bye so far gets one
        for (std::size_t i = order.size(); i-- > 0;)
            if (!run.seats[static_cast<std::size_t>(order[i])].met.count(-1) || i == 0) { pairs.emplace_back(order[i], -1); order.erase(order.begin() + static_cast<std::ptrdiff_t>(i)); break; }
    }
    const auto fill = [&](const auto& self, std::vector<int> left, bool rematches) -> bool {
        if (left.empty()) return true;
        const int one = left.front();
        for (std::size_t i = 1; i < left.size(); ++i) {
            if (!rematches && run.seats[static_cast<std::size_t>(one)].met.count(left[i])) continue;
            auto rest = left;
            rest.erase(rest.begin() + static_cast<std::ptrdiff_t>(i));
            rest.erase(rest.begin());
            pairs.emplace_back(one, left[i]);
            if (self(self, rest, rematches)) return true;
            pairs.pop_back();
        }
        return false;
    };
    if (!fill(fill, order, false)) fill(fill, order, true);
    return pairs;
}
}

// The database's own names of cards that a list may give another printed name (Kavaero, Mind-Bitten is Superior Spider-Man).
static std::map<std::string, std::string> other_names(const std::string& cards_db) {
    std::map<std::string, std::string> names;
    sqlite3* db = nullptr;
    sqlite3_stmt* rows = nullptr;
    if (sqlite3_open_v2(cards_db.c_str(), &db, SQLITE_OPEN_READONLY, nullptr) == SQLITE_OK &&
        sqlite3_prepare_v2(db, "SELECT list_name, canonical_name FROM cube_cards WHERE list_name <> canonical_name", -1, &rows, nullptr) == SQLITE_OK)
        while (sqlite3_step(rows) == SQLITE_ROW)
            names[reinterpret_cast<const char*>(sqlite3_column_text(rows, 0))] = reinterpret_cast<const char*>(sqlite3_column_text(rows, 1));
    sqlite3_finalize(rows);
    sqlite3_close(db);
    return names;
}

card_pool load_card_pool(const std::string& cards_db, const std::string& implemented_list) {
    const auto others = other_names(cards_db);
    std::map<std::string, card_ref> by_name;
    for (auto& each : load_all_cards(cards_db)) if (!each.is_face && !each.token) { const auto name = each.card_name; by_name.emplace(name, std::move(each)); }
    std::ifstream in(implemented_list);
    if (!in) throw std::runtime_error("can't read " + implemented_list);
    card_pool pool;
    for (std::string line; std::getline(in, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.pop_back();
        if (line.empty() || line.front() == '#') continue;
        auto found = by_name.find(line);
        if (found == by_name.end()) found = by_name.find(line.substr(0, line.find(" // ")));
        if (const auto other = others.find(line); found == by_name.end() && other != others.end()) found = by_name.find(other->second);
        if (found == by_name.end()) throw std::runtime_error("cube card not in the database: " + line);
        pool.cube.push_back(found->second);
    }
    for (const auto& each : by_name) pool.others.push_back(each.second);
    // Some basic lands aren't in the database: they are Forest with another land type.
    const char* const names[] = {"Plains", "Island", "Swamp", "Mountain", "Forest"};
    const char* const symbols[] = {"{W}", "{U}", "{B}", "{R}", "{G}"};
    for (std::size_t i = 0; i < 5; ++i) {
        if (const auto found = by_name.find(names[i]); found != by_name.end()) { pool.basics[i] = found->second; continue; }
        card basic = by_name.at("Forest");
        basic.id = -1 - static_cast<int>(i);
        basic.card_name = names[i];
        basic.subtypes = {names[i]};
        basic.produces = parse_mana_cost(symbols[i]);
        pool.basics[i] = basic;
    }
    return pool;
}

int first_flip(unsigned seed, int match) { return static_cast<int>(mix(seed, "first" + std::to_string(match)) >> 7 & 1u); }

std::vector<std::string> deal(const card_pool& pool, unsigned seed, const draft_rules& rules) {
    const auto needed = static_cast<std::size_t>(rules.seats * rules.packs * rules.pack_size);
    if (needed > pool.cube.size()) throw std::runtime_error("the cube has " + std::to_string(pool.cube.size()) + " cards; this draft needs " + std::to_string(needed));
    auto cube = pool.cube;
    shuffle(cube, mix(seed, "cube"));
    cube.resize(needed);
    return names_of(cube);
}

std::vector<seat_result> run_draft(const card_pool& pool, const run_options& options, recorder* record) {
    if (options.rules.seats < 2 || options.rules.seats != static_cast<int>(options.seats.size())) throw std::runtime_error("a draft needs two or more seats, with an agent for each");
    std::vector<seat_state> seats(options.seats.size());
    for (std::size_t i = 0; i < seats.size(); ++i) seats[i].player = make_agent(options.seats[i].settings);
    context run{options, record, seats};
    draft_cards(run, pool);
    build_decks(run, pool);
    for (int round = 1; !options.draft_only && round <= options.rules.rounds; ++round) {
        const auto pairs = pair_up(run, round);
        side_by_side(static_cast<int>(pairs.size()), options.jobs > 0 ? options.jobs : static_cast<int>(pairs.size()), [&](int i) {
            play_match(run, pool, round, i + 1, pairs[static_cast<std::size_t>(i)].first, pairs[static_cast<std::size_t>(i)].second);
        });
        for (const auto& [a, b] : pairs) {
            seats[static_cast<std::size_t>(a)].met.insert(b);
            if (b >= 0) seats[static_cast<std::size_t>(b)].met.insert(a);
        }
    }
    std::vector<seat_result> results;
    for (auto& each : seats) results.push_back(std::move(each.result));
    return results;
}

played_game play_one_game(const game_setup_for_agents& setup) {
    struct borrowed : agent {   // the caller keeps its agents
        agent* real;
        explicit borrowed(agent* a) : real(a) {}
        answer pick(const pick_question& q) override { return real->pick(q); }
        answer build(const deck_question& q) override { return real->build(q); }
        answer act(const game_question& q) override { return real->act(q); }
        bool builds_moves() const override { return real->builds_moves(); }
    };
    run_options options;
    options.seed = setup.seed;
    options.max_moves = setup.max_moves;
    options.draw_at_limit = true;
    std::vector<seat_state> seats(2);
    for (std::size_t i = 0; i < 2; ++i) {
        seats[i].player = std::make_unique<borrowed>(setup.agents[i]);
        seats[i].deck = setup.decks[i];
        seats[i].companion = setup.companions[i];
    }
    context run{options, nullptr, seats};
    table at{run, {0, 1}, "game:1:1"};
    return play(at, setup.seed, setup.first);
}
}
