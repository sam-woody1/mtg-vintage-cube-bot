#pragma once
#include "describe.h"
#include "../move_builder.h"

namespace draft {
struct option {
    std::vector<game_action> steps;
    std::string text;
    const game_action& main() const { return steps.back(); }
    bool build = false;
    std::optional<move_option> part{};
};

std::vector<option> options_for(const Battle& b, int player, const player_view& view);
std::vector<option> options_for(const Battle& b, const move_builder& building, const player_view& view);
bool nothing_to_decide(const std::vector<option>& options);
int pass_index(const std::vector<option>& options);
}
