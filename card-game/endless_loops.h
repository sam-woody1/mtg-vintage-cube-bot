#pragma once

#include "game_actions.h"

// A loop of mandatory actions that nobody stops makes the game a draw (rules 104.4b, 732.4): Worldgorger Dragon
// returned again and again by Animate Dead, with nothing else to return.
//
// After many actions in a row in which no player started anything (passes, triggers and other answers only), the game
// is compared with an earlier position: every zone, hidden ones too, what is on the stack, all effects and the random
// numbers to come, with new objects taking the place of old ones. If it is the same again, the steps between are
// replayed. It is a draw only if none but passing was a choice: every other step had one legal answer, or answers that
// differ only in the order triggers are put on the stack. So a player who could choose otherwise is never cut short,
// and a loop that changes something each time around (a life total, a counter) isn't noticed.
struct loop_watch {
    std::shared_ptr<const Battle> start;     // the position compared with
    std::string state;                       // ... and its description
    std::vector<game_action> actions;        // everything since
    std::size_t patience = 64;               // how many of those before a later position is taken instead
};

namespace engine_detail {
constexpr int forced_actions_before_watching = 100;
// After `action` has been carried out.
void watch_for_loops(Battle& b, const game_action& action);
// Everything that decides how the game goes on, apart from which object is which.
std::string loop_state(const Battle& b);
}
