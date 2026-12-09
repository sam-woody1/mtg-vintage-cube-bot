#include "effects.h"
#include "zones.h"
#include <algorithm>
#include <vector>

// Target kinds the player picks themselves; the rest are worked out automatically.
static bool is_chosen(target_kind kind) {
    return kind == target_kind::any || kind == target_kind::creature ||
           kind == target_kind::player || kind == target_kind::spell;
}

static bool is_creature_at(const Battle& b, int player_index, int permanent_index) {
    const Player& p = b.players[player_index];
    return permanent_index >= 0 &&
           static_cast<std::size_t>(permanent_index) < p.battlefield.size() &&
           p.battlefield[permanent_index].source.has_type(card_type::creature);
}

std::vector<target_kind> targets_needed(const card& c, effect_event when, int ability_index) {
    std::vector<target_kind> kinds;
    for (const effect& e : c.effects)
        if (e.event == when && e.ability_index == ability_index && is_chosen(e.target))
            kinds.push_back(e.target);
    return kinds;
}

bool is_valid_target(const Battle& b, target_kind kind, const target& t) {
    if (kind == target_kind::spell) {
        if (t.stack_id <= 0 || t.player_index != -1 || t.permanent_index != -1) return false;
        return std::any_of(b.priority.stack.begin(), b.priority.stack.end(), [&](const stack_entry& entry) {
            return entry.id == t.stack_id && entry.kind == stack_entry_kind::spell;
        });
    }
    if (t.stack_id != 0) return false;
    if (t.player_index < 0 || t.player_index > 1) return false;
    const bool is_player = t.permanent_index == -1;

    switch (kind) {
        case target_kind::any:
            return is_player || is_creature_at(b, t.player_index, t.permanent_index);
        case target_kind::creature:
            return !is_player && is_creature_at(b, t.player_index, t.permanent_index);
        case target_kind::player:
            return is_player;
        default:
            return false;   // the other kinds are never chosen by the player
    }
}

// One target per chosen-target effect, in order; each checked against its own effect's kind.
std::optional<std::vector<stack_target>> capture_targets(
    const Battle& b, const std::vector<target_kind>& kinds, const std::vector<target>& selections) {
    if (kinds.size() != selections.size()) return std::nullopt;
    std::vector<stack_target> captured;
    captured.reserve(selections.size());
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const target& selection = selections[i];
        if (!is_valid_target(b, kinds[i], selection)) return std::nullopt;
        if (selection.stack_id > 0) {
            captured.push_back({-1, 0, selection.stack_id});
        } else if (selection.permanent_index == -1) {
            captured.push_back({selection.player_index, 0});
        } else {
            const auto& permanent = b.players[selection.player_index].battlefield[selection.permanent_index];
            if (permanent.id <= 0) return std::nullopt;
            captured.push_back({-1, permanent.id});
        }
    }
    return captured;
}

bool has_legal_targets(const Battle& b, const std::vector<target_kind>& kinds) {
    if (std::find(kinds.begin(), kinds.end(), target_kind::spell) != kinds.end() &&
        std::none_of(b.priority.stack.begin(), b.priority.stack.end(), [](const stack_entry& entry) {
            return entry.kind == stack_entry_kind::spell;
        })) return false;
    // These target kinds can repeat the same object in separate target slots.
    if (std::find(kinds.begin(), kinds.end(), target_kind::creature) == kinds.end()) return true;
    for (const Player& player : b.players)
        for (const permanent& object : player.battlefield)
            if (object.id > 0 && object.source.has_type(card_type::creature)) return true;
    return false;
}

static target locate_target(const Battle& b, const stack_target& stored) {
    if (stored.stack_id > 0) return {-1, -1, stored.stack_id};
    if (stored.permanent_id == 0) return {stored.player_index, -1};
    for (int player = 0; player < 2; ++player) {
        const auto& field = b.players[player].battlefield;
        for (std::size_t i = 0; i < field.size(); ++i)
            if (field[i].id == stored.permanent_id) return {player, static_cast<int>(i)};
    }
    return {};
}

static std::vector<int> permanent_ids(const Battle& b, const std::vector<target>& targets) {
    std::vector<int> ids;
    ids.reserve(targets.size());
    for (const auto& selection : targets)
        if (selection.permanent_index >= 0)
            ids.push_back(b.players[selection.player_index].battlefield[selection.permanent_index].id);
    return ids;
}

// Everything an effect with this target kind affects.
static std::vector<target> affected(const Battle& b, int controller,
                                    target_kind kind, const target& chosen) {
    std::vector<target> result;
    switch (kind) {
        case target_kind::any:
        case target_kind::creature:
        case target_kind::player:
        case target_kind::spell:
            if (is_valid_target(b, kind, chosen)) result.push_back(chosen);
            break;
        case target_kind::you:
            result.push_back(target{controller, -1});
            break;
        case target_kind::opponent:
        case target_kind::each_opponent:          // same thing with two players
            result.push_back(target{1 - controller, -1});
            break;
        case target_kind::each_creature:
            for (int p = 0; p < 2; ++p) {
                const auto& field = b.players[p].battlefield;
                for (std::size_t i = 0; i < field.size(); ++i) {
                    if (field[i].source.has_type(card_type::creature)) {
                        result.push_back(target{p, static_cast<int>(i)});
                    }
                }
            }
            break;
        case target_kind::none:
            break;
    }
    return result;
}

static void resolve_effect(Battle& b, int controller, const effect& e, const target& t) {
    const std::vector<target> targets = affected(b, controller, e.target, t);

    switch (e.action) {
        case effect_action::damage:
            for (const target& each : targets) mark_damage(b, each, e.amount);
            break;
        case effect_action::gain_life:
            for(const target& each : targets)
                if(each.permanent_index == -1)
                    gain_life(b.players[each.player_index], e.amount);
            break;
        case effect_action::draw:
            for(const target& each : targets){
                if (each.permanent_index != -1) continue;
                for(int i = 0; i < e.amount; i++)
                    if (!engine_detail::draw_card(b, each.player_index)) break;
            }
            break;
        case effect_action::destroy:
            for (int id : permanent_ids(b, targets))
                engine_detail::move_card(b, id, {zone::graveyard});
            break;
        case effect_action::adjust_stats:
            for (const target& each : targets) {
                if (each.permanent_index < 0) continue;
                auto& object = b.players[each.player_index].battlefield[each.permanent_index];
                object.stat_modifiers.push_back({stat_operation::adjust, {e.amount, e.amount}});
            }
            break;
        case effect_action::counter:
            for (const target& each : targets) engine_detail::counter_spell(b, each.stack_id);
            break;
        case effect_action::exile:
            for (int id : permanent_ids(b, targets))
                engine_detail::move_card(b, id, {zone::exile});
            break;
        case effect_action::exile_return: {
            std::vector<int> exiled;
            for (int id : permanent_ids(b, targets))
                if (const auto moved = engine_detail::move_card(b, id, {zone::exile})) exiled.push_back(*moved);
            for (int id : exiled) engine_detail::move_card(b, id, {zone::battlefield});
            break;
        }
        case effect_action::change_control:
            for (int id : permanent_ids(b, targets))
                engine_detail::change_control(b, id, controller);
            break;
    }
}

void resolve_effects(Battle& b, const stack_entry& entry) {
    const auto kinds = targets_needed(entry.source, entry.event, entry.ability_index);
    if (kinds.size() != entry.targets.size()) return;
    std::vector<bool> legal;
    legal.reserve(kinds.size());
    bool can_resolve = kinds.empty();
    for (std::size_t i = 0; i < kinds.size(); ++i) {
        const target selection = locate_target(b, entry.targets[i]);
        const bool valid = is_valid_target(b, kinds[i], selection);
        can_resolve = can_resolve || valid;
        legal.push_back(valid);
    }
    if (!can_resolve) return;

    std::size_t next = 0;
    for (const effect& e : entry.source.effects) {
        if (e.event != entry.event || e.ability_index != entry.ability_index) continue;
        target chosen{};
        if (is_chosen(e.target)) {
            if (legal[next]) chosen = locate_target(b, entry.targets[next]);
            ++next;
        }
        resolve_effect(b, entry.controller, e, chosen);
    }
}

