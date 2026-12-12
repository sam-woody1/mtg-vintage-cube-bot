#pragma once

#include "cards.h"

#include <optional>
#include <vector>

struct Battle;

namespace engine_detail {
// Checks a player's picks for "sacrifice a ..." costs: one distinct permanent they control per
// requirement, in order, each matching its filter (and not `source_id` where it says "another").
// Returns the IDs to sacrifice, or nothing if the picks don't fit.
std::optional<std::vector<int>> check_sacrifices(const Battle& b, int player, int source_id,
                                                 const std::vector<sacrifice_requirement>& requirements,
                                                 const std::vector<int>& picks);
// Whether the player could pay these requirements at all (for an empty pick list, any fit).
bool can_sacrifice(const Battle& b, int player, int source_id,
                   const std::vector<sacrifice_requirement>& requirements);
}
