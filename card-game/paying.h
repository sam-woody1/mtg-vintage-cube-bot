#pragma once

#include "game_actions.h"

struct payment_due {
    Battle game;
    mana_cost cost;
    cost_choice choice;
    std::optional<card_ref> spell{};
    int life = 0;
};

std::optional<payment_due> payment_due_for(const Battle& b, const game_action& action, bool any_targets = false);
mana_pool spendable_mana(const payment_due& due);
bool can_pay(const payment_due& due, const std::optional<mana_pool>& allocation = std::nullopt);
