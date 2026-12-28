#pragma once

#include "effects.h"
#include "battle.h"
#include "game_actions.h"
#include "combat.h"
#include "zones.h"

#include <algorithm>
#include <iostream>
#include <stdexcept>

extern int passed;
extern int failed;
// With CARD_TESTS_FAIL_FAST set (the mutation runners set it), the first failure prints the
// summary line and exits: a mutant is caught as soon as one check fails.
void stop_if_fail_fast();

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (condition) { ++passed; }                                        \
        else { ++failed; std::cout << "  FAIL  line " << __LINE__ << ": " #condition "\n"; stop_if_fail_fast(); } \
    } while (0)

inline card find_card(const std::vector<card>& cards, const std::string& name) {
    for (const card& c : cards)
        if (c.card_name == name && !c.is_face) return c;   // a face may share a real card's name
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

// `at_opponent`: a trigger with "target opponent" as its one target is aimed there; anything else with
// a target stops it, for the test to choose.
inline void resolve_pending(Battle& b, bool at_opponent = false) {
    for (int i = 0; i < 100; ++i) {
        const int chooser = trigger_choice_player(b);
        if (chooser >= 0) {
            const auto& waiting = b.priority.pending.front();
            const auto needs = targets_needed(waiting.source, waiting.event, waiting.ability_index);
            const bool opponent = at_opponent && needs.size() == 1 && needs.front().kind == target_kind::target_opponent;
            if (!choose_trigger(b, chooser, 0, opponent ? std::vector<target>{{1 - chooser, -1}} : std::vector<target>{}))
                break;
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
    // The fewest attackers allowed: none, or the creatures that must attack.
    if (b.step == turn_step::declare_attackers && !b.combat_declared)
        declare_attackers(b, required_attackers(b, b.active_player));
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
// A fresh copy of cards.db named for this process ("cards.<label>.<pid>.db"), so two test runs
// never share it. Copying retries for a moment if the file is locked (a sync client or virus
// scanner holding it). Empty if no copy could be made. remove_scratch_database never throws.
std::string scratch_database(const char* label);
void remove_scratch_database(const std::string& path);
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
void run_stage3_combat_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_stage3_part6_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_stage4_part1_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_stage4_part2_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_stage4_part3_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_stage4_part4_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_stage4_part5_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_rng_tests();
void run_static_ability_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_alternative_cost_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_modal_spell_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_planeswalker_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_equipment_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_card_face_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_transform_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_planeswalker_face_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_legal_actions_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_condition_tap_counter_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cost_and_library_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_converge_explore_fight_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_player_rule_static_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_subtype_effect_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_combat_restriction_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_divided_copy_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_emblem_spellcount_tests(const std::vector<card>& deck, const std::vector<card>& all);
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
void run_cube_stage3e_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage3f_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage4a_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage4b_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage4c_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage4d_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage4e_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage5a_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage5b_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage5c_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage6a_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage6b_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage6c_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage6d_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage6e_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7a_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7b_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7c_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7d_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7e_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7f_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7g_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7h_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7i_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7j_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_impulse_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7k_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7o_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_artifact_mana_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7m_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_monarch_blink_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7l_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_graveyard_finisher_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7n_tests(const std::vector<card>& deck, const std::vector<card>& all);
// Lane O: abilities from hand, Lhurgoyfs and voting.
void run_hand_land_ability_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7r_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_aura_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7p_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_saga_modal_trigger_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7q_tests(const std::vector<card>& deck, const std::vector<card>& all);
// Lane P: the remaining planeswalkers.
void run_planeswalker_extra_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage7s_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_classic_spell_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane Q
void run_cube_stage7t_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_equipment_extra_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane R
void run_cube_stage7u_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_copy_token_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane S
void run_cube_stage7v_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_creature_trigger_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane T
void run_cube_stage7w_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_keyword_mechanic_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane U
void run_cube_stage7x_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_entry_choice_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane V
void run_cube_stage7y_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_replacement_exile_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane W
void run_cube_stage7z_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_mtgo1_tests(const std::vector<card>& deck, const std::vector<card>& all);
extern const std::vector<std::string> cube_mtgo1_cards_with_tests;   // cube_mtgo1_tests.cpp
void run_cube_mtgo2_tests(const std::vector<card>& deck, const std::vector<card>& all);
extern const std::vector<std::string> cube_mtgo2_cards_with_tests;   // cube_mtgo2_tests.cpp
void run_cube_mtgo3_tests(const std::vector<card>& deck, const std::vector<card>& all);
extern const std::vector<std::string> cube_mtgo3_cards_with_tests;   // cube_mtgo3_tests.cpp
void run_cube_mtgo4_tests(const std::vector<card>& deck, const std::vector<card>& all);
extern const std::vector<std::string> cube_mtgo4_cards_with_tests;   // cube_mtgo4_tests.cpp
void run_cube_mtgo5_tests(const std::vector<card>& deck, const std::vector<card>& all);
extern const std::vector<std::string> cube_mtgo5_cards_with_tests;   // cube_mtgo5_tests.cpp
void run_cube_mtgo6_tests(const std::vector<card>& deck, const std::vector<card>& all);
extern const std::vector<std::string> cube_mtgo6_cards_with_tests;   // cube_mtgo6_tests.cpp
void run_cube_mtgo7_tests(const std::vector<card>& deck, const std::vector<card>& all);
extern const std::vector<std::string> cube_mtgo7_cards_with_tests;   // cube_mtgo7_tests.cpp
void run_cube_mtgo8_tests(const std::vector<card>& deck, const std::vector<card>& all);
extern const std::vector<std::string> cube_mtgo8_cards_with_tests;   // cube_mtgo8_tests.cpp
void run_companion_tests(const std::vector<card>& all);
void run_rules_gaps_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_exact_rules_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_one_off_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane X
void run_cube_stage8a_tests(const std::vector<card>& deck, const std::vector<card>& all);
void run_cube_stage8b_tests(const std::vector<card>& deck, const std::vector<card>& all);   // lane Y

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
extern const std::vector<std::string> cube_stage3e_cards_with_tests;   // cube_stage3e_tests.cpp
extern const std::vector<std::string> cube_stage3f_cards_with_tests;   // cube_stage3f_tests.cpp
extern const std::vector<std::string> cube_stage4a_cards_with_tests;   // cube_stage4a_tests.cpp
extern const std::vector<std::string> cube_stage4b_cards_with_tests;   // cube_stage4b_tests.cpp
extern const std::vector<std::string> cube_stage4c_cards_with_tests;   // cube_stage4c_tests.cpp
extern const std::vector<std::string> cube_stage4d_cards_with_tests;   // cube_stage4d_tests.cpp
extern const std::vector<std::string> cube_stage4e_cards_with_tests;   // cube_stage4e_tests.cpp
extern const std::vector<std::string> cube_stage5a_cards_with_tests;   // cube_stage5a_tests.cpp
extern const std::vector<std::string> cube_stage5b_cards_with_tests;   // cube_stage5b_tests.cpp
extern const std::vector<std::string> cube_stage5c_cards_with_tests;   // cube_stage5c_tests.cpp
extern const std::vector<std::string> cube_stage6a_cards_with_tests;   // cube_stage6a_tests.cpp
extern const std::vector<std::string> cube_stage6b_cards_with_tests;   // cube_stage6b_tests.cpp
extern const std::vector<std::string> cube_stage6c_cards_with_tests;   // cube_stage6c_tests.cpp
extern const std::vector<std::string> cube_stage6d_cards_with_tests;   // cube_stage6d_tests.cpp
extern const std::vector<std::string> cube_stage6e_cards_with_tests;   // cube_stage6e_tests.cpp
extern const std::vector<std::string> cube_stage7a_cards_with_tests;   // cube_stage7a_tests.cpp
extern const std::vector<std::string> cube_stage7b_cards_with_tests;   // cube_stage7b_tests.cpp
extern const std::vector<std::string> cube_stage7c_cards_with_tests;   // cube_stage7c_tests.cpp
extern const std::vector<std::string> cube_stage7d_cards_with_tests;   // cube_stage7d_tests.cpp
extern const std::vector<std::string> cube_stage7e_cards_with_tests;   // cube_stage7e_tests.cpp
extern const std::vector<std::string> cube_stage7f_cards_with_tests;   // cube_stage7f_tests.cpp
extern const std::vector<std::string> cube_stage7g_cards_with_tests;   // cube_stage7g_tests.cpp
extern const std::vector<std::string> cube_stage7h_cards_with_tests;   // cube_stage7h_tests.cpp
extern const std::vector<std::string> cube_stage7i_cards_with_tests;   // cube_stage7i_tests.cpp
extern const std::vector<std::string> cube_stage7j_cards_with_tests;   // cube_stage7j_tests.cpp
extern const std::vector<std::string> cube_stage7k_cards_with_tests;   // cube_stage7k_tests.cpp
extern const std::vector<std::string> cube_stage7o_cards_with_tests;   // cube_stage7o_tests.cpp
extern const std::vector<std::string> cube_stage7m_cards_with_tests;   // cube_stage7m_tests.cpp
extern const std::vector<std::string> cube_stage7l_cards_with_tests;   // cube_stage7l_tests.cpp
extern const std::vector<std::string> cube_stage7n_cards_with_tests;   // cube_stage7n_tests.cpp
extern const std::vector<std::string> cube_stage7r_cards_with_tests;   // cube_stage7r_tests.cpp (lane O)
extern const std::vector<std::string> cube_stage7p_cards_with_tests;   // cube_stage7p_tests.cpp
extern const std::vector<std::string> cube_stage7q_cards_with_tests;   // cube_stage7q_tests.cpp
extern const std::vector<std::string> cube_stage7s_cards_with_tests;   // cube_stage7s_tests.cpp (lane P)
extern const std::vector<std::string> cube_stage7t_cards_with_tests;   // cube_stage7t_tests.cpp (lane Q)
extern const std::vector<std::string> cube_stage7u_cards_with_tests;   // cube_stage7u_tests.cpp (lane R)
extern const std::vector<std::string> cube_stage7v_cards_with_tests;   // cube_stage7v_tests.cpp (lane S)
extern const std::vector<std::string> cube_stage7w_cards_with_tests;   // cube_stage7w_tests.cpp (lane T)
extern const std::vector<std::string> cube_stage7x_cards_with_tests;   // cube_stage7x_tests.cpp (lane U)
extern const std::vector<std::string> cube_stage7y_cards_with_tests;   // cube_stage7y_tests.cpp (lane V)
extern const std::vector<std::string> cube_stage7z_cards_with_tests;   // cube_stage7z_tests.cpp (lane W)
extern const std::vector<std::string> cube_stage8a_cards_with_tests;   // cube_stage8a_tests.cpp (lane X)
extern const std::vector<std::string> cube_stage8b_cards_with_tests;   // cube_stage8b_tests.cpp (lane Y)

// A started game in player 0's first main phase with empty mana pools, and the helpers most
// behaviour tests need. Test files derive from it to add their own.
struct game_fixture {
    Battle b;
    const std::vector<card>& all;
    game_fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    // Puts a card straight onto the battlefield, ready to attack or tap; returns its object ID.
    int field(int player, const std::string& name) {
        const int id = b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
        find_permanent(b, id)->summoning_sick = false;
        return id;
    }
    // Casts or plays a card from `player`'s hand with this mana; returns the new stack item's ID
    // (0 if refused, or the land's object ID for a land).
    int start(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        if (!apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), {}}}))
            return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    // Player 0 casts it and everything resolves.
    bool cast(const std::string& name, const mana_pool& pool, std::vector<target> targets = {}) {
        if (!start(0, name, pool, std::move(targets))) return false;
        resolve_pending(b);
        return true;
    }
    int first(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int count(int player, const std::string& name) const {
        const auto& field = b.players[player].battlefield;
        return static_cast<int>(std::count_if(field.begin(), field.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    int counters(int id, const std::string& kind) const {
        const permanent* object = find_permanent(b, id);
        return object ? object->counter_count(kind) : -1;
    }
    int index_of(int player, int id) const {
        const auto& objects = b.players[player].battlefield;
        for (std::size_t i = 0; i < objects.size(); ++i)
            if (objects[i].id == id) return static_cast<int>(i);
        return -1;
    }
    // On to `player`'s next upkeep, with hands emptied so cleanup never stops to discard.
    void next_upkeep_of(int player) {
        for (int turns = 0; turns < 4; ++turns) {   // a stuck game fails instead of hanging
            b.players[0].hand.clear();
            b.players[1].hand.clear();
            advance_to(b, turn_step::cleanup);
            advance_to(b, turn_step::upkeep);
            resolve_pending(b);
            if (b.active_player == player && b.step == turn_step::upkeep) return;
        }
        CHECK(!"next_upkeep_of: the game didn't reach that player's upkeep");
    }
};
