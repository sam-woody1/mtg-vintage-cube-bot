#pragma once

#include "player.h"
#include "stack.h"
#include "casting_permissions.h"
#include "zone_replacements.h"
#include "damage.h"
#include "draws.h"
#include <random>

constexpr int opening_hand_size = 7;
constexpr int max_hand_size = 7;


enum class turn_step {
    opening_hand,
    untap, upkeep, draw, 
    main1, 
    begin_combat, declare_attackers, declare_blockers, combat_damage, end_combat,
    main2, 
    end, cleanup, 
    game_over
};

// "At the beginning of the next end step, sacrifice it": set up as an instruction resolves
// (rule 603.7). It triggers once, at the beginning of the next end step after it was set up, and
// its ability is the source's 'delayed' rows with `ability_index`, about `object_id`.
struct delayed_trigger {
    card_ref source;
    int controller;
    int ability_index;
    int source_object_id;
    int object_id;
};

namespace engine_detail {
struct zone_move_followup {
    enum class kind { shuffle_library, complete_cleanup } what;
    int player = -1;   // shuffle_library: whose library
};
}

struct Battle {
    Player players [2];

    int active_player = 0;
    int turn_number = 0;      // incremented at the start of each turn
    turn_step step = turn_step::untap;
    int winner = -1;          // index of the winning player, -1 if none yet, draw_result (-2) for a draw
    int next_object_id = 1;
    int next_card_id = 1;
    std::vector<card_instance> exile;
    std::vector<temporary_cast_permission> cast_permissions;
    int next_cast_permission_id = 1;
    std::vector<continuous_effect> continuous_effects;
    std::vector<delayed_trigger> delayed_triggers;
    std::optional<engine_detail::zone_move_batch> zone_moves;
    int next_zone_choice_id = 1;
    // Steps that wait for a paused zone move to finish, run in order (see continue_after_game_event).
    std::vector<engine_detail::zone_move_followup> after_zone_moves;
    std::vector<engine_detail::prevention_effect> damage_prevention;
    std::vector<engine_detail::timed_draw_rule> timed_draw_rules;
    std::optional<engine_detail::damage_batch> pending_damage;
    std::optional<engine_detail::draw_batch> pending_draws;
    std::optional<event_choice> pending_event_choice;
    std::optional<engine_detail::legend_rule_choice> pending_legend_rule;
    std::optional<engine_detail::mana_choice> pending_mana_choice;
    int next_event_choice_id = 1;
    int next_rules_effect_id = 1;
    priority_state priority;
    bool combat_declared = false;  // mandatory declaration for the current combat step
    bool had_attackers = false;
    bool combat_damage_dealt = false;
    // Combat with first or double strike has two combat damage steps (rule 510.4).
    enum class damage_step { only, first_strike, regular } combat_damage_step = damage_step::only;
    std::vector<int> first_strikers;   // had first or double strike as the first-strike step began
    bool cleanup_priority = false;
    std::mt19937 rng;
};

constexpr int draw_result = -2;

void advance_step(Battle& b);
void lose_game(Battle& b, int loser);
bool check_state_based_actions(Battle& b);
// `choice` settles hybrid, Phyrexian and X symbols; `allocation` pays the resulting mana exactly.
bool play_card(Battle& b, int player_index, int hand_index,
               const std::vector<target>& targets = {}, const cost_choice& choice = {},
               const std::optional<mana_pool>& allocation = std::nullopt);
bool cast_from_graveyard(Battle& b, int player_index, int object_id,
                         const std::vector<target>& targets = {},
                         const std::optional<mana_pool>& allocation = std::nullopt,
                         const cost_choice& choice = {});
void start_battle(Battle& b, std::vector<card> deck0, std::vector<card> deck1, unsigned seed,
                  int starting_player = 0);
bool keep_hand(Battle& b, int player_index);
bool mulligan(Battle& b, int player_index);
bool put_on_bottom(Battle& b, int player_index, std::vector<int> hand_indexes);
bool tap_for_mana (Battle& b, int player_index, int permanent_index);
permanent* find_permanent(Battle& b, int id);   // nullptr if nothing has that id (it left the battlefield)
const permanent* find_permanent(const Battle& b, int id);
// deathtouch = the damage comes from a deathtouch source (any amount kills a creature)
void mark_damage(Battle& b, const target& t, int amount, bool deathtouch = false);
int current_power(const Battle& b, const permanent& p);
int current_toughness(const Battle& b, const permanent& p);
bool discard_to_hand_size(Battle& b, std::vector<int> hand_indexes);

namespace engine_detail {
// Your main phase with an empty stack: when sorceries are cast (rule 307.1).
bool sorcery_timing(const Battle& b, int player);
void complete_cleanup(Battle& b);
void finish_game(Battle& b, int winner);

// The resolution choice of type Request that is waiting for an answer, if that is the one.
template <class Request>
const Request* pending_resolution_choice(const Battle& b) {
    if (b.step == turn_step::game_over || b.zone_moves || !b.priority.resolving || !b.priority.resolving->choice)
        return nullptr;
    return std::get_if<Request>(&*b.priority.resolving->choice);
}
// Clears the answered choice and carries on resolving, unless a game event is still pending.
void finish_resolution_choice(Battle& b);
// Runs `followup` now, or once the pending zone move finishes.
void after_zone_moves(Battle& b, zone_move_followup followup);
bool run_zone_move_followups(Battle& b);
}

