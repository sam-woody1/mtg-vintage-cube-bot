#pragma once

#include "zones.h"

#include <array>
#include <string>

enum class zone_choice_kind { order, pay_life, discard_land, copy, entry_choice, attack_target, enchant };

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
    entry_choice_kind entry_kind = entry_choice_kind::player;
};

int zone_choice_player(const Battle& b);
std::optional<zone_replacement_choice> zone_choice_for(const Battle& b, int viewer);
bool choose_zone_replacement(Battle& b, int player, int request_id, int selection);
std::vector<std::string> nameable_cards(const Battle& b, int chooser, const target_filter& filter);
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

struct waiting_zone_moves {
    std::vector<zone_move> moves;
    int token_creator = -1;
};

struct zone_move_batch {
    std::vector<planned_zone_move> moves;
    int token_creator = -1;
    std::array<int, 2> life_reserved{};
    std::optional<zone_replacement_choice> choice;
    std::size_t chosen_move = 0;
    std::vector<replacement_source> choices;
};

bool token_enters_tapped(const Battle& b, const card_ref& definition, int controller);
bool plan_zone_moves(Battle& b);
std::vector<int> commit_zone_moves(Battle& b);
}
