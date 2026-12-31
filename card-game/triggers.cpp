#include "triggers.h"
#include "static_abilities.h"
#include "battle.h"
#include "continuous_effects.h"
#include "zones.h"
#include "monarch.h"

#include <algorithm>
#include <utility>

namespace {
using engine_detail::game_event;

bool matches(const triggered_ability& ability, const game_event& event, int controller, int source_id,
             int attached_to) {
    const auto& condition = ability.condition;
    if (condition.event != event.kind) return false;
    if (event.kind == trigger_event::deals_combat_damage && event.recipient_id != 0 && !condition.or_planeswalker)
        return false;
    if (event.copy && !condition.or_copy) return false;
    switch (condition.subject) {
        case trigger_subject::self:
            if (event.object_id == 0 || event.object_id != source_id) return false;
            break;
        case trigger_subject::another:
            if (event.object_id == 0 || event.object_id == source_id) return false;
            break;
        case trigger_subject::any: break;
        case trigger_subject::attached:
            if (event.object_id == 0 || event.object_id != attached_to) return false;
            break;
    }
    if (condition.event == trigger_event::you_become_target && event.targeted_player != controller) return false;
    if (condition.player == trigger_player::you && event.player != controller) return false;
    if (condition.player == trigger_player::opponent && (event.player < 0 || event.player == controller))
        return false;
    if (condition.from && condition.from != event.from && (!condition.or_from || condition.or_from != event.from))
        return false;
    if (condition.to && condition.to != event.to) return false;
    if (condition.step && condition.step != event.step) return false;
    if (condition.nth_this_turn > 0 &&
        condition.nth_this_turn != (condition.nth_noncreature ? event.nth_noncreature_this_turn : event.nth_this_turn))
        return false;
    if (condition.min_nth_this_turn > 0 && event.nth_this_turn < condition.min_nth_this_turn) return false;
    if (condition.except_first_draw_step && event.first_draw_step_draw) return false;
    if (condition.chapter > 0 && (event.amount_before >= condition.chapter || event.amount < condition.chapter))
        return false;
    if (!ability.filter.empty() && (!event.object || !matches_filter(ability.filter, *event.object, controller)))
        return false;
    return true;
}

void trigger_one(Battle& b, const card_ref& source, int controller, int source_id, const game_event& event,
                 const triggered_ability& ability, int ability_index, bool self_only) {
    if (self_only && ability.condition.subject != trigger_subject::self) return;
    int bearer = 0;
    if (ability.equipped_has) {
        const permanent* equipment = find_permanent(b, source_id);
        const permanent* wearer = equipment ? find_permanent(b, equipment->attached_to) : nullptr;
        if (!wearer || lost_abilities_since(b, *wearer, equipment->timestamp)) return;
        controller = wearer->controller;
        bearer = wearer->id;
    }
    const permanent* attached = ability.condition.subject == trigger_subject::attached ? find_permanent(b, source_id)
                                                                                       : nullptr;
    if (event.kind == trigger_event::put_into_graveyard && event.from == trigger_zone::battlefield &&
        !ability.condition.from != event.arrived)
        return;
    const bool granted = (event.kind == trigger_event::becomes_target &&
                              (ability.condition.subject == trigger_subject::attached ||
                               ability.condition.subject == trigger_subject::another ||
                               ability.condition.object_limit > 0)) ||
                              (event.kind == trigger_event::deals_combat_damage_to_creature &&
                               ability.condition.subject == trigger_subject::attached);
    if (granted && attached)
        if (const permanent* wearer = find_permanent(b, attached->attached_to)) controller = wearer->controller;
    if (!matches(ability, event, controller, source_id, attached ? attached->attached_to : 0)) return;
    if (granted) {
        const permanent* granter = find_permanent(b, source_id);
        const permanent* object = find_permanent(b, event.object_id);
        if (granter && object && lost_abilities_since(b, *object, granter->timestamp)) return;
    }
    if (ability.gained > 0) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || std::find(object->gained_abilities.begin(), object->gained_abilities.end(), ability.gained) ==
                           object->gained_abilities.end())
            return;
    }
    if (ability.condition.min_source_x > 0) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || object->x < ability.condition.min_source_x) return;
    }
    if (ability.if_controls_count > 0 &&
        controlled_matching(b, controller, ability.if_controls_filter,
                            ability.if_controls_filter.another ? event.object_id : 0) < ability.if_controls_count) return;
    if (ability.if_cards_drawn > 0 && b.players[controller].cards_drawn_this_turn < ability.if_cards_drawn) return;
    if (ability.if_graveyard_count > 0 &&
        static_cast<int>(b.players[controller].graveyard.size()) < ability.if_graveyard_count) return;
    if (ability.if_delirium && !has_delirium(b, controller)) return;
    if (ability.sticker_goblin && (event.from == trigger_zone::graveyard || event.from == trigger_zone::exile ||
                                   !engine_detail::sticker_goblin_applies(b, controller, source_id)))
        return;
    if (ability.if_cast_noncreature && b.players[controller].noncreature_spells_cast_this_turn == 0) return;
    if (ability.if_gained_life && !b.players[controller].gained_life_this_turn) return;
    if (ability.if_card_left_graveyard && b.players[controller].card_left_graveyard_turn != b.turn_number) return;
    if (ability.by_spell && !engine_detail::find_spell(b, event.stack_object_id)) return;
    std::vector<int> attackers;
    if (event.kind == trigger_event::player_attacks &&
        std::any_of(source->effects.begin(), source->effects.end(), [&](const effect& e) {
            return e.event == ability.effects && e.ability_index == ability_index && e.target == target_kind::event_attackers;
        })) {
        for (const auto& player : b.players)
            for (const auto& each : player.battlefield)
                if (each.attacking && each.attacking_planeswalker == 0) attackers.push_back(each.id);
        if (attackers.empty()) return;
    }
    if (ability.condition.first_attack) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || object->attack_count != 1) return;
    }
    if (ability.fewer_creatures && !engine_detail::oath_applies(b, event.player)) return;
    if (!ability.if_source_filter.empty()) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || !matches_filter(ability.if_source_filter, b, *object, controller))
            return;
    }
    if (!ability.if_source_counter.empty()) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || (object->counter_count(ability.if_source_counter) == 0) !=
                           (event.kind == trigger_event::no_counters)) return;
    }
    if (ability.condition.evoked) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || !object->evoked) return;
    }
    if (ability.condition.impending) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || !object->impending) return;
    }
    if (event.kind == trigger_event::enters && ability.condition.from == trigger_zone::graveyard) {
        const permanent* object = find_permanent(b, event.object_id);
        if (object && object->identity.owner != controller) return;
    }
    if (ability.monarch == triggered_ability::monarch_rule::you_attacked) {
        const auto& attackers = b.players[1 - controller].battlefield;
        if (b.monarch != controller || event.player != 1 - controller ||
            std::none_of(attackers.begin(), attackers.end(), [](const permanent& each) {
                return each.attacking && each.attacking_planeswalker == 0;
            }))
            return;
    }
    if (ability.monarch == triggered_ability::monarch_rule::attacked) {
        const permanent* attacker = find_permanent(b, event.object_id);
        if (!attacker || attacker->attacking_planeswalker != 0 || b.monarch != 1 - attacker->controller) return;
    }
    if (ability.condition.min_attackers > 0) {
        int attacking = 0;
        for (const auto& player : b.players)
            for (const auto& each : player.battlefield) attacking += each.attacking ? 1 : 0;
        if (attacking < ability.condition.min_attackers) return;
    }
    if (ability.condition.no_minus_counters) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || object->counter_count("-1/-1") > 0) return;
    }
    const stack_entry* own_spell = ability.condition.subject == trigger_subject::self &&
                                           event.kind == trigger_event::cast && !event.copy
                                       ? engine_detail::find_spell(b, source_id)
                                       : nullptr;
    if (ability.condition.replicated && (!own_spell || own_spell->replicate == 0)) return;
    if (ability.condition.kicked) {
        const permanent* object = event.kind == trigger_event::cast ? nullptr : find_permanent(b, source_id);
        if (event.kind == trigger_event::cast ? !own_spell || !own_spell->kicked : !object || !object->kicked) return;
    }
    if (ability.condition.cast) {
        const permanent* object = find_permanent(b, source_id);
        if (!object || !object->was_cast) return;
    }
    std::vector<int> targeted;
    if (ability.targets_permanent) {
        if (const stack_entry* spell = event.copy ? nullptr : engine_detail::find_spell(b, event.object_id))
            for (const auto& each : spell->targets)
                if (each.permanent_id > 0 &&
                    std::find(targeted.begin(), targeted.end(), each.permanent_id) == targeted.end())
                    targeted.push_back(each.permanent_id);
        if (targeted.empty()) return;
    }
    if (ability.class_level > 0) {
        const permanent* object = find_permanent(b, source_id);
        if (ability.condition.event == trigger_event::becomes_level ? event.amount != ability.class_level
                                                                    : !object || object->class_level < ability.class_level)
            return;
    }
    if ((ability.once_per_batch || event.kind == trigger_event::creates_tokens) &&
        std::any_of(b.priority.pending.begin(), b.priority.pending.end(), [&](const stack_entry& waiting) {
            return waiting.source_object_id == source_id && waiting.ability_index == ability_index &&
                   waiting.event_batch == event.batch &&
                   (source_id >= 0 || &waiting.source.get() == &source.get());
        }))
        return;
    if (ability.condition.once_each_turn) {
        permanent* object = find_permanent(b, source_id);
        if (!object) return;
        const bool counts_doing = std::any_of(source->effects.begin(), source->effects.end(), [&](const effect& e) {
            return e.event == ability.effects && e.ability_index == ability_index && e.optional;
        });
        int& turn = counts_doing ? b.optional_done_turn[{controller, source_id, ability_index}] : object->ability_turns[-ability_index];
        if (turn == b.turn_number) return;
        if (!counts_doing) turn = b.turn_number;
    }
    if (ability.condition.object_limit > 0) {
        permanent* object = find_permanent(b, event.object_id);
        if (!object) return;
        auto& [turn, times] = object->limited_triggers[{source_id, ability_index}];
        if (turn != b.turn_number) {
            turn = b.turn_number;
            times = 0;
        }
        if (times >= ability.condition.object_limit) return;
        ++times;
    }
    stack_entry entry{stack_entry_kind::trigger, controller, source, ability.effects, {}, ability_index};
    entry.source_object_id = source_id;
    if (granted) entry.ability_object_id = event.object_id;
    if (bearer != 0) entry.source_object_id = bearer;
    entry.event_batch = event.batch;
    entry.event_object_id = event.object_id;
    if (event.kind == trigger_event::deals_combat_damage_to_creature) entry.event_object_id = event.recipient_id;
    if (source_id > 0)
        if (const permanent* object = find_permanent(b, source_id)) {
            entry.x = object->x;
            entry.mana_spent = object->mana_spent;
        }
    entry.event_stack_id = event.stack_object_id;
    entry.event_amount = event.amount;
    entry.event_permanents = attackers.empty() ? std::move(targeted) : std::move(attackers);
    entry.event_player = event.player;
    if (const permanent* object = source_id > 0 ? find_permanent(b, source_id) : nullptr)
        entry.returned_creature = object->returned_creature;
    if (const auto location = engine_detail::locate_card(b, source_id))
        entry.source_owner = engine_detail::identity_at(b, *location).owner;
    entry.times_opponent_monarch = b.times_monarch[1 - controller];
    if (own_spell) entry.cast_spell = std::make_shared<const stack_entry>(*own_spell);
    b.priority.pending.push_back(std::move(entry));
}

bool has_triggers(const card& source) {
    return !source.triggers.empty() || std::any_of(source.effects.begin(), source.effects.end(),
        [](const effect& e) { return preset_trigger(e.event) != nullptr; });
}

void trigger_from(Battle& b, const card_ref& source, int controller, int source_id, const game_event& event,
                  bool self_only = false) {
    for (const auto& ability : source->triggers)
        if (!ability.granted && !ability.from_graveyard)
            trigger_one(b, source, controller, source_id, event, ability, ability.ability_index, self_only);
    const auto& effects = source->effects;
    for (std::size_t i = 0; i < effects.size(); ++i) {
        const auto* preset = preset_trigger(effects[i].event);
        if (!preset) continue;
        const bool repeat = std::any_of(effects.begin(), effects.begin() + i, [&](const effect& earlier) {
            return earlier.event == effects[i].event && earlier.ability_index == effects[i].ability_index;
        });
        if (!repeat) trigger_one(b, source, controller, source_id, event, *preset, effects[i].ability_index, self_only);
    }
}
}

bool engine_detail::sticker_goblin_applies(const Battle& b, int player, int source_id) {
    const permanent* source = find_permanent(b, source_id);
    if (!source) return false;
    const auto& field = b.players[player].battlefield;
    return std::count_if(field.begin(), field.end(), [&](const permanent& each) {
               return each.source->card_name == source->source->card_name && current_has_type(b, each, card_type::creature);
           }) <= 9;
}

void engine_detail::fire_delayed_triggers(Battle& b, trigger_step step) {
    std::vector<delayed_trigger> firing;
    auto& waiting = b.delayed_triggers;
    for (auto it = waiting.begin(); it != waiting.end();) {
        const bool main_phase = step == trigger_step::main1 || step == trigger_step::main2;
        if (it->your_main ? main_phase && b.active_player == it->controller : it->step == step) {
            firing.push_back(std::move(*it));
            it = waiting.erase(it);
        } else {
            ++it;
        }
    }
    for (auto& delayed : firing) {
        stack_entry entry{stack_entry_kind::trigger, delayed.controller, delayed.source, effect_event::delayed, {},
                          delayed.ability_index};
        entry.source_object_id = delayed.source_object_id;
        entry.event_object_id = delayed.object_id;
        entry.x = delayed.amount;
        b.priority.pending.push_back(std::move(entry));
    }
}

void engine_detail::player_gains_life(Battle& b, int player, int amount) {
    if (player < 0 || player > 1 || amount <= 0) return;
    if (b.players[player].cant_gain_life) return;
    gain_life(b.players[player], amount);
    game_event gained{trigger_event::gains_life, 0, player};
    gained.amount = amount;
    raise_event(b, gained);
}

bool engine_detail::oath_applies(const Battle& b, int player) {
    if (player < 0 || player > 1 || b.players[1 - player].protection_from_everything) return false;
    const auto creatures = [&b](int who) {
        const auto& field = b.players[who].battlefield;
        return std::count_if(field.begin(), field.end(), [&b](const permanent& object) {
            return current_has_type(b, object, card_type::creature);
        });
    };
    return creatures(player) < creatures(1 - player);
}

void engine_detail::raise_becomes_tapped(Battle& b, int object_id) {
    const permanent* object = find_permanent(b, object_id);
    if (!object) return;
    game_event event{trigger_event::becomes_tapped, object_id, object->controller};
    event.object = permanent_filter_subject(b, *object);
    raise_event(b, event);
}

void engine_detail::tap_permanent(Battle& b, int object_id) {
    permanent* object = find_permanent(b, object_id);
    if (!object || object->tapped) return;
    object->tapped = true;
    raise_becomes_tapped(b, object_id);
}

trigger_zone engine_detail::trigger_zone_of(zone area) {
    switch (area) {
        case zone::library: return trigger_zone::library;
        case zone::hand: return trigger_zone::hand;
        case zone::stack: return trigger_zone::stack;
        case zone::battlefield: return trigger_zone::battlefield;
        case zone::graveyard: return trigger_zone::graveyard;
        case zone::exile:
        case zone::nowhere: break;
    }
    return trigger_zone::exile;
}

void engine_detail::raise_event_for(Battle& b, const card_ref& source, int controller, int source_id,
                                    const game_event& event) {
    if (b.step != turn_step::game_over && b.step != turn_step::opening_hand)
        trigger_from(b, source, controller, source_id, event);
}

void engine_detail::raise_event(Battle& b, const game_event& event) {
    if (b.step == turn_step::game_over || b.step == turn_step::opening_hand) return;
    if (event.arrived) {
        if (const auto location = locate_card(b, event.object_id); location && location->area == zone::graveyard) {
            const card_instance object = b.players[location->player].graveyard[location->index];
            trigger_from(b, object.source, object.identity.owner, object.id, event, true);
        }
        for (const auto& player : b.players)
            for (const auto& source : player.battlefield)
                if (has_triggers(source.source) && has_printed_abilities(b, source))
                    trigger_from(b, source.source, source.controller, source.id, event);
        return;
    }
    bool object_on_battlefield = false;
    for (const auto& player : b.players) {
        for (const auto& source : player.battlefield) {
            object_on_battlefield |= source.id == event.object_id;
            if (has_triggers(source.source) && has_printed_abilities(b, source))
                trigger_from(b, source.source, source.controller, source.id, event);
        }
    }
    std::vector<std::pair<card_ref, int>> graveyard_sources;
    for (int owner = 0; owner < 2; ++owner)
        for (const auto& object : b.players[owner].graveyard)
            if (std::any_of(object.source->triggers.begin(), object.source->triggers.end(),
                            [](const triggered_ability& ability) { return ability.from_graveyard; }))
                graveyard_sources.push_back({object.source, object.id});
    for (const auto& [source, id] : graveyard_sources) {
        const auto location = locate_card(b, id);
        if (!location || location->area != zone::graveyard) continue;
        for (const auto& ability : source->triggers)
            if (ability.from_graveyard)
                trigger_one(b, source, location->player, id, event, ability, ability.ability_index, false);
    }
    auto granted = b.turn_triggers;
    granted.insert(granted.end(), b.emblems.begin(), b.emblems.end());
    for (const auto& each : granted)
        for (const auto& ability : each.source->triggers)
            if (ability.granted && ability.ability_index == each.ability_index &&
                (each.object_id == 0 || each.object_id == event.object_id)) {
                int controller = each.controller;
                if (each.gained_at > 0)
                    if (const permanent* object = find_permanent(b, each.object_id)) {
                        if (lost_abilities_since(b, *object, each.gained_at)) continue;
                        controller = object->controller;
                    }
                trigger_one(b, each.source, controller, -1, event, ability, ability.ability_index, false);
            }
    if (event.object_id == 0 || object_on_battlefield) return;
    const auto location = locate_card(b, event.object_id);
    if (!location) return;
    if (location->area == zone::stack) {
        const auto& spell = b.priority.stack[location->index];
        trigger_from(b, spell.source, spell.controller, spell.id, event, true);
    } else if (location->area != zone::library) {
        const auto& player = b.players[location->player < 0 ? 0 : location->player];
        const card_instance& object = location->area == zone::exile ? b.exile[location->index]
                                    : location->area == zone::hand ? player.hand[location->index]
                                                                    : player.graveyard[location->index];
        trigger_from(b, object.source, object.identity.owner, object.id, event, true);
    }
}
