#include "player.h"
#include "continuous_effects.h"
#include <algorithm>
#include <cstdint>
#include <limits>

namespace {
void change_life(Player& player, std::int64_t amount) {
    const auto total = std::int64_t{player.life} + amount;
    player.life = static_cast<int>(std::clamp<std::int64_t>(total, std::numeric_limits<int>::min(),
                                                          std::numeric_limits<int>::max()));
}
}

void lose_life(Player& player, int amount){
    if (amount > 0) player.lost_life_this_turn = true;   // lane Y
    change_life(player, -std::int64_t{amount});
}

void gain_life(Player& player, int amount){
    if (amount > 0) player.gained_life_this_turn = true;   // lane Y
    change_life(player, amount);
}

bool can_tap_as_cost(const Battle& b, const permanent& object) {
    return !object.tapped &&
        (!current_has_type(b, object, card_type::creature) || !object.summoning_sick ||
         current_has_keyword(b, object, keyword::haste));
}


