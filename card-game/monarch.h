#pragma once

#include <string>

struct Battle;

namespace engine_detail {
extern const std::string monarch_rules_name;
void become_monarch(Battle& b, int player);
void monarch_end_step(Battle& b);
void monarch_dealt_combat_damage(Battle& b, int damaged, int controller, int creature_id);
int domain_count(const Battle& b, int player);
}
