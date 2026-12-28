#include "abilities.h"
#include "continuous_effects.h"
#include "battle.h"
#include "effects.h"
#include "mana_abilities.h"
#include "paying.h"
#include "sacrifice_costs.h"
#include "static_abilities.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>
#include <array>
#include <utility>

namespace {
int removable_counters(const permanent& source, const std::string& kind) {
    if (kind != "any") return source.counter_count(kind);
    int total = 0;
    for (const auto& [name, count] : source.counters) total += count;
    return total;
}

// "Remove a counter": the kind the player chose (cost_choice::counter_kind); with none chosen -1/-1 counters go first,
// then the rest in name order.
void remove_cost_counters(permanent& source, const std::string& kind, int count) {
    while (count > 0 && !source.counters.empty()) {
        auto it = source.counters.find(kind == "any" ? "-1/-1" : kind);
        if (it == source.counters.end()) {
            if (kind != "any") return;
            it = source.counters.begin();
        }
        const int taken = std::min(count, it->second);
        count -= taken;
        if ((it->second -= taken) == 0) source.counters.erase(it);
    }
}

// The picks for a "discard N" or "exile N from your graveyard" cost: exactly `count` different
// cards from `zone_cards`. (The source is on the battlefield: abilities activated from hand can't
// have these costs.)
bool cards_fit(const std::vector<card_instance>& zone_cards, const std::vector<int>& picks, int count) {
    if (static_cast<int>(picks.size()) != count) return false;
    for (std::size_t i = 0; i < picks.size(); ++i) {
        if (std::find(picks.begin(), picks.begin() + i, picks[i]) != picks.begin() + i) return false;
        if (std::none_of(zone_cards.begin(), zone_cards.end(), [&](const card_instance& each) { return each.id == picks[i]; }))
            return false;
    }
    return true;
}
}

mana_cost reduced_ability_cost(const Battle& b, int player, const permanent* source, mana_cost cost) {
    // Lane T (Forensic Gadgeteer): "can't reduce the mana in that cost to less than one mana".
    const int reduction = std::min({ability_cost_reduction(b, player, source), cost.generic_cost,
                                    std::max(cost.mana_value() - 1, 0)});
    if (reduction > 0) cost.generic_cost -= reduction;
    // Lane X (Mutagen Man): a reduction without that limit, down to {0}.
    cost.generic_cost -= std::min(ability_cost_reduction(b, player, source, true), cost.generic_cost);
    return cost;
}

mana_cost activation_mana_cost(const Battle& b, int player, const activated_ability& ability,
                               const permanent* source, const card* definition, int x) {
    if (const Battle* before = locked_battle(b, player)) {
        Battle now = b;
        now.before_mana.reset();
        const auto after = activation_mana_cost(now, player, ability, source ? find_permanent(now, source->id) : nullptr, definition, x);
        const permanent* earlier = source ? find_permanent(*before, source->id) : nullptr;
        if (source && !earlier) return after;
        const auto then = activation_mana_cost(*before, player, ability, earlier, definition, x);
        return then.generic_cost < after.generic_cost ? then : after;
    }
    mana_cost cost = ability.mana;
    if (x >= 0 && x <= (1 << 16)) cost = cost.with_x(x);
    // Lane V (Anointed Peacekeeper): "cost {2} more to activate", before any reduction.
    if (const card* named = source ? &source->source.get() : definition)
        cost.generic_cost += ability_cost_increase(b, named->card_name);
    cost = reduced_ability_cost(b, player, source, cost);   // lane U: from hand or a graveyard too (Zirda)
    if (ability.cost_reduction_filter.empty()) return cost;
    int count = 0;
    for (const auto& object : b.players[player].battlefield)
        if (matches_filter(ability.cost_reduction_filter, permanent_filter_subject(b, object), player)) ++count;
    cost.generic_cost = std::max(0, cost.generic_cost - count);
    return cost;
}

std::vector<int> waterbend_candidates(const Battle& b, int player, int except) {
    std::vector<int> ids;
    for (const auto& each : b.players[player].battlefield)
        if (!each.tapped && each.id != except &&
            (current_has_type(b, each, card_type::artifact) || current_has_type(b, each, card_type::creature)))
            ids.push_back(each.id);
    return ids;
}

std::vector<int> tap_cost_candidates(const Battle& b, int player, const target_filter& filter) {
    std::vector<int> ids;
    for (const auto& each : b.players[player].battlefield)
        if (!each.tapped && matches_filter(filter, permanent_filter_subject(b, each), player)) ids.push_back(each.id);
    return ids;
}

std::vector<int> unblocked_attackers(const Battle& b, int player) {
    std::vector<int> ids;
    if (player != b.active_player || (b.step != turn_step::declare_blockers && b.step != turn_step::combat_damage &&
                                      b.step != turn_step::end_combat))
        return ids;
    for (const auto& each : b.players[player].battlefield)
        if (each.attacking && !each.blocked && current_has_type(b, each, card_type::creature)) ids.push_back(each.id);
    return ids;
}

static bool activate_in_place(Battle& b, int player, int source_id, int ability_index,
                              const std::vector<target>& targets, const activation_payment& payment) {
    if (player < 0 || player > 1 || priority_player(b) != player || ability_index <= 0) return false;
    const auto location = engine_detail::locate_card(b, source_id);
    if (!location) return false;
    permanent* source = nullptr;
    card definition;
    const int named_index = ability_index;   // what this permanent keeps count of
    bool lent = false;                       // MTGO cube: it has another card's ability
    if (location->area == zone::battlefield) {
        source = find_permanent(b, source_id);
        if (!source || source->controller != player) return false;
        definition = source->source;
        if (ability_index >= lent_ability_base) {
            const auto all = lent_abilities(b, *source);
            const auto found = std::find_if(all.begin(), all.end(), [&](const lent_ability& each) { return each.index == named_index; });
            if (found == all.end()) return false;
            definition = found->source;
            definition.card_name = source->source->card_name;
            ability_index = found->own_index;
            lent = true;
        }
    } else if (location->area == zone::hand && location->player == player) {
        definition = b.players[player].hand[location->index].source;
    } else if (location->area == zone::graveyard && location->player == player) {
        definition = b.players[player].graveyard[location->index].source;
    } else if (location->area == zone::exile && b.exile[location->index].identity.owner == player) {   // MTGO cube (Q)
        const auto gained = std::find_if(b.exile_abilities.begin(), b.exile_abilities.end(), [&](const auto& each) {
            return each.object_id == source_id && each.ability_index == ability_index;
        });
        if (gained == b.exile_abilities.end() || activation_forbidden(b, b.exile[location->index].source->card_name)) return false;
        definition = gained->source;
    } else {
        return false;
    }
    if (location->area != zone::exile && activation_forbidden(b, definition.card_name)) return false;   // lane V: Phyrexian Revoker
    const auto& definitions = definition.activated_abilities;
    const auto ability = std::find_if(definitions.begin(), definitions.end(), [ability_index](const auto& item) {
        return item.index == ability_index;
    });
    // Each ability works from one zone: the battlefield, or its owner's hand or graveyard.
    if (ability == definitions.end() || ability->from_hand != (location->area == zone::hand) ||
        ability->from_graveyard != (location->area == zone::graveyard) ||
        ability->from_exile != (location->area == zone::exile))
        return false;
    // Lane R: an ability gained from the permanent's own gain_ability instruction.
    if (lent ? false : source ? !has_ability_now(b, *source, ability->gained) : ability->gained > 0) return false;
    if (ability->tap_source && !can_tap_as_cost(b, *source)) return false;
    std::string counter_kind = ability->remove_counter_kind;
    if (const int which = payment.choice.counter_kind; which != 0) {
        if (counter_kind != "any" || !source || which < 0 || which > static_cast<int>(source->counters.size())) return false;
        counter_kind = std::next(source->counters.begin(), which - 1)->first;
    }
    if (ability->remove_counter_count > 0 &&
        (!source || removable_counters(*source, counter_kind) < ability->remove_counter_count))
        return false;
    if (ability->sorcery_speed && !engine_detail::sorcery_timing(b, player)) return false;
    // "Level N" (rule 716.2a): only while the Class is level N-1.
    if (ability->level_up > 0 && (!source || source->class_level != ability->level_up - 1)) return false;
    // Exhaust: once for as long as this permanent stays the same object.
    if (ability->exhaust && std::count(source->exhausted_abilities.begin(), source->exhausted_abilities.end(),
                                       named_index) > 0)
        return false;
    // Lane T: "Activate only once each turn".
    if (ability->once_each_turn && source) {
        const auto used = source->ability_turns.find(named_index);
        if (used != source->ability_turns.end() && used->second == b.turn_number) return false;
    }
    // "{X}, {T}: Untap X target lands": the ability has X targets.
    const bool cost_x = ability->mana.x_count > 0;
    if (cost_x && payment.choice.x < 0) return false;
    const bool x_targets = cost_x && std::any_of(definition.effects.begin(), definition.effects.end(),
        [ability_index](const effect& item) {
            return item.targets_x && item.event == effect_event::activated && item.ability_index == ability_index;
        });
    // Loyalty abilities (rule 606.3): once per turn per permanent, at sorcery speed unless a static
    // allows more; the cost can't remove more loyalty counters than it has (606.4).
    int loyalty_removed = 0;
    if (ability->loyalty) {
        if (!source || source->loyalty_turn == b.turn_number) return false;
        if (!engine_detail::sorcery_timing(b, player) && !loyalty_at_instant_speed(b, *source)) return false;
        if (ability->loyalty_x && payment.choice.x < 0) return false;
        loyalty_removed = ability->loyalty_x ? payment.choice.x : std::max(0, -*ability->loyalty);
        if (source->counter_count("loyalty") < loyalty_removed) return false;
    }
    // Crew N (rule 702.122): distinct untapped creatures you control, total power N or more.
    // Summoning sickness doesn't matter: they aren't paying a {T} cost of their own.
    if (ability->crew == 0 && !ability->tap_filter && !ability->waterbend && !payment.choice.tap_ids.empty()) return false;
    if (ability->tap_filter) {   // lane Y: exactly one, and not the source it taps for {T}
        const auto& ids = payment.choice.tap_ids;
        const auto candidates = tap_cost_candidates(b, player, *ability->tap_filter);
        if (ids.size() != 1 || (ability->tap_source && ids.front() == source_id) ||
            std::find(candidates.begin(), candidates.end(), ids.front()) == candidates.end())
            return false;
    }
    if (ability->crew > 0) {
        int power = 0;
        const auto& ids = payment.choice.tap_ids;
        for (std::size_t i = 0; i < ids.size(); ++i) {
            const permanent* crew = find_permanent(b, ids[i]);
            if (!crew || crew->controller != player || crew->tapped || !current_has_type(b, *crew, card_type::creature) ||
                std::find(ids.begin(), ids.begin() + i, ids[i]) != ids.begin() + i)
                return false;
            // Lane T: saddle taps other creatures, by their power (crew bonuses are for crewing).
            if (ids[i] == source_id) return false;   // "other untapped creatures" (rules 702.122a, 702.171a)
            power += ability->saddle ? std::max(current_power(b, *crew), 0) : crew_power(b, *crew);
        }
        if (power < ability->crew) return false;
        if (ability->saddle && !engine_detail::sorcery_timing(b, player)) return false;
    }
    if (!engine_detail::activation_condition_met(b, player, source, ability->condition)) return false;
    const auto& instructions = definition.effects;
    if (std::none_of(instructions.begin(), instructions.end(), [ability_index](const effect& item) {
        return item.event == effect_event::activated && item.ability_index == ability_index;
    })) return false;
    // A modal ability's modes are chosen as it is activated (rule 602.2b), before its targets.
    const auto modes = sorted_modes(mode_rule_of(definition, effect_event::activated, ability_index),
                                    payment.choice.modes);
    if (!modes) return false;
    auto captured = capture_targets(b, targets_needed(definition, effect_event::activated, ability_index, source_id,
                                                      *modes, x_targets ? static_cast<std::size_t>(payment.choice.x) : 0),
                                    targets, player);
    if (!captured && b.any_targets) captured.emplace();
    if (!captured) return false;
    std::optional<std::vector<int>> sacrifices;
    const auto moves_fit = [&] {
        sacrifices = engine_detail::check_sacrifices(b, player, source_id, ability->sacrifices, payment.choice.sacrifice_ids);
        return sacrifices && cards_fit(b.players[player].hand, payment.choice.pitch_ids, ability->exile_hand_cost) &&   // MTGO cube
               cards_fit(b.players[player].hand, payment.choice.discard_ids, ability->discard_cost) &&
               cards_fit(b.players[player].graveyard, payment.choice.exile_ids, ability->exile_graveyard_cost);
    };
    if (!moves_fit()) return false;

    // Lane Y: ninjutsu returns exactly one unblocked attacker.
    int ninja_planeswalker = 0;
    if (ability->ninjutsu) {
        const auto& returned = payment.choice.return_ids;
        const auto attackers = unblocked_attackers(b, player);
        if (returned.size() != 1 || std::find(attackers.begin(), attackers.end(), returned.front()) == attackers.end())
            return false;
        ninja_planeswalker = find_permanent(b, returned.front())->attacking_planeswalker;
    } else if (ability->return_filter) {   // MTGO cube (Quirion Ranger): exactly one permanent you control
        const auto& returned = payment.choice.return_ids;
        const permanent* object = returned.size() == 1 ? find_permanent(b, returned.front()) : nullptr;
        if (!object || object->controller != player ||
            !matches_filter(*ability->return_filter, permanent_filter_subject(b, *object), player))
            return false;
    } else if (!payment.choice.return_ids.empty()) {
        return false;
    }

    auto& state = b.players[player];
    // -X is paid in loyalty, not mana: the mana side sees no X.
    cost_choice mana_choice = payment.choice;
    if (ability->loyalty_x) mana_choice.x = 0;
    if (ability->life > state.life) return false;   // rule 119.4
    mana_cost total = activation_mana_cost(b, player, *ability, source, &definition,
                                           ability->mana.x_count > 0 ? mana_choice.x : -1);
    if (total.x_count < ability->mana.x_count) mana_choice.x = 0;
    if (ability->waterbend) {   // lane Y: each untapped artifact or creature tapped pays for {1}
        const auto& ids = payment.choice.tap_ids;
        const auto candidates = waterbend_candidates(b, player, ability->tap_source ? source_id : 0);
        // "Waterbend {3}": at most three, even if something makes the ability cost more.
        if (static_cast<int>(ids.size()) > std::min(ability->mana.generic_cost, total.generic_cost)) return false;
        for (std::size_t i = 0; i < ids.size(); ++i)
            if (std::find(candidates.begin(), candidates.end(), ids[i]) == candidates.end() ||
                std::find(ids.begin(), ids.begin() + i, ids[i]) != ids.begin() + i)
                return false;
        total.generic_cost -= static_cast<int>(ids.size());
    }
    if (source && any_color_activates(b, *source)) engine_detail::loosen_mana(total, mana_choice, false);   // MTGO cube
    std::optional<engine_detail::cost_payment> cost;
    const auto can_pay = [&] {
        if (ability->life > state.life) return false;
        cost = engine_detail::plan_cost_payment(state, state.life - ability->life, total, mana_choice, payment.mana);
        return cost.has_value();
    };
    const auto& making = payment.choice.mana;
    if (making.empty() && !b.pause_to_pay && !can_pay()) return false;

    stack_entry entry{stack_entry_kind::activated_ability, player, definition,
                      effect_event::activated, std::move(*captured), ability_index};
    entry.source_object_id = source ? source_id : 0;
    entry.modes = *modes;
    for (int id : *sacrifices)   // lane T (boast): "the sacrificed permanent's mana value"
        if (const permanent* gone = find_permanent(b, id)) entry.cost_sacrificed_mana_value += gone->source->mana_value();
    if (ability->loyalty_x || cost_x) entry.x = payment.choice.x;
    if (!ability->x_from_counters.empty() && source) entry.x = source->counter_count(ability->x_from_counters);
    if (ability->stays_in_graveyard || ability->from_exile) entry.hand_card_id = source_id;
    if (ability->from_hand && ability->stays_in_graveyard) state.hand_seen_by_opponent.push_back(source_id);   // revealed
    if (ability->ninjutsu) {
        entry.hand_card_id = source_id;
        entry.ninja_planeswalker = ninja_planeswalker;
        state.hand_seen_by_opponent.push_back(source_id);   // revealed
    }
    const auto note_mana = [&](stack_entry& noted) {   // MTGO cube: "note the type of mana spent to pay this activation cost"
        const auto held = [](mana_pool all, const auto& restricted) {
            std::array<int, 6> amounts{all.white, all.blue, all.black, all.red, all.green, all.colorless};
            for (const auto& each : restricted) {
                const int more[] = {each.mana.white, each.mana.blue, each.mana.black, each.mana.red, each.mana.green,
                                    each.mana.colorless};
                for (std::size_t i = 0; i < 6; ++i) amounts[i] += more[i];
            }
            return amounts;
        };
        const auto before = held(state.mana, state.restricted_mana), after = held(cost->mana, cost->restricted);
        for (int i = 5; i >= 0; --i)
            if (before[static_cast<std::size_t>(i)] > after[static_cast<std::size_t>(i)]) noted.spent_type = i + 1;
    };
    if (making.empty() && !b.pause_to_pay) note_mana(entry);
    engine_detail::push_stack(b, std::move(entry));
    if (!making.empty() || b.pause_to_pay) {
        // Mana made now, with the ability on the stack (rule 602.2b). It may have used up the source, or what another
        // cost needs.
        if (!engine_detail::make_mana_while_paying(b, player, making)) return false;
        const bool was_permanent = source != nullptr;
        if (was_permanent) source = find_permanent(b, source_id);
        const auto now = engine_detail::locate_card(b, source_id);
        if (was_permanent && !source &&
            (ability->tap_source || ability->sacrifice_source || ability->return_source_to_hand || ability->exile_source ||
             ability->remove_counter_count > 0 || ability->loyalty))
            return false;
        if (!was_permanent && (!now || now->area != location->area)) return false;
        if (ability->tap_source && !can_tap_as_cost(b, *source)) return false;
        if ((ability->remove_counter_count > 0 && removable_counters(*source, counter_kind) < ability->remove_counter_count) ||
            (ability->loyalty && source->counter_count("loyalty") < loyalty_removed) || !moves_fit() ||
            std::any_of(payment.choice.tap_ids.begin(), payment.choice.tap_ids.end(), [&](int id) {
                const permanent* tapped = find_permanent(b, id);
                return !tapped || tapped->tapped;
            }) ||
            std::any_of(payment.choice.return_ids.begin(), payment.choice.return_ids.end(),
                        [&](int id) { return !find_permanent(b, id); }))
            return false;
        if (b.pause_to_pay) {
            b.pause_to_pay = false;
            b.paying_player = player;
            throw payment_due{b, total, mana_choice, std::nullopt, ability->life};
        }
        if (!can_pay()) return false;
        note_mana(b.priority.stack.back());
    }
    state.mana = cost->mana;
    spend_combat_mana(state);
    state.restricted_mana = cost->restricted;
    if (ability->exhaust && source) source->exhausted_abilities.push_back(named_index);
    if (ability->once_each_turn && source) source->ability_turns[named_index] = b.turn_number;
    if (ability->life + cost->life > 0) lose_life(state, ability->life + cost->life);
    if (ability->tap_source) engine_detail::tap_permanent(b, source_id);
    for (const int id : payment.choice.tap_ids) engine_detail::tap_permanent(b, id);
    if (ability->remove_counter_count > 0) remove_cost_counters(*source, counter_kind, ability->remove_counter_count);
    if (ability->loyalty) {
        source->loyalty_turn = b.turn_number;
        if (*ability->loyalty > 0) source->counters["loyalty"] += *ability->loyalty;
        else if (loyalty_removed > 0) remove_cost_counters(*source, "loyalty", loyalty_removed);
    }
    // The costs that move objects are paid together.
    std::vector<zone_move> moves;
    for (int id : *sacrifices) moves.push_back({id, engine_detail::sacrifice_destination()});
    if (ability->sacrifice_source) moves.push_back({source_id, engine_detail::sacrifice_destination()});
    if (ability->return_source_to_hand) moves.push_back({source_id, {zone::hand}});
    if (ability->exile_source) moves.push_back({source_id, {zone::exile}});
    for (int id : payment.choice.return_ids) moves.push_back({id, {zone::hand}});   // lane Y: ninjutsu
    if (ability->from_hand && !ability->ninjutsu && !ability->stays_in_graveyard) moves.push_back({source_id, {zone::graveyard}, true});   // discarding is the cost
    if (ability->from_graveyard && !ability->stays_in_graveyard) moves.push_back({source_id, {zone::exile}});   // "Exile this card from your graveyard"
    for (int id : payment.choice.discard_ids) moves.push_back({id, {zone::graveyard}, true});
    for (int id : payment.choice.exile_ids) moves.push_back({id, {zone::exile}});
    for (int id : payment.choice.pitch_ids) moves.push_back({id, {zone::exile}});   // MTGO cube
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    engine_detail::grant_priority(b, player);
    return true;
}

bool activate_ability(Battle& b, int player, int source_id, int ability_index,
                      const std::vector<target>& targets, const activation_payment& payment) {
    if (payment.choice.mana.empty() || b.pause_to_pay) return activate_in_place(b, player, source_id, ability_index, targets, payment);
    Battle trial = b;   // whether it can be paid is known only once the mana is made
    if (!activate_in_place(trial, player, source_id, ability_index, targets, payment)) return false;
    b = std::move(trial);
    return true;
}
