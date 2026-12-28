#include "endless_loops.h"
#include "player_view.h"

#include <algorithm>
#include <cctype>
#include <map>
#include <sstream>

namespace {
// Answers and passes; not an action a player starts something with, nor the end of a turn.
bool only_answers(const action_payload& payload) {
    return std::holds_alternative<pass_action>(payload) || std::holds_alternative<trigger_action>(payload) ||
           std::holds_alternative<replacement_action>(payload) || std::holds_alternative<game_event_action>(payload) ||
           std::holds_alternative<search_action>(payload) || std::holds_alternative<look_action>(payload) ||
           std::holds_alternative<hand_choice_action>(payload) || std::holds_alternative<permanent_choice_action>(payload) ||
           std::holds_alternative<optional_action>(payload) || std::holds_alternative<color_action>(payload) ||
           std::holds_alternative<copy_action>(payload) || std::holds_alternative<payment_action>(payload);
}

// The fields of a player view (format_player_view) that name an object.
bool names_object(const std::string& field) {
    static const std::set<std::string> names{"permanent", "stack", "graveyard", "exile", "source", "attached_to", "enchants",
        "planeswalker", "blocking", "by", "object", "while", "permission", "exile_if_dies", "damage_by_toughness",
        "must_attack_player"};
    return names.count(field) > 0;
}

// The text with each object's number replaced by its place among those named, in the order they first come up.
// (0 and 1 are "none" and players.)
std::string renumbered(const std::string& text) {
    std::map<int, std::size_t> places;
    std::string result, word;
    bool object = false;   // a number here names an object
    for (std::size_t i = 0; i < text.size();) {
        const char c = text[i];
        if (std::isdigit(static_cast<unsigned char>(c)) && object) {
            int number = 0;
            std::size_t digits = 0;
            for (; i < text.size() && std::isdigit(static_cast<unsigned char>(text[i])); ++i, ++digits)
                if (digits < 9) number = number * 10 + (text[i] - '0');
            if (number < 2) result += std::to_string(number);
            else result += "o" + std::to_string(places.emplace(number, places.size()).first->second);
            object = i < text.size() && text[i] == ',';   // the next of a list
            continue;
        }
        if (c == '#') object = true;
        else if (c == '=') object = names_object(word);
        else if (c != '[' && c != ',') object = false;
        if (std::isalpha(static_cast<unsigned char>(c)) || c == '_') word += c;
        else word.clear();
        result += c;
        ++i;
    }
    return result;
}

// Whether the player had no other answer, except to put triggers on the stack in another order.
bool forced(const Battle& b, const game_action& action) {
    if (std::holds_alternative<pass_action>(action.payload)) return true;
    const auto* chosen = std::get_if<trigger_action>(&action.payload);
    const auto others = legal_game_actions(b);
    if (!chosen) return others.size() == 1;
    std::map<std::size_t, int> ways;   // of putting each waiting trigger on the stack
    for (const auto& each : others) {
        const auto* other = std::get_if<trigger_action>(&each.payload);
        if (!other || ++ways[other->pending_index] > 1) return false;
    }
    return true;
}

bool mandatory(const loop_watch& watch) {
    Battle b = *watch.start;
    for (const auto& each : watch.actions)
        if (!forced(b, each) || !apply_game_action(b, each)) return false;
    return true;
}
}

std::string engine_detail::loop_state(const Battle& b) {
    std::ostringstream out;
    for (int viewer = 0; viewer < 2; ++viewer) out << renumbered(format_player_view(view_for(b, viewer)));
    for (const auto& player : b.players) {
        std::vector<int> hand;
        for (const auto& each : player.hand) hand.push_back(each.identity.id);
        std::sort(hand.begin(), hand.end());
        out << "\nhand";
        for (int id : hand) out << ' ' << id;
        out << "\nlibrary";
        for (const auto& each : player.library) out << ' ' << each.identity.id;
        out << "\nshuffled " << player.times_shuffled << " deathtouched";
        // Which permanent has the earlier timestamp (rule 613.7), and limits on triggers and abilities.
        std::vector<int> times;
        for (const auto& each : player.battlefield) times.push_back(each.timestamp);
        for (const auto& each : player.battlefield) {
            out << ' ' << std::count_if(times.begin(), times.end(), [&](int time) { return time < each.timestamp; })
                << (each.hit_by_deathtouch ? "d" : "") << each.stat_modifiers.size();
            for (const auto& used : each.limited_triggers) out << '/' << used.second.first << ':' << used.second.second;
            for (const auto& done : b.ability_resolutions)
                if (done.source_object_id == each.id) out << '~' << done.ability_index << ':' << done.count;
        }
    }
    out << "\ncounts " << b.optional_done_turn.size() << ' ' << b.borrowed.size() << ' ' << b.gains_as_permanent.size() << ' '
        << b.linked_exiles.size() << ' ' << b.exile_abilities.size() << ' ' << b.granted_mana_abilities.size() << ' '
        << b.times_monarch[0] << ' ' << b.times_monarch[1] << ' ' << b.priority.one_pass << ' ' << b.priority.holder
        << "\nrandom " << b.rng;
    return out.str();
}

void engine_detail::watch_for_loops(Battle& b, const game_action& action) {
    if (!only_answers(action.payload) || b.step == turn_step::game_over) {
        b.actions_since_choice = 0;
        b.loop.reset();
        return;
    }
    if (++b.actions_since_choice < forced_actions_before_watching) return;
    const bool comparable = priority_player(b) >= 0;
    auto watch = b.loop ? std::make_shared<loop_watch>(*b.loop) : std::make_shared<loop_watch>();
    if (b.loop) {
        watch->actions.push_back(action);
        if (comparable && loop_state(b) == watch->state && mandatory(*watch)) {
            b.loop.reset();
            finish_game(b, draw_result);
            return;
        }
    }
    if (comparable && (!b.loop || watch->actions.size() >= watch->patience)) {
        if (b.loop) watch->patience *= 2;
        b.loop.reset();
        watch->start = std::make_shared<const Battle>(b);
        watch->state = loop_state(b);
        watch->actions.clear();
    } else if (!b.loop) {
        return;
    }
    b.loop = std::move(watch);
}
