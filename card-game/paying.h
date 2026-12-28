#pragma once

#include "game_actions.h"

// The game between putting a spell or ability on the stack and paying for it: when mana abilities can be used
// (rules 601.2g, 602.2b). For working out how something can be paid; nothing here changes a game.
struct payment_due {
    Battle game;            // paying_player is set: activate_mana_ability works as it does then
    mana_cost cost;         // the total mana cost, fixed
    cost_choice choice;     // what is left to settle in it (hybrid and Phyrexian symbols, "pay X life")
    std::optional<card_ref> spell{};   // none: an ability
    int life = 0;           // life paid besides
};

// Announces this spell or ability and uses its mana steps, whether or not the pool can then pay the cost. Nothing if
// something else is wrong with it, or it isn't a spell or ability.
// `any_targets`: whatever is wrong with its targets and the division among them.
std::optional<payment_due> payment_due_for(const Battle& b, const game_action& action, bool any_targets = false);
// Whether the pool of `due.game` pays the cost (exactly with `allocation`, if given).
bool can_pay(const payment_due& due, const std::optional<mana_pool>& allocation = std::nullopt);
