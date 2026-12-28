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
    mana_payment,      // "unless its controller pays": pay, decline, or activate mana abilities first
    permanent_choice,  // permanents to sacrifice or untap while a spell or ability resolves
    copy_targets       // keep or change the targets of a copy of a spell (rule 707.10c)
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
// Lane Y: turn_face_up.
struct turn_up_action { int object_id; std::optional<mana_pool> allocation = std::nullopt; cost_choice choice{}; };
struct begin_action { int object_id; int exile_id; };   // lane Y: begin_with_card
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
struct trigger_action {
    std::size_t pending_index;
    std::vector<target> targets;
    std::vector<int> division{};   // a divided instruction's amount for each of its targets
    std::vector<int> modes{};      // a modal ability's chosen modes (rule 603.3c)
};
// The targets of a copy of a spell: one per target, an unchosen one keeping the original's.
struct copy_action { int request_id; std::vector<target> targets{}; };
// Lane U: plot a hand card (a special action, plot_card).
struct plot_action { int object_id; std::optional<mana_pool> allocation{}; };
// Pay {3} and put your companion into your hand (a special action, companion_to_hand).
struct companion_action { std::optional<mana_pool> allocation{}; };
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

// Identifies the next decision and its player. Automatic advances use player -1.
game_decision current_decision(const Battle& b);
bool apply_game_action(Battle& b, const game_action& action);
// Probe legality without changing the game. Accepted actions can be recorded and replayed.
bool is_legal_game_action(const Battle& b, const game_action& action);
// Replays a prefix or a complete game. Returns the index of the first rejected
// action, if any, and leaves the battle at the last accepted state.
std::optional<std::size_t> replay_game(Battle& b, const game_setup& setup,
                                       const std::vector<game_action>& actions);

// Limits on legal_game_actions for choices whose full space is too large to list. Each family of
// combinations has a fixed order, and when it is larger than its cap, that many of them spread
// evenly over the whole order are listed: the same game always gives the same list, both seats get
// the same choices in mirrored positions, and no card or creature is always in or always out.
// apply_game_action accepts any legal action, listed or not; a move_builder (move_builder.h) leads to every one of them. Every hard-coded limit of the enumerator is here.
namespace legal_action_caps {
constexpr int max_x = 20;                  // X (and "pay X life", loyalty -X): every value up to this, then every fifth,
                                           // the opponent's life total and the most that is affordable
constexpr std::size_t target_sets = 96;    // target combinations per way of casting or activating
constexpr std::size_t target_rows = 1024;  // rows of the per-target product looked at for those (repeats dropped)
// For one way of casting or activating: after this many target sets in a row are refused with none
// accepted, the rest are skipped (they fail for a reason the targets don't change, such as mana).
constexpr int refusals_before_giving_up = 2;
constexpr std::size_t cost_variants = 96;  // cost choices (modes, alternative costs, sacrifices, ...) per card or ability
constexpr std::size_t cost_variants_built = 4096;   // the cost choices put together before those are picked
constexpr std::size_t card_sets = 64;      // subsets of cards or permanents (discards, bottoms, sacrifices, picks)
constexpr std::size_t ordered_card_sets = 128;   // cards put on top of the library in any order
constexpr std::size_t cost_card_sets = 16; // sets of two or more for one cost component (pitch, discard, exile, return,
                                           // crew); a single card or permanent: card_sets
constexpr std::size_t sacrifice_rows = 64; // rows of the "sacrifice a ..." product looked at (repeats dropped)
constexpr std::size_t crew_subsets_scanned = 512;  // crew sets looked at for minimal ones (after the strongest-first set)
constexpr int phyrexian_all_up_to = 3;     // every life/mana pick up to this many Phyrexian symbols; then all mana,
                                           // all life and the engine's default
// Attacks: every way to send each creature at the player, at a planeswalker or nowhere when there are
// at most attack_sets; beyond that none, all, each alone and all but one (each at one defender, with
// the creatures that must attack), then others spread over all of them.
constexpr std::size_t attack_sets = 256;   // attack declarations listed (legal ones counted)
constexpr std::size_t block_sets = 256;    // block declarations (every combination when they fit, or canonical ones and others)
constexpr std::size_t block_pairs = 16;    // canonical blocks: pairs of blockers per attacker (for menace)
constexpr std::size_t damage_sets = 96;    // combat damage assignments
constexpr std::size_t damage_splits = 48;  // ways to split one attacker's damage, besides the canonical ones
constexpr std::size_t look_sets = 64;      // library_look arrangements
constexpr std::size_t scry_orders_up_to = 3;  // scry/surveil: every order of the cards kept on top, up to this many
constexpr int scry_split_cards = 6;        // scry/surveil: top/away splits of this many first cards (after all top, all away)
constexpr int arrange_orders_up_to = 4;    // arrange: every order up to this many cards, then canonical ones
constexpr std::size_t distributions = 48;  // damage prevention distributions
// A divided amount (Fury, Pyrokinesis): for each way of casting or putting the ability on the
// stack, at most this many (targets, division) pairs with two or more targets, each number of targets
// getting its share. One target or none is always listed.
constexpr std::size_t divisions = 128;
constexpr int max_replicate = 10;          // replicate paid 0..min(this, what is affordable) times
constexpr std::size_t copy_target_sets = 48;  // target choices for a copy of a spell (keeping them comes first)
}

// A capped, deterministic subset of the legal actions for the current decision (current_decision),
// each accepted by is_legal_game_action, within the limits of legal_action_caps. It always includes
// passing or declining where that is legal (pass, keep, no attack or block, no search pick, ...),
// so it is empty only when the game is over. Mana is paid automatically from the pool (no
// allocation) and hybrid symbols use the engine's default; Phyrexian symbols are listed both ways
// and with the engine's default. tap_action is left out: mana_action with ability 0 does the same.
std::vector<game_action> legal_game_actions(const Battle& b);
// The same, or nothing when `player` isn't the one deciding.
std::vector<game_action> legal_game_actions(const Battle& b, int player);

// One action as a line of text, and back (for replays and logs). parse_game_action returns
// nothing for text that isn't a whole action.
std::string format_game_action(const game_action& action);
std::optional<game_action> parse_game_action(const std::string& text);
