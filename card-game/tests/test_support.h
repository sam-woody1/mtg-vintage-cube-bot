#pragma once

#include "battle.h"
#include "combat.h"
#include "zones.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

extern int passed;
extern int failed;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (condition) { ++passed; }                                        \
        else { ++failed; std::cout << "  FAIL  line " << __LINE__ << ": " #condition "\n"; } \
    } while (0)

inline card find_card(const std::vector<card>& cards, const std::string& name) {
    for (const card& c : cards)
        if (c.card_name == name) return c;
    throw std::runtime_error("test setup: no card named " + name);
}

// A battle that has started turn 1, with both players' opening hands kept.
inline Battle started_battle(const std::vector<card>& deck, unsigned seed = 42) {
    Battle b;
    start_battle(b, deck, deck, seed);
    keep_hand(b, 0);
    keep_hand(b, 1);
    return b;
}

inline bool pass_pair(Battle& b) {
    const int first = priority_player(b);
    return first >= 0 && pass_priority(b, first) && pass_priority(b, 1 - first);
}

inline void resolve_pending(Battle& b) {
    for (int i = 0; i < 100; ++i) {
        const int chooser = trigger_choice_player(b);
        if (chooser >= 0) {
            if (!choose_trigger(b, chooser, 0)) break;
        } else if (b.priority.stack.empty() || !pass_pair(b)) {
            break;
        }
    }
}

inline void assign_default_damage(Battle& b) {
    std::vector<combat_damage_assignment> assignments;
    for (const auto& choice : pending_combat_damage(b)) {
        combat_damage_assignment assignment{choice.attacker_id, {}};
        int remaining = choice.damage;
        for (const auto& blocker : choice.blockers) {
            const int amount = choice.can_damage_defender ? std::min(remaining, blocker.lethal_damage) : remaining;
            assignment.blockers.push_back({blocker.id, amount});
            remaining -= amount;
        }
        assignment.to_defender = remaining;
        assignments.push_back(assignment);
    }
    if (!assignments.empty()) CHECK(assign_combat_damage(b, b.active_player, assignments));
}

inline void advance_one(Battle& b) {
    if (b.step == turn_step::declare_attackers && !b.combat_declared) declare_attackers(b, {});
    if (b.step == turn_step::declare_blockers && !b.combat_declared) declare_blockers(b, {});
    resolve_pending(b);
    if (!pass_pair(b)) advance_step(b);
    assign_default_damage(b);
}

inline void advance_to(Battle& b, turn_step step) {
    for (int i = 0; i < 100 && b.step != step && b.step != turn_step::game_over; ++i)
        advance_one(b);
}

inline bool cast_and_resolve(Battle& b, int player, int index, const std::vector<target>& targets = {}) {
    if (priority_player(b) == 1 - player && !pass_priority(b, 1 - player)) return false;
    if (!play_card(b, player, index, targets)) return false;
    resolve_pending(b);
    return true;
}
// Puts a card straight onto the battlefield, ready to use (no summoning sickness).
// Returns its battlefield index.
inline int put_on_battlefield(Battle& b, int player, const card& c) {
    permanent perm{engine_detail::make_card_instance(b, player, c), player};
    perm.summoning_sick = false;
    b.players[player].battlefield.push_back(perm);
    return static_cast<int>(b.players[player].battlefield.size()) - 1;
}

// Puts a card in a player's hand. Returns its hand index.
inline int put_in_hand(Battle& b, int player, const card& c) {
    b.players[player].hand.push_back(engine_detail::make_card_instance(b, player, c));
    return static_cast<int>(b.players[player].hand.size()) - 1;
}

// Puts a card in a player's graveyard. Returns its object ID.
inline int add_to_graveyard(Battle& b, int player, const card& c) {
    b.players[player].graveyard.push_back(engine_detail::make_card_instance(b, player, c));
    return b.players[player].graveyard.back().id;
}

// Prints `name: what` and fails the check when `ok` is false.
void report(bool ok, const std::string& name, const char* what);
mana_pool pool_of(int w, int u, int b, int r, int g, int c);

// Puts a card on top of a player's library. Returns its object ID.
inline int put_on_library_top(Battle& b, int player, const card& c) {
    b.players[player].library.push_back(engine_detail::make_card_instance(b, player, c));
    return b.players[player].library.back().id;
}

// Replaces a player's hand with these cards. Returns their object IDs in hand order.
inline std::vector<int> set_hand(Battle& b, int player, const std::vector<card>& cards) {
    b.players[player].hand.clear();
    std::vector<int> ids;
    for (const auto& each : cards) ids.push_back(b.players[player].hand[put_in_hand(b, player, each)].id);
    return ids;
}

// Each row edits a copy of cards.db (it must change exactly one row, unless it changes the schema)
// and the loader must refuse it.
struct bad_row { const char* sql; const char* reason; bool schema_change = false; };
void expect_rejected_rows(const bad_row* rows, std::size_t count, const char* what);
template <std::size_t N>
void expect_rejected_rows(const bad_row (&rows)[N], const char* what) { expect_rejected_rows(rows, N, what); }

// ---------------------------------------------------------------------------
// Tests
// ---------------------------------------------------------------------------

void run_stack_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_combat_damage_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_zone_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_ability_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_library_search_tests(const std::vector<card>& starter);
void run_battlefield_search_tests(const std::vector<card>& all);
void run_graveyard_effect_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_graveyard_cast_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_casting_permission_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_continuous_effect_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_effects_catalog_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_zone_replacement_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_zone_event_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_damage_prevention_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_draw_replacement_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_target_filter_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_search_filter_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_library_look_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_hand_choice_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_optional_choice_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_each_player_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_trigger_event_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_counter_variant_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_sacrifice_cost_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_resolution_choice_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_delayed_trigger_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_keyword_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_counter_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_token_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_stage3_extra_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_catalog_tests();
void run_cube_card_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage1_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage1b_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage2_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage2b_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage2c_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage2d_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage2e_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage2f_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage2g_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage2h_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage3a_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage3b_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage3c_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage3d_tests(const std::vector<card>& deck, const std::vector<card>& all);

// Cube cards that have a behaviour test in cube_card_tests.cpp.
extern const std::vector<std::string> cube_cards_with_tests;
// Stage 1 cube cards that have a behaviour test in cube_stage1_tests.cpp.
extern const std::vector<std::string> cube_stage1_cards_with_tests;
extern const std::vector<std::string> cube_stage1b_cards_with_tests;   // cube_stage1b_tests.cpp
extern const std::vector<std::string> cube_stage2_cards_with_tests;    // cube_stage2_tests.cpp
extern const std::vector<std::string> cube_stage2b_cards_with_tests;   // cube_stage2b_tests.cpp
extern const std::vector<std::string> cube_stage2c_cards_with_tests;   // cube_stage2c_tests.cpp
extern const std::vector<std::string> cube_stage2d_cards_with_tests;   // cube_stage2d_tests.cpp
extern const std::vector<std::string> cube_stage2e_cards_with_tests;   // cube_stage2e_tests.cpp
extern const std::vector<std::string> cube_stage2f_cards_with_tests;   // cube_stage2f_tests.cpp
extern const std::vector<std::string> cube_stage2g_cards_with_tests;   // cube_stage2g_tests.cpp
extern const std::vector<std::string> cube_stage2h_cards_with_tests;   // cube_stage2h_tests.cpp
extern const std::vector<std::string> cube_stage3a_cards_with_tests;   // cube_stage3a_tests.cpp
extern const std::vector<std::string> cube_stage3b_cards_with_tests;   // cube_stage3b_tests.cpp
extern const std::vector<std::string> cube_stage3c_cards_with_tests;   // cube_stage3c_tests.cpp
extern const std::vector<std::string> cube_stage3d_cards_with_tests;   // cube_stage3d_tests.cpp
