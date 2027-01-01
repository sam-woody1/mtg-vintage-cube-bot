#pragma once

#include "game_actions.h"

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
