#pragma once

#include "zones.h"

#include <array>
#include <string>

// discard_land: "you may discard a land card instead" (Mox Diamond). The options are the land
// cards in the player's hand (source_id: the card's object ID).
// copy (lane S): "you may have this enter as a copy of ...": the options are what it may copy
// (source_id: the permanent's or graveyard card's object ID).
// entry_choice (lane V): "as this enters, choose ..." (rule 614.12): one of the options must be
// chosen (selection: a zero-based option index). entry_kind says what they are: players (source_id
// the player index, source_name "Player N"), card names or basic land types (source_name).
enum class zone_choice_kind { order, pay_life, discard_land, copy, entry_choice };

struct zone_replacement_option {
    zone_replacement_kind kind;
    int source_id;
    std::string source_name;
};

struct zone_replacement_choice {
    int id;
    int player;
    zone_choice_kind kind;
    std::string moving_card_name;
    std::vector<zone_replacement_option> options;
    int life_cost = 0;
    entry_choice_kind entry_kind = entry_choice_kind::player;   // lane V: entry_choice only
};

int zone_choice_player(const Battle& b);
std::optional<zone_replacement_choice> zone_choice_for(const Battle& b, int viewer);
// Order choices use a zero-based option index. Payment choices use 0 to
// decline and 1 to pay. A discard_land choice uses 0 to decline (the card goes to its owner's
// graveyard) and N to discard the Nth listed land card. A copy choice uses 0 to enter as itself
// and N to enter as a copy of the Nth listed object. A stale choice ID is rejected.
bool choose_zone_replacement(Battle& b, int player, int request_id, int selection);
// Lane V: the card names a player may name ("choose a card name"): the names of the cards in this
// game (every zone; both faces of a double-faced card; no tokens) matching `filter` (empty: any),
// sorted and each once.
std::vector<std::string> card_names_in_game(const Battle& b, const target_filter& filter);
// The five basic land types, in WUBRG order.
const std::vector<std::string>& basic_land_type_names();

namespace engine_detail {
struct replacement_source {
    int object_id;
    std::size_t rule_index;
    zone_replacement_rule rule;
};

struct planned_zone_move {
    zone_move move;
    int owner;
    int affected_player;
    bool complete = false;
    std::vector<replacement_source> applied;
    std::optional<replacement_source> payment;
};

struct zone_move_batch {
    std::vector<planned_zone_move> moves;
    std::array<int, 2> life_reserved{};
    std::optional<zone_replacement_choice> choice;
    std::size_t chosen_move = 0;
    std::vector<replacement_source> choices;
};

// Whether a token with this definition, created under `controller`, enters tapped: the entering
// replacements apply to tokens too (rule 614.12). Checked before any of a batch enters.
bool token_enters_tapped(const Battle& b, const card_ref& definition, int controller);
bool plan_zone_moves(Battle& b);
std::vector<int> commit_zone_moves(Battle& b);
}
