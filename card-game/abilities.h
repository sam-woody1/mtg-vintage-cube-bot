#pragma once

#include "mana.h"
#include "stack.h"

struct activation_payment {
    std::optional<mana_pool> mana = std::nullopt;
    cost_choice choice{};
};

std::vector<int> waterbend_candidates(const Battle& b, int player, int except);
std::vector<int> tap_cost_candidates(const Battle& b, int player, const target_filter& filter);
std::vector<int> unblocked_attackers(const Battle& b, int player);
bool activate_ability(Battle& b, int player, int source_id, int ability_index,
                      const std::vector<target>& targets = {}, const activation_payment& payment = {});

mana_cost activation_mana_cost(const Battle& b, int player, const activated_ability& ability,
                               const permanent* source = nullptr, const card* definition = nullptr, int x = -1);
