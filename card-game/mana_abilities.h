#pragma once

#include "battle.h"

#include <optional>
#include <vector>

std::vector<mana_ability> mana_abilities_of(const Battle& b, const permanent& object);

std::vector<mana_ability> hand_mana_abilities(const card& definition);

bool may_activate_mana_abilities(const Battle& b, int player);
bool activate_mana_ability(Battle& b, int player, int object_id, int ability_index, int option = 0,
                           const std::optional<mana_pool>& allocation = std::nullopt,
                           const cost_choice& choice = {});

namespace engine_detail {
// Uses these mana abilities while a spell or ability is being paid for. False if one can't be used: the game is
// then in between and must be thrown away (casting and activating with mana_steps work on a copy).
bool make_mana_while_paying(Battle& b, int player, const std::vector<mana_step>& steps);
int count_controlled(const Battle& b, int player, card_type type);
bool activation_condition_met(const Battle& b, int player, const permanent* source,
                              const activation_condition& condition);
}
