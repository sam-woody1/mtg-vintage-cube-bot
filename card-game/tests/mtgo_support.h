#pragma once

// Helpers for the behaviour tests of the MTGO Vintage Cube additions (CubeAdditions.txt).
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "event_choice.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"

#include <algorithm>
#include <map>

namespace mtgo {
inline target on_player(int player) { target t; t.player_index = player; return t; }
inline target on(int permanent_id) { target t; t.permanent_id = permanent_id; return t; }
inline target on_card(int graveyard_id) { target t; t.graveyard_id = graveyard_id; return t; }
inline target on_stack(int stack_id) { target t; t.stack_id = stack_id; return t; }
inline mana_pool any_mana(int each = 5) { return pool_of(each, each, each, each, each, each); }

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    fixture(const fixture& other) : game_fixture(other) {}   // me and you are its own players
    Player& me = b.players[0];
    Player& you = b.players[1];
    permanent* find(int id) { return find_permanent(b, id); }
    int power(int id) { return find(id) ? current_power(b, *find(id)) : -100; }
    int toughness(int id) { return find(id) ? current_toughness(b, *find(id)) : -100; }
    bool keyword_of(int id, keyword k) { return find(id) && current_has_keyword(b, *find(id), k); }
    // The object ID of a card by name in a zone (0: not there).
    static int in(const std::vector<card_instance>& zone, const std::string& name) {
        for (const auto& each : zone) if (each.source->card_name == name) return each.id;
        return 0;
    }
    static int amount(const std::vector<card_instance>& zone, const std::string& name) {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(), [&](const auto& c) { return c.source->card_name == name; }));
    }
    int bury(int player, const std::string& name) { return add_to_graveyard(b, player, get(name)); }
    int stock(int player, const std::string& name) { return put_on_library_top(b, player, get(name)); }
    int hold(int player, const std::string& name) { return b.players[player].hand[static_cast<std::size_t>(put_in_hand(b, player, get(name)))].id; }
    // Casts a hand card and leaves it on the stack; the stack item's ID, or 0 if refused.
    int put(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets = {}, cost_choice choice = {}) {
        const int id = hold(player, name);
        return play(player, id, pool, std::move(targets), std::move(choice));
    }
    int play(int player, int id, const mana_pool& pool, std::vector<target> targets = {}, cost_choice choice = {}) {
        b.players[player].mana = pool;
        if (priority_player(b) != player) engine_detail::grant_priority(b, player);
        if (!apply_game_action(b, {player, play_action{id, std::move(targets), std::move(choice)}})) return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    bool from_graveyard(int player, int id, const mana_pool& pool, std::vector<target> targets = {}, cost_choice choice = {}) {
        b.players[player].mana = pool;
        return apply_game_action(b, {player, graveyard_cast_action{id, std::move(targets), {}, std::move(choice)}});
    }
    // The first way to cast or play an exiled card its permissions offer.
    bool from_exile(int player, int id, const mana_pool& pool, std::vector<target> targets = {}, cost_choice choice = {}) {
        b.players[player].mana = pool;
        for (const auto& permission : b.cast_permissions)
            if (apply_game_action(b, {player, permitted_cast_action{id, permission.id, targets, {}, choice}})) return true;
        return false;
    }
    bool activate(int player, int source, int index, const mana_pool& pool = {}, std::vector<target> targets = {}, cost_choice choice = {}) {
        if (priority_player(b) != player) engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {std::nullopt, std::move(choice)}}});
    }
    bool make_mana(int player, int source, int index, int option = 0) {
        return apply_game_action(b, {player, mana_action{source, index, option}});
    }
    void resolve() { resolve_pending(b); }
    // Resolves until a trigger of `player` waits for its targets, then chooses them.
    bool aim(int player, std::vector<target> targets) {
        for (int i = 0; i < 20 && trigger_choice_player(b) != player; ++i)
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        return trigger_choice_player(b) == player && apply_game_action(b, {player, trigger_action{0, std::move(targets)}});
    }
    bool answer(int player, bool yes) {
        const auto view = optional_choice_for(b, player);
        return view && choose_optional(b, player, view->request_id, yes);
    }
    bool pay(int player, bool yes) {
        const auto view = mana_payment_for(b, player);
        return view && choose_mana_payment(b, player, view->request_id, yes);
    }
    // Picks this card in a library search (empty: finds nothing).
    bool search(int player, const std::string& name) {
        const auto view = library_search_for(b, player);
        if (!view) return false;
        if (name.empty()) return choose_library_card(b, player, view->request_id, std::nullopt);
        for (const auto& option : view->options)
            if (option.name == name) return choose_library_card(b, player, view->request_id, option.object_id);
        return false;
    }
    bool can_find(int player, const std::string& name) {
        const auto view = library_search_for(b, player);
        return view && std::any_of(view->options.begin(), view->options.end(), [&](const auto& o) { return o.name == name; });
    }
    bool pick_hand(int player, const std::vector<int>& ids) {
        const auto view = hand_choice_for(b, player);
        return view && choose_hand_cards(b, player, view->request_id, ids);
    }
    bool pick_permanents(int player, const std::vector<int>& ids) {
        const auto view = permanent_choice_for(b, player);
        return view && choose_permanents(b, player, view->request_id, ids);
    }
    bool look(int player, const library_look_choice& choice) {
        const auto view = library_look_for(b, player);
        return view && choose_library_look(b, player, view->request_id, choice);
    }
    // A creature attacks alone; stops with its attack triggers waiting or resolved.
    bool attack(const std::vector<int>& ids) {
        advance_to(b, turn_step::declare_attackers);
        return apply_game_action(b, {b.active_player, attack_action{ids}});
    }
    void next_turn_of(int player) {
        next_upkeep_of(player);
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
};
using scenario = void (*)(const std::vector<card>& deck, const std::vector<card>& all, const std::string& name);
struct card_scenario { const char* name; scenario run; };
template <std::size_t N>
void run_scenarios(const card_scenario (&table)[N], const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << std::unitbuf;   // what failed is seen even if a test then crashes
    for (const auto& each : table) {
        try {
            // "Front // Back" is registered by both faces' names and played by the front's.
            const std::string whole = each.name;
            each.run(deck, all, whole.substr(0, whole.find(" // ")));
        } catch (const std::exception& error) {
            report(false, each.name, error.what());
        }
    }
}
template <std::size_t N>
std::vector<std::string> names_of(const card_scenario (&table)[N]) {
    std::vector<std::string> names;
    for (const auto& each : table) names.push_back(each.name);
    return names;
}
}
#define SCENARIO [](const std::vector<card>& deck, const std::vector<card>& all, const std::string& name)
