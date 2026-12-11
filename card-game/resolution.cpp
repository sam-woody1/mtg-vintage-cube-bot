#include "battle.h"
#include "effects.h"
#include "zones.h"

#include <algorithm>
#include <utility>

namespace {
bool condition_holds(const Battle& b, int controller, effect_condition condition) {
    const bool threshold = b.players[controller].graveyard.size() >= 7;
    switch (condition) {
        case effect_condition::none: return true;
        case effect_condition::threshold: return threshold;
        case effect_condition::no_threshold: return !threshold;
    }
    return false;
}

void finish_resolution(Battle& b, const stack_entry& entry) {
    b.priority.resolving.reset();
    if (entry.kind == stack_entry_kind::spell) {
        const zone_destination destination = entry.source.is_permanent()
            ? zone_destination{zone::battlefield, entry.controller}
            : zone_destination{zone::graveyard};
        engine_detail::move_card(b, entry.id, destination);
    } else {
        b.priority.stack.pop_back();
    }
    engine_detail::grant_priority(b, b.active_player);
}
}

void engine_detail::resolve_top(Battle& b) {
    const auto& entry = b.priority.stack.back();
    if (entry.kind == stack_entry_kind::spell && entry.source.is_permanent()) {
        finish_resolution(b, entry);
        return;
    }

    const auto specs = targets_needed(entry.source, entry.event, entry.ability_index);
    if (specs.size() != entry.targets.size()) {
        finish_resolution(b, entry);
        return;
    }
    resolution_progress progress;
    progress.legal_targets.reserve(specs.size());
    for (std::size_t i = 0; i < specs.size(); ++i)
        progress.legal_targets.push_back(is_valid_target(b, specs[i], locate_target(b, entry.targets[i]),
                                                        entry.controller));
    if (!specs.empty() && std::none_of(progress.legal_targets.begin(), progress.legal_targets.end(),
                                      [](bool legal) { return legal; })) {
        finish_resolution(b, entry);
        return;
    }
    b.priority.resolving = std::move(progress);
    resume_resolution(b);
}

void engine_detail::resume_resolution(Battle& b) {
    if (pending_game_event(b) || !b.priority.resolving || b.priority.resolving->search ||
        b.priority.resolving->look || b.priority.resolving->hand_choice)
        return;
    auto& progress = *b.priority.resolving;
    // An instruction can remove a lower spell and invalidate vector references.
    const stack_entry entry = b.priority.stack.back();
    while (progress.next_effect < entry.source.effects.size()) {
        const effect& instruction = entry.source.effects[progress.next_effect++];
        if (instruction.event != entry.event || instruction.ability_index != entry.ability_index) continue;
        target chosen{};
        if (is_chosen_target(instruction.target)) {
            const auto next = progress.next_target++;
            if (progress.legal_targets[next]) chosen = locate_target(b, entry.targets[next]);
        }
        if (!condition_holds(b, entry.controller, instruction.condition)) continue;
        if (instruction.action == effect_action::untap_source) {
            if (auto* source = find_permanent(b, entry.source_object_id)) source->tapped = false;
            continue;
        }
        if (instruction.action == effect_action::source_to_library_top) {
            if (find_permanent(b, entry.source_object_id)) move_card(b, entry.source_object_id, {zone::library});
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::library_look && instruction.look) {
            const int count = instruction.amount_is_x ? entry.x : instruction.amount;
            if (start_library_look(b, entry.controller, *instruction.look, count)) return;
            continue;
        }
        if (instruction.action == effect_action::discard || instruction.action == effect_action::discard_chosen) {
            const int owner = instruction.target == target_kind::you ? entry.controller
                            : instruction.target == target_kind::player
                                ? (chosen.permanent_index == -1 ? chosen.player_index : -1)
                                : 1 - entry.controller;
            if (owner < 0) continue;   // the target became illegal
            const int count = instruction.amount_is_x ? entry.x : instruction.amount;
            const int chooser = instruction.action == effect_action::discard ? owner : entry.controller;
            if (start_hand_discard(b, chooser, owner, count, instruction.card_choice)) return;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::add_mana && instruction.mana.size() > 1) {
            start_mana_choice(b, entry.controller, instruction.mana);
            return;
        }
        if (instruction.action == effect_action::search_library &&
            instruction.target == target_kind::you && instruction.search &&
            instruction.search->valid_destination()) {
            progress.search = library_search_request{
                b.priority.next_search_id++, entry.controller, *instruction.search};
            return;
        }
        if (instruction.amount_is_x) {
            effect with_x = instruction;
            with_x.amount = entry.x;
            apply_effect(b, entry.controller, with_x, chosen, entry.id, entry.source.card_name);
        } else {
            apply_effect(b, entry.controller, instruction, chosen, entry.id, entry.source.card_name);
        }
        if (b.step == turn_step::game_over || pending_game_event(b)) return;
    }
    finish_resolution(b, entry);
}

void engine_detail::continue_after_game_event(Battle& b) {
    if (b.step == turn_step::game_over || b.zone_moves || b.pending_event_choice) return;
    if (b.pending_draws) resume_draws(b);
    if (b.step == turn_step::game_over || pending_game_event(b)) return;
    const int shuffle = std::exchange(b.shuffle_after_zone_move, -1);
    if (shuffle >= 0) shuffle_library(b, shuffle);
    if (std::exchange(b.cleanup_after_zone_move, false)) {
        complete_cleanup(b);
    } else if (b.priority.resolving) {
        resume_resolution(b);
    } else if (b.priority.recipient >= 0) {
        grant_priority(b, b.priority.recipient);
    }
}
