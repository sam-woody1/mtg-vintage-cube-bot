#pragma once

#include "game_actions.h"

#include <functional>

struct spell_start {
    card_ref definition;
    int spell_id;
    bool alternatives;
    cost_choice base;
    std::function<action_payload(const std::vector<target>&, const cost_choice&)> make;
    std::optional<mana_cost> paid;
    bool own_graveyard_cost;
    int escape;
    bool retrace;
    int increase;
};
struct activation_start {
    card_ref definition;
    activated_ability ability;
    int source_id;
    bool permanent;
    int named;
};
struct move_starts {
    std::vector<game_action> whole;
    std::vector<spell_start> spells;
    std::vector<activation_start> activations;
};
struct move_target { target probe; target chosen; };

namespace engine_detail {
move_starts starts_of_moves(const Battle& b);
std::optional<std::vector<int>> first_trigger_modes(const Battle& b, const stack_entry& entry);
std::vector<move_target> everything_to_target(const Battle& b, int chooser);
}
