#include "player.h"

void lose_life(Player& player, int amount){
    player.life -= amount;
}

void gain_life(Player& player, int amount){
    player.life +=amount;
}

bool can_tap_as_cost(const permanent& object) {
    return !object.tapped &&
        (!object.source.has_type(card_type::creature) || !object.summoning_sick ||
         object.source.has_keyword(keyword::haste));
}


