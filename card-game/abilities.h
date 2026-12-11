#pragma once

#include "mana.h"
#include "stack.h"

struct activation_payment {
    int sacrifice_id = 0;   // object ID for a chosen creature
    std::optional<mana_pool> mana = std::nullopt;
    cost_choice choice{};   // hybrid and Phyrexian symbols in the ability's cost
};

// `source_id` is a battlefield object, or for an ability activated from hand (such as
// cycling) a card in the player's hand.
bool activate_ability(Battle& b, int player, int source_id, int ability_index,
                      const std::vector<target>& targets = {}, const activation_payment& payment = {});
