#pragma once
#include "battle.h"
#include "combat_damage.h"
#include <vector>

struct block {
    int blocker_index; 
    int attacker_id;
};

bool can_attack(const permanent& perm);   // creature, untapped, not summoning sick (or has haste)
bool declare_attackers (Battle& b, const std::vector<int>& attacker_indexes);
bool declare_blockers(Battle& b, const std::vector<block>& blocks);

void end_combat_step(Battle& b);



