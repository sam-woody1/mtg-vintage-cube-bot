#pragma once
#include "battle.h"
#include "combat_damage.h"
#include <vector>

struct block {
    int blocker_index; 
    int attacker_id;
};

// Indexes of the player's creatures that must attack and can (rule 508.1d). The smallest legal
// declaration: every legal one contains these.
std::vector<int> required_attackers(const Battle& b, int player);
bool can_attack(const Battle& b, const permanent& perm);
// `planeswalker_ids`: for each attacker, in order, the planeswalker it attacks (0: the defending
// player). Empty: every attacker attacks the player.
bool declare_attackers(Battle& b, const std::vector<int>& attacker_indexes,
                       const std::vector<int>& planeswalker_ids = {});
bool declare_blockers(Battle& b, const std::vector<block>& blocks);

namespace engine_detail {
// Whether this creature could block that attacker, leaving aside how many blockers it needs.
bool may_block(const Battle& b, const permanent& blocker, const permanent& attacker);
}

void end_combat_step(Battle& b);



