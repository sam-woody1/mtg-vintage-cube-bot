#pragma once

struct Battle;
struct effect;
struct target;

namespace engine_detail {
void apply_graveyard_effect(Battle& b, int controller, const effect& instruction, const target& selection);
}
