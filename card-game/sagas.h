#pragma once

#include <vector>

struct Battle;

namespace engine_detail {
void raise_lore_counters(Battle& b, int object_id, int before);
void add_saga_lore_counters(Battle& b);
std::vector<int> sagas_to_sacrifice(const Battle& b);
}
