#pragma once
#include "battle.h"
#include "combat_damage.h"
#include <vector>

struct block {
    int blocker_index; 
    int attacker_id;
};

std::vector<int> required_attackers(const Battle& b, int player);
bool can_attack(const Battle& b, const permanent& perm);
bool declare_attackers(Battle& b, const std::vector<int>& attacker_indexes,
                       const std::vector<int>& planeswalker_ids = {});
bool declare_blockers(Battle& b, const std::vector<block>& blocks);

namespace engine_detail {
bool may_block(const Battle& b, const permanent& blocker, const permanent& attacker);
}

void end_combat_step(Battle& b);

