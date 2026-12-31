#pragma once

#include "cards.h"

#include <optional>
#include <vector>

struct Battle;

namespace engine_detail {
std::optional<std::vector<int>> check_sacrifices(const Battle& b, int player, int source_id,
                                                 const std::vector<sacrifice_requirement>& requirements,
                                                 const std::vector<int>& picks);
bool can_sacrifice(const Battle& b, int player, int source_id,
                   const std::vector<sacrifice_requirement>& requirements);
}
