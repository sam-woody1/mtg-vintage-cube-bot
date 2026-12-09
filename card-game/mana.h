#pragma once
#include "cards.h"

struct mana_pool {
    int white = 0;
    int blue = 0;
    int black = 0;
    int red = 0;
    int green = 0;
    int colorless = 0;
    int total() const {return white + blue + black + red + green + colorless; }
};

void add_mana(mana_pool& pool, const mana_cost& produced);

bool pay(mana_pool& pool, const mana_cost& cost);
bool pay(mana_pool& pool, const mana_cost& cost, const mana_pool& allocation);

bool can_pay(const mana_pool& pool, const mana_cost& cost);

