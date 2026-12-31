#pragma once

#include "cards.h"

#include <optional>
#include <string>

struct Battle;

struct mana_payment_request {
    int id;
    int player;
    std::string source_name;
    std::string spell_name;
    mana_cost cost;
};

struct mana_payment_view {
    int request_id;
    std::string source_name;
    std::string spell_name;
    mana_cost cost;
};

int mana_payment_player(const Battle& b);
std::optional<mana_payment_view> mana_payment_for(const Battle& b, int viewer);
bool choose_mana_payment(Battle& b, int player, int request_id, bool pay);
