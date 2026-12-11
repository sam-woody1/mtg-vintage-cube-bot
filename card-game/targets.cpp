#include "effects.h"
#include "continuous_effects.h"

#include <algorithm>

bool engine_detail::is_chosen_target(target_kind kind) {
    return kind == target_kind::any || kind == target_kind::creature ||
           kind == target_kind::player || kind == target_kind::spell || kind == target_kind::permanent ||
           kind == target_kind::exile_card || is_graveyard_card_target(kind);
}

std::vector<target_kind> targets_needed(const card& c, effect_event when, int ability_index) {
    std::vector<target_kind> kinds;
    for (const effect& e : c.effects)
        if (e.event == when && e.ability_index == ability_index && engine_detail::is_chosen_target(e.target))
            kinds.push_back(e.target);
    return kinds;
}

namespace {
bool is_creature(const Battle& b, const permanent& object) {
    return object.id > 0 && current_has_type(b, object, card_type::creature);
}

bool finds_graveyard_card(const Battle& b, target_kind kind, int controller, int required_id = 0) {
    const bool own_only = kind == target_kind::own_graveyard_card ||
                          kind == target_kind::own_graveyard_creature ||
                          kind == target_kind::own_graveyard_permanent;
    const bool creature_only = kind == target_kind::graveyard_creature ||
                               kind == target_kind::own_graveyard_creature;
    const bool permanent_only = kind == target_kind::graveyard_permanent ||
                                kind == target_kind::own_graveyard_permanent;
    const auto matches = [&](const card_instance& object) {
        return object.id > 0 && (required_id == 0 || object.id == required_id) &&
               (!creature_only || object.source.has_type(card_type::creature)) &&
               (!permanent_only || std::any_of(object.source.types.begin(), object.source.types.end(),
                                               is_battlefield_type));
    };
    for (int owner = 0; owner < 2; ++owner) {
        if (own_only && owner != controller) continue;
        const auto& graveyard = b.players[owner].graveyard;
        if (std::any_of(graveyard.begin(), graveyard.end(), matches)) return true;
    }
    return false;
}

bool finds_spell(const Battle& b, int required_id = 0) {
    return std::any_of(b.priority.stack.begin(), b.priority.stack.end(), [&](const stack_entry& entry) {
        return entry.id > 0 && entry.kind == stack_entry_kind::spell &&
               (required_id == 0 || entry.id == required_id);
    });
}

bool finds_exiled_card(const Battle& b, int required_id = 0) {
    return std::any_of(b.exile.begin(), b.exile.end(), [&](const card_instance& object) {
        return object.id > 0 && (required_id == 0 || object.id == required_id);
    });
}
}

bool is_valid_target(const Battle& b, target_kind kind, const target& t, int controller) {
    if (is_graveyard_card_target(kind)) {
        return t.graveyard_id > 0 && t.exile_id == 0 && t.stack_id == 0 && t.player_index == -1 &&
               t.permanent_index == -1 && finds_graveyard_card(b, kind, controller, t.graveyard_id);
    }
    if (t.graveyard_id != 0) return false;
    if (kind == target_kind::exile_card) {
        return t.exile_id > 0 && t.stack_id == 0 && t.player_index == -1 &&
               t.permanent_index == -1 && finds_exiled_card(b, t.exile_id);
    }
    if (t.exile_id != 0) return false;
    if (kind == target_kind::spell) {
        return t.stack_id > 0 && t.player_index == -1 && t.permanent_index == -1 &&
               finds_spell(b, t.stack_id);
    }
    if (t.stack_id != 0 || t.player_index < 0 || t.player_index > 1) return false;
    if (t.permanent_index == -1) return kind == target_kind::any || kind == target_kind::player;
    const auto& field = b.players[t.player_index].battlefield;
    if (t.permanent_index < 0 || static_cast<std::size_t>(t.permanent_index) >= field.size()) return false;
    const auto& object = field[t.permanent_index];
    return (kind == target_kind::permanent && object.id > 0) ||
           ((kind == target_kind::any || kind == target_kind::creature) && is_creature(b, object));
}

std::optional<std::vector<stack_target>> capture_targets(
    const Battle& b, const std::vector<target_kind>& kinds, const std::vector<target>& selections,
    int controller) {
    if (kinds.size() != selections.size()) return std::nullopt;
    std::vector<stack_target> captured;
    captured.reserve(selections.size());
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const auto& selection = selections[i];
        if (!is_valid_target(b, kinds[i], selection, controller)) return std::nullopt;
        if (selection.graveyard_id > 0) {
            captured.push_back({-1, 0, 0, selection.graveyard_id});
        } else if (selection.exile_id > 0) {
            captured.push_back({-1, 0, 0, 0, selection.exile_id});
        } else if (selection.stack_id > 0) {
            captured.push_back({-1, 0, selection.stack_id});
        } else if (selection.permanent_index == -1) {
            captured.push_back({selection.player_index, 0});
        } else {
            const auto& object = b.players[selection.player_index].battlefield[selection.permanent_index];
            captured.push_back({-1, object.id});
        }
    }
    return captured;
}

bool has_legal_targets(const Battle& b, const std::vector<target_kind>& kinds, int controller) {
    return std::all_of(kinds.begin(), kinds.end(), [&](target_kind kind) {
        if (is_graveyard_card_target(kind)) return finds_graveyard_card(b, kind, controller);
        if (kind == target_kind::exile_card) return finds_exiled_card(b);
        if (kind == target_kind::spell) return finds_spell(b);
        if (kind != target_kind::creature && kind != target_kind::permanent) return true;
        const auto matches = [&](const permanent& object) {
            return kind == target_kind::permanent ? object.id > 0 : is_creature(b, object);
        };
        return std::any_of(b.players[0].battlefield.begin(), b.players[0].battlefield.end(), matches) ||
               std::any_of(b.players[1].battlefield.begin(), b.players[1].battlefield.end(), matches);
    });
}

target engine_detail::locate_target(const Battle& b, const stack_target& stored) {
    if (stored.graveyard_id > 0) return {-1, -1, 0, stored.graveyard_id};
    if (stored.exile_id > 0) return {-1, -1, 0, 0, stored.exile_id};
    if (stored.stack_id > 0) return {-1, -1, stored.stack_id};
    if (stored.permanent_id == 0) return {stored.player_index, -1};
    for (int player = 0; player < 2; ++player) {
        const auto& field = b.players[player].battlefield;
        for (std::size_t i = 0; i < field.size(); ++i)
            if (field[i].id == stored.permanent_id) return {player, static_cast<int>(i)};
    }
    return {};
}
