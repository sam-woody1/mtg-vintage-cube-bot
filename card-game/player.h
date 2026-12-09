#pragma once

#include "cards.h"
#include <string>
#include <vector>
#include "mana.h"
#include "stats.h"


struct permanent{
    card source;              // the card this permanent is
    int id = 0;               // unique for the whole game; 0 = not assigned (see enter_battlefield)
    int damage_marked = 0;
    bool hit_by_deathtouch = false;   // took damage from a deathtouch source this turn; reset at cleanup
    bool tapped = false;
    bool summoning_sick = true;
    bool destroyed = false;
    bool attacking = false;
    int blocking_id = -1;   
    bool blocked = false;   
    std::vector<stat_modifier> stat_modifiers{};
};

struct Player {
    std::string name;

    int life = 20;
    bool drew_from_empty = false;

    mana_pool mana;
    int lands_played_this_turn = 0;
    int mulligans = 0;
    bool mulligan_bottomed = false;
    bool kept_hand = false;     // true once this player keeps their opening hand

    std::vector<card> library;
    std::vector<card> hand;
    std::vector<permanent> battlefield;
    std::vector<card> graveyard;
};

void lose_life (Player& player, int amount);
bool Draw_card (Player& player);
void gain_life(Player& player, int amount);
