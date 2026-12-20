#pragma once

#include "cards.h"

#include <optional>
#include <string>

struct Battle;

// A paused "counter target spell unless its controller pays {N}": the spell's controller decides,
// as the counterspell resolves, whether to pay. While it is their decision they may activate mana
// abilities (rule 605.3a) but nothing else.
struct mana_payment_request {
    int id;
    int player;
    std::string source_name;   // the card asking for payment
    std::string spell_name;    // the spell that is countered if they don't pay; empty for the
                               // source's own "you may pay {4}. If you do, ..." (pay_mana)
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
// `pay` true pays the cost from the player's mana pool (refused if the pool can't); false
// declines.
bool choose_mana_payment(Battle& b, int player, int request_id, bool pay);
