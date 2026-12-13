#pragma once

#include "mana.h"
#include "stack.h"
#include "zones.h"

struct Battle;

struct temporary_cast_permission {
    int id;
    int player;
    int object_id;
    zone source_zone;
    int turn;
    std::optional<mana_cost> alternate_cost;
    bool exile_on_leave_stack;
    bool lasting = false;   // for as long as the card stays in that zone (an adventure, rule 715.4), not this turn
};

bool grant_temporary_cast_permission(Battle& b, int player, int object_id,
                                     const std::optional<mana_cost>& alternate_cost = std::nullopt,
                                     bool exile_on_leave_stack = false, bool lasting = false);

// Reports the player's active grants, independently of current timing or mana.
std::vector<temporary_cast_permission> temporary_cast_options(const Battle& b, int player, int object_id);

// Permission ID 0 tries the grants in order. Use a specific ID to choose a
// cost and stack-exit treatment when several grants apply to the same card.
bool cast_with_permission(Battle& b, int player, int object_id,
                          const std::vector<target>& targets = {},
                          const std::optional<mana_pool>& allocation = std::nullopt,
                          int permission_id = 0, const cost_choice& choice = {});

namespace engine_detail {
void revoke_cast_permissions(Battle& b, int object_id);
void expire_cast_permissions(Battle& b);
}
