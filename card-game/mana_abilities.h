#pragma once

#include "battle.h"

#include <optional>
#include <vector>

// The mana abilities a permanent has right now. Index 0, when present, combines the
// `produces` shorthand with the intrinsic ability of each basic land type (rule 305.6).
std::vector<mana_ability> mana_abilities_of(const Battle& b, const permanent& object);

// Mana abilities that can be activated from a hand card (for example, Spirit Guides).
std::vector<mana_ability> hand_mana_abilities(const card& definition);

// Activates a mana ability of a battlefield object the player controls, or a hand mana
// ability of a card in the player's hand. `option` selects one of the ability's outputs.
// `allocation` optionally pays the ability's own mana cost exactly. Mana abilities do not
// use the stack; the player keeps priority.
// `choice` settles hybrid symbols in the ability's cost (Sunken Ruins).
// With priority, or while being asked to pay mana (rule 605.3a).
bool may_activate_mana_abilities(const Battle& b, int player);
bool activate_mana_ability(Battle& b, int player, int object_id, int ability_index, int option = 0,
                           const std::optional<mana_pool>& allocation = std::nullopt,
                           const cost_choice& choice = {});

namespace engine_detail {
// Uses these mana abilities while a spell or ability is being paid for. False if one can't be used: the game is
// then in between and must be thrown away (casting and activating with mana_steps work on a copy).
bool make_mana_while_paying(Battle& b, int player, const std::vector<mana_step>& steps);
int count_controlled(const Battle& b, int player, card_type type);
// Checks an "activate only if" restriction for a source controlled by `player`.
// `source` is null for an ability activated from hand.
bool activation_condition_met(const Battle& b, int player, const permanent* source,
                              const activation_condition& condition);
}
