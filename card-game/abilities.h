#pragma once

#include "mana.h"
#include "stack.h"

struct activation_payment {
    std::optional<mana_pool> mana = std::nullopt;
    cost_choice choice{};   // hybrid and Phyrexian symbols, and what is sacrificed
};

// `source_id` is a battlefield object, or for an ability activated from hand (such as
// cycling) a card in the player's hand.
bool activate_ability(Battle& b, int player, int source_id, int ability_index,
                      const std::vector<target>& targets = {}, const activation_payment& payment = {});

// The ability's mana cost for `player` now: its printed cost, less {1} for each permanent they
// control matching its cost_reduction_filter (Channel), generic mana only and never below {0}.
mana_cost activation_mana_cost(const Battle& b, int player, const activated_ability& ability);
