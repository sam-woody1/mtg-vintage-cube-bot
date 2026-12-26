// Checks traces of random play in Forge (ForgeTraces.java) against this engine: from each state, some way of
// making the choices the rules leave open must reach the state Forge reached next. See README.md.
//
//   compare_forge TRACES [--db cards.db] [--nodes N] [--only SEED] [--verbose]
#include "continuous_effects.h"
#include "game_actions.h"
#include "stats.h"
#include "zones.h"

#include <algorithm>
#include <chrono>
#include <fstream>
#include <iostream>
#include <map>
#include <set>
#include <sstream>

namespace {
using strings = std::vector<std::string>;

strings split(const std::string& text, char at) {
    strings parts;
    std::string part;
    std::istringstream in(text);
    while (std::getline(in, part, at)) if (!part.empty()) parts.push_back(part);
    return parts;
}

std::string front(const std::string& name) { return name.substr(0, name.find(" // ")); }

const card& printed(const permanent& object) {
    return object.transformed || object.manifested || object.bestowed ? *object.whole_card : *object.source;
}
std::string shown(const permanent& object) {
    if (object.source->token) return "token";
    if (!object.manifested && object.source->card_name == "Face-down creature") return "";   // a copy of one has no name
    return object.manifested ? "facedown" : front(object.source->card_name);
}

std::string names(std::vector<std::string> list) {
    std::sort(list.begin(), list.end());
    std::string text;
    for (const auto& each : list) text += (text.empty() ? "" : "^") + each;
    return text;
}

std::string text_of(const Battle& b, const permanent& object) {
    std::ostringstream s;
    const auto now = current_characteristics(b, object);
    s << shown(object) << '|';
    if (object.source->has_supertype(card_supertype::legendary)) s << 'L';
    if (now.has_type(card_type::creature)) s << 'c';
    if (now.has_type(card_type::artifact)) s << 'a';
    if (now.has_type(card_type::enchantment)) s << 'e';
    if (now.has_type(card_type::land)) s << 'l';
    if (now.has_type(card_type::planeswalker)) s << 'p';
    s << '|';
    const char* letters = "WUBRG";
    for (int i = 0; i < 5; ++i) if (now.colors & (1u << i)) s << letters[i];
    s << '|';
    if (now.has_type(card_type::creature))
        s << current_power(b, object) << '/' << current_toughness(b, object) << " d" << object.damage_marked;
    s << '|' << (object.tapped ? "T" : "") << '|';
    std::map<std::string, int> counters;
    for (const auto& [kind, count] : object.counters) {
        std::string lower;
        for (char c : kind) lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        if (count > 0) counters[lower] += count;
    }
    for (const auto& [kind, count] : counters) s << kind << ':' << count << ',';
    s << '|';
    static const std::pair<keyword, const char*> shown_keywords[] = {{keyword::flying, "fl"}, {keyword::first_strike, "fs"},
        {keyword::double_strike, "ds"}, {keyword::trample, "tr"}, {keyword::vigilance, "vi"}, {keyword::deathtouch, "de"},
        {keyword::lifelink, "li"}, {keyword::haste, "ha"}, {keyword::indestructible, "in"}, {keyword::menace, "me"},
        {keyword::reach, "re"}, {keyword::defender, "df"}, {keyword::hexproof, "hx"}};
    for (const auto& [which, letters_of] : shown_keywords) if (current_has_keyword(b, object, which)) s << letters_of << ',';
    s << '|';
    if (const auto* host = object.attached_to ? find_permanent(b, object.attached_to) : nullptr) s << shown(*host);
    return s.str();
}

std::string state_text(const Battle& b) {
    std::ostringstream s;
    const auto list = [](const std::vector<card_instance>& zone) {
        strings all;
        for (const auto& each : zone) all.push_back(front(each.source->card_name));
        return names(all);
    };
    for (int seat = 0; seat < 2; ++seat) {
        const auto& p = b.players[seat];
        s << "life=" << p.life << " poison=" << p.poison << " energy=" << p.energy << " ~hand:" << list(p.hand)
          << " ~grave:" << list(p.graveyard) << " ~exile:";
        std::vector<card_instance> exiled;
        for (const auto& each : b.exile) if (each.identity.owner == seat) exiled.push_back(each);
        s << list(exiled) << " ~library:";
        for (auto it = p.library.rbegin(); it != p.library.rend(); ++it) s << front(it->source->card_name) << '^';
        strings field;
        for (const auto& each : p.battlefield) field.push_back(text_of(b, each));
        s << " ~field:" << names(field) << " ~~" << (seat ? "" : " ");
    }
    return s.str();
}

std::string name_of(const Battle& b, int id) {
    for (const auto& p : b.players) {
        for (const auto& each : p.battlefield)
            if (each.id == id) return shown(each);
        for (const auto* zone : {&p.hand, &p.graveyard, &p.library})
            for (const auto& each : *zone) if (each.id == id) return front(each.source->card_name);
    }
    for (const auto& each : b.exile) if (each.id == id) return front(each.source->card_name);
    return "?";
}
std::string shown_name(const Battle& b, int id) {
    const auto* object = find_permanent(b, id);
    return object ? shown(*object) : "?";
}

// The object whose card or ability a priority action uses, or 0.
int used_object(const game_action& action) {
    return std::visit([](const auto& each) -> int {
        using type = std::decay_t<decltype(each)>;
        if constexpr (std::is_same_v<type, play_action> || std::is_same_v<type, graveyard_cast_action> ||
                      std::is_same_v<type, permitted_cast_action> || std::is_same_v<type, prepared_cast_action> ||
                      std::is_same_v<type, activate_action> || std::is_same_v<type, plot_action> ||
                      std::is_same_v<type, turn_up_action>)
            return each.object_id;
        else return 0;
    }, action.payload);
}

// The spell a prepared creature lets its controller cast: Forge keeps a copy of it in exile.
std::string prepared_spell(const Battle& b, const game_action& action) {
    const auto* cast = std::get_if<prepared_cast_action>(&action.payload);
    const auto* object = cast ? find_permanent(b, cast->object_id) : nullptr;
    return object && object->source->face_card ? front(object->source->face_card->card_name) : "";
}

struct step_hint {
    std::string used;                      // the card played or used first; empty: the player passes
    std::map<int, std::string> attacks;    // unused seats stay empty
    std::vector<std::pair<int, std::string>> responses;   // who responded, with which card, in order
    strings attackers, blocks;             // one per combat
    bool has_attack = false, has_block = false;
};

// The state with each library in alphabetical order.
std::string loose_order(const std::string& state) {
    std::string text;
    std::size_t from = 0;
    for (;;) {
        const auto at = state.find("~library:", from);
        if (at == std::string::npos) return text + state.substr(from);
        const auto begin = at + 9, end = state.find(" ~field", begin);
        text += state.substr(from, begin - from) + names(split(state.substr(begin, end - begin), '^'));
        from = end;
    }
}
// Puts the libraries in the order of `state`.
void adopt_order(Battle& b, const std::string& state) {
    std::size_t from = 0;
    for (auto& p : b.players) {
        const auto begin = state.find("~library:", from) + 9, end = state.find(" ~field", begin);
        auto order = split(state.substr(begin, end - begin), '^');
        std::vector<card_instance> library;
        for (auto it = order.rbegin(); it != order.rend(); ++it)
            for (auto card = p.library.begin(); card != p.library.end(); ++card)
                if (front(card->source->card_name) == *it) { library.push_back(*card); p.library.erase(card); break; }
        p.library = library;
        from = end;
    }
}

struct search {
    const step_hint& hint;
    const std::string& goal;
    int node_cap;
    std::size_t share = 60;   // matching states to keep
    int nodes = 0;
    std::vector<Battle> found;
    std::set<std::string> reached;
    std::set<std::string> seen;
    bool capped = false;
    std::string loose_goal;            // the goal with each library's cards in alphabetical order
    std::vector<Battle> loose;         // states that differ from the goal only in the order of a library
    int depth = 0;
    std::size_t responded = 0;   // responses made on the way here
    int combats = 0;   // attacks declared on the way here
    bool refused = true;   // the first action was not among the legal ones

    bool at_checkpoint(const Battle& b) const {
        const auto decision = current_decision(b);
        return decision.kind == decision_kind::priority && b.priority.stack.empty() && decision.player == b.active_player &&
               (b.step == turn_step::main1 || b.step == turn_step::main2);
    }
    // What state_text doesn't show but later turns may depend on.
    static std::string key(const Battle& b) {
        std::ostringstream s;
        for (int turn : b.extra_turns) s << 't' << turn;
        for (const auto& each : b.continuous_effects) {
            s << 'c' << each.target_id << ',' << each.timestamp << ',' << static_cast<int>(each.change.ability) << ',' << each.change.colors << ',' << each.change.shield.colors;
            for (const auto& type : each.change.subtypes) s << type;
        }
        for (const auto& each : b.cast_permissions) s << 'p' << each.object_id;
        for (const auto& each : b.delayed_triggers) s << 'd' << each.object_id << ',' << each.ability_index;
        for (const auto& each : b.linked_exiles) s << 'l' << each.source_object_id << ',' << each.card;
        for (const auto& each : b.combat_restrictions) s << (each.cant_block ? "k" : "u") << each.object_id << "," << each.controller;
        for (int id : b.must_attack_player) s << "m" << id;
        for (int id : b.damage_by_toughness) s << "o" << id;
        for (int id : b.exile_if_dies) s << 'x' << id;
        s << 'e' << b.emblems.size() << 'g' << b.turn_triggers.size() << 'r' << b.combat_restrictions.size() << 'n' << b.damage_prevention.size();
        for (const auto& p : b.players) {
            s << '#' << p.lands_played_this_turn << ',' << p.graveyard_play_turn << ',' << (p.permanent_left_turn == b.turn_number) << p.lost_life_this_turn
              << p.gained_life_this_turn << ',' << p.cards_drawn_this_turn << ',' << p.spells_cast_this_turn << ',' << p.noncreature_spells_cast_this_turn;
            for (const auto& each : p.battlefield)
                s << ' ' << each.id << (each.summoning_sick ? "s" : "") << each.attached_to << ',' << each.class_level << ',' << each.prepared << each.exerted_by << each.chosen_player << each.chosen_name;
        }
        return s.str();
    }
    void visit(const Battle& b, bool first) {
        if (capped || found.size() >= share) return;
        if (depth > 150) { capped = true; return; }
        struct deeper { int& value; explicit deeper(int& v) : value(v) { ++value; } ~deeper() { --value; } } level(depth);
        if (++nodes > node_cap) { capped = true; return; }
        const auto decision = current_decision(b);
        if (decision.kind == decision_kind::finished) {
            const std::string text = "over " + std::string(b.winner == draw_result ? "draw" : std::to_string(b.winner));
            refused = false;
            reached.insert(text);
            if (text == goal && responded == hint.responses.size()) found.push_back(b);
            return;
        }
        if (!first && at_checkpoint(b)) {
            const auto text = std::to_string(b.active_player) + " " + (b.step == turn_step::main1 ? "1 " : "2 ") + state_text(b);
            refused = false;
            if (responded != hint.responses.size()) return;   // Forge's players did more on the way
            if (text == goal) {
                if (seen.insert(key(b)).second) found.push_back(b);
            } else {
                if (loose.size() < 3 && loose_order(text) == loose_goal) loose.push_back(b);
                if (reached.size() < 4000) reached.insert(text);
            }
            return;
        }
        const auto go = [&](const game_action& action) {
            Battle next = b;
            if (apply_game_action(next, action)) visit(next, false);
        };
        if (decision.kind == decision_kind::priority) {
            if (first && !hint.used.empty()) {
                for (const auto& action : legal_game_actions(b))
                    if (const int id = used_object(action); id != 0 && (name_of(b, id) == hint.used || prepared_spell(b, action) == hint.used)) {
                        refused = false;
                        go(action);
                    }
                return;
            }
            if (!first && responded < hint.responses.size() && hint.responses[responded].first == decision.player) {
                Battle ready = b;
                ready.players[decision.player].mana = {4, 4, 4, 4, 4, 4};
                ready.players[decision.player].restricted_mana.clear();
                const auto& name = hint.responses[responded].second;
                ++responded;
                for (const auto& action : legal_game_actions(ready))
                    if (const int id = used_object(action); id != 0 && (name_of(b, id) == name || prepared_spell(b, action) == name)) {
                        Battle next = ready;
                        if (apply_game_action(next, action)) visit(next, false);
                    }
                --responded;
            }
            go({decision.player, pass_action{}});
            return;
        }
        if (decision.kind == decision_kind::advance) { go({-1, advance_action{}}); return; }
        bool listed_block = false;
        for (const auto& action : legal_game_actions(b)) {
            if (const auto* attack = std::get_if<attack_action>(&action.payload); attack && hint.has_attack) {
                strings all;
                for (int id : attack->attacker_ids) all.push_back(shown_name(b, id));
                // Each combat of the turn: the one Forge declared there. Forge doesn't ask when nothing can attack.
                const auto at = static_cast<std::size_t>(combats);
                if (names(all) != (at < hint.attackers.size() ? hint.attackers[at] : "")) continue;
                ++combats;
                go(action);
                --combats;
                continue;
            }
            if (const auto* block = std::get_if<block_action>(&action.payload); block && hint.has_block) {
                strings all;
                for (const auto& each : block->blocks) all.push_back(shown_name(b, each.blocker_id) + ">" + shown_name(b, each.attacker_id));
                if (std::find(hint.blocks.begin(), hint.blocks.end(), names(all)) == hint.blocks.end()) continue;
                listed_block = true;
            }
            go(action);
        }
        // The list of blocks is a selection when there are many: declare the one Forge made.
        if (decision.kind == decision_kind::blockers && hint.has_block && !listed_block)
            for (const auto& wanted : hint.blocks) {
                std::vector<block_choice> blocks;
                bool found = true;
                for (const auto& pair : split(wanted, '^')) {
                    const auto at = pair.find('>');
                    if (at == std::string::npos) continue;
                    int blocker = 0, attacker = 0;
                    for (const auto& each : b.players[1 - b.active_player].battlefield)
                        if (blocker == 0 && !each.tapped && shown_name(b, each.id) == pair.substr(0, at) &&
                            std::none_of(blocks.begin(), blocks.end(), [&](const block_choice& c) { return c.blocker_id == each.id; }))
                            blocker = each.id;
                    for (const auto& each : b.players[b.active_player].battlefield)
                        if (attacker == 0 && each.attacking && shown_name(b, each.id) == pair.substr(at + 1)) attacker = each.id;
                    found &= blocker != 0 && attacker != 0;
                    blocks.push_back({blocker, attacker});
                }
                if (found) go({decision.player, block_action{blocks}});
            }
    }
};

// What differs between two states, one part per line.
strings parts_of(const std::string& state) {
    strings parts;
    int seat = 0;
    std::string rest = state;
    while (!rest.empty()) {
        const auto end = rest.find("~~");
        std::string half = rest.substr(0, end);
        rest = end == std::string::npos ? "" : rest.substr(end + 2);
        if (half.find('~') == std::string::npos) continue;
        std::string zone = "p" + std::to_string(seat) + " ";
        std::size_t from = 0;
        bool first = true;
        while (from != std::string::npos) {
            const auto next = half.find(" ~", from);
            std::string piece = half.substr(from, next == std::string::npos ? next : next - from);
            from = next == std::string::npos ? next : next + 2;
            if (first) { for (const auto& each : split(piece, ' ')) parts.push_back(zone + each); first = false; continue; }
            const auto colon = piece.find(':');
            const auto label = piece.substr(0, colon);
            int place = 0;
            for (const auto& each : split(piece.substr(colon + 1), '^')) {
                auto text = each;
                while (!text.empty() && text.back() == ' ') text.pop_back();
                if (text.empty()) continue;
                parts.push_back(zone + label + (label == "library" ? std::to_string(place++) : "") + ": " + text);
            }
        }
        ++seat;
    }
    return parts;
}
std::pair<strings, strings> difference(const std::string& forge, const std::string& ours) {
    auto a = parts_of(forge), b = parts_of(ours);
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    strings only_a, only_b;
    std::set_difference(a.begin(), a.end(), b.begin(), b.end(), std::back_inserter(only_a));
    std::set_difference(b.begin(), b.end(), a.begin(), a.end(), std::back_inserter(only_b));
    return {only_a, only_b};
}
}  // namespace

int main(int argc, char* argv[]) {
    std::string traces, db = "cards.db", only;
    int node_cap = 20000;
    bool verbose = false;
    for (int i = 1; i < argc; ++i) {
        const std::string flag = argv[i];
        if (flag == "--db") db = argv[++i];
        else if (flag == "--nodes") node_cap = std::stoi(argv[++i]);
        else if (flag == "--only") only = argv[++i];
        else if (flag == "--verbose") verbose = true;
        else traces = flag;
    }
    const auto all = load_all_cards(db);
    std::map<std::string, card_ref> by_name;
    for (const auto& each : all) if (!each.is_face && !each.token) by_name.emplace(front(each.card_name), each);
    auto pool = std::make_shared<std::vector<card>>();
    std::ifstream in(traces);
    if (!in) { std::cerr << "can't read " << traces << "\n"; return 2; }

    std::vector<Battle> states;
    std::string scenario, skip;
    step_hint hint;
    int steps = 0, scenarios = 0, differences = 0, capped = 0;
    const auto start = [&] {
        std::vector<card> deck(30, *by_name.at("Forest"));
        Battle b;
        start_battle(b, deck, deck, 7);
        keep_hand(b, 0);
        keep_hand(b, 1);
        for (int i = 0; i < 50 && b.step != turn_step::main1; ++i) {
            const auto decision = current_decision(b);
            apply_game_action(b, decision.kind == decision_kind::advance ? game_action{-1, advance_action{}}
                                                                        : game_action{decision.player, pass_action{}});
        }
        b.turn_number = 3;
        for (auto& p : b.players) {
            p.library.clear(); p.hand.clear(); p.battlefield.clear(); p.graveyard.clear();
            p.mana = {};
            p.cards_drawn_this_turn = 0;
            p.turns_started = &p == &b.players[0] ? 2 : 1;   // turn 3 begins
        }
        return b;
    };
    const auto report = [&](const std::string& kind, const strings& lines, const std::string& action) {
        ++differences;
        std::cout << "DIFF " << kind << " seed " << scenario << " step " << steps << " [" << (action.empty() ? "pass" : action) << "]\n";
        for (const auto& each : lines) std::cout << "    " << each << "\n";
    };
    std::string last_action, line;
    bool same = false;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto word = line.substr(0, line.find(' '));
        const auto rest = line.size() > word.size() ? line.substr(word.size() + 1) : std::string();
        if (word == "scenario") {
            scenario = rest;
            skip = !only.empty() && only != scenario ? "not chosen" : "";
            if (skip.empty()) ++scenarios;
            states = {start()};
            hint = {};
            steps = 0;
            last_action.clear();
            continue;
        }
        if (!skip.empty()) continue;
        if (word == "card") {
            Battle& b = states.front();
            const int seat = rest[0] - '0';
            const auto zone_name = rest.substr(2, rest.find(' ', 2) - 2);
            const auto name = front(rest.substr(rest.find(' ', 2) + 1));
            const auto found = by_name.find(name);
            if (found == by_name.end()) { skip = "no card " + name; std::cout << "NOCARD " << name << "\n"; continue; }
            auto made = engine_detail::make_card_instance(b, seat, *found->second);
            auto& p = b.players[seat];
            if (zone_name == "Battlefield") {
                permanent object{made, seat};
                object.summoning_sick = false;
                object.timestamp = b.next_object_id;
                object.entered_turn = b.turn_number;   // as Forge sees it
                if (made.source->loyalty > 0 && made.source->has_type(card_type::planeswalker)) object.counters["loyalty"] = made.source->loyalty;
                p.battlefield.push_back(object);
            } else if (zone_name == "Hand") p.hand.push_back(made);
            else if (zone_name == "Graveyard") p.graveyard.push_back(made);
            else p.library.insert(p.library.begin(), made);   // Forge's first library card is the top one
            continue;
        }
        if (word == "do" || word == "same") {
            same = word == "same";
            auto text = same ? rest.substr(3) : rest;   // "KIND ZONE NAME ## description"
            last_action = text;
            text = text.substr(text.find(' ') + 1);
            text = text.substr(text.find(' ') + 1);
            hint.used = text.substr(0, text.find(" ## "));
            continue;
        }
        if (word == "respond") {   // "SEAT KIND ZONE NAME ## description"
            auto text = rest.substr(rest.find(' ', 2) + 1);
            text = text.substr(text.find(' ') + 1);
            hint.responses.push_back({rest[0] - '0', text.substr(0, text.find(" ## "))});
            continue;
        }
        if (word == "attack") { hint.has_attack = true; hint.attackers.push_back(names(split(rest, '^'))); continue; }
        if (word == "block") { hint.has_block = true; hint.blocks.push_back(names(split(rest, '^'))); continue; }
        if (word != "state" && word != "over") continue;
        // "state TURN SEAT MAIN text"
        auto goal = word == "over" ? line : rest.substr(rest.find(' ') + 1);
        while (!goal.empty() && goal.back() == ' ') goal.pop_back();
        if (steps == 0) {
            check_state_based_actions(states.front());
            const auto& b = states.front();
            const auto text = std::to_string(b.active_player) + " 1 " + state_text(b);
            if (text != goal) {
                const auto [forge, ours] = difference(goal, text);
                strings lines;
                for (const auto& each : forge) lines.push_back("forge  " + each);
                for (const auto& each : ours) lines.push_back("engine " + each);
                report("start", lines, "");
                skip = "start";
                continue;
            }
        } else {
            std::vector<Battle> next;
            std::set<std::string> reached;
            std::vector<Battle> loose;
            bool was_capped = false, refused = true;
            int nodes = 0;
            const auto begun = std::chrono::steady_clock::now();
            for (int seed = 0; seed < 30 && next.empty(); ++seed) {
                for (auto state : states) {
                    const int active = state.active_player;
                    for (auto& p : state.players) { p.mana = {}; p.restricted_mana.clear(); }
                    state.players[active].mana = {4, 4, 4, 4, 4, 4};
                    if (seed > 0) state.rng.seed(static_cast<unsigned>(seed));
                    search look{hint, goal, node_cap};
                    // A fair share for each state, so that no early choice crowds out the others.
                    look.share = std::max<std::size_t>(2, 60 / states.size());
                    look.loose_goal = loose_order(goal);
                    look.visit(state, true);
                    nodes += look.nodes;
                    was_capped |= look.capped;
                    refused &= look.refused;
                    for (auto& each : look.found) next.push_back(std::move(each));
                    for (auto& each : look.loose) loose.push_back(std::move(each));
                    reached.insert(look.reached.begin(), look.reached.end());
                }
                if (was_capped || !loose.empty()) break;
            }
            if (next.empty() && !loose.empty()) {
                std::cout << "ORDER seed " << scenario << " [" << last_action << "]\n";
                for (auto& each : loose) { adopt_order(each, goal); next.push_back(std::move(each)); }
            }
            if (same) for (const auto& each : states) if (next.size() < 8) next.push_back(each);
            if (verbose) std::cout << "step " << steps << " " << last_action << ": " << next.size() << " matches, " << nodes << " nodes, "
                                   << std::chrono::duration<double>(std::chrono::steady_clock::now() - begun).count() << " s\n";
            if (next.empty() && was_capped) { ++capped; std::cout << "CAPPED seed " << scenario << " [" << last_action << "]\n"; skip = "capped"; continue; }
            if (next.empty()) {
                strings best;
                std::size_t least = 100000;
                for (const auto& each : reached) {
                    const auto [forge, ours] = difference(goal, each);
                    if (forge.size() + ours.size() < least) {
                        least = forge.size() + ours.size();
                        best.clear();
                        for (const auto& part : forge) best.push_back("forge  " + part);
                        for (const auto& part : ours) best.push_back("engine " + part);
                    }
                }
                if (reached.empty()) best.push_back("engine  no way to do all of this");
                if (goal.rfind("over", 0) == 0) best.insert(best.begin(), "forge  " + goal);
                report(refused ? "refused" : "result", best, last_action);
                skip = "different";
                continue;
            }
            states = std::move(next);
        }
        ++steps;
        hint = {};
        last_action.clear();
        same = false;
    }
    std::cout << "TOTAL " << scenarios << " scenarios, " << differences << " differences, " << capped << " too large\n";
}
