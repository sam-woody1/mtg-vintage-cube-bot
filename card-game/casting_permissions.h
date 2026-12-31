#pragma once

#include "mana.h"
#include "stack.h"
#include "zones.h"

struct Battle;

struct play_permission_terms {
    bool lands = false;
    int cost_increase = 0;
    bool alternatives = false;
    int until_end_of_turn_of = -1;
    int until_end_step_of = -1;
    bool later_turn = false;
    bool plotted = false;
    bool front_only = false;
    bool only_graveyard_exiled = false;
    int most_mana_value = -1;
    std::vector<card_type> types{};
    bool any_mana = false;
};

struct temporary_cast_permission {
    int id;
    int player;
    int object_id;
    zone source_zone;
    int turn;
    std::optional<mana_cost> alternate_cost;
    bool exile_on_leave_stack;
    bool lasting = false;
    play_permission_terms terms{};
    int turns_started = 0;
    bool before_end_step = false;
};

bool grant_temporary_cast_permission(Battle& b, int player, int object_id,
                                     const std::optional<mana_cost>& alternate_cost = std::nullopt,
                                     bool exile_on_leave_stack = false, bool lasting = false,
                                     const play_permission_terms& terms = {});

std::vector<temporary_cast_permission> temporary_cast_options(const Battle& b, int player, int object_id);

bool cast_with_permission(Battle& b, int player, int object_id,
                          const std::vector<target>& targets = {},
                          const std::optional<mana_pool>& allocation = std::nullopt,
                          int permission_id = 0, const cost_choice& choice = {});

bool may_look_at_exiled(const Battle& b, int viewer, const card_instance& object);
bool cast_during_resolution(Battle& b, int player, int object_id, const std::vector<target>& targets = {},
                            const std::optional<mana_pool>& allocation = std::nullopt, int permission_id = 0,
                            const cost_choice& choice = {});

namespace engine_detail {
void revoke_cast_permissions(Battle& b, int object_id);
void expire_cast_permissions(Battle& b, bool end_step_begins = false);
}
