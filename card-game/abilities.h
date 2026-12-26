#pragma once

#include "mana.h"
#include "stack.h"

struct activation_payment {
    std::optional<mana_pool> mana = std::nullopt;
    cost_choice choice{};   // hybrid and Phyrexian symbols, and what is sacrificed
};

// `source_id` is a battlefield object, or for an ability activated from hand (such as
// cycling) a card in the player's hand.
// Lane Y, waterbend: the untapped artifacts and creatures the player could tap to help pay (not `except`).
std::vector<int> waterbend_candidates(const Battle& b, int player, int except);
// Lane Y: the untapped permanents the player controls that an ability's tap_filter cost could tap.
std::vector<int> tap_cost_candidates(const Battle& b, int player, const target_filter& filter);
// Lane Y: attacking creatures the player controls that ninjutsu could return: unblocked, once blockers have
// been declared (rule 702.49a).
std::vector<int> unblocked_attackers(const Battle& b, int player);
bool activate_ability(Battle& b, int player, int source_id, int ability_index,
                      const std::vector<target>& targets = {}, const activation_payment& payment = {});

// The ability's mana cost for `player` now: its printed cost, less {1} for each permanent they
// control matching its cost_reduction_filter (Channel), generic mana only and never below {0}.
// source: the permanent whose ability it is (null: one activated from hand or a graveyard).
mana_cost activation_mana_cost(const Battle& b, int player, const activated_ability& ability,
                               const permanent* source = nullptr, const card* definition = nullptr, int x = -1);
// `x`: the X chosen, which becomes part of the generic mana (-1: the cost keeps its {X}).
// Lane V: `definition` names a card in hand or a graveyard whose ability it is ("sources with the
// chosen name" cost more); a permanent's name is its own.
