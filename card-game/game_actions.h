#pragma once

#include "abilities.h"
#include "mana_abilities.h"
#include "combat.h"
#include "spell_copies.h"

#include <array>
#include <variant>

enum class decision_kind {
    finished, opening_hand, advance, replacement, library_search, library_look, trigger,
    priority, attackers, blockers, combat_damage, discard, game_event, hand_choice, optional_choice, color_choice,
    mana_payment,
    permanent_choice,
    copy_targets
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
struct turn_up_action { int object_id; std::optional<mana_pool> allocation = std::nullopt; cost_choice choice{}; };
struct begin_action { int object_id; int exile_id; };
struct advance_action {};
struct replacement_action { int request_id; int choice; };
struct game_event_action { int request_id; int choice; std::vector<int> distribution{}; };
struct search_action { int request_id; std::optional<int> object_id; };
struct look_action { int request_id; library_look_choice choice; };
struct hand_choice_action { int request_id; std::vector<int> object_ids; };
struct permanent_choice_action { int request_id; std::vector<int> object_ids; };
struct optional_action { int request_id; bool accept; };
struct color_action { int request_id; color_mask color; };
struct payment_action { int request_id; bool pay; };
struct trigger_action {
    std::size_t pending_index;
    std::vector<target> targets;
    std::vector<int> division{};
    std::vector<int> modes{};
};
struct copy_action { int request_id; std::vector<target> targets{}; };
struct plot_action { int object_id; std::optional<mana_pool> allocation{}; };
struct companion_action { std::optional<mana_pool> allocation{}; };
struct pass_action {};
struct play_action {
    int object_id;
    std::vector<target> targets{};
    cost_choice choice{};
    std::optional<mana_pool> allocation{};
};
struct tap_action { int object_id; };
struct graveyard_cast_action {
    int object_id;
    std::vector<target> targets{};
    std::optional<mana_pool> allocation{};
    cost_choice choice{};
};
struct permitted_cast_action {
    int object_id;
    int permission_id;
    std::vector<target> targets{};
    std::optional<mana_pool> allocation{};
    cost_choice choice{};
};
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
struct mana_action {
    int object_id;
    int ability_index;
    int option = 0;
    std::optional<mana_pool> allocation{};
    cost_choice choice{};
};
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
    payment_action, permanent_choice_action, prepared_cast_action, copy_action, plot_action,
    begin_action, turn_up_action, companion_action>;

struct game_action {
    int player;
    action_payload payload;
};

struct game_setup {
    std::array<std::vector<card>, 2> decks;
    unsigned seed = 0;
    int starting_player = 0;
    companion_choices companions{};
};

game_decision current_decision(const Battle& b);
bool apply_game_action(Battle& b, const game_action& action);
bool is_legal_game_action(const Battle& b, const game_action& action);
std::optional<std::size_t> replay_game(Battle& b, const game_setup& setup,
                                       const std::vector<game_action>& actions);

namespace legal_action_caps {
constexpr int max_x = 20;
constexpr std::size_t target_sets = 96;
constexpr std::size_t target_rows = 1024;
constexpr int refusals_before_giving_up = 2;
constexpr std::size_t cost_variants = 96;
constexpr std::size_t cost_variants_built = 4096;
constexpr std::size_t card_sets = 64;
constexpr std::size_t ordered_card_sets = 128;
constexpr std::size_t cost_card_sets = 16;
constexpr std::size_t sacrifice_rows = 64;
constexpr std::size_t crew_subsets_scanned = 512;
constexpr int phyrexian_all_up_to = 3;
constexpr std::size_t attack_sets = 256;
constexpr std::size_t block_sets = 256;
constexpr std::size_t block_pairs = 16;
constexpr std::size_t damage_sets = 96;
constexpr std::size_t damage_splits = 48;
constexpr std::size_t look_sets = 64;
constexpr std::size_t scry_orders_up_to = 3;
constexpr int scry_split_cards = 6;
constexpr int arrange_orders_up_to = 4;
constexpr std::size_t distributions = 48;
constexpr std::size_t divisions = 128;
constexpr int max_replicate = 10;
constexpr std::size_t copy_target_sets = 48;
}

std::vector<game_action> legal_game_actions(const Battle& b);
std::vector<game_action> legal_game_actions(const Battle& b, int player);

std::string format_game_action(const game_action& action);
std::optional<game_action> parse_game_action(const std::string& text);
