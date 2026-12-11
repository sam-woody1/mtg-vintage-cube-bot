#pragma once
#include "battle.h"


std::vector<target_kind> targets_needed(const card& c, effect_event event = effect_event::cast,
                                        int ability_index = 1);
bool is_valid_target(const Battle& b, target_kind kind, const target& t, int controller = -1);
std::optional<std::vector<stack_target>> capture_targets(
    const Battle& b, const std::vector<target_kind>& kinds, const std::vector<target>& selections,
    int controller = -1);
bool has_legal_targets(const Battle& b, const std::vector<target_kind>& kinds, int controller = -1);

namespace engine_detail {
bool is_chosen_target(target_kind kind);
target locate_target(const Battle& b, const stack_target& stored);
void apply_effect(Battle& b, int controller, const effect& e, const target& t,
                  int source_id = 0, const std::string& source_name = {});
}
