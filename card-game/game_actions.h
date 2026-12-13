#pragma once

#include "abilities.h"
#include "mana_abilities.h"
#include "combat.h"

#include <array>
#include <variant>

enum class decision_kind {
    finished, opening_hand, advance, replacement, library_search, library_look, trigger,
    priority, attackers, blockers, combat_damage, discard, game_event, hand_choice, optional_choice, color_choice,
    mana_payment,      // "unless its controller pays": pay, decline, or activate mana abilities first
    permanent_choice   // permanents to sacrifice or untap while a spell or ability resolves
};

struct game_decision {
    decision_kind kind;
    int player;
};

struct keep_action {};
struct mulligan_action {};
// Game actions name cards by object ID, never by position, so a recorded action means the same
// thing however a zone is ordered. Targets name permanents with target::permanent_id.
struct bottom_action { std::vector<int> object_ids; };
struct advance_action {};
struct replacement_action { int request_id; int choice; };
struct game_event_action { int request_id; int choice; std::vector<int> distribution{}; };
struct search_action { int request_id; std::optional<int> object_id; };
struct look_action { int request_id; library_look_choice choice; };
// Cards picked from a hand for a discard effect (not the cleanup discard: see discard_action).
struct hand_choice_action { int request_id; std::vector<int> object_ids; };
// Permanents picked for a resolving sacrifice or untap.
struct permanent_choice_action { int request_id; std::vector<int> object_ids; };
// Yes or no to a "you may" instruction.
struct optional_action { int request_id; bool accept; };
struct color_action { int request_id; color_mask color; };
// Pay or decline the cost of "counter target spell unless its controller pays".
struct payment_action { int request_id; bool pay; };
struct trigger_action { std::size_t pending_index; std::vector<target> targets; };
struct pass_action {};
struct play_action {
    int object_id;   // a card in the player's hand
    std::vector<target> targets{};
    cost_choice choice{};                 // hybrid, Phyrexian and X symbols
    std::optional<mana_pool> allocation{};
};
struct tap_action { int object_id; };
struct graveyard_cast_action {
    int object_id;
    std::vector<target> targets{};
    std::optional<mana_pool> allocation;
    cost_choice choice{};
};
struct permitted_cast_action {
    int object_id;
    int permission_id;
    std::vector<target> targets{};
    std::optional<mana_pool> allocation;
    cost_choice choice{};
};
// Cast a copy of the prepare spell of a prepared permanent the player controls (object_id).
struct prepared_cast_action {
    int object_id;
    std::vector<target> targets{};
    std::optional<mana_pool> allocation{};
    cost_choice choice{};
};
struct activate_action {
    int object_id;
    int ability_index;
    std::vector<target> targets{};
    activation_payment payment{};
};
// A mana ability of a battlefield object, or a hand mana ability (object_id is then the hand card's ID).
struct mana_action {
    int object_id;
    int ability_index;
    int option = 0;
    std::optional<mana_pool> allocation{};
    cost_choice choice{};
};
// Each attacker attacks the defending player, or (planeswalker_ids, in the same order; 0 for the
// player, or empty for all players) a planeswalker that player controls.
struct attack_action { std::vector<int> attacker_ids; std::vector<int> planeswalker_ids{}; };
struct block_choice { int blocker_id; int attacker_id; };
struct block_action { std::vector<block_choice> blocks; };
struct damage_action { std::vector<combat_damage_assignment> assignments; };
struct discard_action { std::vector<int> object_ids; };

using action_payload = std::variant<keep_action, mulligan_action, bottom_action, advance_action,
    replacement_action, search_action, trigger_action, pass_action, play_action, tap_action,
    graveyard_cast_action, permitted_cast_action, activate_action, attack_action, block_action,
    damage_action, discard_action, game_event_action, mana_action, look_action, hand_choice_action, optional_action,
    color_action,
    payment_action, permanent_choice_action, prepared_cast_action>;

struct game_action {
    int player;
    action_payload payload;
};

struct game_setup {
    std::array<std::vector<card>, 2> decks;
    unsigned seed = 0;
    int starting_player = 0;
};

// Identifies the next decision and its player. Automatic advances use player -1.
game_decision current_decision(const Battle& b);
bool apply_game_action(Battle& b, const game_action& action);
// Probe legality without changing the game. Accepted actions can be recorded and replayed.
bool is_legal_game_action(const Battle& b, const game_action& action);
// Replays a prefix or a complete game. Returns the index of the first rejected
// action, if any, and leaves the battle at the last accepted state.
std::optional<std::size_t> replay_game(Battle& b, const game_setup& setup,
                                       const std::vector<game_action>& actions);
