#pragma once

#include <vector>

struct Battle;
struct permanent;

struct combat_blocker {
    int id;
    int lethal_damage;
};

struct combat_damage_choice {
    int attacker_id;
    int damage;
    std::vector<combat_blocker> blockers;
    bool can_damage_defender;
};

struct blocker_damage {
    int blocker_id;
    int damage;
};

struct combat_damage_assignment {
    int attacker_id;
    std::vector<blocker_damage> blockers;
    int to_defender = 0;
};

// Only attackers with multiple legal assignments appear here.
std::vector<combat_damage_choice> pending_combat_damage(const Battle& b);

// Submit one assignment per pending attacker. Unlisted blockers receive zero.
bool assign_combat_damage(Battle& b, int player, const std::vector<combat_damage_assignment>& assignments);

namespace engine_detail {
void begin_combat_damage(Battle& b);
// Decides whether this combat damage step is the only one, the first-strike step, or the
// regular step that follows it, and records who strikes first.
void begin_combat_damage_step(Battle& b);
// Whether this attacking or blocking creature deals combat damage in the current step.
bool deals_combat_damage_now(const Battle& b, const permanent& creature);
}
