#include "stack.h"
#include "battle.h"
#include "effects.h"

#include <algorithm>
#include <utility>

int priority_player(const Battle& b) {
    return b.step == turn_step::game_over ? -1 : b.priority.holder;
}

int trigger_choice_player(const Battle& b) {
    if (b.step == turn_step::game_over || b.priority.recipient < 0 || b.priority.pending.empty())
        return -1;
    return b.priority.pending.front().controller;
}

namespace {
void place_trigger(Battle& b, std::size_t index, std::vector<stack_target> targets) {
    auto& pending = b.priority.pending;
    pending[index].targets = std::move(targets);
    engine_detail::push_stack(b, std::move(pending[index]));
    pending.erase(pending.begin() + index);
}

void place_unambiguous_triggers(Battle& b) {
    auto& priority = b.priority;
    while (!priority.pending.empty()) {
        const auto& first = priority.pending.front();
        const bool order_choice = priority.pending.size() > 1 &&
                                  priority.pending[1].controller == first.controller;
        if (order_choice || !targets_needed(first.source, first.event, first.ability_index).empty()) return;
        place_trigger(b, 0, {});
    }
    priority.holder = std::exchange(priority.recipient, -1);
}

void resolve_top(Battle& b) {
    auto& stack = b.priority.stack;
    stack_entry entry = std::move(stack.back());
    stack.pop_back();
    if (entry.kind == stack_entry_kind::spell && entry.source.is_permanent()) {
        engine_detail::enter_battlefield(b, entry.controller, std::move(entry.source));
    } else {
        resolve_effects(b, entry);
        if (entry.kind == stack_entry_kind::spell)
            b.players[entry.controller].graveyard.push_back(std::move(entry.source));
    }
    engine_detail::grant_priority(b, b.active_player);
}
}

bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets) {
    if (player < 0 || trigger_choice_player(b) != player) return false;
    const auto& pending = b.priority.pending;
    if (pending_index >= pending.size() || pending[pending_index].controller != player) return false;
    const auto& entry = pending[pending_index];
    auto captured = capture_targets(b, targets_needed(entry.source, entry.event, entry.ability_index), targets);
    if (!captured) return false;
    place_trigger(b, pending_index, std::move(*captured));
    place_unambiguous_triggers(b);
    return true;
}

bool pass_priority(Battle& b, int player) {
    if (player < 0 || priority_player(b) != player) return false;
    auto& priority = b.priority;
    if (!priority.one_pass) {
        priority.one_pass = true;
        priority.holder = 1 - player;
        return true;
    }
    priority.one_pass = false;
    priority.holder = -1;
    if (priority.stack.empty()) engine_detail::next_step(b);
    else resolve_top(b);
    return true;
}

void engine_detail::push_stack(Battle& b, stack_entry entry) {
    entry.id = b.priority.next_id++;
    b.priority.stack.push_back(std::move(entry));
}

void engine_detail::counter_spell(Battle& b, int id) {
    auto& stack = b.priority.stack;
    const auto spell = std::find_if(stack.begin(), stack.end(), [id](const stack_entry& entry) {
        return entry.id == id && entry.kind == stack_entry_kind::spell;
    });
    if (spell == stack.end()) return;
    b.players[spell->controller].graveyard.push_back(std::move(spell->source));
    stack.erase(spell);
}

void engine_detail::collect_trigger(Battle& b, int controller, const card& source, effect_event event) {
    std::vector<int> seen;
    for (const effect& item : source.effects) {
        if (item.event != event ||
            std::find(seen.begin(), seen.end(), item.ability_index) != seen.end()) continue;
        seen.push_back(item.ability_index);
        b.priority.pending.push_back({stack_entry_kind::trigger, controller, source, event, {}, item.ability_index});
    }
}

void engine_detail::grant_priority(Battle& b, int player) {
    auto& priority = b.priority;
    priority.holder = -1;
    priority.one_pass = false;
    check_state_based_actions(b);
    if (b.step == turn_step::game_over) return;

    priority.recipient = player;
    auto& pending = priority.pending;
    pending.erase(std::remove_if(pending.begin(), pending.end(), [&](const stack_entry& entry) {
        return !has_legal_targets(b, targets_needed(entry.source, entry.event, entry.ability_index));
    }), pending.end());
    std::stable_partition(pending.begin(), pending.end(), [&](const stack_entry& entry) {
        return entry.controller == b.active_player;
    });
    place_unambiguous_triggers(b);
}
