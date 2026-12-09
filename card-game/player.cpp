#include "player.h"

bool Draw_card (Player& player){
    if (player.library.empty()){
        return false;
    }

    player.hand.push_back(player.library.back());
    player.library.pop_back();

    return true;

}

void lose_life(Player& player, int amount){
    player.life -= amount;
}

void gain_life(Player& player, int amount){
    player.life +=amount;
}


