#pragma once
#include "battle.h"


std::vector<target_kind> targets_needed(const card& c, effect_event event = effect_event::cast,
                                        int ability_index = 1);
bool is_valid_target(const Battle& b, target_kind kind, const target& t);
std::optional<std::vector<stack_target>> capture_targets(
    const Battle& b, const std::vector<target_kind>& kinds, const std::vector<target>& selections);
bool has_legal_targets(const Battle& b, const std::vector<target_kind>& kinds);
void resolve_effects(Battle& b, const stack_entry& entry);
