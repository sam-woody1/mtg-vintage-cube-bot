#include "battle.h"
#include "effects.h"
#include "zones.h"
#include "hand_choice.h"
#include "permanent_choice.h"
#include "continuous_effects.h"

#include <algorithm>
#include <utility>

namespace {
bool condition_holds(const Battle& b, int controller, effect_condition condition) {
    const bool threshold = b.players[controller].graveyard.size() >= 7;
    switch (condition) {
        case effect_condition::none: return true;
        case effect_condition::threshold: return threshold;
        case effect_condition::no_threshold: return !threshold;
        case effect_condition::if_you_did: return true;   // resolution tracks it
    }
    return false;
}

// The players a draw or discard instruction affects, in APNAP order. Empty if its target is gone.
std::vector<int> recipients(const Battle& b, const stack_entry& entry, const effect& instruction,
                            const target& chosen) {
    switch (instruction.target) {
        case target_kind::you: return {entry.controller};
        case target_kind::player:
        case target_kind::target_opponent:
        case target_kind::target_controller:   // resolution put the player in `chosen`
            if (chosen.player_index >= 0 && chosen.permanent_index == -1) return {chosen.player_index};
            return {};
        case target_kind::opponent:
        case target_kind::each_opponent: return {1 - entry.controller};
        case target_kind::each_player: return {b.active_player, 1 - b.active_player};
        default: return {};
    }
}

bool has_follow_ups(const effect& instruction) {
    return instruction.then_gains || instruction.then_delayed;
}

// The physical card of an object, or 0 if it can't be found.
int identity_of(const Battle& b, int object_id) {
    const auto location = engine_detail::locate_card(b, object_id);
    return location ? engine_detail::identity_at(b, *location).id : 0;
}

// Remembers which cards the instruction at `index` is about to move.
void track(resolution_progress& progress, std::size_t index, const std::vector<int>& cards) {
    progress.follow_up_effect = index;
    for (int card : cards)
        if (card > 0) progress.follow_up_cards.push_back(card);
}

// Once the move has finished: "That creature gains haste" and "At the beginning of the next end
// step, sacrifice it" for each tracked card where the instruction put it. A card that went
// somewhere else (a replacement effect moved it) is a new object the instruction doesn't follow.
void apply_follow_ups(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    if (progress.follow_up_cards.empty() || b.zone_moves) return;
    const effect& instruction = entry.source->effects[progress.follow_up_effect];
    const bool exiled = instruction.action == effect_action::exile;
    for (int card : std::exchange(progress.follow_up_cards, {})) {
        int object_id = 0;
        if (exiled) {
            for (const auto& each : b.exile)
                if (each.identity.id == card) object_id = each.id;
        } else {
            for (const auto& player : b.players)
                for (const auto& each : player.battlefield)
                    if (each.identity.id == card) object_id = each.id;
        }
        if (object_id == 0) continue;
        if (instruction.then_gains) {
            continuous_effect gains;
            gains.target_id = object_id;
            gains.change.operation = continuous_operation::grant_keyword;
            gains.change.ability = *instruction.then_gains;
            gains.expires_at_cleanup = instruction.then_gains_until_end_of_turn;
            add_continuous_effect(b, gains);
        }
        if (instruction.then_delayed)
            b.delayed_triggers.push_back({entry.source, entry.controller, entry.ability_index, entry.source_object_id,
                                          object_id});
    }
}

// The mana value of a targeted card or permanent, or -1 for a player or a target that is gone.
int target_mana_value(const Battle& b, const stack_target& stored) {
    for (int id : {stored.permanent_id, stored.stack_id, stored.graveyard_id, stored.exile_id})
        if (const auto location = engine_detail::locate_card(b, id))
            return engine_detail::definition_at(b, *location).cost.mana_value();
    return -1;
}

// Carries on with the current per-player instruction. True if resolution has to wait.
bool continue_per_player(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    const effect& instruction = entry.source->effects[progress.next_effect - 1];
    const int count = instruction.amount_is_x ? entry.x : instruction.amount;
    while (!progress.players_left.empty()) {
        const int player = progress.players_left.front();
        progress.players_left.erase(progress.players_left.begin());
        const auto& filter = instruction.card_choice();
        switch (instruction.action) {
            case effect_action::draw: engine_detail::draw_cards(b, player, count); break;
            case effect_action::put_from_hand:
                if (engine_detail::start_hand_put(b, player, count, filter)) return true;
                break;
            case effect_action::sacrifice:
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::sacrifice, count,
                                                          filter))
                    return true;
                break;
            case effect_action::untap_chosen:
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::untap, count, filter))
                    return true;
                break;
            default: {
                const int chooser = instruction.action == effect_action::discard ? player : entry.controller;
                if (engine_detail::start_hand_discard(b, chooser, player, count, filter)) return true;
            }
        }
        if (b.step == turn_step::game_over || engine_detail::pending_game_event(b)) return true;
    }
    if (!progress.held_objects.empty()) {
        // Every player's picks happen at the same time.
        const auto held = std::exchange(progress.held_objects, {});
        if (has_follow_ups(instruction)) {
            std::vector<int> cards;
            for (int id : held) cards.push_back(identity_of(b, id));
            track(progress, progress.next_effect - 1, cards);
        }
        std::vector<zone_move> moves;
        switch (instruction.action) {
            case effect_action::put_from_hand:
                for (int id : held) moves.push_back({id, {zone::battlefield}});
                break;
            case effect_action::sacrifice:
                for (int id : held) moves.push_back({id, {zone::graveyard}});
                break;
            case effect_action::untap_chosen:
                for (int id : held)
                    if (auto* object = find_permanent(b, id)) engine_detail::untap_permanent(*object);
                break;
            default: engine_detail::discard_cards(b, held); break;
        }
        if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
        apply_follow_ups(b, entry, progress);
        if (b.step == turn_step::game_over || engine_detail::pending_game_event(b)) return true;
    }
    return false;
}

// Carries out one instruction. True if resolution has to wait (a choice, a game event, or the
// game ended).
bool resolve_instruction(Battle& b, const stack_entry& entry, resolution_progress& progress,
                         const effect& instruction, const target& chosen) {
    using namespace engine_detail;
    const auto must_wait = [&b] { return b.step == turn_step::game_over || pending_game_event(b); };
    switch (instruction.action) {
        case effect_action::untap_source:
            if (auto* source = find_permanent(b, entry.source_object_id)) untap_permanent(*source);
            return false;
        case effect_action::source_to_opponent:
            if (find_permanent(b, entry.source_object_id))
                change_control(b, entry.source_object_id, 1 - entry.controller);
            return must_wait();
        case effect_action::sacrifice_it:
            // Only what you control can be sacrificed (rule 701.21a).
            if (const auto* object = find_permanent(b, entry.event_object_id);
                object && object->controller == entry.controller)
                move_card(b, entry.event_object_id, {zone::graveyard});
            return must_wait();
        case effect_action::exile_it:
            if (find_permanent(b, entry.event_object_id)) move_card(b, entry.event_object_id, {zone::exile});
            return must_wait();
        case effect_action::return_it:
            // The ID is the exiled card's: one that has left exile since is a new object.
            if (locate_card(b, entry.event_object_id)) move_card(b, entry.event_object_id, {zone::battlefield});
            return must_wait();
        case effect_action::return_top_graveyard_creature: {
            const auto& graveyard = b.players[entry.controller].graveyard;
            const auto top = std::find_if(graveyard.rbegin(), graveyard.rend(), [](const card_instance& each) {
                return each.source->has_type(card_type::creature);
            });
            if (top == graveyard.rend()) return false;
            const int id = top->id;
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, {top->identity.id});
            move_card(b, id, {zone::battlefield, entry.controller});
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
        case effect_action::source_to_library_top:
            if (find_permanent(b, entry.source_object_id)) move_card(b, entry.source_object_id, {zone::library});
            return must_wait();
        case effect_action::library_look:
            return instruction.look() &&
                start_library_look(b, entry.controller, *instruction.look(),
                                   instruction.amount_is_x ? entry.x : instruction.amount);
        case effect_action::draw:
        case effect_action::discard:
        case effect_action::discard_chosen:
        case effect_action::put_from_hand:
        case effect_action::sacrifice:
        case effect_action::untap_chosen:
            progress.players_left = recipients(b, entry, instruction, chosen);
            return continue_per_player(b, entry, progress);
        case effect_action::search_library:
            if (instruction.target != target_kind::you || !instruction.search() ||
                !instruction.search()->valid_destination())
                return false;
            progress.choice = library_search_request{b.priority.next_search_id++, entry.controller,
                                                     *instruction.search()};
            return true;
        case effect_action::add_mana:
            if (instruction.mana().size() > 1) {
                start_mana_choice(b, entry.controller, instruction.mana());
                return true;
            }
            break;
        default:
            break;
    }
    if (has_follow_ups(instruction)) {
        const int moved = chosen.graveyard_id > 0 ? chosen.graveyard_id
            : chosen.player_index >= 0 && chosen.permanent_index >= 0 &&
                    static_cast<std::size_t>(chosen.permanent_index) < b.players[chosen.player_index].battlefield.size()
                ? b.players[chosen.player_index].battlefield[chosen.permanent_index].id
                : 0;
        track(progress, progress.next_effect - 1, {identity_of(b, moved)});
    }
    if (instruction.amount_is_recipient_artifacts) {
        effect with_amount = instruction;
        const int recipient = instruction.target == target_kind::opponent ? 1 - entry.controller : chosen.player_index;
        with_amount.amount = 0;
        if (recipient >= 0)
            for (const auto& object : b.players[recipient].battlefield)
                if (current_has_type(b, object, card_type::artifact)) ++with_amount.amount;
        apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_x || instruction.amount_is_target_mana_value) {
        effect with_amount = instruction;
        with_amount.amount = instruction.amount_is_x ? entry.x
            : progress.target_mana_values.empty()    ? 0
                                                     : std::max(progress.target_mana_values.front(), 0);
        apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else {
        apply_effect(b, entry.controller, instruction, chosen, entry.id, entry.source->card_name);
    }
    apply_follow_ups(b, entry, progress);
    return must_wait();
}

void finish_resolution(Battle& b, const stack_entry& entry) {
    b.priority.resolving.reset();
    if (entry.kind == stack_entry_kind::spell) {
        const zone_destination destination = entry.source->is_permanent()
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
    if (entry.kind == stack_entry_kind::spell && entry.source->is_permanent()) {
        finish_resolution(b, entry);
        return;
    }

    const auto specs = targets_needed(entry.source, entry.event, entry.ability_index, entry.source_object_id);
    if (specs.size() != entry.targets.size()) {
        finish_resolution(b, entry);
        return;
    }
    resolution_progress progress;
    progress.legal_targets.reserve(specs.size());
    bool any_chosen = false;
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const bool chosen = !no_target(entry.targets[i]);
        any_chosen = any_chosen || chosen;
        const auto located = locate_target(b, entry.targets[i]);
        progress.legal_targets.push_back(chosen && is_valid_target(b, specs[i], located, entry.controller));
        progress.target_mana_values.push_back(target_mana_value(b, entry.targets[i]));
    }
    // It doesn't resolve if every target it chose is now illegal (rule 608.2b). With "up to" targets
    // it may have chosen none, and then it resolves.
    if (any_chosen && std::none_of(progress.legal_targets.begin(), progress.legal_targets.end(),
                                   [](bool legal) { return legal; })) {
        finish_resolution(b, entry);
        return;
    }
    b.priority.resolving = std::move(progress);
    resume_resolution(b);
}

namespace {
// Who controls a chosen target as an instruction resolves: a spell's or ability's controller, a
// permanent's controller, or the player. -1 for a card in a graveyard or exile.
int target_controller(const Battle& b, const target& chosen) {
    if (chosen.stack_id > 0) {
        for (const auto& item : b.priority.stack)
            if (item.id == chosen.stack_id) return item.controller;
        return -1;
    }
    if (chosen.player_index >= 0 && chosen.permanent_index >= 0)
        return b.players[chosen.player_index].battlefield[chosen.permanent_index].controller;
    if (chosen.player_index >= 0) return chosen.player_index;
    return -1;
}
}

void engine_detail::resume_resolution(Battle& b) {
    if (pending_game_event(b) || !b.priority.resolving || b.priority.resolving->choice) return;
    auto& progress = *b.priority.resolving;
    // An instruction can remove a lower spell and invalidate vector references.
    const stack_entry entry = b.priority.stack.back();
    // A move that paused for a replacement choice has finished: follow the cards it moved.
    apply_follow_ups(b, entry, progress);
    // An instruction paused partway through its players carries on first.
    if ((!progress.players_left.empty() || !progress.held_objects.empty()) &&
        continue_per_player(b, entry, progress))
        return;
    while (progress.next_effect < entry.source->effects.size()) {
        const effect& instruction = entry.source->effects[progress.next_effect];
        if (instruction.event != entry.event || instruction.ability_index != entry.ability_index) {
            ++progress.next_effect;
            continue;
        }
        const bool chosen_target = is_chosen_target(instruction.target);
        const bool target_legal = !chosen_target || progress.legal_targets[progress.next_target];
        // "You may": ask as the instruction resolves. An instruction whose target became illegal
        // does nothing, so there is nothing to ask.
        bool declined = false;
        if (instruction.optional && target_legal) {
            if (!progress.optional_answer) {
                progress.choice = optional_choice_request{b.priority.next_search_id++, entry.controller,
                                                          entry.source->card_name, describe_action(instruction)};
                return;
            }
            declined = !*progress.optional_answer;
            progress.optional_answer.reset();
        }
        if (instruction.optional) progress.did_optional = target_legal && !declined;
        if (instruction.condition == effect_condition::if_you_did && !progress.did_optional) {
            if (chosen_target) ++progress.next_target;
            ++progress.next_effect;
            continue;
        }
        // What a counter instruction counters: its target, or (ward) what targeted its source.
        const int countered_id = instruction.target == target_kind::targeting_object ? entry.event_stack_id
                               : chosen_target && target_legal ? entry.targets[progress.next_target].stack_id : 0;
        // "Counter it unless its controller pays": that player decides first. Nothing is asked if
        // it is gone or can't be countered, since paying would change nothing.
        if (instruction.action == effect_action::counter && countered_id > 0) {
            const auto& spec = instruction.counter();
            const auto* countered = find_stack_entry(b, countered_id);
            if (countered && !countered->uncounterable && spec.unless_pays) {
                if (!progress.payment_answer) {
                    progress.choice = mana_payment_request{b.priority.next_search_id++, countered->controller,
                                                           entry.source->card_name, countered->source->card_name,
                                                           *spec.unless_pays};
                    return;
                }
                declined = *progress.payment_answer;   // paid: it isn't countered
                progress.payment_answer.reset();
            } else if (countered && !countered->uncounterable && spec.unless_pays_life > 0) {
                // Life can be paid only if the player has at least that much (rule 119.4).
                auto& payer = b.players[countered->controller];
                if (payer.life >= spec.unless_pays_life) {
                    if (!progress.optional_answer) {
                        progress.choice = optional_choice_request{b.priority.next_search_id++, countered->controller,
                            entry.source->card_name, "pay " + std::to_string(spec.unless_pays_life) + " life"};
                        return;
                    }
                    if (*progress.optional_answer) {
                        lose_life(payer, spec.unless_pays_life);
                        declined = true;
                    }
                    progress.optional_answer.reset();
                }
            }
        }
        // "Protection from the color of your choice": the controller chooses as it resolves.
        effect adjusted = instruction;
        if (instruction.action == effect_action::apply_continuous && instruction.continuous()->shield.choose_color &&
            target_legal && !declined) {
            if (!progress.chosen_color) {
                progress.choice = color_choice_request{b.priority.next_search_id++, entry.controller,
                    entry.source->card_name, instruction.continuous()->shield.choice_allows_colorless};
                return;
            }
            auto change = *instruction.continuous();
            change.shield.choose_color = false;
            change.shield.colors = *progress.chosen_color;
            change.shield.colorless = *progress.chosen_color == 0;
            adjusted.details = change;
            progress.chosen_color.reset();
        }
        ++progress.next_effect;
        target chosen{};
        if (chosen_target) {
            const auto next = progress.next_target++;
            if (progress.legal_targets[next]) {
                chosen = locate_target(b, entry.targets[next]);
                progress.target_controller = target_controller(b, chosen);
            } else {
                progress.target_controller = -1;
            }
        } else if (instruction.target == target_kind::target_controller) {
            if (progress.target_controller >= 0) chosen = target{progress.target_controller, -1};
        } else if (instruction.target == target_kind::each_creature && instruction.filter.another) {
            chosen.permanent_id = entry.source_object_id;   // "each other ...": not the source
        } else if (instruction.target == target_kind::targeting_object) {
            chosen.stack_id = entry.event_stack_id;
        } else if (instruction.target == target_kind::self) {
            // The same object only: one that left and came back is new (rule 400.7).
            for (int player = 0; player < 2; ++player) {
                const auto& field = b.players[player].battlefield;
                for (std::size_t i = 0; i < field.size(); ++i)
                    if (entry.source_object_id > 0 && field[i].id == entry.source_object_id)
                        chosen = target{player, static_cast<int>(i)};
            }
        }
        if (declined || !condition_holds(b, entry.controller, instruction.condition)) continue;
        if (resolve_instruction(b, entry, progress, adjusted, chosen)) return;
    }
    finish_resolution(b, entry);
}

void engine_detail::finish_resolution_choice(Battle& b) {
    if (b.priority.resolving) b.priority.resolving->choice.reset();
    if (!pending_game_event(b)) resume_resolution(b);
}

void engine_detail::after_zone_moves(Battle& b, zone_move_followup followup) {
    b.after_zone_moves.push_back(followup);
    if (!b.zone_moves) run_zone_move_followups(b);
}

// Runs queued follow-ups in order. True if one of them finished the cleanup step.
bool engine_detail::run_zone_move_followups(Battle& b) {
    bool cleaned_up = false;
    for (const auto& followup : std::exchange(b.after_zone_moves, {})) {
        if (followup.what == zone_move_followup::kind::shuffle_library) {
            shuffle_library(b, followup.player);
        } else {
            complete_cleanup(b);
            cleaned_up = true;
        }
    }
    return cleaned_up;
}

void engine_detail::continue_after_game_event(Battle& b) {
    if (b.step == turn_step::game_over || b.zone_moves || b.pending_event_choice) return;
    if (b.pending_draws) resume_draws(b);
    if (b.step == turn_step::game_over || pending_game_event(b)) return;
    if (run_zone_move_followups(b)) {
        return;
    } else if (b.priority.resolving) {
        resume_resolution(b);
    } else if (b.priority.recipient >= 0) {
        grant_priority(b, b.priority.recipient);
    }
}
