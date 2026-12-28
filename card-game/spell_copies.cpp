#include "spell_copies.h"
#include "battle.h"
#include "effects.h"
#include "triggers.h"

#include <utility>

namespace {
// What a copy_spell instruction copies: the resolving spell itself ("copy this spell"), or the
// spell whose casting triggered the ability ("copy it"), as it last existed on the stack.
std::shared_ptr<const stack_entry> spell_to_copy(const Battle& b, const stack_entry& entry,
                                                const resolution_progress& progress, const effect& instruction) {
    // Lane U (Lutri): "copy target instant or sorcery spell you control", if it is still a legal target.
    if (instruction.target == target_kind::spell) {
        const auto at = progress.next_target;
        if (at >= entry.targets.size() || at >= progress.legal_targets.size() || !progress.legal_targets[at])
            return nullptr;
        if (const auto* live = engine_detail::find_spell(b, entry.targets[at].stack_id))
            return std::make_shared<const stack_entry>(*live);
        return nullptr;
    }
    if (instruction.action == effect_action::copy_trigger) {   // lane Y (Mister Fantastic)
        const auto at = progress.next_target;
        if (at >= entry.targets.size() || at >= progress.legal_targets.size() || !progress.legal_targets[at])
            return nullptr;
        if (const auto* live = engine_detail::find_stack_entry(b, entry.targets[at].stack_id))
            return std::make_shared<const stack_entry>(*live);
        return nullptr;
    }
    if (entry.kind == stack_entry_kind::spell) return std::make_shared<const stack_entry>(entry);
    if (const auto* live = engine_detail::find_spell(b, entry.event_object_id))
        return std::make_shared<const stack_entry>(*live);
    return entry.cast_spell;
}

std::vector<target_spec> copy_specs(const stack_entry& copy) {
    // (Lane Y: a triggered ability's own source matters: "another target".)
    return targets_needed(copy.source, copy.event, copy.ability_index,
                          copy.kind == stack_entry_kind::spell ? 0 : copy.source_object_id, copy.modes,
                          copy.kind == stack_entry_kind::spell ? copy.division.size() : engine_detail::counted_targets(copy));
}

bool same_object(const stack_target& a, const stack_target& b) {
    return a.player_index == b.player_index && a.permanent_id == b.permanent_id && a.stack_id == b.stack_id &&
           a.graveyard_id == b.graveyard_id && a.exile_id == b.exile_id;
}

// Puts the copy on the stack under the resolving spell or ability (which leaves the stack once it
// finishes, so the copy ends up on top) and raises its events.
void put_copy_on_stack(Battle& b, stack_entry copy) {
    copy.id = b.next_object_id++;
    copy.cast_from_exile = false;   // a copy isn't cast
    auto& stack = b.priority.stack;
    const auto at = b.priority.resolving && !stack.empty() ? stack.end() - 1 : stack.end();
    const stack_entry placed = *stack.insert(at, std::move(copy));
    if (placed.kind != stack_entry_kind::spell) {   // lane Y: an ability isn't cast
        engine_detail::raise_targeting_events(b, placed);
        return;
    }
    engine_detail::game_event copied{trigger_event::cast, placed.id, placed.controller, {}, trigger_zone::stack};
    copied.object = card_filter_subject(placed.source, placed.controller, placed.x);
    copied.copy = true;
    engine_detail::raise_event(b, copied);
    engine_detail::raise_targeting_events(b, placed);
}
}

int copy_targets_player(const Battle& b) {
    const auto* request = engine_detail::pending_resolution_choice<copy_target_request>(b);
    return request ? request->player : -1;
}

std::optional<copy_targets_view> copy_targets_for(const Battle& b, int viewer) {
    const auto* request = engine_detail::pending_resolution_choice<copy_target_request>(b);
    if (!request || request->player != viewer) return std::nullopt;
    return copy_targets_view{request->id, request->copy.source->card_name, copy_specs(request->copy),
                             request->copy.targets, b.priority.resolving->copies_left};
}

bool choose_copy_targets(Battle& b, int player, int request_id, const std::vector<target>& targets) {
    const auto* request = engine_detail::pending_resolution_choice<copy_target_request>(b);
    if (!request || request->player != player || request->id != request_id) return false;
    stack_entry copy = request->copy;
    const auto specs = copy_specs(copy);
    if (targets.size() != specs.size() || specs.size() != copy.targets.size()) return false;
    std::vector<bool> changed(specs.size(), false);
    for (std::size_t i = 0; i < specs.size(); ++i) {
        if (engine_detail::no_target(targets[i])) continue;   // unchanged, legal or not
        if (engine_detail::no_target(copy.targets[i])) return false;   // none was chosen: there is none to change (707.10c)
        auto spec = specs[i];
        spec.optional = false;
        const auto captured = capture_targets(b, {spec}, {targets[i]}, player);
        if (!captured) return false;
        copy.targets[i] = captured->front();
        changed[i] = true;
    }
    // A new target can't be an object the same word "target" already names (rule 115.3).
    for (std::size_t i = 0; i < specs.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if ((changed[i] || changed[j]) && specs[i].group != 0 && specs[i].group == specs[j].group &&
                !engine_detail::no_target(copy.targets[i]) && same_object(copy.targets[i], copy.targets[j]))
                return false;
    // The final set has to be legal: "with total mana value N or less" (rule 115.7e).
    for (std::size_t i = 0; i < specs.size(); ++i) {
        if (specs[i].group_mana_value < 0 || std::count(changed.begin(), changed.end(), true) == 0) continue;
        int total = 0;
        for (std::size_t j = 0; j < specs.size(); ++j)
            if (specs[j].group == specs[i].group)
                if (const permanent* each = find_permanent(b, copy.targets[j].permanent_id)) total += each->source->mana_value();
        if (total > specs[i].group_mana_value) return false;
    }
    --b.priority.resolving->copies_left;
    put_copy_on_stack(b, std::move(copy));
    engine_detail::finish_resolution_choice(b);
    return true;
}

bool engine_detail::resolve_copy_spell(Battle& b, const stack_entry& entry, resolution_progress& progress,
                                       const effect& instruction) {
    // "That player may copy": the earlier target's controller; with none (it was illegal), nothing happens.
    const int copier = instruction.target == target_kind::target_controller ? progress.target_controller
                                                                            : entry.controller;
    const auto finished = [&progress] {
        progress.copy_of.reset();
        progress.copies_left = -1;
        progress.copy_paid = false;
        return false;
    };
    if (progress.copies_left < 0) {
        if (copier < 0) return finished();
        // "... may pay {R}{R}. If the player does, they may copy this spell": the payment comes first.
        const auto& cost = instruction.counter().unless_pays;
        if (cost && !progress.copy_paid) {
            if (!progress.payment_answer) {
                progress.choice = mana_payment_request{b.priority.next_search_id++, copier, entry.source->card_name,
                                                       entry.source->card_name, *cost};
                return true;
            }
            const bool paid = *progress.payment_answer;
            progress.payment_answer.reset();
            if (!paid) return finished();
            progress.copy_paid = true;
        }
        if (instruction.optional) {
            if (!progress.optional_answer) {
                progress.choice = optional_choice_request{b.priority.next_search_id++, copier, entry.source->card_name,
                                                          describe_action(instruction)};
                return true;
            }
            const bool accepted = *progress.optional_answer;
            progress.optional_answer.reset();
            if (!accepted) return finished();
        }
        progress.copy_of = spell_to_copy(b, entry, progress, instruction);
        if (!progress.copy_of) return finished();
        progress.copies_left = instruction.amount_is_storm       ? progress.copy_of->storm_count
                             : instruction.amount_is_replicate   ? progress.copy_of->replicate
                                                                 : instruction.amount;
    }
    while (progress.copies_left > 0) {
        stack_entry copy = *progress.copy_of;
        copy.controller = copier;
        copy.copy = true;
        copy.physical_card.reset();
        if (copy.kind == stack_entry_kind::spell) copy.cast_spell.reset();
        copy.mana_spent = copy.delved_spells = 0;   // MTGO cube
        copy.colors_spent = 0;        // no mana was spent to cast the copy (converge, rule 707.10)
        copy.uncounterable = false;   // "can't be countered" came from how the original was paid for
        if (!copy.targets.empty()) {
            progress.choice = copy_target_request{b.priority.next_search_id++, copier, std::move(copy)};
            return true;
        }
        --progress.copies_left;
        put_copy_on_stack(b, std::move(copy));
    }
    return finished();
}
