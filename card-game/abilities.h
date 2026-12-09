#pragma once

#include "mana.h"
#include "stack.h"

struct activation_payment {
    int sacrifice_id = 0;   // object ID for a chosen creature
    std::optional<mana_pool> mana = std::nullopt;
};

bool activate_ability(Battle& b, int player, int source_id, int ability_index,
                      const std::vector<target>& targets = {}, const activation_payment& payment = {});
