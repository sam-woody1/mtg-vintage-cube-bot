#include "battle.h"
#include "effects.h"
#include "zones.h"

#include <algorithm>
#include <utility>

namespace {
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

    const auto kinds = targets_needed(entry.source, entry.event, entry.ability_index);
    if (kinds.size() != entry.targets.size()) {
        finish_resolution(b, entry);
        return;
    }
    resolution_progress progress;
    progress.legal_targets.reserve(kinds.size());
    for (std::size_t i = 0; i < kinds.size(); ++i)
        progress.legal_targets.push_back(is_valid_target(b, kinds[i], locate_target(b, entry.targets[i]),
                                                        entry.controller));
    if (!kinds.empty() && std::none_of(progress.legal_targets.begin(), progress.legal_targets.end(),
                                      [](bool legal) { return legal; })) {
        finish_resolution(b, entry);
        return;
    }
    b.priority.resolving = std::move(progress);
    resume_resolution(b);
}

void engine_detail::resume_resolution(Battle& b) {
    if (!b.priority.resolving || b.priority.resolving->search) return;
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
        if (instruction.action == effect_action::search_library &&
            instruction.target == target_kind::you && instruction.search &&
            instruction.search->valid_destination()) {
            progress.search = library_search_request{
                b.priority.next_search_id++, entry.controller, *instruction.search};
            return;
        }
        apply_effect(b, entry.controller, instruction, chosen);
    }
    finish_resolution(b, entry);
}
