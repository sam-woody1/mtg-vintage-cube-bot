#pragma once
// The choices put to an agent: the engine's legal actions, and every spell or ability the player could afford by
// tapping permanents, as one choice that taps them first.
#include "describe.h"

namespace draft {
struct option {
    std::vector<game_action> steps;   // done in order; the last one is the choice itself
    std::string text;
    const game_action& main() const { return steps.back(); }
};

// Nothing if it isn't `player`'s decision. `view` is that player's view of `b`.
std::vector<option> options_for(const Battle& b, int player, const player_view& view);
// Only passing, or making mana for nothing: not worth asking about.
bool nothing_to_decide(const std::vector<option>& options);
// The index of the plain pass, or -1.
int pass_index(const std::vector<option>& options);
}
