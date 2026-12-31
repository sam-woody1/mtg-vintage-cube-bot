#pragma once

#include "game_actions.h"

// Loops (rules 104.4b, 733).
//
// After many actions in a row in which no player started anything, or very many in one turn, the game is compared with
// an earlier position: every zone, hidden ones too, what is on the stack, all effects and the random numbers to come,
// with new objects taking the place of old ones. If it is the same again, the steps between are replayed to see who
// could have chosen otherwise. Passing isn't such a choice, nor is declining an offer: nobody has to do something to
// end a loop (733.5, 733.6). Nor is the order of triggers, or of cards in a graveyard.
//
// Nobody could: the game is a draw (733.4). Worldgorger Dragon returned again and again by Animate Dead, with nothing
// else to return. That holds too if only life totals, floating mana, energy, experience and +1/+1 counters go up each
// time around, once it has gone around often enough.
//
// Somebody could: the active player, or if they had no such choice the other one, must choose differently (733.3).
// Their last choice in the loop is no longer legal at that position this turn, as many times as it takes. A loop in which something changes
// by a player's choice goes on for as long as they like; the rules only ask how often.
struct loop_ban {
    std::string position;
    std::string result;
};

struct loop_watch {
    std::shared_ptr<const Battle> start;
    std::string outline;
    std::vector<game_action> actions;
    std::size_t patience = 64;
    int rounds = 0;
};

namespace engine_detail {
constexpr int forced_actions_before_watching = 100;
constexpr int turn_actions_before_watching = 300;
constexpr int growing_rounds_for_draw = 50;
void watch_for_loops(Battle& b, const game_action& action);
bool goes_on_looping(const std::vector<std::string>& barred_results, const Battle& after);
std::string loop_state(const Battle& b);
bool carry_out_action(Battle& b, const game_action& action);
}
