#include "effects.h"
#include "graveyard_effects.h"
#include "zones.h"
#include <vector>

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
    if (engine_detail::is_chosen_target(kind)) {
        if (is_valid_target(b, kind, chosen, controller)) return {chosen};
        return {};
    }
    std::vector<target> result;
    switch (kind) {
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
        default:
            break;
    }
    return result;
}

void engine_detail::apply_effect(Battle& b, int controller, const effect& e, const target& t) {
    const std::vector<target> targets = affected(b, controller, e.target, t);

    switch (e.action) {
        case effect_action::damage:
            for (const target& each : targets) mark_damage(b, each, e.amount);
            break;
        case effect_action::gain_life:
            for(const target& each : targets)
                if(each.player_index >= 0 && each.permanent_index == -1)
                    gain_life(b.players[each.player_index], e.amount);
            break;
        case effect_action::draw:
            for(const target& each : targets){
                if (each.player_index < 0 || each.permanent_index != -1) continue;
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
        case effect_action::return_graveyard_to_battlefield:
        case effect_action::return_graveyard_to_owner_battlefield:
        case effect_action::return_graveyard_to_hand:
        case effect_action::exile_graveyard_card:
        case effect_action::graveyard_to_library_top:
        case effect_action::graveyard_to_library_bottom:
        case effect_action::exile_graveyard:
        case effect_action::mill:
            for (const target& each : targets) apply_graveyard_effect(b, controller, e, each);
            break;
        case effect_action::search_library:
            // Resolution schedules the private choice before applying later effects.
            break;
    }
}

