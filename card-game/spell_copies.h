#pragma once

#include "stack.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

struct copy_targets_view {
    int request_id;
    std::string spell_name;
    std::vector<target_spec> specs;
    std::vector<stack_target> targets;
    int copies_left = 0;
};

int copy_targets_player(const Battle& b);
std::optional<copy_targets_view> copy_targets_for(const Battle& b, int viewer);
bool choose_copy_targets(Battle& b, int player, int request_id, const std::vector<target>& targets);

namespace engine_detail {
bool resolve_copy_spell(Battle& b, const stack_entry& entry, resolution_progress& progress, const effect& instruction);
}
