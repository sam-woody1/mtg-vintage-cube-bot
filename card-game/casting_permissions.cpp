#include "casting_permissions.h"
#include "battle.h"

#include <algorithm>

namespace {
bool valid_player(int player) {
    return player == 0 || player == 1;
}

bool is_permission_source(zone area) {
    // Lane U: a hand card only while a miracle trigger asks about it (revoked as it finishes).
    return area == zone::graveyard || area == zone::exile || area == zone::hand;
}
}

bool grant_temporary_cast_permission(Battle& b, int player, int object_id,
                                     const std::optional<mana_cost>& alternate_cost,
                                     bool exile_on_leave_stack, bool lasting, const play_permission_terms& terms) {
    if (b.step == turn_step::game_over || !valid_player(player)) return false;
    const auto location = engine_detail::locate_card(b, object_id);
    if (!location || !is_permission_source(location->area)) return false;
    const auto* object = engine_detail::spell_cast_card_at(b, *location);
    if (!object) return false;
    const card& definition = object->source;
    if (definition.has_type(card_type::land) ? !terms.lands
        : !definition.is_permanent() && !definition.has_type(card_type::instant) &&
              !definition.has_type(card_type::sorcery)) return false;

    b.cast_permissions.push_back({b.next_cast_permission_id++, player, object_id, location->area,
                                  b.turn_number, alternate_cost, exile_on_leave_stack, lasting, terms});
    if (valid_player(terms.until_end_of_turn_of))
        b.cast_permissions.back().turns_started = b.players[terms.until_end_of_turn_of].turns_started;
    if (valid_player(terms.until_end_step_of)) {   // lane T
        b.cast_permissions.back().turns_started = b.players[terms.until_end_step_of].turns_started;
        b.cast_permissions.back().before_end_step = b.active_player == terms.until_end_step_of &&
                                                    b.step < turn_step::end;
    }
    return true;
}

std::vector<temporary_cast_permission> temporary_cast_options(const Battle& b, int player, int object_id) {
    if (b.step == turn_step::game_over || !valid_player(player) || b.cast_permissions.empty()) return {};
    const auto location = engine_detail::locate_card(b, object_id);
    if (!location || !is_permission_source(location->area)) return {};

    std::vector<temporary_cast_permission> options;
    for (const auto& permission : b.cast_permissions)
        if (permission.player == player && permission.object_id == object_id &&
            permission.source_zone == location->area &&
            (!permission.terms.later_turn || permission.turn != b.turn_number) &&   // lane U
            (permission.lasting || permission.turn == b.turn_number || permission.terms.until_end_of_turn_of >= 0 ||
             permission.terms.until_end_step_of >= 0))
            options.push_back(permission);
    return options;
}

void engine_detail::revoke_cast_permissions(Battle& b, int object_id) {
    auto& permissions = b.cast_permissions;
    permissions.erase(std::remove_if(permissions.begin(), permissions.end(), [object_id](const auto& entry) {
        return entry.object_id == object_id;
    }), permissions.end());
}

// At cleanup: "this turn" grants end, and "until the end of your next turn" ones end in that
// player's next turn (a turn of theirs that began after the grant).
void engine_detail::expire_cast_permissions(Battle& b, bool end_step_begins) {
    auto& permissions = b.cast_permissions;
    permissions.erase(std::remove_if(permissions.begin(), permissions.end(), [&b, end_step_begins](const auto& entry) {
        if (entry.lasting) return false;
        if (const int player = entry.terms.until_end_step_of; valid_player(player))   // lane T
            return end_step_begins && b.active_player == player &&
                   (entry.before_end_step || b.players[player].turns_started > entry.turns_started);
        if (end_step_begins) return false;
        const int until = entry.terms.until_end_of_turn_of;
        return until < 0 || (b.active_player == until && b.players[until].turns_started > entry.turns_started);
    }), permissions.end());
}

bool may_look_at_exiled(const Battle& b, int viewer, const card_instance& object) {
    if (!object.face_down) return true;
    if (std::any_of(b.cast_permissions.begin(), b.cast_permissions.end(), [&](const temporary_cast_permission& each) {
            return each.player == viewer && each.object_id == object.id;
        }))
        return true;
    if (viewer < 0 || viewer > 1) return false;
    if (object.looked_at_by[viewer]) return true;
    const auto& field = b.players[viewer].battlefield;
    return std::any_of(field.begin(), field.end(), [&](const permanent& each) {
        return std::find(each.hidden_cards.begin(), each.hidden_cards.end(), object.identity.id) != each.hidden_cards.end();
    });
}
