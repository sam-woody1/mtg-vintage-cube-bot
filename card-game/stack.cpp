#include "stack.h"
#include "battle.h"
#include "static_abilities.h"
#include "effects.h"
#include "zones.h"
#include "triggers.h"
#include "continuous_effects.h"

#include <algorithm>
#include <utility>

int priority_player(const Battle& b) {
    return b.step == turn_step::game_over || b.priority.resolving || engine_detail::pending_game_event(b) ?
        -1 : b.priority.holder;
}

bool can_be_placed_now(const Battle& b, std::size_t index) {
    const auto& pending = b.priority.pending;
    return index < pending.size() && pending[index].controller == pending.front().controller &&
           pending[index].placing_round == pending.front().placing_round;
}

int trigger_choice_player(const Battle& b) {
    if (b.step == turn_step::game_over || b.priority.resolving || engine_detail::pending_game_event(b) ||
        b.priority.recipient < 0 || b.priority.pending.empty())
        return -1;
    return b.priority.pending.front().controller;
}

bool unrevealed_miracle(const stack_entry& entry) {
    return std::any_of(entry.source->effects.begin(), entry.source->effects.end(), [&](const effect& each) {
        return each.action == effect_action::miracle && each.event == entry.event && each.ability_index == entry.ability_index;
    });
}

namespace {
// Whether a pending trigger can be put on the stack: some allowed choice of its modes (none, if it
// isn't modal) has legal targets. Otherwise it is removed (rules 603.3c-d).
bool can_be_put_on_stack(const Battle& b, const stack_entry& entry) {
    for (const auto& modes : mode_choices(mode_rule_of(entry.source, entry.event, entry.ability_index), 96, entry.x))
        if (has_legal_targets(b, targets_needed(entry.source, entry.event, entry.ability_index,
                                                entry.source_object_id, modes, engine_detail::counted_targets(entry)),
                              entry.controller))
            return true;
    return false;
}

// (`placed` false: a miracle card that isn't revealed never triggers.)
void place_trigger(Battle& b, std::size_t index, std::vector<stack_target> targets, bool placed = true) {
    auto& pending = b.priority.pending;
    pending[index].targets = std::move(targets);
    const int round = std::exchange(pending[index].placing_round, 0);
    const auto waiting = pending.size();
    if (placed) engine_detail::push_stack(b, std::move(pending[index]));
    // What triggered on this waits until all the others are on the stack (rule 603.3b).
    for (std::size_t i = waiting; i < pending.size(); ++i) pending[i].placing_round = round + 1;
    pending.erase(pending.begin() + index);
    if (pending.empty() || pending.front().placing_round == round) return;
    pending.erase(std::remove_if(pending.begin(), pending.end(),
                                 [&](const stack_entry& entry) { return !can_be_put_on_stack(b, entry); }),
                  pending.end());
    std::stable_partition(pending.begin(), pending.end(),
                          [&](const stack_entry& entry) { return entry.controller == b.active_player; });
}

void place_unambiguous_triggers(Battle& b) {
    auto& priority = b.priority;
    while (!priority.pending.empty()) {
        const auto& first = priority.pending.front();
        const bool order_choice = priority.pending.size() > 1 &&
                                  can_be_placed_now(b, 1);
        // A modal ability's modes are chosen as it is put on the stack (rule 603.3c).
        if (order_choice || unrevealed_miracle(first) || !targets_needed(first.source, first.event, first.ability_index, 0, {}, engine_detail::counted_targets(first)).empty() ||
            mode_rule_of(first.source, first.event, first.ability_index))
            return;
        place_trigger(b, 0, {});
    }
    priority.holder = std::exchange(priority.recipient, -1);
}


}

bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets, const std::vector<int>& division,
                    const std::vector<int>& modes) {
    if (player < 0 || trigger_choice_player(b) != player) return false;
    auto& pending = b.priority.pending;
    if (pending_index >= pending.size() || !can_be_placed_now(b, pending_index)) return false;
    auto& entry = pending[pending_index];
    if (unrevealed_miracle(entry) && modes == std::vector<int>{0}) {
        if (!targets.empty() || !division.empty()) return false;
        place_trigger(b, pending_index, {}, false);
        place_unambiguous_triggers(b);
        return true;
    }
    const auto chosen_modes = sorted_modes(mode_rule_of(entry.source, entry.event, entry.ability_index), modes, entry.x);
    if (!chosen_modes) return false;
    auto captured = capture_targets(b, targets_needed(entry.source, entry.event, entry.ability_index,
                                                      entry.source_object_id, *chosen_modes,
                                                      counted_target_slots(entry.source, entry.event, entry.ability_index,
                                                                           entry.x, division.size())),
                                    targets, entry.controller);
    // A divided amount is divided as the trigger is put on the stack (rule 603.3d).
    if (!captured ||
        !division_fits(entry.source, entry.event, entry.ability_index, *chosen_modes, entry.x, division, *captured))
        return false;
    entry.division = division;
    entry.modes = *chosen_modes;
    place_trigger(b, pending_index, std::move(*captured));
    place_unambiguous_triggers(b);
    return true;
}

bool pass_priority(Battle& b, int player) {
    if (player < 0 || priority_player(b) != player) return false;
    b.before_mana.reset();
    auto& priority = b.priority;
    // Triggers a mana ability left waiting (activate_mana_ability) go on the stack first, and the player
    // then has priority again. If none can be put there, this is the pass.
    if (!priority.pending.empty()) {
        const bool passed = priority.one_pass;
        const auto on_stack = priority.stack.size();
        engine_detail::grant_priority(b, player);
        if (b.step == turn_step::game_over || priority.holder != player || !priority.pending.empty() ||
            priority.stack.size() != on_stack)
            return true;
        priority.one_pass = passed;
    }
    if (!priority.one_pass) {
        priority.one_pass = true;
        priority.holder = 1 - player;
        return true;
    }
    priority.one_pass = false;
    priority.holder = -1;
    if (priority.stack.empty()) engine_detail::next_step(b);
    else engine_detail::resolve_top(b);
    return true;
}

void engine_detail::raise_spell_cast(Battle& b, int spell_id) {
    const stack_entry* spell = find_spell(b, spell_id);
    if (!spell) return;
    Player& caster = b.players[spell->controller];
    game_event cast{trigger_event::cast, spell_id, spell->controller, {}, trigger_zone::stack};
    cast.object = painted_subject(b, spell->source.get(), spell->controller, spell->x);
    cast.nth_this_turn = ++caster.spells_cast_this_turn;
    ++caster.spells_cast_this_game;   // lane W
    if (!spell->source->has_type(card_type::creature))
        cast.nth_noncreature_this_turn = ++caster.noncreature_spells_cast_this_turn;   // lane R
    cast.amount = cast.object->mana_value;   // "that spell's mana value"
    raise_event(b, cast);
}

void engine_detail::raise_targeting_events(Battle& b, const stack_entry& entry) {
    std::vector<int> targeted;
    for (const auto& each : entry.targets)
        if (each.permanent_id > 0 && std::find(targeted.begin(), targeted.end(), each.permanent_id) == targeted.end())
            targeted.push_back(each.permanent_id);
    const int id = entry.id;
    const int controller = entry.controller;
    for (int permanent_id : targeted) {
        const permanent* object = find_permanent(b, permanent_id);
        if (!object) continue;
        game_event event{trigger_event::becomes_target, permanent_id, controller};
        event.object = permanent_filter_subject(b, *object);
        event.stack_object_id = id;
        raise_event(b, event);
    }
    // Lane X: spells too, once each ("or a creature spell you control becomes the target").
    std::vector<int> spells;
    for (const auto& each : entry.targets)
        if (each.stack_id > 0 && std::find(spells.begin(), spells.end(), each.stack_id) == spells.end())
            spells.push_back(each.stack_id);
    for (int spell_id : spells) {
        const stack_entry* spell = find_spell(b, spell_id);
        if (!spell) continue;
        game_event event{trigger_event::spell_becomes_target, spell_id, controller};
        event.object = painted_subject(b, spell->source.get(), spell->controller, spell->x);
        event.stack_object_id = id;
        raise_event(b, event);
    }
    // Players too, once each ("whenever you become the target of a spell or ability").
    std::vector<int> players;
    for (const auto& each : entry.targets)
        if (each.player_index >= 0 && std::find(players.begin(), players.end(), each.player_index) == players.end())
            players.push_back(each.player_index);
    // Oath of Druids: "that player chooses target player who ... is their opponent" leaves no choice, so the
    // target isn't recorded.
    if (entry.event == effect_event::triggered &&
        std::any_of(entry.source->effects.begin(), entry.source->effects.end(), [&](const effect& each) {
            return each.action == effect_action::oath_reveal && each.ability_index == entry.ability_index;
        }))
        players.push_back(1 - b.active_player);
    for (int player : players) {
        game_event event{trigger_event::you_become_target, 0, controller};
        event.targeted_player = player;
        event.stack_object_id = id;
        raise_event(b, event);
    }
}

void engine_detail::push_stack(Battle& b, stack_entry entry) {
    entry.id = b.next_object_id++;
    b.priority.stack.push_back(std::move(entry));
    raise_targeting_events(b, b.priority.stack.back());
}

const stack_entry* engine_detail::find_spell(const Battle& b, int id) {
    for (const auto& entry : b.priority.stack)
        if (entry.id == id && entry.kind == stack_entry_kind::spell) return &entry;
    return nullptr;
}

const stack_entry* engine_detail::find_stack_entry(const Battle& b, int id) {
    for (const auto& entry : b.priority.stack)
        if (entry.id == id) return &entry;
    return nullptr;
}

void engine_detail::counter_spell(Battle& b, int id, spell_destination destination) {
    const auto* spell = find_spell(b, id);
    if (!spell) {
        // A countered ability is removed from the stack and does nothing (rule 701.6b).
        auto& stack = b.priority.stack;
        stack.erase(std::remove_if(stack.begin(), stack.end(), [&](const stack_entry& entry) {
            return entry.id == id && entry.kind != stack_entry_kind::spell;
        }), stack.end());
        return;
    }
    if (spell->uncounterable || spells_cant_be_countered(b, spell->controller)) return;   // lane X: a static
    // A replacement such as flashback's exile still applies to the new destination.
    zone_destination to{zone::graveyard};
    switch (destination) {
        case spell_destination::graveyard: break;
        case spell_destination::library_top: to = {zone::library}; break;
        case spell_destination::hand: to = {zone::hand}; break;
        case spell_destination::exile: to = {zone::exile}; break;
    }
    request_card_move(b, id, to);
}

namespace {
// What a player may look at now they keep knowing: cards exiled face down (rule 406.3) and the top card of their
// library (Bolas's Citadel).
void remember_looks(Battle& b) {
    for (int viewer = 0; viewer < 2; ++viewer) {
        for (auto& object : b.exile)
            if (object.face_down && may_look_at_exiled(b, viewer, object)) object.looked_at_by[viewer] = true;
        Player& player = b.players[viewer];
        if (player.library.empty() || !may_look_at_library_top(b, viewer)) continue;
        auto& seen = player.library_seen_by[viewer];
        const int top = player.library.back().id;
        if (std::find(seen.begin(), seen.end(), top) == seen.end()) seen.push_back(top);
    }
}
}

void engine_detail::grant_priority(Battle& b, int player) {
    b.before_mana.reset();
    if (b.step == turn_step::game_over) return;
    remember_looks(b);
    auto& priority = b.priority;
    priority.holder = -1;
    priority.one_pass = false;
    priority.recipient = player;
    if (pending_game_event(b)) return;
    auto& pending = priority.pending;
    // State-based actions, then triggers that can't be put on the stack are removed; that can
    // make a state-based action apply (a Saga whose last chapter had no target, rule 714.4), so
    // they are checked again (rule 117.5).
    for (int round = 0; round < 8; ++round) {
        check_state_based_actions(b);
        if (b.step == turn_step::game_over || pending_game_event(b)) return;
        const auto waiting = pending.size();
        pending.erase(std::remove_if(pending.begin(), pending.end(), [&](const stack_entry& entry) {
            return !can_be_put_on_stack(b, entry);
        }), pending.end());
        if (pending.size() == waiting) break;
    }
    std::stable_partition(pending.begin(), pending.end(), [&](const stack_entry& entry) {
        return entry.controller == b.active_player;
    });
    place_unambiguous_triggers(b);
}
