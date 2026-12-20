#pragma once

#include <vector>

// Sagas (rule 714): lore counters, chapter abilities and the sacrifice after the last chapter.
struct Battle;

namespace engine_detail {
// Lore counters were put on the permanent, which had `before` of them: each chapter ability whose
// number it has now reached triggers (rule 714.2c). A Saga entering with its lore counter counts.
void raise_lore_counters(Battle& b, int object_id, int before);
// The turn-based action as the precombat main phase begins (rule 714.3b): the active player puts a
// lore counter on each Saga they control.
void add_saga_lore_counters(Battle& b);
// The state-based action (rule 714.4): each Saga with at least its final chapter number of lore
// counters, none of whose chapter abilities has triggered but not yet left the stack. Its
// controller sacrifices it.
std::vector<int> sagas_to_sacrifice(const Battle& b);
}
