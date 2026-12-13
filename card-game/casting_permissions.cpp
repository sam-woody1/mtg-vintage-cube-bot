#include "casting_permissions.h"
#include "battle.h"

#include <algorithm>

namespace {
bool valid_player(int player) {
    return player == 0 || player == 1;
}

bool is_permission_source(zone area) {
    return area == zone::graveyard || area == zone::exile;
}
}

bool grant_temporary_cast_permission(Battle& b, int player, int object_id,
                                     const std::optional<mana_cost>& alternate_cost,
                                     bool exile_on_leave_stack, bool lasting) {
    if (b.step == turn_step::game_over || !valid_player(player)) return false;
    const auto location = engine_detail::locate_card(b, object_id);
    if (!location || !is_permission_source(location->area)) return false;
    const auto* object = engine_detail::spell_cast_card_at(b, *location);
    if (!object || object->source->has_type(card_type::land)) return false;
    const card& definition = object->source;
    if (!definition.is_permanent() && !definition.has_type(card_type::instant) &&
        !definition.has_type(card_type::sorcery)) return false;

    b.cast_permissions.push_back({b.next_cast_permission_id++, player, object_id, location->area,
                                  b.turn_number, alternate_cost, exile_on_leave_stack, lasting});
    return true;
}

std::vector<temporary_cast_permission> temporary_cast_options(const Battle& b, int player, int object_id) {
    if (b.step == turn_step::game_over || !valid_player(player) || b.cast_permissions.empty()) return {};
    const auto location = engine_detail::locate_card(b, object_id);
    if (!location || !is_permission_source(location->area)) return {};

    std::vector<temporary_cast_permission> options;
    for (const auto& permission : b.cast_permissions)
        if (permission.player == player && permission.object_id == object_id &&
            permission.source_zone == location->area && (permission.lasting || permission.turn == b.turn_number))
            options.push_back(permission);
    return options;
}

void engine_detail::revoke_cast_permissions(Battle& b, int object_id) {
    auto& permissions = b.cast_permissions;
    permissions.erase(std::remove_if(permissions.begin(), permissions.end(), [object_id](const auto& entry) {
        return entry.object_id == object_id;
    }), permissions.end());
}

void engine_detail::expire_cast_permissions(Battle& b) {
    auto& permissions = b.cast_permissions;
    permissions.erase(std::remove_if(permissions.begin(), permissions.end(),
                                     [](const auto& entry) { return !entry.lasting; }), permissions.end());
}
