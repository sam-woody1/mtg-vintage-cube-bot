#include "endless_loops.h"
#include "graveyard_order.h"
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

// Whether the player had no other answer, or none that the rules ask them for: another order of triggers or of cards in a
// graveyard, something to do rather than pass, an offer to accept.
bool forced(const Battle& b, const game_action& action) {
    if (std::holds_alternative<pass_action>(action.payload) || graveyard_order_player(b) == action.player) return true;
    if (const auto* answer = std::get_if<optional_action>(&action.payload); answer && !answer->accept) return true;
    if (const auto* answer = std::get_if<payment_action>(&action.payload); answer && !answer->pay) return true;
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

bool all_forced(const loop_watch& watch) {
    Battle b = *watch.start;
    for (const auto& each : watch.actions)
        if (!forced(b, each) || !engine_detail::carry_out_action(b, each)) return false;
    return true;
}

// What an action from this position may not lead to.
std::shared_ptr<const std::vector<std::string>> barred_from(const std::vector<loop_ban>& bans, const std::string& position) {
    std::vector<std::string> results;
    for (const auto& each : bans)
        if (each.position == position) results.push_back(each.result);
    return results.empty() ? nullptr : std::make_shared<const std::vector<std::string>>(std::move(results));
}

// The same position has come up again. Makes the game a draw, or bars the choice its player must make differently.
void went_around(Battle& b, const loop_watch& watch) {
    struct choice { Battle before; loop_ban ban; };
    std::vector<choice> choices[2];   // the last few of each player
    Battle game = *watch.start;
    const auto bans = b.loop_bans ? *b.loop_bans : std::vector<loop_ban>{};
    for (const auto& each : watch.actions) {
        const std::string position = engine_detail::loop_state(game);
        game.barred_results = barred_from(bans, position);
        const bool free = !forced(game, each);
        std::optional<Battle> before;
        if (free) before = game;
        if (!engine_detail::carry_out_action(game, each)) return;
        if (!free) continue;
        auto& theirs = choices[each.player];
        theirs.push_back({std::move(*before), {position, engine_detail::loop_state(game)}});
        if (theirs.size() > 32) theirs.erase(theirs.begin());
    }
    for (const int player : {b.active_player, 1 - b.active_player})
        for (auto last = choices[player].rbegin(); last != choices[player].rend(); ++last) {
            auto more = bans;
            more.push_back(last->ban);
            last->before.barred_results = barred_from(more, last->ban.position);
            if (legal_game_actions(last->before).empty()) continue;   // it comes to the same whatever they choose
            b.loop_bans = std::make_shared<const std::vector<loop_ban>>(std::move(more));
            return;
        }
    engine_detail::finish_game(b, draw_result);
}

// The amounts that may grow without end in a loop; the rest must be the same each time around.
struct amounts {
    int life, energy, experience, mana, counters;
    bool operator<=(const amounts& o) const {
        return life <= o.life && energy <= o.energy && experience <= o.experience && mana <= o.mana && counters <= o.counters;
    }
};
amounts take_amounts(Player& player) {
    amounts taken{player.life, player.energy, player.experience, player.mana.total(), 0};
    player.life = 1;
    player.energy = player.experience = 0;
    player.mana = {};
    player.combat_mana = {};
    for (auto& object : player.battlefield)
        if (const auto found = object.counters.find("+1/+1"); found != object.counters.end() && found->second > 1) {
            taken.counters += found->second - 1;
            found->second = 1;
        }
    return taken;
}
bool same_but_for_growth(Battle before, Battle after) {
    for (int player = 0; player < 2; ++player) {
        const auto was = take_amounts(before.players[player]), is = take_amounts(after.players[player]);
        if (!(was <= is)) return false;
    }
    return engine_detail::loop_state(before) == engine_detail::loop_state(after);
}

// Quick to compare, and the same whenever the position is.
std::string outline_of(const Battle& b) {
    std::ostringstream out;
    out << static_cast<int>(b.step) << ' ' << b.active_player << ' ' << b.priority.holder << ' ' << b.priority.stack.size() << ' '
        << b.priority.pending.size() << ' ' << b.exile.size() << ' ' << b.continuous_effects.size();
    for (const auto& player : b.players)
        out << ' ' << player.hand.size() << ' ' << player.library.size() << ' ' << player.graveyard.size() << ' '
            << player.battlefield.size() << ' ' << player.poison;
    return out.str();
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
                if (done.source_object_id == each.id) {   // as far as anything asks how often it has resolved
                    int asked = 0;
                    for (const auto& effect : each.source->effects)
                        if (effect.ability_index == done.ability_index && (effect.condition == effect_condition::nth_resolution ||
                                                                           effect.condition == effect_condition::not_nth_resolution))
                            asked = std::max(asked, effect.condition_count + 1);
                    if (asked > 0) out << '~' << done.ability_index << ':' << std::min(asked, static_cast<int>(done.count));
                }
        }
    }
    out << "\ncounts " << b.optional_done_turn.size() << ' ' << b.borrowed.size() << ' ' << b.gains_as_permanent.size() << ' '
        << b.linked_exiles.size() << ' ' << b.exile_abilities.size() << ' ' << b.granted_mana_abilities.size() << ' '
        << b.times_monarch[0] << ' ' << b.times_monarch[1] << ' ' << b.priority.one_pass << ' ' << b.priority.holder
        << "\nrandom " << b.rng;
    return out.str();
}

bool engine_detail::goes_on_looping(const std::vector<std::string>& barred_results, const Battle& after) {
    return std::find(barred_results.begin(), barred_results.end(), loop_state(after)) != barred_results.end();
}

void engine_detail::watch_for_loops(Battle& b, const game_action& action) {
    if (b.turn_number != b.loop_turn || b.step == turn_step::game_over) {
        b.loop_turn = b.turn_number;
        b.actions_since_choice = b.actions_this_turn = 0;
        b.loop.reset();
        b.loop_bans.reset();
        b.barred_results.reset();
        if (b.step == turn_step::game_over) return;
    }
    b.actions_since_choice = only_answers(action.payload) ? b.actions_since_choice + 1 : 0;
    ++b.actions_this_turn;
    if (b.actions_since_choice < forced_actions_before_watching && b.actions_this_turn < turn_actions_before_watching) {
        b.loop.reset();
        return;
    }
    const bool comparable = priority_player(b) >= 0 && graveyard_order_player(b) < 0;
    auto watch = b.loop ? std::make_shared<loop_watch>(*b.loop) : std::make_shared<loop_watch>();
    bool again = false;   // the position has come up again: compare with this one from now on
    if (b.loop) {
        watch->actions.push_back(action);
        if (comparable && outline_of(b) == watch->outline) {
            if (loop_state(b) == loop_state(*watch->start)) {
                went_around(b, *watch);
                if (b.step == turn_step::game_over) {
                    b.loop.reset();
                    b.barred_results.reset();
                    return;
                }
                again = true;
                watch->rounds = 0;
            } else if (same_but_for_growth(*watch->start, b) && all_forced(*watch)) {
                again = true;
                if (++watch->rounds >= growing_rounds_for_draw) {
                    b.loop.reset();
                    finish_game(b, draw_result);
                    return;
                }
            }
        }
    }
    b.barred_results = b.loop_bans ? barred_from(*b.loop_bans, loop_state(b)) : nullptr;
    if (comparable && (again || !b.loop || watch->actions.size() >= watch->patience)) {
        if (again) watch->patience = 64;
        else {
            if (b.loop) watch->patience = std::min<std::size_t>(watch->patience * 2, 2048);
            watch->rounds = 0;
        }
        b.loop.reset();
        watch->start = std::make_shared<const Battle>(b);
        watch->outline = outline_of(b);
        watch->actions.clear();
    } else if (!b.loop) {
        return;
    }
    b.loop = std::move(watch);
}
