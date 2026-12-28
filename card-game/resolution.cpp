#include "static_abilities.h"
#include "battle.h"
#include "effects.h"
#include "zones.h"
#include "casting_permissions.h"
#include "hand_choice.h"
#include "permanent_choice.h"
#include "continuous_effects.h"
#include "damage.h"
#include "rng.h"
#include "spell_copies.h"
#include "triggers.h"
#include "monarch.h"
#include "auras.h"
#include "sagas.h"

#include <algorithm>
#include <limits>
#include <map>
#include <utility>

namespace {
int source_counters(const Battle& b, int source_object_id, const std::string& kind);

bool condition_holds(const Battle& b, const stack_entry& entry, const resolution_progress& progress,
                     const effect& instruction) {
    const effect_condition condition = instruction.condition;
    const bool threshold = b.players[entry.controller].graveyard.size() >= 7;
    switch (condition) {
        case effect_condition::none: return true;
        case effect_condition::threshold: return threshold;
        case effect_condition::no_threshold: return !threshold;
        case effect_condition::if_you_did: return true;   // resolution tracks it
        case effect_condition::kicked: return entry.kicked;
        case effect_condition::not_kicked: return !entry.kicked;
        case effect_condition::target_matches: return true;   // resolution checks the target
        case effect_condition::delirium: return has_delirium(b, entry.controller);
        case effect_condition::no_delirium: return !has_delirium(b, entry.controller);
        case effect_condition::alternative_paid: return entry.alternative;
        case effect_condition::city_blessing: return has_city_blessing(b, entry.controller);   // lane Y
        case effect_condition::opponent_lost_life: return b.players[1 - entry.controller].lost_life_this_turn;   // lane Y
        case effect_condition::source_counters_at_least:   // lane Y (Malcolm)
            return source_counters(b, entry.source_object_id, instruction.counter_kind) >= instruction.condition_count;
        case effect_condition::no_source_counters: return true;   // resolution checks the source
        case effect_condition::controls_at_least: return true;    // resolution counts with the filter
        case effect_condition::graveyard_at_least: return true;   // resolution counts with condition_count
        case effect_condition::target_card_matches: return true;  // resolution checks the snapshot
        case effect_condition::revolt: return b.players[entry.controller].permanent_left_turn == b.turn_number;
        case effect_condition::library_empty: return b.players[entry.controller].library.empty();
        case effect_condition::library_at_most:   // lane V: any player's library
            return std::any_of(std::begin(b.players), std::end(b.players), [&](const Player& player) {
                return static_cast<int>(player.library.size()) <= instruction.condition_count;
            });
        case effect_condition::another_target: return true;   // lane T: resolution checks the target
        case effect_condition::target_was_yours: return progress.target_controller == entry.controller;
        case effect_condition::life_at_most: return b.players[entry.controller].life <= instruction.condition_count;
        case effect_condition::discarded_nonland: return progress.discarded_nonland > 0;
        case effect_condition::exiled_creature: return progress.exiled_creatures > 0;
        case effect_condition::cast_from_exile: return entry.cast_from_exile;
        case effect_condition::not_cast_from_exile: return !entry.cast_from_exile;
        case effect_condition::cards_drawn_at_least:
            return b.players[entry.controller].cards_drawn_this_turn >= instruction.condition_count;
        case effect_condition::source_saddled:       // lane T
        case effect_condition::source_not_saddled: {
            const permanent* source = find_permanent(b, entry.source_object_id);
            const bool saddled = source ? source->saddled_turn == b.turn_number && b.turn_number > 0
                                        : b.last_known_saddled.count(entry.source_object_id) != 0;
            return saddled == (instruction.condition == effect_condition::source_saddled);
        }
        case effect_condition::looked_at_library:   // lane Q (Thassa's Oracle)
            return progress.looked_amount >= static_cast<int>(b.players[entry.controller].library.size());
        case effect_condition::nth_resolution: return progress.resolution_number == instruction.condition_count;
        case effect_condition::not_nth_resolution: return progress.resolution_number != instruction.condition_count;
        case effect_condition::target_mv_at_most_colors_spent: return true;   // resolution checks the target
        case effect_condition::source_matches: return true;       // resolution checks the source
        case effect_condition::if_you_didnt: return true;         // resolution tracks it
        case effect_condition::lost_flip: return progress.flip_won && !*progress.flip_won;
        case effect_condition::won_flip: return progress.flip_won && *progress.flip_won;
        case effect_condition::no_target_chosen:
            return std::all_of(entry.targets.begin(), entry.targets.end(),
                               [](const stack_target& each) { return engine_detail::no_target(each); });
        case effect_condition::monarch: return b.monarch == entry.controller;
        case effect_condition::it_returned_to_you: {
            // The card return_it returned is on the battlefield under this player's control.
            const auto& field = b.players[entry.controller].battlefield;
            return progress.returned_card > 0 &&
                   std::any_of(field.begin(), field.end(), [&](const permanent& each) {
                       return each.identity.id == progress.returned_card;
                   });
        }
        case effect_condition::not_escaped: return true;          // resolution checks the source
        case effect_condition::sacrificed_matches: {
            if (!entry.sacrificed) return false;
            const auto& gone = *entry.sacrificed;
            filter_subject subject;
            subject.types = gone.types;
            subject.colors = gone.colors;
            subject.mana_value = gone.mana_value;
            subject.power = gone.power;
            subject.toughness = gone.toughness;
            subject.controller = gone.controller;
            subject.subtypes = gone.subtypes;
            subject.keywords = gone.keywords;
            return matches_filter(instruction.condition_filter, subject, entry.controller);
        }
    }
    return false;
}

// Whether this trigger's intervening if counts permanents other than the one its event was about (Roiling Canopy).
bool if_controls_another(const stack_entry& entry) {
    return entry.event == effect_event::triggered &&
           std::any_of(entry.source->triggers.begin(), entry.source->triggers.end(), [&](const triggered_ability& each) {
               return each.ability_index == entry.ability_index && each.if_controls_filter.another;
           });
}

// A permanent about to be sacrificed, as it last existed on the battlefield (rule 608.2h).
sacrificed_snapshot snapshot_of(const Battle& b, const permanent& object) {
    const filter_subject now = permanent_filter_subject(b, object);
    sacrificed_snapshot snapshot;
    snapshot.types = now.types;
    snapshot.colors = now.colors;
    snapshot.mana_value = now.mana_value;
    snapshot.power = now.power.value_or(0);
    snapshot.toughness = now.toughness.value_or(0);
    snapshot.controller = object.controller;
    snapshot.subtypes = now.subtypes.value_or(std::vector<std::string>{});
    snapshot.keywords = now.keywords.value_or(std::vector<keyword>{});
    return snapshot;
}

// "If it's blue": whether the chosen target, as it is now, matches the instruction's condition_filter.
bool target_still_matches(const Battle& b, const effect& instruction, const target& chosen, int controller) {
    if (chosen.stack_id > 0) {
        const auto* spell = engine_detail::find_stack_entry(b, chosen.stack_id);
        return spell && matches_filter(instruction.condition_filter,
                                       card_filter_subject(b, spell->source, spell->controller, spell->x), controller);
    }
    if (chosen.player_index >= 0 && chosen.permanent_index >= 0) {
        const auto& object = b.players[chosen.player_index].battlefield[chosen.permanent_index];
        return matches_filter(instruction.condition_filter, permanent_filter_subject(b, object), controller);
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
        case target_kind::event_player:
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
    return instruction.then_gains || instruction.then_delayed || instruction.link != exile_link::none ||
           !instruction.then_subtypes.empty() || instruction.then_stats || instruction.then_not_creature ||
           instruction.then_play != impulse_play::none;
}

// "Each of them is a 1/1 Spirit", "It's an enchantment. (It's not a creature.)": the permanent enters
// that way (rule 611.2e; zone_destination::as_enters), so these two actions don't apply them afterwards.
bool changes_as_enters(const effect& instruction) {
    return instruction.action == effect_action::linked_to_battlefield ||
           instruction.action == effect_action::return_it_from_graveyard;
}

std::vector<continuous_change> entering_changes(const effect& instruction) {
    std::vector<continuous_change> changes;
    if (!instruction.then_subtypes.empty()) {
        changes.emplace_back();
        changes.back().operation = continuous_operation::add_subtype;
        changes.back().subtypes = instruction.then_subtypes;
    }
    if (instruction.then_stats) {
        changes.emplace_back();
        changes.back().operation = continuous_operation::set_stats;
        changes.back().stats = *instruction.then_stats;
    }
    if (instruction.then_not_creature) {   // "It's an enchantment": nothing else, whatever card it is
        changes.emplace_back();
        changes.back().operation = continuous_operation::set_type;
        changes.back().type = card_type::enchantment;
        changes.emplace_back();
        changes.back().operation = continuous_operation::set_subtypes;
    }
    return changes;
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
    const effect& instruction = entry.source->effects[progress.order[progress.follow_up_effect]];
    const bool exiled = instruction.action == effect_action::exile || instruction.action == effect_action::exile_chosen ||
                        instruction.action == effect_action::exile_hand ||
                        instruction.action == effect_action::exile_graveyard_card ||
                        instruction.action == effect_action::exile_it_from_graveyard ||   // lane W
                        instruction.action == effect_action::exile_library_top ||
                        instruction.action == effect_action::exile_library ||
                        instruction.action == effect_action::exile_graveyard_random ||
                        (instruction.action == effect_action::search_library && instruction.search() &&
                         instruction.search()->destination == search_destination::exile);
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
        if (instruction.then_play != impulse_play::none) {   // "You may play that card this turn"
            play_permission_terms terms;
            terms.lands = instruction.then_play == impulse_play::play;
            terms.cost_increase = instruction.then_play_cost_increase;
            terms.alternatives = !instruction.then_play_free;
            if (instruction.then_play_until == impulse_duration::end_of_your_next_turn)
                terms.until_end_of_turn_of = entry.controller;
            if (instruction.then_play_until == impulse_duration::your_next_end_step)   // lane T
                terms.until_end_step_of = entry.controller;
            const auto location = engine_detail::locate_card(b, object_id);
            const int player = instruction.then_play_by_owner && location
                ? engine_detail::identity_at(b, *location).owner : entry.controller;
            grant_temporary_cast_permission(b, player, object_id,
                                            instruction.then_play_free ? std::optional<mana_cost>{mana_cost{}}
                                                                       : std::nullopt,
                                            false, instruction.then_play_until == impulse_duration::while_exiled,
                                            terms);
        }
        // A token copy's exception is part of its copiable values (rule 707.9b), not an effect.
        if (instruction.then_gains && instruction.action != effect_action::create_token_copy) {
            continuous_effect gains;
            gains.target_id = object_id;
            gains.change.operation = continuous_operation::grant_keyword;
            gains.change.ability = *instruction.then_gains;
            gains.expires_at_cleanup = instruction.then_gains_until_end_of_turn;
            add_continuous_effect(b, gains);
        }
        const bool entered_so = changes_as_enters(instruction);
        if (!entered_so && !instruction.then_subtypes.empty()) {   // "It's a Phyrexian in addition to its other types"
            continuous_effect named;
            named.target_id = object_id;
            named.change.operation = continuous_operation::add_subtype;
            named.change.subtypes = instruction.then_subtypes;
            named.expires_at_cleanup = false;
            add_continuous_effect(b, named);
        }
        if (!entered_so && instruction.then_stats) {   // lane W: "Each of them is a 1/1 ..." (layer 7b)
            continuous_effect sized;
            sized.target_id = object_id;
            sized.change.operation = continuous_operation::set_stats;
            sized.change.stats = *instruction.then_stats;
            sized.expires_at_cleanup = false;
            add_continuous_effect(b, sized);
        }
        if (instruction.then_delayed)
            b.delayed_triggers.push_back({entry.source, entry.controller,
                                          instruction.delayed_index > 0 ? instruction.delayed_index : entry.ability_index,
                                          entry.source_object_id, object_id});
        if (instruction.link != exile_link::none)
            b.linked_exiles.push_back({entry.source_object_id, card,
                                       instruction.action == effect_action::exile_chosen ||
                                               instruction.action == effect_action::exile_hand
                                           ? zone::hand
                                           : zone::battlefield,
                                       instruction.link == exile_link::until_source_leaves,
                                       instruction.link == exile_link::until_opponent_monarch ? entry.controller
                                                                                              : -1});
    }
}

// The source's power, or its last known power once it has left the battlefield (rule 608.2h).
int source_power(const Battle& b, int source_object_id) {
    if (const permanent* object = find_permanent(b, source_object_id)) return std::max(current_power(b, *object), 0);
    const auto known = b.last_known_power.find(source_object_id);
    return known == b.last_known_power.end() ? 0 : std::max(known->second, 0);
}

// Who controls the source, or did as it last existed on the battlefield (rules 701.50, 701.63).
int source_controller(const Battle& b, const stack_entry& entry) {
    if (const permanent* object = find_permanent(b, entry.source_object_id)) return object->controller;
    const auto known = b.last_known_copiable.find(entry.source_object_id);
    return known == b.last_known_copiable.end() ? entry.controller : known->second.controller;
}

// "It connives", said of the source: the draw is marked, the discard and the counter belong to the same ability.
// (A target that connives is a creature the ability's controller controls.)
bool source_connives(const stack_entry& entry, const effect& instruction) {
    const auto& all = entry.source->effects;
    const auto same_ability = [&](const effect& each) {
        return each.event == entry.event && each.ability_index == entry.ability_index;
    };
    return instruction.target == target_kind::you &&
           (instruction.action == effect_action::draw || instruction.action == effect_action::discard) &&
           std::any_of(all.begin(), all.end(), [&](const effect& each) {
               return each.amount_is_discarded_nonland && each.target == target_kind::self && same_ability(each);
           }) &&
           std::any_of(all.begin(), all.end(), [&](const effect& each) {
               return each.connive && each.target == target_kind::you && same_ability(each);
           });
}

// How many `kind` counters the source has, or had as it last existed on the battlefield.
int source_counters(const Battle& b, int source_object_id, const std::string& kind) {
    if (const permanent* object = find_permanent(b, source_object_id)) return object->counter_count(kind);
    const auto known = b.last_known_counters.find(source_object_id);
    if (known == b.last_known_counters.end()) return 0;
    const auto found = known->second.find(kind);
    return found == known->second.end() ? 0 : found->second;
}

// How many permanents `player` controls that match `filter`.
int count_controlled(const Battle& b, int player, const target_filter& filter, int source_id) {
    int count = 0;
    for (const auto& object : b.players[player].battlefield)
        if ((!filter.another || object.id != source_id) &&
            (filter.empty() || matches_filter(filter, permanent_filter_subject(b, object), player))) ++count;
    return count;
}

// The mana value of a targeted card or permanent, or -1 for a player or a target that is gone.
int target_mana_value(const Battle& b, const stack_target& stored) {
    // On the stack X is the number chosen for it (rule 202.3e); a copy is there without a card.
    for (const auto& entry : b.priority.stack)
        if (stored.stack_id > 0 && entry.id == stored.stack_id)
            return entry.kind == stack_entry_kind::spell
                       ? card_filter_subject(entry.source, entry.controller, entry.x).mana_value : 0;
    for (int id : {stored.permanent_id, stored.graveyard_id, stored.exile_id})
        if (const auto location = engine_detail::locate_card(b, id))
            return engine_detail::definition_at(b, *location).mana_value();
    return -1;
}

// The power of a targeted permanent, or -1 for anything else.
int target_power(const Battle& b, const stack_target& stored) {
    const permanent* object = stored.permanent_id > 0 ? find_permanent(b, stored.permanent_id) : nullptr;
    return object ? current_power(b, *object) : -1;
}

// Lane Q, amass: "an Army creature you control".
target_filter army_filter() {
    target_alternative army;
    army.types = {card_type::creature};
    army.subtypes = {"Army"};
    target_filter filter;
    filter.alternatives.push_back(army);
    return filter;
}

// Lane Q (Thassa's Oracle): devotion to a color (rule 700.5): its mana symbols, hybrid and
// Phyrexian ones included, among the mana costs of permanents the player controls.
int devotion(const Battle& b, int player, color_mask color) {
    static const std::pair<card_color, mana_color> colors[] = {
        {card_color::white, mana_color::white}, {card_color::blue, mana_color::blue},
        {card_color::black, mana_color::black}, {card_color::red, mana_color::red},
        {card_color::green, mana_color::green}};
    int total = 0;
    for (const auto& object : b.players[player].battlefield) {
        const mana_cost& cost = object.source->cost;
        const int plain[] = {cost.w_cost, cost.u_cost, cost.b_cost, cost.r_cost, cost.g_cost};
        for (std::size_t i = 0; i < 5; ++i) {
            if (!(color & color_bit(colors[i].first))) continue;
            total += plain[i] + cost.phyrexian[i];
            for (const auto& symbol : cost.hybrid)
                if (symbol.first == colors[i].second || symbol.second == colors[i].second) ++total;
        }
    }
    return total;
}

// Lane Q (Flash): the permanent the last put_from_hand of one card put onto the battlefield, if
// it is still there.
const permanent* put_permanent(const Battle& b, const resolution_progress& progress) {
    if (progress.put_card == 0) return nullptr;
    for (const auto& player : b.players)
        for (const auto& each : player.battlefield)
            if (each.identity.id == progress.put_card) return &each;
    return nullptr;
}

// Lane Q (Balance): the player's cards in hand (a discard) or matching permanents (a sacrifice),
// minus the fewest any player has.
int over_fewest(const Battle& b, const effect& instruction, int player) {
    const auto amount = [&](int who) {
        if (instruction.action == effect_action::discard) return static_cast<int>(b.players[who].hand.size());
        int found = 0;
        for (const auto& object : b.players[who].battlefield)
            if (object.controller == who &&
                matches_filter(instruction.card_choice(), permanent_filter_subject(b, object), who))
                ++found;
        return found;
    };
    const int fewest = std::min(amount(0), amount(1));
    return amount(player) - fewest;
}

// MTGO cube: an amount found as the instruction is carried out.
int special_value(const Battle& b, const stack_entry& entry, const resolution_progress& progress, const effect& instruction) {
    switch (instruction.special) {
        case special_amount::none: return instruction.amount;
        case special_amount::hand_size: return static_cast<int>(b.players[entry.controller].hand.size());
        case special_amount::half_x: return std::max(entry.x, 0) / 2;
        case special_amount::mana_spent: return entry.mana_spent;
        case special_amount::returned: return progress.returned_to_hand;
        case special_amount::graveyard_creatures: {
            const auto& cards = b.players[entry.controller].graveyard;
            return static_cast<int>(std::count_if(cards.begin(), cards.end(), [](const card_instance& each) {
                return each.source->has_type(card_type::creature) && !each.source->token;
            }));
        }
        case special_amount::exiled_creatures: return progress.exiled_creatures;
    }
    return instruction.amount;
}

// Carries on with the current per-player instruction. True if resolution has to wait.
bool continue_per_player(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    const effect& instruction = entry.source->effects[progress.order[progress.next_effect - 1]];
    const int count_for_all = instruction.special != special_amount::none ? special_value(b, entry, progress, instruction)
                    : instruction.amount_is_x ? entry.x
                    : instruction.amount_is_colors_spent ? entry.colors_spent   // converge
                    : instruction.amount_is_event_amount ? entry.event_amount   // "draw X cards" (lane P)
                    : instruction.amount_is_source_counters
                        ? source_counters(b, entry.source_object_id, instruction.counter_kind)
                    // Lane Q: "connives X, where X is the number of attacking creatures".
                    : instruction.amount_is_count
                        ? count_controlled(b, entry.controller, instruction.count_filter, entry.source_object_id)
                        : instruction.amount;
    // "Half the number of cards in your library, rounded up", counted as the draws begin.
    const int half_library = static_cast<int>((b.players[entry.controller].library.size() + 1) / 2);
    while (!progress.players_left.empty()) {
        const int player = progress.players_left.front();
        progress.players_left.erase(progress.players_left.begin());
        // Lane Y (Tamiyo): an opponent's spell or ability can't make this player discard or sacrifice.
        if ((instruction.action == effect_action::discard || instruction.action == effect_action::discard_chosen ||
             instruction.action == effect_action::sacrifice || instruction.action == effect_action::sacrifice_unchosen) &&
            cant_be_forced(b, player, entry.controller)) {
            if (instruction.action == effect_action::discard_chosen)
                engine_detail::reveal_hand(b, entry.controller, player);
            continue;
        }
        const auto& filter = instruction.card_choice();
        // Lane Q (Balance): how many more than the player with the fewest. Earlier players' picks are
        // only held until every player has chosen, so the numbers don't change between them.
        const int count = instruction.amount_is_over_fewest ? over_fewest(b, instruction, player) : count_for_all;
        switch (instruction.action) {
            case effect_action::let_controller_draw:   // lane Y
            case effect_action::draw:
                engine_detail::draw_cards(b, player,
                                          (instruction.amount_is_half_library ? half_library
                                           : instruction.amount_is_discarded  ? progress.discarded
                                                                              : count) +
                                              // Lane W: "instead you draw a card, then that creature connives"
                                              (instruction.connive ? connive_extra_draws(b, player) : 0));
                break;
            case effect_action::put_from_hand:
                if (engine_detail::start_hand_put(b, player, count, filter)) return true;
                break;
            case effect_action::sacrifice:
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::sacrifice, count,
                                                          filter, filter.another ? entry.source_object_id : 0))
                    return true;
                break;
            case effect_action::untap_chosen:
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::untap, count, filter))
                    return true;
                break;
            case effect_action::tap_chosen_for_damage:
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::tap,
                                                          std::numeric_limits<int>::max(), filter))
                    return true;
                break;
            case effect_action::sacrifice_unchosen:
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::keep, 0, filter))
                    return true;
                break;
            case effect_action::destroy_chosen_random:   // lane X: you choose one of that opponent's permanents
                if (engine_detail::start_permanent_choice(b, entry.controller,
                                                          permanent_choice_purpose::opponent_permanent, 1, filter,
                                                          0, -1, player))
                    return true;
                break;
            case effect_action::vote_exile:   // lane O: one vote each, for a permanent you don't control
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::vote, 1, filter, 0,
                                                          entry.controller))
                    return true;
                break;
            case effect_action::hand_to_library_top:
                if (engine_detail::start_hand_to_library(b, player, count)) return true;
                break;
            case effect_action::proliferate:   // lane V: any number of permanents with counters
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::proliferate,
                                                          std::numeric_limits<int>::max(), {}))
                    return true;
                break;
            case effect_action::amass:   // lane Q: one Army to put the counters on
                if (engine_detail::start_permanent_choice(b, player, permanent_choice_purpose::counters, 1,
                                                          army_filter()))
                    return true;
                break;
            default: {
                const int chooser = instruction.action == effect_action::discard ? player : entry.controller;
                // "You may choose" (and imprint's "you may exile a card from your hand") is an up-to
                // choice, not a yes or no first.
                const bool up_to = instruction.optional &&
                    (instruction.action == effect_action::discard_chosen ||
                     (instruction.action == effect_action::exile_chosen && instruction.target == target_kind::you));
                // "Target player reveals their hand", even if it is their own; not "you may discard".
                if (instruction.action == effect_action::discard_chosen && instruction.target != target_kind::you)
                    engine_detail::reveal_hand(b, 1 - player, player);
                if (engine_detail::start_hand_discard(b, chooser, player, count, filter, up_to)) return true;
            }
        }
        if (b.step == turn_step::game_over || engine_detail::pending_game_event(b)) return true;
    }
    // "You may sacrifice / discard ... If you do": only if something was (rule 608.2c). Lane P: a
    // sacrifice that isn't optional too ("Sacrifice a creature. When you do, ...").
    if ((instruction.optional && instruction.action == effect_action::discard) ||
        instruction.action == effect_action::sacrifice)
        progress.did_optional = !progress.held_objects.empty();
    if (instruction.action == effect_action::sacrifice) {
        progress.sacrificed.reset();
        if (progress.held_objects.size() == 1)
            if (const permanent* gone = find_permanent(b, progress.held_objects.front()))
                progress.sacrificed = snapshot_of(b, *gone);
    }
    if (!progress.held_objects.empty()) {
        // Every player's picks happen at the same time.
        const auto held = std::exchange(progress.held_objects, {});
        // "You may choose ... If you do": only if a card was chosen.
        if (instruction.action == effect_action::discard_chosen && instruction.optional) progress.did_optional = true;
        if (has_follow_ups(instruction)) {
            std::vector<int> cards;
            for (int id : held) cards.push_back(identity_of(b, id));
            track(progress, progress.next_effect - 1, cards);
        }
        std::vector<zone_move> moves;
        switch (instruction.action) {
            case effect_action::put_from_hand:
                for (int id : held) moves.push_back({id, {zone::battlefield}});
                if (held.size() == 1) progress.put_card = identity_of(b, held.front());   // lane Q (Flash)
                break;
            case effect_action::sacrifice:
            case effect_action::sacrifice_unchosen:
                for (int id : held) moves.push_back({id, engine_detail::sacrifice_destination()});
                break;
            case effect_action::exile_chosen:
                for (int id : held) moves.push_back({id, {zone::exile}});
                break;
            case effect_action::vote_exile: {
                // "Exile each permanent with the most votes or tied for most votes", together.
                std::map<int, int> votes;
                for (int id : held) ++votes[id];
                int most = 0;
                for (const auto& [id, count] : votes) most = std::max(most, count);
                for (const auto& [id, count] : votes)
                    if (count == most && find_permanent(b, id)) moves.push_back({id, {zone::exile}});
                break;
            }
            case effect_action::untap_chosen:
                for (int id : held)
                    if (auto* object = find_permanent(b, id)) engine_detail::untap_permanent(*object);
                break;
            case effect_action::tap_chosen_for_damage: {
                // The event's amount is the planeswalker it attacks (0: the player).
                const int x = static_cast<int>(held.size()), planeswalker = entry.event_amount;
                for (int id : held) engine_detail::tap_permanent(b, id);
                if (find_permanent(b, entry.source_object_id)) {
                    continuous_effect stronger;
                    stronger.target_id = entry.source_object_id;
                    stronger.change.operation = continuous_operation::adjust_stats;
                    stronger.change.stats = {x, 0};
                    add_continuous_effect(b, stronger);
                }
                const permanent* attacked = planeswalker > 0 ? find_permanent(b, planeswalker) : nullptr;
                if (planeswalker == 0 || (attacked && current_has_type(b, *attacked, card_type::planeswalker)))
                    engine_detail::deal_damage(b, {{{attacked ? attacked->controller : 1 - entry.controller, planeswalker}, x,
                                                    entry.source_object_id, entry.source->card_name,
                                                    last_had_keyword(b, entry.source_object_id, keyword::deathtouch)}});
                break;
            }
            case effect_action::destroy_chosen_random: {
                // Lane X: "Destroy one of them chosen at random" (indestructible stays, rule 702.12b).
                const int id = held[engine_rng::below(b.rng, static_cast<std::uint32_t>(held.size()))];
                if (const permanent* object = find_permanent(b, id);
                    object && !current_has_keyword(b, *object, keyword::indestructible))
                    engine_detail::move_battlefield_to_graveyard(b, {id});
                break;
            }
            case effect_action::proliferate:   // lane V: one more of each kind already there
                for (int id : held)
                    if (permanent* object = find_permanent(b, id))
                        for (auto& [kind, number] : object->counters)
                            if (number > 0) {
                                const int before = number;
                                ++number;
                                if (kind == "lore") engine_detail::raise_lore_counters(b, id, before);
                            }
                break;
            case effect_action::amass:
                // Lane Q: the counters. (An Army that isn't already of the amassed type would become
                // one too, rule 701.47a; the only Armies in the cube are the Orc Army tokens.)
                for (int id : held)
                    if (permanent* army = find_permanent(b, id)) army->counters["+1/+1"] += instruction.amount;
                break;
            case effect_action::hand_to_library_top:
                // Held top card first; each goes on top in turn, so the first ends on top.
                for (auto it = held.rbegin(); it != held.rend(); ++it) moves.push_back({*it, {zone::library}});
                break;
            default:
                for (int id : held)   // "for each nonland card discarded this way"
                    if (const auto location = engine_detail::locate_card(b, id);
                        location && !engine_detail::definition_at(b, *location).has_type(card_type::land))
                        ++progress.discarded_nonland;
                for (int id : held)   // lane W: "for each card type among cards discarded this way"
                    if (const auto location = engine_detail::locate_card(b, id))
                        for (int kind = 0; kind <= static_cast<int>(card_type::kindred); ++kind)
                            if (engine_detail::definition_at(b, *location).has_type(static_cast<card_type>(kind)))
                                progress.discarded_types |= 1u << kind;
                progress.discarded_cards.clear();   // lane Y: "the discarded card"
                for (int id : held) progress.discarded_cards.push_back(identity_of(b, id));
                engine_detail::discard_cards(b, held);
                progress.discarded += static_cast<int>(held.size());   // "then draw that many"
                break;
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
    std::vector<int> exiling;   // lane Y: what was on the battlefield, to count what this exiles
    if (instruction.action == effect_action::exile)
        for (const auto& player : b.players)
            for (const auto& each : player.battlefield) exiling.push_back(each.id);
    switch (instruction.action) {
        case effect_action::incubate: {   // lane Y (rule 701.53)
            const int counters = instruction.amount_is_exiled ? progress.exiled_count : instruction.amount;
            if (!instruction.token) return false;
            for (int id : create_tokens(b, entry.controller, instruction.token, 1))
                if (permanent* token = find_permanent(b, id); token && counters > 0) token->counters["+1/+1"] += counters;
            return must_wait();
        }
        case effect_action::extra_land_play:   // MTGO cube
            b.players[entry.controller].extra_lands_this_turn += instruction.amount;
            return false;
        case effect_action::mill_repeat: {
            if (chosen.player_index < 0 || chosen.permanent_index != -1) return false;
            const auto& library = b.players[chosen.player_index].library;
            std::vector<zone_move> moves;
            color_mask seen = 0;
            bool shared = false;
            for (auto it = library.rbegin(); it != library.rend() && static_cast<int>(moves.size()) < instruction.amount; ++it) {
                const color_mask colors = printed_colors(*it->source) | painted_colors(b);
                shared = shared || (seen & colors) != 0;
                seen |= colors;
                moves.push_back({it->id, {zone::graveyard}});
            }
            if (moves.empty()) return false;
            move_cards_simultaneously(b, moves);
            if (shared) {   // "repeat this process", for the same target
                --progress.next_effect;
                --progress.next_target;
            }
            return must_wait();
        }
        case effect_action::exile_copyable: {   // MTGO cube (Q)
            const int player = entry.controller;
            shuffle_library(b, player);
            auto& library = b.players[player].library;
            for (bool found = false; !found && !library.empty();) {
                found = !library.back().source->has_type(card_type::land);
                const auto moved = move_card(b, library.back().id, zone_destination{zone::exile});
                if (!moved) break;
                if (found) b.exile_abilities.push_back({*moved, entry.source, instruction.amount});
            }
            return must_wait();
        }
        case effect_action::grist_mill: {   // MTGO cube: the row before it (create the token) is part of the process
            const auto& library = b.players[entry.controller].library;
            if (library.empty()) return false;
            const card_ref milled = library.back().source;
            move_card(b, library.back().id, {zone::graveyard});
            if (milled->has_subtype("Insect")) {
                if (permanent* source = find_permanent(b, entry.source_object_id)) ++source->counters["loyalty"];
                progress.next_effect -= 2;
            }
            return must_wait();
        }
        case effect_action::note_mana:
            if (auto* source = find_permanent(b, entry.source_object_id); source && entry.spent_type != 0)
                source->noted_mana = entry.spent_type;
            return false;
        case effect_action::untap_put:
            if (const permanent* put = put_permanent(b, progress)) untap_permanent(*find_permanent(b, put->id));
            return false;
        case effect_action::untap_source:
            if (auto* source = find_permanent(b, entry.source_object_id)) untap_permanent(*source);
            return false;
        case effect_action::attach:
            // The same Equipment onto its target (rule 701.3). The target is still a creature, or the
            // ability wouldn't resolve; an Equipment that is a creature is unattached by state-based
            // actions straight after (301.5c).
            if (auto* source = find_permanent(b, entry.source_object_id);
                source && chosen.player_index >= 0 && chosen.permanent_index >= 0)
                attach(b, *source, b.players[chosen.player_index].battlefield[chosen.permanent_index].id);
            return false;
        case effect_action::prepare:
            // The same permanent; one already prepared can't become prepared again.
            if (auto* source = find_permanent(b, entry.source_object_id);
                source)
                become_prepared(*source);
            return false;
        case effect_action::transform:
            // Not if it has transformed since this ability was put on the stack (rule 701.28f).
            if (const permanent* source = find_permanent(b, entry.source_object_id);
                source && source->source->id == entry.source->id)
                transform_permanent(b, source->id);
            return must_wait();
        case effect_action::exile_return_transformed: {
            // "Exile it, then return it to the battlefield transformed under its owner's control." Only
            // the same object (rule 400.7); a card that can't transform stays in exile (rule 712.14a).
            const permanent* source = find_permanent(b, entry.source_object_id);
            if (!source || source->source->id != entry.source->id) return false;
            const card_ref whole = source->transformed ? source->whole_card : source->source;
            const auto exiled = move_card(b, source->id, {zone::exile});
            if (!exiled || must_wait()) return must_wait();
            // A token that has left the battlefield can't come back (rule 111.8).
            if (!whole->token && whole->transforms() && locate_card(b, *exiled)) {
                zone_destination back{zone::battlefield};
                back.transformed = true;
                if (instruction.amount == 1) back.controller = entry.controller;   // "under your control" (Fable)
                move_card(b, *exiled, back);
            }
            return must_wait();
        }
        case effect_action::sacrifice_source:   // only one its controller still controls (rule 701.21a)
            if (const permanent* source = find_permanent(b, entry.source_object_id);
                source && source->controller == entry.controller) {
                progress.did_optional = true;   // "If you do"
                move_card(b, source->id, sacrifice_destination());
                return must_wait();
            }
            progress.did_optional = false;
            return false;
        case effect_action::source_to_opponent:
            if (find_permanent(b, entry.source_object_id))
                change_control(b, entry.source_object_id, 1 - entry.controller);
            return must_wait();
        case effect_action::return_and_attach:   // Animate Dead, Necromancy (auras.cpp)
            engine_detail::return_and_attach(b, entry, chosen.graveyard_id);
            return must_wait();
        case effect_action::sacrifice_returned:
            engine_detail::sacrifice_returned(b, entry);
            return must_wait();
        case effect_action::create_token_attach:
            engine_detail::create_token_attach(b, entry, instruction,
                chosen.player_index >= 0 && chosen.permanent_index >= 0
                    ? b.players[chosen.player_index].battlefield[chosen.permanent_index].id : 0);
            return must_wait();
        case effect_action::sacrifice_it:
            // Only what you control can be sacrificed (rule 701.21a).
            if (const auto* object = find_permanent(b, entry.event_object_id);
                object && object->controller == entry.controller)
                move_card(b, entry.event_object_id, sacrifice_destination());
            return must_wait();
        case effect_action::exile_it:
            // Lane S: or the graveyard card a copy entered as ("When you do, exile that card").
            if (const auto location = locate_card(b, entry.event_object_id);
                location && (location->area == zone::battlefield || location->area == zone::graveyard))
                move_card(b, entry.event_object_id, {zone::exile});
            return must_wait();
        case effect_action::warp_exile:   // lane U: exiled; its owner may cast it from exile on a later turn
            if (const auto location = locate_card(b, entry.event_object_id);
                location && location->area == zone::battlefield) {
                const int owner = identity_at(b, *location).owner;
                if (const auto exiled = move_card(b, entry.event_object_id, {zone::exile})) {
                    play_permission_terms later;
                    later.later_turn = true;
                    grant_temporary_cast_permission(b, owner, *exiled, std::nullopt, false, true, later);
                }
            }
            return must_wait();
        case effect_action::return_it_to_hand:   // dash: a permanent that left since is a new object
            if (find_permanent(b, entry.event_object_id)) move_card(b, entry.event_object_id, {zone::hand});
            return must_wait();
        case effect_action::exile_graveyard_random: {   // the cards move together
            std::vector<int> ids;
            for (const auto& each : b.players[entry.controller].graveyard) ids.push_back(each.id);
            engine_rng::shuffle(ids, b.rng);
            ids.resize(std::min(ids.size(), static_cast<std::size_t>(instruction.amount)));
            std::vector<zone_move> moves;
            std::vector<int> cards;
            for (int id : ids) {
                moves.push_back({id, {zone::exile}});
                cards.push_back(identity_of(b, id));
            }
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, cards);
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
        case effect_action::exile_library:         // every card of it
        case effect_action::exile_library_top: {   // the cards move together, face up
            std::vector<zone_move> moves;
            std::vector<int> cards;
            for (int player : recipients(b, entry, instruction, chosen)) {
                const auto& library = b.players[player].library;
                int count = instruction.action == effect_action::exile_library ? static_cast<int>(library.size())
                                                                               : instruction.amount;
                for (auto it = library.rbegin(); count > 0 && it != library.rend(); ++it, --count) {
                    zone_destination to{zone::exile};
                    to.face_down = instruction.exiled_face_down;
                    moves.push_back({it->id, to});
                    cards.push_back(it->identity.id);
                }
            }
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, cards);
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            // "That card", for a later cast_exiled: where the move put it, if that is exile.
            progress.exiled_cards.clear();
            for (int card : cards)
                for (const auto& each : b.exile)
                    if (each.identity.id == card) progress.exiled_cards.push_back(each.id);
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
        case effect_action::graveyard_retrace:   // an emblem: it lasts the game
            b.players[entry.controller].graveyard_retrace = true;
            return false;
        case effect_action::gain_level: {
            // Rule 716.2a: only a Class at the level below becomes this level; the same object only.
            permanent* source = find_permanent(b, entry.source_object_id);
            if (!source || source->class_level != instruction.amount - 1) return false;
            source->class_level = instruction.amount;
            game_event levelled{trigger_event::becomes_level, source->id, source->controller};
            levelled.object = permanent_filter_subject(b, *source);
            levelled.amount = instruction.amount;
            raise_event(b, levelled);
            return false;
        }
        case effect_action::monstrosity: {
            // Lane T (rule 701.37): "If this creature isn't monstrous, put N +1/+1 counters on it and it
            // becomes monstrous." Only the same object: one that left and came back isn't the source.
            permanent* source = find_permanent(b, entry.source_object_id);
            if (!source || source->monstrous) return false;
            source->counters["+1/+1"] += instruction.amount;
            source->monstrous = true;
            game_event monstrous{trigger_event::becomes_monstrous, source->id, source->controller};
            monstrous.object = permanent_filter_subject(b, *source);
            raise_event(b, monstrous);
            return false;
        }
        case effect_action::separate_piles:
            // The controller separates the player's permanents; continue_piles carries on from there.
            if (chosen.player_index < 0 || chosen.permanent_index != -1 ||
                b.players[chosen.player_index].battlefield.empty())
                return false;
            progress.pile_player = chosen.player_index;
            progress.pile_stage = 1;
            progress.pile.clear();
            progress.choice = permanent_choice_request{
                b.priority.next_search_id++, entry.controller, permanent_choice_purpose::pile,
                static_cast<int>(b.players[chosen.player_index].battlefield.size()), {}, 0, chosen.player_index};
            return true;
        case effect_action::exchange_control: {
            // Lane P: the first row remembers its permanent; the second exchanges the two. If either
            // target is illegal, or one player controls both, nothing happens (rule 701.12b).
            const int id = chosen.player_index >= 0 && chosen.permanent_index >= 0
                ? b.players[chosen.player_index].battlefield[chosen.permanent_index].id : 0;
            if (!progress.exchange_first) {
                progress.exchange_first = id;
                return false;
            }
            const int first = *std::exchange(progress.exchange_first, std::nullopt);
            const permanent* one = first > 0 ? find_permanent(b, first) : nullptr;
            const permanent* other = id > 0 ? find_permanent(b, id) : nullptr;
            if (!one || !other || one->controller == other->controller) return false;
            const int first_controller = one->controller, second_controller = other->controller;
            change_control(b, first, second_controller);
            change_control(b, id, first_controller);
            return must_wait();
        }
        case effect_action::weld: {
            // Lane Y (Goblin Welder): the first row remembers the artifact. "If both targets are still legal
            // ..., that player simultaneously sacrifices the artifact and returns the artifact card".
            if (!progress.exchange_first) {
                progress.exchange_first = chosen.player_index >= 0 && chosen.permanent_index >= 0
                    ? b.players[chosen.player_index].battlefield[chosen.permanent_index].id : 0;
                return false;
            }
            const int first = *std::exchange(progress.exchange_first, std::nullopt);
            const permanent* artifact = first > 0 ? find_permanent(b, first) : nullptr;
            const auto location = chosen.graveyard_id > 0 ? locate_card(b, chosen.graveyard_id) : std::nullopt;
            if (!artifact || !location || location->area != zone::graveyard || location->player != artifact->controller)
                return false;
            std::vector<zone_move> moves;
            if (!cant_be_forced(b, artifact->controller, entry.controller))   // Tamiyo: the card still returns
                moves.push_back({first, sacrifice_destination()});
            moves.push_back({chosen.graveyard_id, {zone::battlefield, artifact->controller}});
            move_cards_simultaneously(b, moves);
            return must_wait();
        }
        case effect_action::additional_combat:   // lane Y (Fear of Missing Out): after this combat phase
            if (b.step >= turn_step::begin_combat && b.step <= turn_step::end_combat) ++b.extra_combats;
            return false;
        case effect_action::reveal_top_land: {   // lane Y (Nadu)
            Player& player = b.players[entry.controller];
            if (player.library.empty()) return false;
            const int id = player.library.back().id;
            if (player.library.back().source->has_type(card_type::land)) {
                move_card(b, id, {zone::battlefield, entry.controller});
            } else if (const auto in_hand = move_card(b, id, {zone::hand})) {   // it was revealed
                auto& seen = b.players[entry.controller].hand_seen_by_opponent;
                if (std::find(seen.begin(), seen.end(), *in_hand) == seen.end()) seen.push_back(*in_hand);
            }
            return must_wait();
        }
        case effect_action::copy_new_tokens: {   // lane Y (Ocelot Pride)
            std::vector<engine_detail::token_copy> copies;
            for (const auto& each : b.players[entry.controller].battlefield)
                if (each.source->token && each.entered_turn == b.turn_number)
                    copies.push_back(engine_detail::token_copy_of(each));
            create_tokens_together(b, entry.controller, std::move(copies));
            return must_wait();
        }
        case effect_action::random_permanent_copy: {   // lane Y (Sin)
            std::vector<int> ids;
            for (const auto& each : b.players[entry.controller].graveyard)
                if (each.source->is_permanent() || each.source->has_type(card_type::land)) ids.push_back(each.id);
            if (ids.empty()) return false;
            engine_rng::shuffle(ids, b.rng);
            const card_ref exiled = definition_at(b, *locate_card(b, ids.front()));
            if (!move_card(b, ids.front(), {zone::exile})) return must_wait();
            create_tokens(b, entry.controller, card_ref{engine_detail::token_copy_of(exiled, exiled, false).definition}, 1,
                          true);
            if (exiled->has_type(card_type::land)) --progress.next_effect;   // "repeat this process"
            return must_wait();
        }
        case effect_action::unearth: {   // MTGO cube (rule 702.84a); its haste and exile are follow-ups
            const auto location = locate_card(b, entry.hand_card_id);
            if (!location || location->area != zone::graveyard) return false;
            zone_destination destination{zone::battlefield, entry.controller};
            destination.unearthed = true;
            track(progress, progress.next_effect - 1, {identity_of(b, entry.hand_card_id)});
            move_card(b, entry.hand_card_id, destination);
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
        case effect_action::return_this_card: {   // lane Y (Otharri)
            const auto location = locate_card(b, entry.hand_card_id);
            // MTGO cube (Talon Gates of Madara): from hand it enters untapped.
            const bool from_hand = location && location->area == zone::hand && location->player == entry.controller;
            if (!location || (location->area != zone::graveyard && !from_hand)) return false;
            zone_destination destination{zone::battlefield, entry.controller};
            destination.enters_tapped = !from_hand;
            move_card(b, entry.hand_card_id, destination);
            return must_wait();
        }
        case effect_action::enter_attacking: {   // lane Y: ninjutsu
            const auto location = locate_card(b, entry.hand_card_id);
            if (!location || location->area != zone::hand || location->player != entry.controller) return false;
            zone_destination destination{zone::battlefield, entry.controller};
            destination.enters_tapped = true;
            const auto moved = move_card(b, entry.hand_card_id, destination);
            permanent* ninja = moved ? find_permanent(b, *moved) : nullptr;
            // Attacking only while its controller's combat goes on, and only as a creature.
            const bool combat = b.active_player == entry.controller &&
                                (b.step == turn_step::declare_blockers || b.step == turn_step::combat_damage ||
                                 b.step == turn_step::end_combat);
            // Nor if the planeswalker it would attack is gone (rule 508.4a).
            const permanent* walker = find_permanent(b, entry.ninja_planeswalker);
            const bool defended = entry.ninja_planeswalker == 0 ||
                                  (walker && walker->controller != entry.controller &&
                                   current_has_type(b, *walker, card_type::planeswalker));
            if (ninja && combat && defended && ninja->controller == entry.controller &&
                current_has_type(b, *ninja, card_type::creature)) {
                ninja->attacking = true;
                ninja->attacking_planeswalker = entry.ninja_planeswalker;
            }
            return must_wait();
        }
        case effect_action::let_controller_draw:   // lane Y: the target said yes
            progress.players_left = {entry.controller};
            return continue_per_player(b, entry, progress);
        case effect_action::mill_for_life_loss: {   // lane Y (Palantír of Orthanc)
            const int count = source_counters(b, entry.source_object_id, instruction.counter_kind);
            const auto& library = b.players[entry.controller].library;
            std::vector<zone_move> moves;
            zone_move_followup loss{zone_move_followup::kind::lose_milled, 1 - entry.controller};   // the opponent it targeted
            for (auto it = library.rbegin(); it != library.rend() && static_cast<int>(moves.size()) < count; ++it) {
                moves.push_back({it->id, {zone::graveyard}});
                loss.cards.push_back(it->identity.id);
            }
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            after_zone_moves(b, std::move(loss));
            return must_wait();
        }
        case effect_action::oath_reveal: {   // lane Y (Oath of Druids): the player whose upkeep it is
            const int player = b.active_player;
            if (!oath_applies(b, player)) return false;   // the target is no longer legal
            const auto& library = b.players[player].library;
            std::vector<zone_move> moves;
            for (auto it = library.rbegin(); it != library.rend(); ++it) {
                const bool creature = it->source->has_type(card_type::creature);
                moves.push_back({it->id, creature ? zone_destination{zone::battlefield, player}
                                                  : zone_destination{zone::graveyard}});
                if (creature) break;
            }
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            return must_wait();
        }
        case effect_action::keep_cards_exile_rest: {   // lane Y (Doomsday)
            const auto& state = b.players[entry.controller];
            if (state.library.empty() && state.graveyard.empty()) return false;
            library_search_spec spec;
            spec.count = instruction.amount;
            spec.keep_exile_rest = true;
            progress.choice = library_search_request{b.priority.next_search_id++, entry.controller, spec, {}};
            raise_event(b, {trigger_event::searches_library, 0, entry.controller});   // MTGO cube
            return true;
        }
        case effect_action::become_copy: {
            // Lane S (rule 707.2): "<it> becomes a copy of <target> until end of turn". A first row
            // (amount 1) names the permanent that becomes the copy; otherwise it is the source.
            int id = 0;
            if (chosen.player_index >= 0 && chosen.permanent_index >= 0)
                id = b.players[chosen.player_index].battlefield[chosen.permanent_index].id;
            if (instruction.amount == 1) {
                progress.copy_first = id;
                return false;
            }
            const int copier = progress.copy_first ? *std::exchange(progress.copy_first, std::nullopt)
                                                   : entry.source_object_id;
            const card* values = nullptr;
            if (id > 0) {
                values = &*find_permanent(b, id)->source;
            } else if (chosen.graveyard_id > 0) {
                if (const auto location = locate_card(b, chosen.graveyard_id); location && location->area == zone::graveyard)
                    values = &definition_at(b, *location);
            }
            if (!values || copier <= 0 || copier == id || !find_permanent(b, copier)) return false;
            card copy = engine_detail::copiable_values(*values, false);
            if (instruction.copy_add_type && !copy.has_type(*instruction.copy_add_type))
                copy.types.push_back(*instruction.copy_add_type);
            if (instruction.copy_keeps_ability) {   // MTGO cube: the ability is part of the copiable values (707.9a)
                const auto& own = entry.source->activated_abilities;
                const auto kept = std::find_if(own.begin(), own.end(),
                                               [&](const activated_ability& each) { return each.index == entry.ability_index; });
                if (kept == own.end()) return false;
                activated_ability ability = *kept;
                ability.index = 1;
                for (const auto& each : copy.activated_abilities) ability.index = std::max(ability.index, each.index + 1);
                copy.activated_abilities.push_back(ability);
                for (effect each : entry.source->effects) {
                    if (each.event != effect_event::activated || each.ability_index != entry.ability_index) continue;
                    each.ability_index = ability.index;
                    copy.effects.push_back(std::move(each));
                }
                const std::string text = "{2}, {T}: This land becomes a copy of target land, except it has this ability.";
                if (copy.rules_text.find(text) == std::string::npos) copy.rules_text += (copy.rules_text.empty() ? "" : " ") + text;
            }
            engine_detail::become_copy(b, copier, card_ref{std::move(copy)}, !instruction.copy_keeps_ability);
            return false;
        }
        case effect_action::change_control:
            if (instruction.target != target_kind::event_targets) break;
            // "Gain control of those permanents": the ones the spell targeted as it was cast.
            for (int id : entry.event_permanents)
                if (find_permanent(b, id)) change_control(b, id, entry.controller);
            return must_wait();
        case effect_action::return_it:
            // The ID is the exiled card's: one that has left exile since is a new object.
            if (const auto location = locate_card(b, entry.event_object_id)) {
                progress.returned_card = identity_at(b, *location).id;
                zone_destination back{zone::battlefield};
                if (!instruction.counter_kind.empty()) {   // MTGO cube: "with a +1/+1 counter on it"
                    back.counters = 1;
                    back.counter_kind = instruction.counter_kind;
                }
                move_card(b, entry.event_object_id, back);
            }
            return must_wait();
        case effect_action::become_monarch:
            // Target 'opponent': the monarch's own ability passes the title to the attacker.
            if (instruction.target == target_kind::opponent) {   // "its controller": as it is now, or last was
                const permanent* creature = find_permanent(b, entry.event_object_id);
                const auto known = b.last_known_copiable.find(entry.event_object_id);
                become_monarch(b, creature ? creature->controller
                                  : known != b.last_known_copiable.end() ? known->second.controller : 1 - entry.controller);
            } else {
                become_monarch(b, entry.controller);
            }
            return must_wait();
        case effect_action::endure: {
            // Lane Q (rule 701.63): the counters if the controller chose them and the permanent is still
            // there; otherwise an N/N white Spirit token.
            const bool counters = progress.endure_counters.value_or(false);
            progress.endure_counters.reset();
            if (permanent* it = find_permanent(b, entry.source_object_id); it && counters) {
                it->counters["+1/+1"] += instruction.amount;
                return false;
            }
            if (!instruction.token) return false;
            card sized = *instruction.token;   // its printed power and toughness are N
            sized.power = instruction.amount;
            sized.toughness = instruction.amount;
            create_tokens(b, source_controller(b, entry), card_ref{std::move(sized)}, 1);
            return must_wait();
        }
        case effect_action::attach_to_source: {
            // Lane R: "If it's an Equipment, attach it to this creature": the earlier target, or the card
            // put onto the battlefield. Only onto the same source, still a creature (rule 701.3).
            const permanent* equipment = instruction.target == target_kind::none ? put_permanent(b, progress)
                : chosen.player_index >= 0 && chosen.permanent_index >= 0
                    ? &b.players[chosen.player_index].battlefield[chosen.permanent_index] : nullptr;
            const permanent* creature = find_permanent(b, entry.source_object_id);
            if (!equipment || !creature || equipment->id == creature->id ||
                !current_has_subtype(b, *equipment, "Equipment") ||
                !current_has_type(b, *creature, card_type::creature))
                return false;
            if (permanent* attaching = find_permanent(b, equipment->id)) attach(b, *attaching, creature->id);
            return false;
        }
        case effect_action::return_self_attach: {
            // Lane R (Sword of the Meek): the card from its owner's graveyard onto the battlefield under
            // its owner's control, then attached to the creature that entered if that is still a creature.
            const auto location = locate_card(b, entry.source_object_id);
            if (!location || location->area != zone::graveyard) return false;
            const auto moved = move_card(b, entry.source_object_id, {zone::battlefield, entry.controller});
            permanent* equipment = moved ? find_permanent(b, *moved) : nullptr;
            const permanent* creature = find_permanent(b, entry.event_object_id);
            if (equipment && creature && current_has_type(b, *creature, card_type::creature) &&
                current_has_subtype(b, *equipment, "Equipment"))
                attach(b, *equipment, creature->id);
            return must_wait();
        }
        case effect_action::gain_ability:
            // Lane R (Urza's Saga): the same permanent gains its abilities with this key.
            if (permanent* source = find_permanent(b, entry.source_object_id)) {
                if (std::find(source->gained_abilities.begin(), source->gained_abilities.end(), instruction.amount) ==
                    source->gained_abilities.end())
                    source->gained_abilities.push_back(instruction.amount);
                source->gained_at[instruction.amount] = b.next_timestamp++;
            }
            return false;
        case effect_action::unattach:
            // Lane R, reconfigure: the same permanent stops being attached (rule 702.151a).
            if (permanent* source = find_permanent(b, entry.source_object_id)) source->attached_to = 0;
            return false;
        case effect_action::sacrifice_put_unless_pays: {   // lane Q (Flash): asked in resume_resolution
            const bool paid = progress.put_paid.value_or(true);
            progress.put_paid.reset();
            const permanent* put = put_permanent(b, progress);
            if (paid || !put) return false;
            move_card(b, put->id, sacrifice_destination());
            return must_wait();
        }
        case effect_action::spell_to_library: {
            // Lane Q (Subtlety): the owner's choice, asked in resume_resolution.
            const bool top = progress.spell_to_top.value_or(true);
            progress.spell_to_top.reset();
            if (chosen.stack_id <= 0 || !find_spell(b, chosen.stack_id)) return false;
            zone_destination destination{zone::library};
            destination.library_bottom = !top;
            move_card(b, chosen.stack_id, destination);
            return must_wait();
        }
        case effect_action::proliferate: {
            // Lane V (rule 701.34a): the players came first (resume_resolution); now the permanents the
            // controller chooses (continue_per_player).
            progress.players_left = {entry.controller};
            return continue_per_player(b, entry, progress);
        }
        case effect_action::amass: {
            // Lane Q (rule 701.47a): an Army token if the controller has no Army, then the counters
            // on an Army they choose (continue_per_player).
            if (!instruction.token) return false;
            if (count_controlled(b, entry.controller, army_filter(), 0) == 0) {
                create_tokens(b, entry.controller, instruction.token, 1);
                if (must_wait()) return true;
            }
            progress.players_left = {entry.controller};
            return continue_per_player(b, entry, progress);
        }
        case effect_action::create_linked_token: {
            // "The exiled card's owner creates an X/X token, where X is the mana value of the exiled
            // card": for the cards exiled with the source that are still in exile. Each owner gets
            // one token, as large as the total mana value of all of them (2020 ruling). The link ends here.
            int total = 0;
            bool owns[2] = {false, false};
            auto& links = b.linked_exiles;
            for (auto it = links.begin(); it != links.end();) {
                if (it->source_object_id != entry.source_object_id || it->on_leave ||
                    it->until_monarch_opponent_of >= 0) {
                    ++it;
                    continue;
                }
                for (const auto& each : b.exile)
                    if (each.identity.id == it->card && each.identity.owner >= 0 && each.identity.owner < 2) {
                        owns[each.identity.owner] = true;
                        total += each.source->mana_value();
                    }
                it = links.erase(it);
            }
            for (int player : {b.active_player, 1 - b.active_player}) {
                if (!owns[player] || !instruction.token) continue;
                card sized = *instruction.token;   // its printed power and toughness are X (rule 111.4)
                sized.power = total;
                sized.toughness = total;
                create_tokens(b, player, card_ref{std::move(sized)}, 1);
            }
            return must_wait();
        }
        case effect_action::create_token_copy: {
            // "Create a token that's a copy of target creature, except it has haste": the copiable
            // values are the permanent's card as it is now, both faces of a double-faced one (rules 707.2,
            // 707.8a); the exception is part of them (707.9b).
            // Lane S: a permanent that has left ("When this creature dies, ... a copy of it"; "Exile
            // target permanent. ... a token that's a copy of it") is copied as it last existed (rule
            // 707.4 / 608.2h).
            std::optional<engine_detail::token_copy> copied;
            int original_controller = -1;
            // "It" (self, the event's object, or a 'previous_target' row, which arrives here as its
            // target's kind): by object ID, on the battlefield or as it last existed there.
            const bool by_id = instruction.target == target_kind::self ||
                               instruction.target == target_kind::event_object || progress.previous_target;
            if (!by_id && chosen.player_index >= 0 && chosen.permanent_index >= 0) {
                const permanent& original = b.players[chosen.player_index].battlefield[chosen.permanent_index];
                copied = engine_detail::token_copy_of(original);
                original_controller = original.controller;
            } else if (instruction.target == target_kind::self && entry.source_object_id == 0 &&
                       entry.kind == stack_entry_kind::activated_ability) {
                // Lane T (eternalize): an ability activated from a graveyard copies its card, which
                // its cost exiled.
                copied = engine_detail::token_copy_of(entry.source, entry.source, false);
                original_controller = entry.controller;
            } else if (by_id) {
                const int id = instruction.target == target_kind::self         ? entry.source_object_id
                             : instruction.target == target_kind::event_object ? entry.event_object_id
                                                                               : progress.previous_target->permanent_id;
                if (const permanent* still = id > 0 ? find_permanent(b, id) : nullptr) {
                    copied = engine_detail::token_copy_of(*still);
                    original_controller = still->controller;
                } else {
                    const auto known = b.last_known_copiable.find(id);
                    if (id <= 0 || known == b.last_known_copiable.end()) return false;
                    copied = engine_detail::token_copy_of(known->second.values, known->second.whole,
                                                          known->second.transformed);
                    original_controller = known->second.controller;
                }
            } else {
                return false;
            }
            copied->modify([&](card& copy) {
                if (instruction.then_gains && !copy.has_keyword(*instruction.then_gains))
                    copy.keywords.push_back(*instruction.then_gains);
                if (instruction.copy_add_type && !copy.has_type(*instruction.copy_add_type))
                    copy.types.push_back(*instruction.copy_add_type);
                if (instruction.copy_power)   // lane T (offspring): "a 1/1 token copy of it"
                    engine_detail::set_copied_stats(copy, *instruction.copy_power, *instruction.copy_toughness);
                if (instruction.copy_no_mana_cost) copy.cost = mana_cost{};   // lane T (eternalize)
                if (instruction.copy_colors) copy.color_indicator = *instruction.copy_colors;
                for (const auto& subtype : instruction.copy_subtypes)
                    if (!copy.has_subtype(subtype)) copy.subtypes.push_back(subtype);
            });
            // "Each player other than its controller creates ...": two players, so its controller's opponent.
            const int creator = instruction.copy_for_others ? 1 - original_controller : entry.controller;
            if (creator < 0 || creator > 1) return false;
            // Lane U (squad): "create that many tokens that are copies of it" (amount_x: the source's X).
            const int count = instruction.amount_is_x ? entry.x : 1;
            if (count <= 0) return must_wait();
            const auto ids = create_tokens(b, creator, card_ref{std::move(copied->definition)}, count, false, false, true,
                                           copied->transformed);
            progress.created_tokens = ids;   // lane S: "If the token isn't a creature, it becomes ..."
            std::vector<int> cards;
            for (int id : ids) cards.push_back(identity_of(b, id));
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, cards);
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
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
        case effect_action::return_linked:
            return_linked_exiles(b, {entry.source_object_id}, false);
            return must_wait();
        case effect_action::shuffle_self_into_library:
            progress.spell_to_library = true;
            return false;
        case effect_action::schedule: {
            delayed_trigger later{entry.source, entry.controller, entry.ability_index, entry.source_object_id, 0,
                                  instruction.delay_step};
            later.your_main = instruction.delay_your_main;
            later.object_id = std::max(entry.event_moved_id, 0);   // MTGO cube: "return that card"
            // "that spell's mana value", fixed now for the delayed rows' amount_x.
            if (instruction.amount_is_target_mana_value && !progress.target_mana_values.empty())
                later.amount = std::max(progress.target_mana_values.front(), 0);
            b.delayed_triggers.push_back(later);
            return false;
        }
        case effect_action::exile_self:
            progress.spell_to_exile = true;
            return false;
        case effect_action::reflexive_trigger: {   // "When you do, ..." (rule 603.12)
            stack_entry reflexive{stack_entry_kind::trigger, entry.controller, entry.source, effect_event::reflexive,
                                  {}, instruction.amount};
            reflexive.source_object_id = entry.source_object_id;
            reflexive.x = progress.times_paid;   // lane Y (Hawkeye): "choose up to that many"
            if (instruction.condition == effect_condition::discarded_nonland) reflexive.x = progress.discarded_nonland;   // MTGO cube
            // "X is that creature's power": the creature the ability sacrificed.
            reflexive.sacrificed = progress.sacrificed;
            if (progress.sacrificed) reflexive.event_amount = std::max(progress.sacrificed->power, 0);
            // "Create a token. When you do, ...": once for each token created (rule 603.12a).
            for (std::size_t i = 1; i < progress.created_tokens.size(); ++i) b.priority.pending.push_back(reflexive);
            b.priority.pending.push_back(std::move(reflexive));
            return false;
        }
        case effect_action::create_emblem:
            {   // An emblem has no mana cost and no color (rule 114.3), unlike the planeswalker it came from.
                card emblem = entry.source.get();
                emblem.cost = mana_cost{};
                emblem.color_indicator = 0;
                b.emblems.push_back({card_ref{std::move(emblem)}, entry.controller, instruction.amount, -1});
            }
            return false;
        case effect_action::emblem_grant_keyword: {
            // "You get an emblem with 'Lands you control have indestructible'": a lasting effect on
            // every permanent of that type the player controls, now and later (rule 114.4).
            continuous_effect emblem;
            const auto& affected = instruction.filter.alternatives.front();
            if (!affected.types.empty()) emblem.filter.type = affected.types.front();
            if (!affected.subtypes.empty()) emblem.filter.subtype = affected.subtypes.front();   // lane Y
            emblem.filter.controller = entry.controller;
            emblem.change = *instruction.continuous();
            emblem.expires_at_cleanup = false;
            add_continuous_effect(b, emblem);
            return false;
        }
        case effect_action::no_maximum_hand_size:
            b.players[entry.controller].no_max_hand_size = true;
            return false;
        case effect_action::win_game:   // rule 104.2a
            finish_game(b, entry.controller);
            return true;
        case effect_action::poison_event_amount:   // lane Y (Etali, Primal Sickness)
            b.players[1 - entry.controller].poison += entry.event_amount;
            return false;
        case effect_action::roll_for_red_mana: {   // lane Y ("Name Sticker" Goblin)
            if (!sticker_goblin_applies(b, entry.controller, entry.source_object_id)) return false;
            const int roll = static_cast<int>(engine_rng::below(b.rng, 20)) + 1;
            b.players[entry.controller].mana.red += roll <= 6 ? 4 : roll <= 14 ? 5 : 6;
            return false;
        }
        case effect_action::airbend: {   // lane Y (Aang)
            int id = chosen.stack_id;
            if (id > 0 ? !find_spell(b, id) : chosen.player_index < 0 || chosen.permanent_index < 0) return false;
            if (id <= 0) id = b.players[chosen.player_index].battlefield[chosen.permanent_index].id;
            const auto location = locate_card(b, id);
            const int owner = location ? identity_at(b, *location).owner : -1;
            const auto exiled = move_card(b, id, {zone::exile});
            mana_cost two;
            two.generic_cost = 2;
            if (exiled && owner >= 0) grant_temporary_cast_permission(b, owner, *exiled, two, false, true);
            return must_wait();
        }
        case effect_action::animate_lands: {   // lane Y (Life // Death)
            std::vector<int> lands;
            for (const auto& each : b.players[entry.controller].battlefield)
                if (current_has_type(b, each, card_type::land)) lands.push_back(each.id);
            for (int id : lands) {
                continuous_effect creature;
                creature.target_id = id;
                creature.change.operation = continuous_operation::add_type;
                creature.change.type = card_type::creature;
                add_continuous_effect(b, creature);
                creature.change.operation = continuous_operation::set_stats;
                creature.change.stats = {1, 1};
                add_continuous_effect(b, creature);
            }
            return false;
        }
        case effect_action::choose_fighter:   // lane Y (The Super Hero Civil War)
            progress.exchange_first = chosen.player_index >= 0 && chosen.permanent_index >= 0
                ? b.players[chosen.player_index].battlefield[chosen.permanent_index].id : 0;
            return false;
        case effect_action::fighters_fight: {
            const permanent* fighter = progress.exchange_first ? find_permanent(b, *progress.exchange_first) : nullptr;
            progress.exchange_first.reset();
            if (!fighter || chosen.player_index < 0 || chosen.permanent_index < 0) return false;
            const permanent& other = b.players[chosen.player_index].battlefield[chosen.permanent_index];
            if (!current_has_type(b, *fighter, card_type::creature) || !current_has_type(b, other, card_type::creature))
                return false;
            const auto hit = [&b](const permanent& from, const permanent& to) {
                return damage_hit{{to.controller, to.id}, std::max(current_power(b, from), 0), from.id,
                                  from.source->card_name, current_has_keyword(b, from, keyword::deathtouch)};
            };
            deal_damage(b, {hit(*fighter, other), hit(other, *fighter)});
            return must_wait();
        }
        case effect_action::permanent_to_library: {   // lane Y (Wan Shi Tong)
            const bool second = progress.spell_to_top.value_or(true);
            progress.spell_to_top.reset();
            if (chosen.player_index < 0 || chosen.permanent_index < 0) return false;
            zone_destination destination{zone::library};
            destination.library_bottom = !second;
            if (second) destination.library_depth = 1;
            move_card(b, b.players[chosen.player_index].battlefield[chosen.permanent_index].id, destination);
            return must_wait();
        }
        case effect_action::adapt:   // lane Y (rule 701.46a)
            if (permanent* source = find_permanent(b, entry.source_object_id);
                source && source->counter_count("+1/+1") == 0)
                source->counters["+1/+1"] += instruction.amount;
            return false;
        case effect_action::return_it_tapped: {   // lane Y (earthbend)
            const auto location = locate_card(b, entry.event_moved_id);
            if (!location || (location->area != zone::graveyard && location->area != zone::exile)) return false;
            zone_destination back{zone::battlefield};
            back.enters_tapped = true;
            back.controller = entry.controller;   // "under your control"
            move_card(b, entry.event_moved_id, back);
            return must_wait();
        }
        case effect_action::grant_lasting_trigger:
        case effect_action::grant_trigger: {
            turn_trigger granted{entry.source, entry.controller, instruction.amount, entry.source_object_id,
                                 instruction.until_your_next_turn ? entry.controller : -1};
            // "Whenever that creature ... this turn": about the earlier target only.
            if (chosen.player_index >= 0 && chosen.permanent_index >= 0)
                granted.object_id = b.players[chosen.player_index].battlefield[chosen.permanent_index].id;
            if (instruction.action == effect_action::grant_lasting_trigger) {   // lane Y: kept with the emblems
                if (granted.object_id > 0) b.emblems.push_back(std::move(granted));
                return false;
            }
            b.turn_triggers.push_back(std::move(granted));
            return false;
        }
        case effect_action::exile_it_from_graveyard: {   // lane W: "exile that card from your graveyard"
            const int id = entry.event_moved_id > 0 ? entry.event_moved_id : entry.event_object_id;
            const auto location = locate_card(b, id);
            if (!location || location->area != zone::graveyard) return false;
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, {identity_of(b, id)});
            move_card(b, id, {zone::exile});
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
        case effect_action::linked_to_battlefield: {
            // Lane W: "Put each creature card exiled with this artifact onto the battlefield under your
            // control with a flying counter on it": they move together, and the link ends for them.
            std::vector<zone_move> moves;
            std::vector<int> cards;
            const auto only = std::exchange(progress.exiled_choice, std::nullopt);   // lane Y: linked_one
            auto& links = b.linked_exiles;
            for (auto it = links.begin(); it != links.end();) {
                bool moved = false;
                if (it->source_object_id == entry.source_object_id && !it->on_leave && it->until_monarch_opponent_of < 0)
                    for (const auto& each : b.exile)
                        if (each.identity.id == it->card && (!only || *only == each.id) &&
                            matches_filter(instruction.card_choice(), painted_subject(b, each.source, entry.controller),
                                           entry.controller)) {
                            zone_destination to{zone::battlefield, entry.controller};
                            to.counter_kind = instruction.counter_kind;
                            to.counters = instruction.counter_kind.empty() ? 0 : instruction.amount;
                            to.as_enters = entering_changes(instruction);
                            moves.push_back({each.id, to});
                            cards.push_back(each.identity.id);
                            moved = true;
                        }
                it = moved ? links.erase(it) : std::next(it);
            }
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, cards);
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
        case effect_action::return_it_from_graveyard:
        case effect_action::shuffle_it_into_library: {
            // "It" is the card the event's object became in the graveyard; one that has left the
            // graveyard since is a new object (rule 400.7).
            const int id = entry.event_moved_id > 0 ? entry.event_moved_id : entry.event_object_id;
            const auto location = locate_card(b, id);
            const bool there = location && location->area == zone::graveyard;
            if (instruction.action == effect_action::return_it_from_graveyard) {
                if (!there) return false;
                zone_destination back{zone::battlefield};   // under its owner's control
                back.counter_kind = instruction.counter_kind;
                back.counters = instruction.counter_kind.empty() ? 0 : instruction.amount;
                back.as_enters = entering_changes(instruction);
                if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, {identity_of(b, id)});
                move_card(b, id, back);
                apply_follow_ups(b, entry, progress);
                return must_wait();
            }
            // The library is shuffled even if the card is no longer there to go in (rule 701.24c).
            const int owner = there ? location->player : entry.source_owner;
            if (there) move_card(b, id, {zone::library});
            if (owner >= 0) after_zone_moves(b, {zone_move_followup::kind::shuffle_library, owner});
            return must_wait();
        }
        case effect_action::owner_shuffles_graveyard: {   // the whole graveyard at once, then the shuffle
            const int owner = entry.source_owner;
            if (owner < 0) return false;
            std::vector<zone_move> moves;
            for (const auto& each : b.players[owner].graveyard) moves.push_back({each.id, {zone::library}});
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            after_zone_moves(b, {zone_move_followup::kind::shuffle_library, owner});
            return must_wait();
        }
        case effect_action::play_from_graveyard:   // "until end of turn": this turn
            b.players[entry.controller].graveyard_play_turn = b.turn_number;
            return false;
        case effect_action::exile_instead_of_graveyard:
            b.players[entry.controller].graveyard_exile_turn = b.turn_number;
            return false;
        case effect_action::sorceries_as_flash:   // ends as the controller's next turn begins
            b.players[entry.controller].sorceries_as_flash = true;
            return false;
        case effect_action::remove_counter_or_sacrifice: {   // rule 702.32a
            permanent* source = find_permanent(b, entry.source_object_id);
            if (!source) return false;
            if (auto found = source->counters.find(instruction.counter_kind); found != source->counters.end()) {
                if (--found->second == 0) source->counters.erase(found);
                return false;
            }
            if (source->controller == entry.controller) move_card(b, source->id, sacrifice_destination());
            return must_wait();
        }
        case effect_action::exile_hand: {   // all at once, face down; linked cards are followed
            std::vector<zone_move> moves;
            std::vector<int> cards;
            for (int player : recipients(b, entry, instruction, chosen))
                for (const auto& each : b.players[player].hand) {
                    zone_destination to{zone::exile};
                    to.face_down = true;
                    moves.push_back({each.id, to});
                    cards.push_back(each.identity.id);
                }
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, cards);
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
        case effect_action::top_to_hand: {   // the cards move together; "its mana value" is their total
            const auto& library = b.players[entry.controller].library;
            std::vector<zone_move> moves;
            int count = instruction.amount;
            for (auto it = library.rbegin(); count > 0 && it != library.rend(); ++it, --count) {
                moves.push_back({it->id, {zone::hand}});
                progress.moved_mana_value += it->source->mana_value();
            }
            std::vector<int> revealed;
            for (const auto& each : moves) revealed.push_back(identity_of(b, each.object_id));
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            auto& owner = b.players[entry.controller];
            for (const auto& each : owner.hand)
                if (std::find(revealed.begin(), revealed.end(), each.identity.id) != revealed.end())
                    owner.hand_seen_by_opponent.push_back(each.id);
            return must_wait();
        }
        case effect_action::explore: {
            // Rule 701.44a: the creature's controller reveals the top card of their library. A land
            // goes to their hand. Otherwise the creature gets a +1/+1 counter (also when nothing is
            // revealed) and they may put the card into their graveyard: a one-card surveil choice.
            if (chosen.player_index < 0 || chosen.permanent_index < 0) return false;
            permanent& explorer = b.players[chosen.player_index].battlefield[chosen.permanent_index];
            const int player = explorer.controller;
            auto& owner = b.players[player];
            const auto remember = [](std::vector<int>& seen, int id) {
                if (std::find(seen.begin(), seen.end(), id) == seen.end()) seen.push_back(id);
            };
            if (!owner.library.empty() && owner.library.back().source->has_type(card_type::land)) {
                if (const auto in_hand = move_card(b, owner.library.back().id, {zone::hand}))
                    remember(owner.hand_seen_by_opponent, *in_hand);   // it was revealed
                return must_wait();
            }
            explorer.counters["+1/+1"] += 1;
            if (owner.library.empty()) return false;
            for (auto& seen : owner.library_seen_by) remember(seen, owner.library.back().id);
            library_look_spec keep_or_bin;
            keep_or_bin.mode = look_mode::surveil;
            return start_library_look(b, player, keep_or_bin, 1);
        }
        case effect_action::fight: {
            // Rule 701.14a: each deals damage equal to its power to the other, at once. If either is
            // no longer on the battlefield or no longer a creature, no damage is dealt (701.14b).
            if (chosen.player_index < 0 || chosen.permanent_index < 0) return false;
            const permanent& other = b.players[chosen.player_index].battlefield[chosen.permanent_index];
            if (instruction.exile_if_dies) b.exile_if_dies.push_back(other.id);
            const permanent* fighter = find_permanent(b, entry.source_object_id);
            if (!fighter || !current_has_type(b, *fighter, card_type::creature) ||
                !current_has_type(b, other, card_type::creature))
                return false;
            const auto hit = [&b](const permanent& from, const permanent& to) {
                return damage_hit{{to.controller, to.id}, std::max(current_power(b, from), 0), from.id,
                                  from.source->card_name, current_has_keyword(b, from, keyword::deathtouch)};
            };
            deal_damage(b, {hit(*fighter, other), hit(other, *fighter)});
            return must_wait();
        }
        case effect_action::event_object_damage: {
            // Lane O: "that creature deals damage equal to its power to any target". It deals the
            // damage itself (deathtouch, lifelink); one that has left uses its last known power.
            const auto recipient = capture_damage_recipient(b, chosen);
            if (!recipient) return false;
            if (const permanent* object = find_permanent(b, entry.event_object_id)) {
                deal_damage(b, {{*recipient, std::max(current_power(b, *object), 0), object->id,
                                 object->source->card_name, current_has_keyword(b, *object, keyword::deathtouch)}});
            } else {
                const auto known = b.last_known_copiable.find(entry.event_object_id);
                deal_damage(b, {{*recipient, source_power(b, entry.event_object_id), entry.event_object_id,
                                 known != b.last_known_copiable.end() ? known->second.values->card_name
                                                                      : entry.source->card_name,
                                 last_had_keyword(b, entry.event_object_id, keyword::deathtouch)}});
            }
            return must_wait();
        }
        case effect_action::destroy_chosen_random:   // lane X: each opponent (the one opponent)
            progress.players_left = {1 - entry.controller};
            return continue_per_player(b, entry, progress);
        case effect_action::vote_exile:
            // Lane O: will of the council. Starting with you, each player votes (rule 701.38).
            progress.players_left = {entry.controller, 1 - entry.controller};
            return continue_per_player(b, entry, progress);
        case effect_action::library_look: {
            int looked = instruction.amount_is_x ? entry.x
                             : instruction.amount_is_event_amount ? entry.event_amount   // "mill that many"
                             : instruction.amount_is_count
                                 ? count_controlled(b, entry.controller, instruction.count_filter,
                                                    entry.source_object_id)
                             : instruction.amount_is_devotion   // lane Q (Thassa's Oracle)
                                 ? devotion(b, entry.controller, instruction.count_filter.alternatives.front().colors)
                                 : instruction.amount;
            // Lane U (Pillage the Bog): "twice the number of lands you control".
            looked *= instruction.amount_multiplier;
            progress.looked_amount = looked;
            return instruction.look() && start_library_look(b, entry.controller, *instruction.look(), looked);
        }
        case effect_action::draw:
        case effect_action::discard:
        case effect_action::discard_chosen:
        case effect_action::exile_chosen:
        case effect_action::put_from_hand:
        case effect_action::sacrifice:
        case effect_action::sacrifice_unchosen:
        case effect_action::untap_chosen:
        case effect_action::tap_chosen_for_damage:
        case effect_action::hand_to_library_top:
            progress.players_left = recipients(b, entry, instruction, chosen);
            if (source_connives(entry, instruction)) progress.players_left = {source_controller(b, entry)};
            return continue_per_player(b, entry, progress);
        case effect_action::search_library:
        {
            // The controller searches, or for "its controller may search" (Path to Exile) the
            // controller of the earlier target, who chose `chosen` as resolution reached it.
            const int searcher = instruction.target == target_kind::you ? entry.controller
                               : instruction.target == target_kind::target_controller ? chosen.player_index
                               : instruction.target == target_kind::opponent ? 1 - entry.controller   // lane Y
                                                                                      : -1;
            if (searcher < 0 || !instruction.search() || !instruction.search()->valid_destination())
                return false;
            library_search_spec spec = *instruction.search();
            spec.filter = spec.filter.with_x(entry.x);   // "with mana value X or less"
            if (instruction.amount_is_exiled) {   // lane Y: "for each creature exiled this way"
                if (progress.exiled_count == 0) return false;
                spec.count = progress.exiled_count;
            }
            if (instruction.amount_is_one_plus_sacrificed) {   // lane Y
                if (!progress.sacrificed) return false;
                spec.mana_value = progress.sacrificed->mana_value + 1;
            }
            progress.put_card = 0;   // MTGO cube: what this search puts onto the battlefield
            raise_event(b, {trigger_event::searches_library, 0, searcher});
            progress.choice = library_search_request{b.priority.next_search_id++, searcher, spec};
            return true;
        }
        case effect_action::add_mana:
            if (instruction.mana().size() > 1) {
                start_mana_choice(b, entry.controller, instruction.mana());
                return true;
            }
            break;
        case effect_action::flip_coin:   // the game's seeded generator: a replay flips the same way
            progress.flip_won = engine_rng::below(b.rng, 2) == 0;
            return false;
        case effect_action::player_protection:   // ends as the controller's next turn begins
            b.players[entry.controller].protection_from_everything = true;
            return false;
        case effect_action::remove_counters_for_mana: {
            // Every counter of the kind comes off; each one removed adds one mana, chosen one at a time.
            permanent* source = find_permanent(b, entry.source_object_id);
            const int removed = source ? source->counter_count(instruction.counter_kind) : 0;
            if (removed <= 0) return false;
            source->counters.erase(instruction.counter_kind);
            if (instruction.mana().size() > 1) {
                start_mana_choice(b, entry.controller, instruction.mana(), removed);
                return true;
            }
            for (int i = 0; i < removed; ++i) add_mana(b.players[entry.controller].mana, instruction.mana().front());
            return false;
        }
        default:
            break;
    }
    // "If that creature would die this turn, exile it instead" (Suplex): set up as it resolves.
    if (instruction.exile_if_dies && chosen.player_index >= 0 && chosen.permanent_index >= 0)
        b.exile_if_dies.push_back(b.players[chosen.player_index].battlefield[chosen.permanent_index].id);
    if (has_follow_ups(instruction) && instruction.action != effect_action::create_token) {
        const int moved = chosen.graveyard_id > 0 ? chosen.graveyard_id
            : chosen.player_index >= 0 && chosen.permanent_index >= 0 &&
                    static_cast<std::size_t>(chosen.permanent_index) < b.players[chosen.player_index].battlefield.size()
                ? b.players[chosen.player_index].battlefield[chosen.permanent_index].id
                : 0;
        track(progress, progress.next_effect - 1, {identity_of(b, moved)});
    }
    if (instruction.amount_kicked > 0 && entry.kicked) {   // "it deals 4 damage instead"
        effect with_amount = instruction;
        with_amount.amount = instruction.amount_kicked;
        apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_event_counters) {   // lane X: "for each +1/+1 counter on it"
        effect with_amount = instruction;
        with_amount.amount = source_counters(b, entry.event_object_id, instruction.counter_kind);
        if (with_amount.amount > 0)
            apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.special != special_amount::none) {   // MTGO cube
        effect with_amount = instruction;
        with_amount.amount = special_value(b, entry, progress, instruction);
        if (with_amount.amount > 0)
            apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_draws_minus_one) {   // MTGO cube (Proft's Eidetic Memory)
        effect with_amount = instruction;
        with_amount.amount = std::max(b.players[entry.controller].cards_drawn_this_turn - 1, 0);
        if (with_amount.amount > 0)
            apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_half_life) {   // lane Y: "half your life, rounded up"
        effect with_amount = instruction;
        with_amount.amount = (std::max(b.players[entry.controller].life, 0) + 1) / 2;
        apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_experience) {   // lane Y: "for each experience counter you have"
        effect with_amount = instruction;
        with_amount.amount = b.players[entry.controller].experience;
        if (with_amount.amount > 0)
            apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_source_counters) {   // "for each burden counter on this"
        effect with_amount = instruction;
        with_amount.amount = source_counters(b, entry.source_object_id, instruction.counter_kind);
        apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_recipient_artifacts) {
        effect with_amount = instruction;
        const int recipient = instruction.target == target_kind::opponent ? 1 - entry.controller : chosen.player_index;
        with_amount.amount = 0;
        if (recipient >= 0)
            for (const auto& object : b.players[recipient].battlefield)
                if (current_has_type(b, object, card_type::artifact)) ++with_amount.amount;
        apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_plus_sacrificed) {   // lane T (boast): "2 plus the sacrificed permanent's mana value"
        effect with_amount = instruction;
        with_amount.amount = instruction.amount + entry.cost_sacrificed_mana_value;
        apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_energy_paid) {   // lane T: "deals that much damage"
        effect with_amount = instruction;
        with_amount.amount = progress.energy_paid;
        if (with_amount.amount > 0)
            apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_recipient_hand) {   // "equal to the number of cards in their hand"
        effect with_amount = instruction;
        const int recipient = instruction.target == target_kind::opponent ? 1 - entry.controller : chosen.player_index;
        with_amount.amount = recipient >= 0 ? static_cast<int>(b.players[recipient].hand.size()) : 0;
        if (with_amount.amount > 0)
            apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else if (instruction.amount_is_x || instruction.amount_is_target_mana_value ||
               instruction.amount_is_target_power || instruction.amount_is_moved_mana_value ||
               instruction.amount_is_source_power || instruction.amount_is_count || instruction.filter.uses_x() ||
               instruction.amount_is_colors_spent || instruction.amount_is_event_amount ||
               instruction.amount_is_discarded_nonland || instruction.amount_is_graveyard_types) {
        const auto first = [](const std::vector<int>& values) { return values.empty() ? 0 : std::max(values.front(), 0); };
        effect with_amount = instruction;
        if (with_amount.filter.uses_x()) with_amount.filter = with_amount.filter.with_x(entry.x);   // "mana value X or less"
        with_amount.amount = !instruction.amount_is_x && !instruction.amount_is_target_mana_value &&
                                     !instruction.amount_is_target_power && !instruction.amount_is_moved_mana_value &&
                                     !instruction.amount_is_source_power && !instruction.amount_is_count &&
                                     !instruction.amount_is_colors_spent && !instruction.amount_is_event_amount &&
                                     !instruction.amount_is_discarded_nonland && !instruction.amount_is_graveyard_types
                                 ? instruction.amount
                           : instruction.amount_is_graveyard_types ? graveyard_card_types(b, entry.controller)   // lane X
                           : instruction.amount_is_discarded_card_types ? __builtin_popcount(progress.discarded_types)
                           : instruction.amount_is_discarded_nonland ? progress.discarded_nonland
                           : instruction.amount_is_event_amount     ? entry.event_amount
                           : instruction.amount_is_x                ? entry.x
                           : instruction.amount_is_colors_spent     ? entry.colors_spent
                           : instruction.amount_is_target_power     ? first(progress.target_powers)
                           : instruction.amount_is_moved_mana_value ? progress.moved_mana_value
                           : instruction.amount_is_source_power     ? source_power(b, entry.source_object_id)
                           : instruction.amount_is_count            ? count_controlled(b, entry.controller, instruction.count_filter, entry.source_object_id)
                                                                    : first(progress.target_mana_values);
        with_amount.amount *= instruction.amount_multiplier;
        // "Just beneath the top X cards": X cards stay above it.
        if (instruction.action == effect_action::into_library && instruction.amount_is_x) with_amount.amount += 1;
        apply_effect(b, entry.controller, with_amount, chosen, entry.id, entry.source->card_name);
    } else {
        apply_effect(b, entry.controller, instruction, chosen, entry.id, entry.source->card_name);
    }
    if (instruction.action == effect_action::exile)
        progress.exiled_count = static_cast<int>(std::count_if(exiling.begin(), exiling.end(),
                                                              [&](int id) { return !find_permanent(b, id); }));
    if (instruction.action == effect_action::create_token) {
        progress.created_tokens = b.last_created_tokens;
        // Lane Q (mobilize): "Sacrifice them at the beginning of the next end step".
        if (has_follow_ups(instruction)) {
            std::vector<int> cards;
            for (int id : b.last_created_tokens) cards.push_back(identity_of(b, id));
            track(progress, progress.next_effect - 1, cards);
        }
    }
    apply_follow_ups(b, entry, progress);
    return must_wait();
}

// "You may cast that card": the card this ability's last exile_library_top instruction exiled, cast
// now, as part of the resolution (rule 608.2g). True if resolution has to wait for the answer.
bool resolve_cast_exiled(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    const int id = progress.exiled_cards.empty() ? 0 : progress.exiled_cards.front();
    if (progress.optional_answer) {   // cast (cast_during_resolution), or declined
        progress.did_optional = *progress.optional_answer;
        progress.optional_answer.reset();
        engine_detail::revoke_cast_permissions(b, id);
        return false;
    }
    progress.did_optional = false;
    const auto location = id > 0 ? engine_detail::locate_card(b, id) : std::nullopt;
    // A land can't be cast, and a card that didn't reach exile isn't "that card" any more.
    if (!location || location->area != zone::exile ||
        engine_detail::definition_at(b, *location).has_type(card_type::land))
        return false;
    play_permission_terms terms;
    terms.alternatives = true;
    if (!grant_temporary_cast_permission(b, entry.controller, id, std::nullopt, false, false, terms)) return false;
    optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name,
                                    "cast " + engine_detail::definition_at(b, *location).card_name};
    request.cast_object_id = id;
    progress.choice = std::move(request);
    return true;
}

// Lane Y (Malcolm): "you may cast the discarded card without paying its mana cost": the card the ability's
// last discard put into a graveyard (or, by a replacement, exile), cast now (cast_during_resolution). True
// if resolution has to wait for the answer.
bool resolve_cast_discarded(Battle& b, const stack_entry& entry, resolution_progress& progress,
                            const effect& instruction) {
    int id = 0;
    if (!progress.discarded_cards.empty()) {
        const auto find = [&](const auto& cards) {
            for (const auto& each : cards)
                if (each.identity.id == progress.discarded_cards.front()) id = each.id;
        };
        for (const auto& player : b.players) find(player.graveyard);
        find(b.exile);
    }
    if (progress.optional_answer) {   // cast, or declined
        progress.did_optional = *progress.optional_answer;
        progress.optional_answer.reset();
        if (id > 0) engine_detail::revoke_cast_permissions(b, id);
        return false;
    }
    progress.did_optional = false;
    if (id == 0 || !condition_holds(b, entry, progress, instruction)) return false;
    // A land card can't be cast.
    if (!grant_temporary_cast_permission(b, entry.controller, id, mana_cost{}, false, false, {})) return false;
    optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name,
                                    "cast " + engine_detail::definition_at(b, *engine_detail::locate_card(b, id)).card_name +
                                        " without paying its mana cost"};
    request.cast_object_id = id;
    progress.choice = std::move(request);
    return true;
}

// Lane V, hideaway: "you may play the exiled card without paying its mana cost": the card the
// source's hideaway exiled, if it is still in exile, cast now (cast_during_resolution). True if
// resolution has to wait for the answer.
bool resolve_play_hidden(Battle& b, const stack_entry& entry, resolution_progress& progress,
                         const effect& instruction) {
    if (progress.optional_answer) {   // cast, or declined
        progress.did_optional = *progress.optional_answer;
        progress.optional_answer.reset();
        if (!progress.exiled_cards.empty()) engine_detail::revoke_cast_permissions(b, progress.exiled_cards.back());
        return static_cast<bool>(b.zone_moves);   // a land played may still be entering
    }
    progress.did_optional = false;
    if (!condition_holds(b, entry, progress, instruction)) return false;
    const permanent* source = find_permanent(b, entry.source_object_id);
    // The ability doesn't need its source any more (rule 113.7a): the cards it had hidden are remembered.
    const auto left = b.last_known_hidden.find(entry.source_object_id);
    if (!source && left == b.last_known_hidden.end()) return false;
    const std::vector<int>& hidden_cards = source ? source->hidden_cards : left->second;
    int hidden = 0;
    for (const auto& each : b.exile)
        if (std::find(hidden_cards.begin(), hidden_cards.end(), each.identity.id) != hidden_cards.end())
            hidden = each.id;
    if (hidden == 0) return false;
    // A land may be played only on its player's turn with a land play left (rule 305.2b).
    const bool land = engine_detail::definition_at(b, *engine_detail::locate_card(b, hidden)).has_type(card_type::land);
    if (land && (b.active_player != entry.controller ||
                 b.players[entry.controller].lands_played_this_turn >= land_plays_allowed(b, entry.controller)))
        return false;
    play_permission_terms terms;
    terms.lands = true;
    if (!grant_temporary_cast_permission(b, entry.controller, hidden, mana_cost{}, false, false, terms)) return false;
    progress.exiled_cards = {hidden};
    optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name,
                                    (land ? "play " : "cast ") +
                                        engine_detail::definition_at(b, *engine_detail::locate_card(b, hidden)).card_name +
                                        " without paying its mana cost"};
    request.cast_object_id = hidden;
    progress.choice = std::move(request);
    return true;
}

// Lane W: the exiled cards linked_to_graveyard (the cards exiled with the source) or
// play_marked_exiled (cards an opponent owns with a counter_kind counter on them) chooses among.
std::vector<int> exiled_candidates(const Battle& b, const stack_entry& entry, const effect& instruction) {
    std::vector<int> ids;
    for (const auto& each : b.exile) {
        if (instruction.action == effect_action::linked_to_graveyard) {
            if (std::any_of(b.linked_exiles.begin(), b.linked_exiles.end(), [&](const linked_exile& link) {
                    return link.source_object_id == entry.source_object_id && link.card == each.identity.id &&
                           !link.on_leave && link.until_monarch_opponent_of < 0;
                }))
                ids.push_back(each.id);
            continue;
        }
        const auto marked = b.exile_counters.find(each.id);
        if (each.identity.owner != entry.controller && marked != b.exile_counters.end()) {
            const auto counters = marked->second.find(instruction.counter_kind);
            if (counters != marked->second.end() && counters->second > 0) ids.push_back(each.id);
        }
    }
    return ids;
}

// Lane W: "Put a card exiled with this artifact into its owner's graveyard" and "Choose an exiled
// card an opponent owns with a void counter on it. You may play it this turn without paying its
// mana cost". The controller chooses when there are two or more. True if resolution has to wait.
bool resolve_exiled_choice(Battle& b, const stack_entry& entry, resolution_progress& progress,
                           const effect& instruction) {
    int chosen = 0;
    if (progress.exiled_choice) {
        chosen = *std::exchange(progress.exiled_choice, std::nullopt);
    } else {
        const auto ids = exiled_candidates(b, entry, instruction);
        if (ids.empty()) return false;
        if (ids.size() > 1) {
            engine_detail::start_exiled_card_choice(b, entry.controller, ids);
            return true;
        }
        chosen = ids.front();
    }
    const auto location = engine_detail::locate_card(b, chosen);
    if (!location || location->area != zone::exile) return false;
    if (instruction.action == effect_action::play_marked_exiled) {
        play_permission_terms terms;
        terms.lands = true;   // "play": a land card may be played (with a land play)
        grant_temporary_cast_permission(b, entry.controller, chosen, mana_cost{}, false, false, terms);
        return false;
    }
    // "If it's a land card, ..." reads the card as it was in exile.
    progress.target_card = card_ref{engine_detail::definition_at(b, *location)};
    const int card = engine_detail::identity_at(b, *location).id;
    auto& links = b.linked_exiles;
    links.erase(std::remove_if(links.begin(), links.end(),
                               [&](const linked_exile& link) {
                                   return link.source_object_id == entry.source_object_id && link.card == card;
                               }),
                links.end());
    engine_detail::move_card(b, chosen, {zone::graveyard});
    return false;
}

// Lane U: cascade's last step: the cards it exiled that are still in exile go on the bottom of
// their owner's library in a random order.
void cascade_to_bottom(Battle& b, resolution_progress& progress) {
    std::vector<int> still;
    for (int id : progress.exiled_cards)
        if (const auto location = engine_detail::locate_card(b, id); location && location->area == zone::exile)
            still.push_back(id);
    progress.exiled_cards.clear();
    engine_rng::shuffle(still, b.rng);
    for (int id : still) {
        zone_destination bottom{zone::library};
        bottom.library_bottom = true;
        bottom.library_random = still.size() > 1;
        engine_detail::move_card(b, id, bottom);
    }
}

// MTGO cube (Exhume): "each player puts a creature card from their graveyard onto the battlefield": the active player
// chooses first, and they enter together. True if resolution has to wait.
bool resolve_exhume(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    (void)entry;
    if (!progress.picking) {
        progress.picking = true;
        progress.picked.clear();
        progress.times_paid = 0;   // how many players have chosen
    }
    if (progress.exiled_choice) {
        progress.picked.push_back(*std::exchange(progress.exiled_choice, std::nullopt));
        ++progress.times_paid;
    }
    while (progress.times_paid < 2) {
        const int player = progress.times_paid == 0 ? b.active_player : 1 - b.active_player;
        std::vector<int> ids;
        for (const auto& each : b.players[player].graveyard)
            if (each.source->has_type(card_type::creature)) ids.push_back(each.id);
        if (ids.size() > 1) {
            engine_detail::start_exiled_card_choice(b, player, ids, "onto the battlefield");
            return true;
        }
        if (ids.size() == 1) progress.picked.push_back(ids.front());
        ++progress.times_paid;
    }
    std::vector<zone_move> moves;
    for (int id : progress.picked)
        if (const auto location = engine_detail::locate_card(b, id); location && location->area == zone::graveyard)
            moves.push_back({id, {zone::battlefield, location->player}});
    progress.picking = false;
    progress.picked.clear();
    progress.times_paid = 0;
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    return false;
}

// MTGO cube (Expressive Iteration): the top three cards: one into hand, one on the bottom, one exiled, which may be
// played this turn; with fewer cards, as many of those as there are, in that order. True if resolution has to wait.
bool resolve_split_top_three(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    const int player = entry.controller;
    auto& library = b.players[player].library;
    if (!progress.picking) {
        progress.picking = true;
        progress.picked.clear();
    }
    if (progress.exiled_choice) progress.picked.push_back(*std::exchange(progress.exiled_choice, std::nullopt));
    std::vector<int> left;
    int looked = 0;
    for (auto it = library.rbegin(); it != library.rend() && looked < 3; ++it, ++looked)
        if (std::count(progress.picked.begin(), progress.picked.end(), it->id) == 0) left.push_back(it->id);
    if (left.size() > 1) {
        engine_detail::start_exiled_card_choice(b, player, left, progress.picked.empty() ? "into your hand" : "on the bottom of your library");
        return true;
    }
    progress.picked.insert(progress.picked.end(), left.begin(), left.end());
    const auto picked = std::exchange(progress.picked, {});
    progress.picking = false;
    if (picked.size() > 1) {
        const auto found = std::find_if(library.begin(), library.end(), [&](const auto& each) { return each.id == picked[1]; });
        std::rotate(library.begin(), found, found + 1);
        // Its owner knows where it is; the opponent no longer does, if they did.
        b.players[player].library_seen_by[player].push_back(picked[1]);
        auto& known = b.players[player].library_seen_by[1 - player];
        for (int id : picked) known.erase(std::remove(known.begin(), known.end(), id), known.end());
    }
    if (picked.size() > 2)
        if (const auto exiled = engine_detail::move_card(b, picked[2], {zone::exile})) {
            play_permission_terms terms;
            terms.lands = terms.alternatives = true;
            grant_temporary_cast_permission(b, player, *exiled, std::nullopt, false, false, terms);
        }
    if (!picked.empty()) engine_detail::move_card(b, picked[0], {zone::hand});
    return false;
}

// MTGO cube (Overlord of the Balemurk): "you may return a non-Avatar creature card or a planeswalker card from your
// graveyard to your hand". True if it has to wait.
bool resolve_graveyard_choice(Battle& b, const stack_entry& entry, resolution_progress& progress, const effect& instruction) {
    if (!progress.exiled_choice) {
        std::vector<int> ids{0};
        for (const auto& each : b.players[entry.controller].graveyard)
            if (matches_filter(instruction.count_filter, painted_subject(b, each.source, entry.controller), entry.controller))
                ids.push_back(each.id);
        if (ids.size() < 2) return false;
        engine_detail::start_exiled_card_choice(b, entry.controller, ids, "into your hand");
        return true;
    }
    const int chosen = *std::exchange(progress.exiled_choice, std::nullopt);
    if (const auto location = engine_detail::locate_card(b, chosen); chosen > 0 && location && location->area == zone::graveyard)
        engine_detail::move_card(b, chosen, {zone::hand});
    return false;
}

// MTGO cube (Beseech the Mirror). True if it has to wait.
bool resolve_cast_or_take(Battle& b, const stack_entry& entry, resolution_progress& progress, const effect& instruction) {
    int id = 0;
    for (const auto& each : b.exile)
        if (each.identity.id == progress.searched_card) id = each.id;
    if (progress.optional_answer) {
        const bool cast = *std::exchange(progress.optional_answer, std::nullopt);
        if (id > 0) engine_detail::revoke_cast_permissions(b, id);
        if (cast) return false;
    } else if (id > 0 && entry.kicked) {
        const card& found = engine_detail::definition_at(b, *engine_detail::locate_card(b, id));
        const auto cheap = [&](const card& face) {
            return !face.has_type(card_type::land) && face.mana_value() <= instruction.amount;
        };
        play_permission_terms terms;
        terms.most_mana_value = instruction.amount;
        const bool other = found.face_card && (found.face == face_kind::adventure || castable_back(found.face));
        if ((cheap(found) || found.face == face_kind::split || (other && cheap(*found.face_card))) &&
            grant_temporary_cast_permission(b, entry.controller, id, mana_cost{}, false, false, terms)) {
            optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name,
                                            "cast " + found.card_name + " without paying its mana cost"};
            request.cast_object_id = id;
            progress.choice = std::move(request);
            return true;
        }
    }
    if (id > 0) engine_detail::move_card(b, id, {zone::hand});
    return false;
}

// MTGO cube (Bilbo): "you may cast an artifact, instant, or sorcery spell from your graveyard", as part of the
// resolution. True if it has to wait.
bool resolve_cast_from_graveyard(Battle& b, const stack_entry& entry, resolution_progress& progress, const effect& instruction) {
    if (progress.optional_answer) {   // cast, or declined
        progress.did_optional = *progress.optional_answer;
        progress.optional_answer.reset();
        if (!progress.picked.empty()) engine_detail::revoke_cast_permissions(b, progress.picked.front());
        progress.picked.clear();
        return false;
    }
    progress.did_optional = false;
    std::vector<card_type> types;
    for (const auto& each : instruction.count_filter.alternatives) types.insert(types.end(), each.types.begin(), each.types.end());
    const auto fits = [&](const card& each) {
        return !each.has_type(card_type::land) &&
               std::any_of(types.begin(), types.end(), [&](card_type type) { return each.has_type(type); });
    };
    int chosen = 0;
    if (progress.exiled_choice) {
        chosen = *std::exchange(progress.exiled_choice, std::nullopt);
        if (chosen == 0) return false;
    } else {
        std::vector<int> ids{0};
        for (const auto& each : b.players[entry.controller].graveyard) {
            const card& front = each.source;
            const bool other = front.face_card && (front.face == face_kind::adventure || castable_back(front.face));
            if (fits(front) || (other && fits(*front.face_card))) ids.push_back(each.id);
        }
        if (ids.size() < 2) return false;
        if (ids.size() > 2) {
            engine_detail::start_exiled_card_choice(b, entry.controller, ids, "to cast");
            return true;
        }
        chosen = ids.back();
    }
    const auto location = engine_detail::locate_card(b, chosen);
    if (!location || location->area != zone::graveyard) return false;
    const card& definition = engine_detail::definition_at(b, *location);
    play_permission_terms terms;
    terms.alternatives = true;
    terms.types = types;
    // "If an instant or sorcery spell cast this way would be put into your graveyard, exile it instead."
    const bool exiles = !definition.has_type(card_type::artifact);
    terms.only_graveyard_exiled = exiles;
    if (!grant_temporary_cast_permission(b, entry.controller, chosen, std::nullopt, exiles, false, terms)) return false;
    progress.picked = {chosen};
    optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name,
                                    "cast " + definition.card_name + " from your graveyard"};
    request.cast_object_id = chosen;
    progress.choice = std::move(request);
    return true;
}

// Lane U: cascade (rule 702.85a): exile cards from the top of the controller's library until a
// nonland card with lesser mana value than the source is exiled; they may cast it without paying
// its mana cost, as part of the resolution (cast_during_resolution); then the rest go on the bottom
// in a random order. True if resolution has to wait for the answer.
// Lane Y (Etali): "each player exiles cards from the top of their library until they exile a nonland card. You may cast
// any number of spells from among the nonland cards exiled this way". True if resolution has to wait.
bool resolve_exile_until_nonland(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    bool chosen = false;
    if (!progress.picking) {
        progress.picking = true;
        progress.picked.clear();
        for (int player : {b.active_player, 1 - b.active_player}) {
            auto& library = b.players[player].library;
            for (bool found = false; !found && !library.empty();) {
                found = !library.back().source->has_type(card_type::land);
                const auto moved = engine_detail::move_card(b, library.back().id, zone_destination{zone::exile});
                if (!moved) break;
                if (found) progress.picked.push_back(*moved);
            }
        }
    } else if (progress.optional_answer) {   // the card asked about was cast, or declined
        progress.optional_answer.reset();
        if (!progress.picked.empty()) {
            engine_detail::revoke_cast_permissions(b, progress.picked.front());
            progress.picked.erase(progress.picked.begin());
        }
    } else if (progress.exiled_choice) {   // which one to cast next (0: no more)
        const int next = *std::exchange(progress.exiled_choice, std::nullopt);
        const auto found = std::find(progress.picked.begin(), progress.picked.end(), next);
        if (found == progress.picked.end()) progress.picked.clear();
        else std::iter_swap(progress.picked.begin(), found);
        chosen = true;
    }
    // "Any number of spells", in the order they choose: with two or more left, which one is next.
    if (!chosen) {
        std::vector<int> ids{0};
        for (int id : progress.picked)
            if (const auto location = engine_detail::locate_card(b, id); location && location->area == zone::exile)
                ids.push_back(id);
        if (ids.size() > 2) {
            engine_detail::start_exiled_card_choice(b, entry.controller, ids);
            return true;
        }
    }
    while (!progress.picked.empty()) {
        const int id = progress.picked.front();
        const auto location = engine_detail::locate_card(b, id);
        if (location && location->area == zone::exile &&
            grant_temporary_cast_permission(b, entry.controller, id, mana_cost{}, false, false, {})) {
            optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name,
                                            "cast " + engine_detail::definition_at(b, *location).card_name +
                                                " without paying its mana cost"};
            request.cast_object_id = id;
            progress.choice = std::move(request);
            return true;
        }
        progress.picked.erase(progress.picked.begin());
    }
    progress.picking = false;
    return false;
}
// Asks whether to cast this exiled card now (for `cost`, or its own). False if it can't be cast at all.
bool offer_cast(Battle& b, const stack_entry& entry, resolution_progress& progress, int id, const std::optional<mana_cost>& cost,
                const std::string& what) {
    play_permission_terms terms;
    terms.alternatives = !cost;   // an alternative cost may be paid instead of its own (rule 118.9a)
    if (!grant_temporary_cast_permission(b, entry.controller, id, cost, false, false, terms)) return false;
    progress.picked = {id};
    optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name, what};
    request.cast_object_id = id;
    progress.choice = std::move(request);
    return true;
}

// MTGO cube (Crabomination): "target opponent exiles the top card of their library, a card at random from their
// graveyard, and a card at random from their hand. You may cast a spell from among cards exiled this way without
// paying its mana cost." True if resolution has to wait.
bool resolve_exile_three(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    if (!progress.picking) {
        progress.picking = true;
        progress.picked.clear();
        const auto& opponent = b.players[1 - entry.controller];
        std::vector<zone_move> moves;
        const auto take = [&](const card_instance& each) {
            moves.push_back({each.id, {zone::exile}});
            progress.picked.push_back(each.identity.id);   // the cards, until one is chosen
        };
        if (!opponent.library.empty()) take(opponent.library.back());
        for (const auto* cards : {&opponent.graveyard, &opponent.hand}) {
            std::vector<std::size_t> at(cards->size());
            for (std::size_t i = 0; i < at.size(); ++i) at[i] = i;
            engine_rng::shuffle(at, b.rng);
            if (!at.empty()) take((*cards)[at.front()]);
        }
        if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
        if (b.step == turn_step::game_over || engine_detail::pending_game_event(b)) return true;
    } else if (progress.optional_answer) {   // cast, or declined
        progress.optional_answer.reset();
        if (!progress.picked.empty()) engine_detail::revoke_cast_permissions(b, progress.picked.front());
        progress.picked.clear();
        progress.picking = false;
        return false;
    }
    int chosen = 0;
    if (progress.exiled_choice) {
        chosen = *std::exchange(progress.exiled_choice, std::nullopt);
    } else {
        std::vector<int> ids{0};
        for (const auto& each : b.exile)
            if (std::count(progress.picked.begin(), progress.picked.end(), each.identity.id) &&
                !each.source->has_type(card_type::land))
                ids.push_back(each.id);
        if (ids.size() > 2) {
            engine_detail::start_exiled_card_choice(b, entry.controller, ids, "to cast");
            return true;
        }
        chosen = ids.back();
    }
    if (const auto at = engine_detail::locate_card(b, chosen); chosen != 0 && at && at->area == zone::exile &&
        offer_cast(b, entry, progress, chosen, mana_cost{},
                   "cast " + engine_detail::definition_at(b, *at).card_name + " without paying its mana cost"))
        return true;
    progress.picked.clear();
    progress.picking = false;
    return false;
}

// MTGO cube (Q): "Create a copy of this card. You may cast the copy." The copy is made in exile (rule 707.12) as a card
// that is no more than a token is: it ceases to exist unless it is on the stack or the battlefield. True if resolution
// has to wait.
bool resolve_cast_copy(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    if (progress.optional_answer) {   // cast, or declined
        progress.optional_answer.reset();
        const int copy = progress.picked.empty() ? 0 : progress.picked.front();
        engine_detail::revoke_cast_permissions(b, copy);
        b.exile.erase(std::remove_if(b.exile.begin(), b.exile.end(), [copy](const card_instance& each) { return each.id == copy; }),
                      b.exile.end());
        progress.picked.clear();
        return false;
    }
    const auto at = engine_detail::locate_card(b, entry.hand_card_id);
    if (!at || at->area != zone::exile) return false;
    card copy = engine_detail::definition_at(b, *at);
    copy.token = true;
    const std::string name = copy.card_name;
    const int id = b.next_object_id++;
    b.exile.push_back({card_ref{std::move(copy)}, id, {b.next_card_id++, entry.controller}});
    if (offer_cast(b, entry, progress, id, std::nullopt, "cast a copy of " + name)) return true;
    b.exile.pop_back();
    return false;
}

bool resolve_cascade(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    if (progress.optional_answer) {   // cast, or declined
        progress.did_optional = *progress.optional_answer;
        progress.optional_answer.reset();
        if (!progress.exiled_cards.empty()) engine_detail::revoke_cast_permissions(b, progress.exiled_cards.back());
        cascade_to_bottom(b, progress);
        return false;
    }
    const int player = entry.controller;
    const int limit = entry.source->mana_value() + entry.x * entry.source->cost.x_count;
    auto& library = b.players[player].library;
    progress.exiled_cards.clear();
    int hit = 0;
    while (!library.empty()) {
        const card& top = library.back().source;
        const bool found = !top.has_type(card_type::land) && top.mana_value() < limit;
        const auto moved = engine_detail::move_card(b, library.back().id, zone_destination{zone::exile});
        if (!moved) break;
        progress.exiled_cards.push_back(*moved);
        if (found) {
            hit = *moved;
            break;
        }
    }
    play_permission_terms lesser;
    lesser.most_mana_value = limit - 1;   // whichever face or half they cast (rule 702.85a)
    if (hit > 0 && grant_temporary_cast_permission(b, player, hit, mana_cost{}, false, false, lesser)) {
        optional_choice_request request{b.priority.next_search_id++, player, entry.source->card_name,
                                        "cast " + engine_detail::definition_at(b, *engine_detail::locate_card(b, hit)).card_name +
                                            " without paying its mana cost"};
        request.cast_object_id = hit;
        progress.choice = std::move(request);
        return true;
    }
    cascade_to_bottom(b, progress);
    return false;
}

// Lane U: miracle (rule 702.94a): the drawn card, if it is still in its owner's hand, may be cast
// for its miracle cost as the trigger resolves (cast_during_resolution). True while it asks.
bool resolve_miracle(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    const int card_id = entry.event_object_id;
    if (progress.optional_answer) {   // cast, or declined
        progress.did_optional = *progress.optional_answer;
        progress.optional_answer.reset();
        engine_detail::revoke_cast_permissions(b, card_id);
        return false;
    }
    const auto location = engine_detail::locate_card(b, card_id);
    if (!location || location->area != zone::hand || location->player != entry.controller) return false;
    const card& drawn = b.players[entry.controller].hand[location->index].source;
    const auto miracle = std::find_if(drawn.cost_options.begin(), drawn.cost_options.end(),
                                      [](const cost_option& option) { return option.kind == cost_option_kind::miracle; });
    if (miracle == drawn.cost_options.end() ||
        !grant_temporary_cast_permission(b, entry.controller, card_id, miracle->mana, false, false, {}))
        return false;
    optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name,
                                    "cast " + drawn.card_name + " for its miracle cost"};
    request.cast_object_id = card_id;
    progress.choice = std::move(request);
    return true;
}

// separate_piles after the controller has separated them: the player chooses a pile and sacrifices
// every permanent in it. True if resolution has to wait.
bool continue_piles(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    const int player = progress.pile_player;
    const auto& field = b.players[player].battlefield;
    if (progress.pile_stage == 1) {
        std::string first;
        for (int id : progress.pile)
            if (const permanent* object = find_permanent(b, id))
                first += (first.empty() ? "" : ", ") + object->source->card_name;
        progress.pile_stage = 2;
        progress.choice = optional_choice_request{
            b.priority.next_search_id++, player, entry.source->card_name,
            "sacrifice the first pile (" + (first.empty() ? std::string("no permanents") : first) +
                ") rather than the other"};
        return true;
    }
    const bool first_pile = progress.optional_answer.value_or(true);
    progress.optional_answer.reset();
    progress.pile_stage = 0;
    std::vector<zone_move> moves;
    if (!cant_be_forced(b, player, entry.controller))   // Tamiyo
    for (const auto& object : field) {
        const bool in_first = std::find(progress.pile.begin(), progress.pile.end(), object.id) != progress.pile.end();
        if (in_first == first_pile) moves.push_back({object.id, engine_detail::sacrifice_destination()});
    }
    progress.pile.clear();
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    return b.step == turn_step::game_over || engine_detail::pending_game_event(b);
}

// `resolved`: false if it didn't resolve (every target illegal): an adventure then goes to the
// graveyard (rule 715.4).
void finish_resolution(Battle& b, const stack_entry& entry, bool resolved) {
    const bool to_library = b.priority.resolving && b.priority.resolving->spell_to_library;
    const bool to_exile = b.priority.resolving && b.priority.resolving->spell_to_exile;
    b.priority.resolving.reset();
    if (entry.kind == stack_entry_kind::spell) {
        // A permanent spell that doesn't resolve (an Aura whose target is illegal) goes to its
        // owner's graveyard (rule 608.3b).
        zone_destination destination = entry.source->is_permanent() && resolved
            ? zone_destination{zone::battlefield, entry.controller}
            : zone_destination{zone::graveyard};
        // Buyback (rule 702.27a): a spell that resolves goes to its owner's hand instead.
        if (entry.bought_back && resolved) destination = zone_destination{zone::hand};
        if (to_library) destination = zone_destination{zone::library};
        if (to_exile) destination = zone_destination{zone::exile};
        destination.x = entry.x;
        destination.bestowed = entry.source->bestowed && resolved && !entry.copy;   // lane Y
        destination.evoked = entry.evoked;
        destination.colors_spent = entry.colors_spent;
        destination.dashed = entry.dashed;
        destination.warped = entry.warped;   // lane U
        destination.time_counters = entry.time_counters;   // MTGO cube: impending
        destination.kicked = entry.kicked;   // lane T
        destination.was_cast = !entry.copy;   // lane U: "if you cast it"
        destination.mana_spent = entry.mana_spent;   // MTGO cube
        destination.delved_spells = entry.delved_spells;
        destination.escaped = entry.escaped;
        destination.transformed = entry.back_face;
        const int owner = entry.physical_card ? entry.physical_card->owner : entry.controller;
        // A copy ceases to exist instead (rule 707.10a: start_moves removes it).
        if (entry.copy && entry.source->is_permanent() && resolved) {
            // A copy of a permanent spell becomes a token as it resolves (rule 608.3f): a token with
            // the spell's characteristics, which enters without being "created".
            // (Lane Y: a copy of a bestowed spell simply becomes the creature.)
            card as_token = entry.source->bestowed ? entry.whole_card : entry.source;
            as_token.token = true;
            const int controller = entry.controller;
            engine_detail::move_card(b, entry.id, destination);
            engine_detail::create_tokens(b, controller, card_ref{std::move(as_token)}, 1, false, false, false);
        } else if (entry.adventure && !to_library && !to_exile && resolved) {
            // Exiled instead; its caster may cast the creature while it stays there (rule 715.4).
            const int caster = entry.controller;
            const auto id = engine_detail::move_card(b, entry.id, zone_destination{zone::exile});
            play_permission_terms creature;
            creature.front_only = true;
            creature.alternatives = true;
            if (id) grant_temporary_cast_permission(b, caster, *id, std::nullopt, false, true, creature);
        } else {
            // The entry is gone once the spell has moved.
            const card_ref source = entry.source;
            const int controller = entry.controller;
            const bool dashed = entry.dashed;
            const bool warped = entry.warped;   // lane U
            const bool hasty = entry.gains_haste;   // lane Y
            const bool cleanup_sacrifice = entry.without_sorcery_timing && resolved;
            const std::optional<stack_target> enchanted = resolved && enchant_row(entry.source) && !entry.targets.empty()
                ? std::optional<stack_target>{entry.targets.front()}
                : std::nullopt;
            if (destination.area == zone::battlefield)
                destination.spell = std::make_shared<const engine_detail::permanent_spell>(
                    engine_detail::permanent_spell{source, controller, dashed, warped, hasty, cleanup_sacrifice, enchanted});
            engine_detail::move_card(b, entry.id, destination);
        }
        if (to_library) engine_detail::shuffle_library(b, owner);
    } else {
        b.priority.stack.pop_back();
    }
    engine_detail::grant_priority(b, b.active_player);
}
}
void engine_detail::finish_permanent_spell(Battle& b, int object_id, const permanent_spell& spell) {
    if (!find_permanent(b, object_id)) return;
    // An Aura spell enters attached to its target (rule 303.4a).
    if (spell.enchanted) attach_resolved_aura(b, object_id, *spell.enchanted);
    const auto& rows = spell.source->effects;
    // The delayed row the loader added for this keyword, as a trigger about this permanent.
    const auto schedule = [&](auto&& wanted, auto&&... step) {
        const auto row = std::find_if(rows.begin(), rows.end(), wanted);
        if (row != rows.end())
            b.delayed_triggers.push_back({spell.source, spell.controller, row->ability_index, object_id, object_id, step...});
    };
    // flash_sacrifice cast at instant speed: "sacrifices it at the beginning of the next cleanup step".
    if (spell.cleanup_sacrifice)
        schedule([](const effect& row) {
            return row.event == effect_event::delayed && row.action == effect_action::sacrifice_it &&
                   row.delay_step == trigger_step::cleanup;
        }, trigger_step::cleanup);
    if (spell.gains_haste) {   // lane Y (Arena of Glory): "it gains haste until end of turn"
        continuous_effect gains;
        gains.target_id = object_id;
        gains.change.operation = continuous_operation::grant_keyword;
        gains.change.ability = keyword::haste;
        add_continuous_effect(b, gains);
    }
    // Dash: "return the permanent this spell becomes to its owner's hand at the beginning of the next
    // end step" (rule 702.109a).
    if (spell.dashed) schedule([](const effect& row) { return row.action == effect_action::return_it_to_hand; });
    // Lane U: warp: "exile it at the beginning of the next end step" (rule 702.185a).
    if (spell.warped) schedule([](const effect& row) { return row.action == effect_action::warp_exile; });
}

void engine_detail::resolve_top(Battle& b) {
    const auto& entry = b.priority.stack.back();
    if (entry.kind == stack_entry_kind::spell && entry.source->is_permanent()) {
        // An Aura spell with an illegal target doesn't resolve (rule 608.3b).
        bool legal = true;
        if (enchant_row(entry.source)) {
            const auto specs = targets_needed(entry.source, effect_event::cast, 1);
            legal = specs.size() == entry.targets.size();
            for (std::size_t i = 0; legal && i < specs.size(); ++i)
                legal = is_valid_target(b, specs[i], locate_target(b, entry.targets[i]), entry.controller);
        }
        if (!legal && entry.source->bestowed) {   // lane Y: it resolves as a creature spell instead (702.103e)
            auto& spell = b.priority.stack.back();
            spell.source = spell.whole_card;
            spell.whole_card = card_ref{};
            spell.spliced = false;
            spell.targets.clear();
            legal = true;
        }
        finish_resolution(b, entry, legal);
        return;
    }

    const auto specs = targets_needed(entry.source, entry.event, entry.ability_index, entry.source_object_id,
                                      entry.modes, engine_detail::counted_targets(entry));
    if (specs.size() != entry.targets.size()) {
        finish_resolution(b, entry, true);
        return;
    }
    resolution_progress progress;
    progress.order = instruction_order(entry.source, entry.event, entry.ability_index, entry.modes);
    progress.legal_targets.reserve(specs.size());
    bool any_chosen = false;
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const bool chosen = !no_target(entry.targets[i]);
        any_chosen = any_chosen || chosen;
        const auto located = locate_target(b, entry.targets[i]);
        progress.legal_targets.push_back(chosen && is_valid_target(b, specs[i], located, entry.controller));
        progress.target_mana_values.push_back(target_mana_value(b, entry.targets[i]));
        progress.target_powers.push_back(target_power(b, entry.targets[i]));
        if (const int id = entry.targets[i].graveyard_id; !progress.target_card && id > 0)
            if (const auto location = engine_detail::locate_card(b, id))
                progress.target_card = card_ref{engine_detail::definition_at(b, *location)};   // a snapshot
    }
    // It doesn't resolve if every target it chose is now illegal (rule 608.2b). With "up to" targets
    // it may have chosen none, and then it resolves.
    if (any_chosen && std::none_of(progress.legal_targets.begin(), progress.legal_targets.end(),
                                   [](bool legal) { return legal; })) {
        finish_resolution(b, entry, false);
        return;
    }
    // "If this is the second time this ability has resolved this turn": it is resolving now. (Spells
    // are counted too; the loader keeps the condition to abilities.)
    auto& counts = b.ability_resolutions;
    auto found = std::find_if(counts.begin(), counts.end(), [&](const ability_resolution_count& each) {
        return each.source_object_id == entry.source_object_id && each.event == entry.event &&
               each.ability_index == entry.ability_index;
    });
    if (found == counts.end())
        found = counts.insert(counts.end(), {entry.source_object_id, entry.event, entry.ability_index, 0});
    progress.resolution_number = ++found->count;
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
    if (!progress.ward_discard && (!progress.players_left.empty() || !progress.held_objects.empty()) &&
        continue_per_player(b, entry, progress))
        return;
    if (progress.pile_stage != 0 && continue_piles(b, entry, progress)) return;
    while (progress.next_effect < progress.order.size()) {
        const effect& instruction = entry.source->effects[progress.order[progress.next_effect]];
        if (instruction.divided) {
            // Each legal target gets its share at the same time; an illegal one's share isn't dealt
            // (rule 608.2b). Without a division its one target, if chosen, gets everything.
            ++progress.next_effect;
            const int total = instruction.amount_is_x ? entry.x : instruction.amount;
            std::vector<damage_hit> hits;
            for (std::size_t n = 0; n < std::max<std::size_t>(entry.division.size(), 1); ++n) {
                const auto at = progress.next_target++;
                if (!progress.legal_targets[at]) continue;
                if (const auto recipient = capture_damage_recipient(b, locate_target(b, entry.targets[at])))
                    hits.push_back({*recipient, entry.division.empty() ? total : entry.division[n], entry.id,
                                    entry.source->card_name});
            }
            deal_damage(b, std::move(hits));
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::copy_spell || instruction.action == effect_action::copy_trigger) {
            if (resolve_copy_spell(b, entry, progress, instruction)) return;
            if (instruction.target == target_kind::spell || instruction.target == target_kind::ability)
                ++progress.next_target;   // lane U (Lutri), lane Y
            ++progress.next_effect;
            continue;
        }
        if (instruction.action == effect_action::miracle) {   // lane U
            if (resolve_miracle(b, entry, progress)) return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::cascade) {   // lane U
            if (resolve_cascade(b, entry, progress)) return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::cast_discarded) {   // lane Y
            if (resolve_cast_discarded(b, entry, progress, instruction)) return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::play_hidden) {   // lane V
            if (resolve_play_hidden(b, entry, progress, instruction)) return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::linked_to_graveyard ||
            instruction.action == effect_action::play_marked_exiled) {   // lane W
            if (resolve_exiled_choice(b, entry, progress, instruction)) return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::exhume || instruction.action == effect_action::split_top_three ||
            instruction.action == effect_action::cast_from_own_graveyard) {   // MTGO cube
            if (instruction.action == effect_action::exhume             ? resolve_exhume(b, entry, progress)
                : instruction.action == effect_action::split_top_three ? resolve_split_top_three(b, entry, progress)
                                                                          : resolve_cast_from_graveyard(b, entry, progress, instruction))
                return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::graveyard_choice_to_hand ||
            instruction.action == effect_action::cast_or_take_searched) {   // MTGO cube
            if (instruction.action == effect_action::cast_or_take_searched
                    ? resolve_cast_or_take(b, entry, progress, instruction)
                    : resolve_graveyard_choice(b, entry, progress, instruction))
                return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::exile_three_cast_one ||
            instruction.action == effect_action::cast_copy_of_this) {   // MTGO cube
            if (instruction.action == effect_action::cast_copy_of_this ? resolve_cast_copy(b, entry, progress)
                                                                       : resolve_exile_three(b, entry, progress))
                return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::exile_until_nonland_cast) {   // lane Y (Etali)
            if (resolve_exile_until_nonland(b, entry, progress)) return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::linked_to_battlefield && instruction.linked_one &&
            !progress.exiled_choice) {   // lane Y (Emperor of Bones): which one
            std::vector<int> ids;
            for (const auto& link : b.linked_exiles)
                if (link.source_object_id == entry.source_object_id && !link.on_leave)
                    for (const auto& each : b.exile)
                        if (each.identity.id == link.card &&
                            matches_filter(instruction.card_choice(), painted_subject(b, each.source, entry.controller),
                                           entry.controller))
                            ids.push_back(each.id);
            if (ids.size() > 1) {
                start_exiled_card_choice(b, entry.controller, ids);
                return;
            }
        }
        if (instruction.action == effect_action::exile_hand_or_chosen) {   // lane Y (Cloak and Dagger)
            const int opponent = 1 - entry.controller;
            if (!progress.exiled_choice) {
                if (progress.legal_targets.empty() || progress.legal_targets.front())
                    reveal_hand(b, entry.controller, opponent);
                std::vector<int> ids{0};
                for (const auto& each : b.players[opponent].hand)
                    if (!each.source->has_type(card_type::land)) ids.push_back(each.id);
                // Each part of it is about a target (its first is the opponent): an illegal one is left alone.
                if (!progress.legal_targets.empty() && !progress.legal_targets.front()) ids.resize(1);
                if (progress.exchange_first && find_permanent(b, *progress.exchange_first))
                    ids.push_back(*progress.exchange_first);
                if (ids.size() > 1) {
                    start_exiled_card_choice(b, entry.controller, ids);
                    return;
                }
            }
            ++progress.next_effect;
            const int picked = std::exchange(progress.exiled_choice, std::nullopt).value_or(0);
            // "Until Cloak and Dagger leave the battlefield": nothing if they already have (rule 611.2b).
            if (picked != 0 && find_permanent(b, entry.source_object_id)) {
                const zone from = find_permanent(b, picked) ? zone::battlefield : zone::hand;
                b.linked_exiles.push_back({entry.source_object_id, identity_of(b, picked), from, true});
                move_card(b, picked, {zone::exile});
                if (b.step == turn_step::game_over || pending_game_event(b)) return;
            }
            continue;
        }
        if (instruction.action == effect_action::widow_exile) {   // lane Y (Black Widow)
            if (!progress.picking) {
                progress.picking = true;
                progress.picked.clear();
                auto& library = b.players[1 - entry.controller].library;
                for (bool found = false; !found && !library.empty();) {
                    found = !library.back().source->has_type(card_type::land);
                    const auto moved = move_card(b, library.back().id, zone_destination{zone::exile});
                    if (!moved) break;
                    if (found) progress.picked.push_back(*moved);
                }
                if (b.step == turn_step::game_over || pending_game_event(b)) return;
            }
            permanent* source = find_permanent(b, entry.source_object_id);
            if (source && !progress.optional_answer) {
                progress.choice = optional_choice_request{b.priority.next_search_id++, entry.controller,
                    entry.source->card_name, "put a +1/+1 counter on it (no: you may cast the exiled card this turn)"};
                return;
            }
            const bool counter = progress.optional_answer.value_or(false);
            progress.optional_answer.reset();
            progress.picking = false;
            if (counter && source) {
                ++source->counters["+1/+1"];
            } else if (!progress.picked.empty()) {
                play_permission_terms terms;
                terms.any_mana = true;
                terms.alternatives = true;   // it sets no cost, so an alternative one may be paid (rule 118.9a)
                grant_temporary_cast_permission(b, entry.controller, progress.picked.front(), std::nullopt, false, false,
                                                terms);
            }
            ++progress.next_effect;
            continue;
        }
        if (instruction.action == effect_action::name_card_reveal) {   // lane Y (Tamiyo)
            Player& player = b.players[entry.controller];
            if (!progress.exiled_choice) {
                std::map<std::string, int> names;   // by name, so the order tells nothing
                const auto offer = [&](const auto& objects) {
                    for (const auto& each : objects) {
                        const card* named = &*each.source;
                        if constexpr (std::is_same_v<std::decay_t<decltype(each)>, permanent>)
                            if (each.manifested) {   // it has no name; its controller knows the card
                                if (each.controller != entry.controller) continue;
                                named = &*each.whole_card;
                            }
                        if (each.identity.owner == entry.controller && !named->token &&
                            !named->has_type(card_type::land))
                            names.emplace(named->card_name, each.id);
                    }
                };
                offer(player.hand);
                offer(player.graveyard);
                offer(b.exile);
                offer(b.players[0].battlefield);
                offer(b.players[1].battlefield);
                offer(player.library);
                std::vector<int> ids;
                for (const auto& [name, id] : names) ids.push_back(id);
                if (!ids.empty()) {
                    ids.push_back(0);
                    start_exiled_card_choice(b, entry.controller, ids);
                    b.pending_event_choice->options.back().description = "any other name";
                    return;
                }
            }
            const int named_id = std::exchange(progress.exiled_choice, std::nullopt).value_or(0);
            const auto location = locate_card(b, named_id);
            const permanent* hidden = find_permanent(b, named_id);
            const std::string name = !location ? std::string{}
                                     : hidden && hidden->manifested ? hidden->whole_card->card_name
                                                                    : definition_at(b, *location).card_name;
            ++progress.next_effect;
            std::vector<zone_move> moves;
            std::vector<int> taken;
            for (auto it = player.library.rbegin(); it != player.library.rend() &&
                                                    static_cast<int>(moves.size()) < instruction.amount; ++it) {
                const bool match = it->source->card_name == name;
                if (match) taken.push_back(it->identity.id);
                moves.push_back({it->id, {match ? zone::hand : zone::graveyard}});
            }
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            for (const auto& each : player.hand)   // everyone saw them
                if (std::find(taken.begin(), taken.end(), each.identity.id) != taken.end())
                    player.hand_seen_by_opponent.push_back(each.id);
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::manifest_dread) {   // lane Y (rule 701.60a)
            const auto& library = b.players[entry.controller].library;
            std::vector<int> ids;
            for (auto it = library.rbegin(); it != library.rend() && ids.size() < 2; ++it) ids.push_back(it->id);
            if (ids.size() > 1 && !progress.exiled_choice) {
                start_exiled_card_choice(b, entry.controller, ids);
                return;
            }
            ++progress.next_effect;
            if (ids.empty()) continue;
            const int picked = std::exchange(progress.exiled_choice, std::nullopt).value_or(ids.front());
            std::vector<zone_move> moves;
            for (int id : ids) {
                zone_destination to{id == picked ? zone::battlefield : zone::graveyard};
                if (id == picked) {
                    to.controller = entry.controller;
                    to.face_down = true;
                }
                moves.push_back({id, to});
            }
            move_cards_simultaneously(b, moves);
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::nantuko_landfall) {   // lane Y (Springheart Nantuko)
            // What it is attached to, or was as it left the battlefield (rule 608.2h).
            const permanent* source = find_permanent(b, entry.source_object_id);
            const auto known = b.last_known_attachment.find(entry.source_object_id);
            const int attached_to = source ? source->attached_to
                                    : known != b.last_known_attachment.end() ? known->second : 0;
            const permanent* host = attached_to != 0 ? find_permanent(b, attached_to) : nullptr;
            if (host && (host->controller != entry.controller || !current_has_type(b, *host, card_type::creature)))
                host = nullptr;
            if (host && !progress.payment_answer) {
                mana_cost cost;
                cost.generic_cost = 1;
                cost.g_cost = 1;
                progress.choice = mana_payment_request{b.priority.next_search_id++, entry.controller,
                                                       entry.source->card_name, {}, cost};
                return;
            }
            const bool paid = progress.payment_answer.value_or(false) && host;
            progress.payment_answer.reset();
            ++progress.next_effect;
            if (paid) {
                auto copy = token_copy_of(*host);
                create_tokens(b, entry.controller, card_ref{std::move(copy.definition)}, 1, false, false, true,
                              copy.transformed);
            } else {
                create_tokens(b, entry.controller, card_ref{instruction.token}, 1);
            }
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::reveal_two_opponent_chooses ||
            instruction.action == effect_action::silver_to_hand) {   // lane Y (Karn, Scion of Urza)
            Player& player = b.players[entry.controller];
            const bool reveals = instruction.action == effect_action::reveal_two_opponent_chooses;
            std::vector<int> ids;
            if (reveals) {
                for (auto it = player.library.rbegin(); it != player.library.rend() && ids.size() < 2; ++it)
                    ids.push_back(it->id);
            } else {
                for (const auto& each : b.exile) {
                    const auto marked = b.exile_counters.find(each.id);
                    if (each.identity.owner != entry.controller || marked == b.exile_counters.end()) continue;
                    const auto silver = marked->second.find("silver");
                    if (silver != marked->second.end() && silver->second > 0) ids.push_back(each.id);
                }
            }
            if (ids.size() > 1 && !progress.exiled_choice) {
                start_exiled_card_choice(b, reveals ? 1 - entry.controller : entry.controller, ids);
                return;
            }
            ++progress.next_effect;
            const auto picked = std::exchange(progress.exiled_choice, std::nullopt);
            if (ids.empty()) continue;
            const int chosen_card = picked.value_or(ids.front());
            std::vector<zone_move> moves{{chosen_card, {zone::hand}}};
            const int card_identity_id = identity_of(b, chosen_card);
            for (int id : ids) {
                if (!reveals || id == chosen_card) continue;
                zone_destination exile{zone::exile};
                exile.counter_kind = "silver";
                exile.counters = 1;
                moves.push_back({id, exile});
            }
            move_cards_simultaneously(b, moves);
            for (const auto& each : player.hand)   // everyone saw the card
                if (each.identity.id == card_identity_id) player.hand_seen_by_opponent.push_back(each.id);
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::copy_chosen_token) {   // lane Y (Good King Mog)
            std::vector<int> tokens;
            for (const auto& each : b.players[entry.controller].battlefield)
                if (each.source->token && !current_has_subtype(b, each, "Saga")) tokens.push_back(each.id);
            if (tokens.size() > 1 && !progress.exiled_choice) {
                start_exiled_card_choice(b, entry.controller, tokens);
                return;
            }
            const int copied = progress.exiled_choice ? *std::exchange(progress.exiled_choice, std::nullopt)
                             : tokens.empty()         ? 0
                                                      : tokens.front();
            ++progress.next_effect;
            if (const permanent* token = copied > 0 ? find_permanent(b, copied) : nullptr) {
                auto copy = token_copy_of(*token);
                create_tokens(b, entry.controller, card_ref{std::move(copy.definition)}, 1, false, false, true,
                              copy.transformed);
            }
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::exile_own_graveyard) {   // lane Y (Emeritus of Ideation)
            const auto& graveyard = b.players[entry.controller].graveyard;
            const auto need = static_cast<std::size_t>(instruction.amount);
            if (!progress.picking) {
                const auto agreed = std::exchange(progress.optional_answer, std::nullopt);
                if (graveyard.size() >= need && !agreed) {
                    progress.choice = optional_choice_request{b.priority.next_search_id++, entry.controller,
                                                              entry.source->card_name, "exile " + std::to_string(need) +
                                                              " cards from your graveyard"};
                    return;
                }
                if (graveyard.size() < need || !*agreed) {
                    progress.did_optional = false;
                    ++progress.next_effect;
                    continue;
                }
                progress.picking = true;
                progress.picked.clear();
            }
            if (progress.exiled_choice) progress.picked.push_back(*std::exchange(progress.exiled_choice, std::nullopt));
            std::vector<int> left;
            for (const auto& each : graveyard)
                if (std::find(progress.picked.begin(), progress.picked.end(), each.id) == progress.picked.end())
                    left.push_back(each.id);
            if (progress.picked.size() < need && progress.picked.size() + left.size() > need) {
                start_exiled_card_choice(b, entry.controller, left);
                return;
            }
            if (progress.picked.size() < need)   // no more cards than it takes
                progress.picked.insert(progress.picked.end(), left.begin(), left.end());
            std::vector<zone_move> moves;
            for (int id : progress.picked) moves.push_back({id, {zone::exile}});
            progress.picking = false;
            progress.picked.clear();
            progress.did_optional = true;
            ++progress.next_effect;
            move_cards_simultaneously(b, moves);
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        if (instruction.action == effect_action::cast_exiled) {
            if (resolve_cast_exiled(b, entry, progress)) return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        // "The token": the first one this ability's last create_token made that is still there.
        int created_token = 0;
        for (int id : progress.created_tokens)
            if (created_token == 0 && find_permanent(b, id)) created_token = id;
        if (instruction.targets_x) {
            // "Untap X target lands": each one that is still a legal target (rule 608.2b).
            ++progress.next_effect;
            // Lane U: "deals damage equal to his power to each of up to X targets": one batch.
            if (instruction.action == effect_action::damage) {
                const int amount = instruction.amount_is_source_power ? source_power(b, entry.source_object_id)
                                                                      : instruction.amount;
                std::vector<damage_hit> hits;
                for (int n = 0; n < entry.x; ++n) {
                    const auto at = progress.next_target++;
                    if (!progress.legal_targets[at] || amount <= 0) continue;
                    if (const auto recipient = capture_damage_recipient(b, locate_target(b, entry.targets[at])))
                        hits.push_back({*recipient, amount, entry.id, entry.source->card_name});
                }
                if (!hits.empty()) deal_damage(b, std::move(hits));
                if (b.step == turn_step::game_over || pending_game_event(b)) return;
                continue;
            }
            // MTGO cube: "return any number of target permanents": together, counting the cards that reach your hand.
            if (instruction.action == effect_action::return_to_hand) {
                std::vector<zone_move> moves;
                for (int n = 0; n < entry.x; ++n) {
                    const auto at = progress.next_target++;
                    if (!progress.legal_targets[at]) continue;
                    const auto there = locate_target(b, entry.targets[at]);
                    if (there.permanent_index < 0) continue;
                    const auto& object = b.players[there.player_index].battlefield[there.permanent_index];
                    moves.push_back({object.id, {zone::hand}});
                    progress.returned_to_hand += object.identity.owner == entry.controller && !object.source->token;
                }
                if (!moves.empty()) move_cards_simultaneously(b, moves);
                if (b.step == turn_step::game_over || pending_game_event(b)) return;
                continue;
            }
            // "Destroy up to X targets": all at the same time (rule 608.2f).
            std::vector<int> destroyed;
            for (int n = 0; n < entry.x; ++n) {
                const auto at = progress.next_target++;
                if (!progress.legal_targets[at]) continue;
                if (instruction.action == effect_action::destroy) {
                    const auto there = locate_target(b, entry.targets[at]);
                    if (there.permanent_index < 0) continue;
                    const auto& object = b.players[there.player_index].battlefield[there.permanent_index];
                    if (!current_has_keyword(b, object, keyword::indestructible)) destroyed.push_back(object.id);
                    continue;
                }
                apply_effect(b, entry.controller, instruction, locate_target(b, entry.targets[at]), entry.id,
                             entry.source->card_name);
            }
            if (!destroyed.empty()) move_battlefield_to_graveyard(b, destroyed);
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        // Lane Q (Flash): "sacrifice it unless you pay its mana cost reduced by {2}".
        if (instruction.action == effect_action::sacrifice_put_unless_pays && !progress.put_paid) {
            if (const permanent* put = put_permanent(b, progress)) {
                mana_cost cost = put->source->cost;
                cost.generic_cost = std::max(0, cost.generic_cost - instruction.amount);
                if (!progress.payment_answer) {   // even {0} may be left unpaid
                    progress.choice = mana_payment_request{b.priority.next_search_id++, entry.controller,
                                                           entry.source->card_name, {}, cost};
                    return;
                } else {
                    progress.put_paid = *progress.payment_answer;
                    progress.payment_answer.reset();
                }
            } else {
                progress.put_paid = true;
            }
        }
        if (instruction.action == effect_action::proliferate) {
            // The players: any number of those with counters (rule 701.34a). Each one chosen gets one more of every
            // kind of counter they have.
            for (int& seat = progress.proliferate_player; seat < 2; ++seat) {
                Player& player = b.players[seat];
                if (player.poison <= 0 && player.energy <= 0 && player.experience <= 0) continue;
                if (!progress.optional_answer) {
                    std::string kinds;
                    const auto add = [&](int number, const char* kind) {
                        if (number > 0) kinds += (kinds.empty() ? "" : ", ") + std::string(kind);
                    };
                    add(player.poison, "poison");
                    add(player.energy, "energy");
                    add(player.experience, "experience");
                    progress.choice = optional_choice_request{b.priority.next_search_id++, entry.controller,
                                                              entry.source->card_name,
                                                              std::string("give ") + (seat == entry.controller ? "yourself" : "the opponent") +
                                                                  " another counter of each kind (" + kinds + ")"};
                    return;
                }
                const bool give = *progress.optional_answer;
                progress.optional_answer.reset();
                if (!give) continue;
                if (player.poison > 0) ++player.poison;
                if (player.energy > 0) ++player.energy;
                if (player.experience > 0) ++player.experience;
            }
            progress.proliferate_player = 0;
        }
        if (instruction.action == effect_action::pay_energy) {
            // Lane T: "you may pay {E}{E}{E}" (one question, asked only if the player has that much), or
            // "you may pay any amount of {E}": one question for each {E}, until the player says no or
            // has none left. "If you do" rows follow a payment; energy_paid is the total.
            Player& payer = b.players[entry.controller];
            const int unit = std::max(instruction.amount, 1);
            bool done = false;
            if (progress.optional_answer) {
                const bool pay = *progress.optional_answer;
                progress.optional_answer.reset();
                if (pay && payer.energy >= unit) {
                    payer.energy -= unit;
                    progress.energy_paid += unit;
                }
                done = !pay || instruction.amount > 0;
            } else {
                progress.energy_paid = 0;
            }
            if (!done && payer.energy >= unit) {
                const std::string paid = progress.energy_paid > 0
                    ? " (" + std::to_string(progress.energy_paid) + " paid so far)" : std::string{};
                std::string symbols;
                for (int i = 0; i < unit; ++i) symbols += "{E}";
                progress.choice = optional_choice_request{b.priority.next_search_id++, entry.controller,
                                                          entry.source->card_name, "pay " + symbols + paid};
                return;
            }
            progress.did_optional = progress.energy_paid > 0;
            ++progress.next_effect;
            continue;
        }
        if (instruction.action == effect_action::pay_one_repeatedly) {   // lane Y (Hawkeye)
            bool done = false;
            if (progress.payment_answer) {
                if (*progress.payment_answer) ++progress.times_paid;
                done = !*progress.payment_answer || progress.times_paid >= instruction.amount;
                progress.payment_answer.reset();
            } else {
                progress.times_paid = 0;
            }
            if (!done) {
                mana_cost one;
                one.generic_cost = 1;
                progress.choice = mana_payment_request{b.priority.next_search_id++, entry.controller,
                                                       entry.source->card_name, {}, one};
                return;
            }
            progress.did_optional = progress.times_paid > 0;
            ++progress.next_effect;
            continue;
        }
        if (instruction.action == effect_action::pay_mana) {
            // "You may pay {4}": the controller pays from their mana pool or declines. "If you do"
            // rows follow a payment.
            if (!progress.payment_answer) {
                progress.choice = mana_payment_request{b.priority.next_search_id++, entry.controller,
                                                       entry.source->card_name, {}, instruction.mana().front()};
                return;
            }
            progress.did_optional = *progress.payment_answer;
            progress.payment_answer.reset();
            ++progress.next_effect;
            continue;
        }
        const bool chosen_target = is_chosen_target(instruction.target);
        const bool target_legal = !chosen_target || progress.legal_targets[progress.next_target];
        // "You may": ask as the instruction resolves. An instruction whose target became illegal
        // does nothing, so there is nothing to ask.
        bool declined = false;
        const bool choose_up_to = instruction.action == effect_action::discard_chosen ||
                                  (instruction.action == effect_action::exile_chosen &&
                                   instruction.target == target_kind::you);
        // "You may remove a counter from it": one question for each kind of counter it has, in
        // turn; the first yes removes one of that kind, and no yes at all is declining.
        const bool counter_of_choice =
            instruction.action == effect_action::remove_counters && instruction.counter_kind == "any";
        std::string chosen_kind;
        if (counter_of_choice) {
            declined = true;
            if (const permanent* source = find_permanent(b, entry.source_object_id)) {
                std::vector<std::string> kinds;
                for (const auto& [kind, count] : source->counters)
                    if (count > 0) kinds.push_back(kind);
                while (progress.counter_offer < kinds.size()) {
                    if (!progress.optional_answer) {
                        progress.choice = optional_choice_request{b.priority.next_search_id++, entry.controller,
                            entry.source->card_name, "remove a " + kinds[progress.counter_offer] + " counter"};
                        return;
                    }
                    const bool remove = *progress.optional_answer;
                    progress.optional_answer.reset();
                    if (remove) {
                        chosen_kind = kinds[progress.counter_offer];
                        declined = false;
                        break;
                    }
                    ++progress.counter_offer;
                }
            }
            progress.counter_offer = 0;
        }
        // "Its controller may": the earlier target's controller decides. With no such player
        // (the target was illegal) nothing is asked and nothing happens.
        const bool for_target_controller = instruction.target == target_kind::target_controller;
        // ("You may put that card on the bottom of that player's library" is still your choice.)
        // Lane Y (Oath of Druids): the player whose upkeep it is decides.
        const bool oath = instruction.action == effect_action::oath_reveal;
        const int decider = for_target_controller && instruction.action != effect_action::top_to_bottom
                                ? progress.target_controller : oath ? b.active_player
                                // Lane Y (Palantír): "target opponent may have you draw a card".
                                : instruction.action == effect_action::let_controller_draw ? 1 - entry.controller
                                                                                            : entry.controller;
        // A player who can't draw can't choose to, nor can another player choose it for them (rule 121.3).
        const bool no_draw = ((instruction.action == effect_action::draw && instruction.target == target_kind::you) ||
                              instruction.action == effect_action::let_controller_draw) &&
                             b.players[entry.controller].cards_drawn_this_turn >= draws_allowed_per_turn(b, entry.controller);
        // Nor may a player choose to mill more cards than their library has (rule 701.17b).
        const bool no_mill = instruction.look() && instruction.look()->mill_first &&
                             (instruction.amount_is_event_amount ? entry.event_amount : instruction.amount) >
                                 static_cast<int>(b.players[entry.controller].library.size());
        // "You may choose a nonland card from it. If you do, ...": nobody can choose from a hand without one.
        bool no_card = false;
        if (instruction.action == effect_action::exile_chosen && instruction.target == target_kind::previous_target &&
            progress.previous_target && progress.previous_target->player_index >= 0) {
            const auto& hand = b.players[progress.previous_target->player_index].hand;
            no_card = std::none_of(hand.begin(), hand.end(), [&](const card_instance& each) {
                return matches_filter(instruction.card_choice(), painted_subject(b, each.source, entry.controller),
                                      entry.controller);
            });
        }
        // "Do this only once each turn" (rule 603.2h): done already, for another of its triggers.
        const bool only_once = instruction.optional && entry.kind == stack_entry_kind::trigger &&
                                         std::any_of(entry.source->triggers.begin(), entry.source->triggers.end(),
                                                     [&](const triggered_ability& ability) {
                                                         return ability.condition.once_each_turn &&
                                                                ability.effects == entry.event &&
                                                                ability.ability_index == entry.ability_index;
                                                     });
        const std::tuple<int, int, int> done_key{source_controller(b, entry), entry.source_object_id, entry.ability_index};
        const auto done = b.optional_done_turn.find(done_key);
        const bool done_already = only_once && done != b.optional_done_turn.end() && done->second == b.turn_number &&
                                  !progress.optional_answer;
        const bool nothing_to_do = (instruction.target == target_kind::created_token && created_token == 0) ||
                                   (oath && !oath_applies(b, b.active_player)) || no_draw || no_mill || no_card || done_already;
        if (instruction.optional && target_legal && decider >= 0 && !choose_up_to && !counter_of_choice &&
            !nothing_to_do) {
            if (!progress.optional_answer) {
                progress.choice = optional_choice_request{b.priority.next_search_id++, decider,
                                                          entry.source->card_name, describe_action(instruction)};
                return;
            }
            declined = !*progress.optional_answer;
            progress.optional_answer.reset();
            if (only_once && !declined) b.optional_done_turn[done_key] = b.turn_number;
        }
        if (instruction.optional && (no_draw || no_mill || done_already)) declined = true;
        // An up-to choice sets it once a card is chosen.
        if (instruction.optional)
            progress.did_optional = target_legal && decider >= 0 && !declined && !choose_up_to && !nothing_to_do;
        if (instruction.condition == effect_condition::if_you_did ? !progress.did_optional
                : instruction.condition == effect_condition::if_you_didnt && progress.did_optional) {
            if (chosen_target) ++progress.next_target;
            ++progress.next_effect;
            continue;
        }
        // Lane Q, endure: "put N +1/+1 counters on it or create an N/N Spirit token" (rule 701.63),
        // asked while the permanent is still there; once it has left, the token is the only choice.
        if (instruction.action == effect_action::endure && !progress.endure_counters &&
            condition_holds(b, entry, progress, instruction)) {
            if (find_permanent(b, entry.source_object_id)) {
                if (!progress.optional_answer) {
                    const std::string n = std::to_string(instruction.amount);
                    progress.choice = optional_choice_request{b.priority.next_search_id++, source_controller(b, entry),
                        entry.source->card_name,
                        "put " + n + " +1/+1 counter(s) on it (no: create a " + n + "/" + n + " Spirit token)"};
                    return;
                }
                progress.endure_counters = *progress.optional_answer;
                progress.optional_answer.reset();
            } else {
                progress.endure_counters = false;
            }
        }
        // Lane Q (Subtlety): the targeted spell's owner chooses the top or the bottom of their library.
        if (instruction.action == effect_action::permanent_to_library && chosen_target && target_legal &&
            !progress.spell_to_top) {   // lane Y (Wan Shi Tong): its owner chooses
            const auto location = engine_detail::locate_card(b, entry.targets[progress.next_target].permanent_id);
            if (location) {
                if (!progress.optional_answer) {
                    progress.choice = optional_choice_request{b.priority.next_search_id++,
                        engine_detail::identity_at(b, *location).owner, entry.source->card_name,
                        "put " + engine_detail::definition_at(b, *location).card_name +
                            " into your library second from the top (no: on the bottom)"};
                    return;
                }
                progress.spell_to_top = *progress.optional_answer;
                progress.optional_answer.reset();
            }
        }
        if (instruction.action == effect_action::spell_to_library && chosen_target && target_legal &&
            !progress.spell_to_top) {
            const int spell_id = entry.targets[progress.next_target].stack_id;
            const auto* spell = find_stack_entry(b, spell_id);
            const auto location = engine_detail::locate_card(b, spell_id);
            if (spell && location) {
                if (!progress.optional_answer) {
                    progress.choice = optional_choice_request{b.priority.next_search_id++,
                        engine_detail::identity_at(b, *location).owner, entry.source->card_name,
                        "put " + spell->source->card_name + " on top of your library (no: on the bottom)"};
                    return;
                }
                progress.spell_to_top = *progress.optional_answer;
                progress.optional_answer.reset();
            }
        }
        // What a counter instruction counters: its target, or (ward) what targeted its source.
        const int countered_id = instruction.target == target_kind::targeting_object ? entry.event_stack_id
                               : chosen_target && target_legal ? entry.targets[progress.next_target].stack_id : 0;
        // "Counter it unless its controller pays": that player decides first. Nothing is asked if
        // it is gone or can't be countered, since paying would change nothing.
        if (instruction.action == effect_action::counter && countered_id > 0) {
            const auto& spec = instruction.counter();
            const auto* found = find_stack_entry(b, countered_id);
            // Lane X: a spell whose controller has "Spells you control can't be countered" is treated the same.
            const auto* countered = found && found->kind == stack_entry_kind::spell &&
                                            spells_cant_be_countered(b, found->controller) ? nullptr : found;
            if (countered && !countered->uncounterable && spec.unless_pays) {
                if (!progress.payment_answer) {
                    progress.choice = mana_payment_request{b.priority.next_search_id++, countered->controller,
                                                           entry.source->card_name, countered->source->card_name,
                                                           *spec.unless_pays};
                    return;
                }
                declined = *progress.payment_answer;   // paid: it isn't countered
                progress.payment_answer.reset();
            } else if (countered && !countered->uncounterable && spec.unless_discards) {   // MTGO cube
                if (!progress.ward_discard) {
                    progress.ward_discard = true;
                    if (engine_detail::start_hand_discard(b, countered->controller, countered->controller, 1, {}, true)) return;
                }
                progress.ward_discard = false;
                const auto held = std::exchange(progress.held_objects, {});
                if (!held.empty()) {
                    declined = true;
                    engine_detail::move_cards_simultaneously(b, {{held.front(), {zone::graveyard}, true}});
                }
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
        if (counter_of_choice) adjusted.counter_kind = chosen_kind;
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
        if (instruction.action == effect_action::apply_continuous) {
            // "Protection from each of your opponents"; "for as long as this ... remains".
            if (instruction.continuous()->shield.from_opponents) {
                auto change = *adjusted.continuous();
                change.shield.from_opponents = false;
                change.shield.player = 1 - entry.controller;
                adjusted.details = change;
            }
            if (instruction.duration == continuous_duration::while_source)
                adjusted.while_source_id = entry.source_object_id;
        }
        if (instruction.action == effect_action::change_control &&   // lane Y
            instruction.duration == continuous_duration::while_source)
            adjusted.while_source_id = entry.source_object_id;
        if (instruction.action == effect_action::counter && instruction.target == target_kind::ability) {
            // "If an ability of ... is countered this way, that permanent ...": its source.
            const auto* countered = countered_id > 0 && !declined ? find_stack_entry(b, countered_id) : nullptr;
            progress.countered_source =
                !countered || countered->kind == stack_entry_kind::spell ? 0
                : countered->ability_object_id > 0                       ? countered->ability_object_id
                                                                         : countered->source_object_id;
        }
        ++progress.next_effect;
        target chosen{};
        if (chosen_target) {
            const auto next = progress.next_target++;
            if (progress.legal_targets[next]) {
                chosen = locate_target(b, entry.targets[next]);
                progress.target_controller = target_controller(b, chosen);
                progress.previous_target = entry.targets[next];
                progress.previous_kind = instruction.target;
            } else {
                progress.target_controller = -1;
                progress.previous_target.reset();
            }
        } else if (instruction.target == target_kind::previous_target) {
            if (!progress.previous_target) continue;   // "it" was illegal or never chosen: nothing happens
            chosen = locate_target(b, *progress.previous_target);
            adjusted.target = progress.previous_kind;   // carried out as an instruction on that target
        } else if (instruction.target == target_kind::target_controller) {
            if (progress.target_controller >= 0) chosen = target{progress.target_controller, -1};
        } else if (instruction.target == target_kind::each_creature && instruction.filter.another) {
            chosen.permanent_id = entry.source_object_id;   // "each other ...": not the source
        } else if (instruction.target == target_kind::event_player) {   // MTGO cube
            if (entry.event_player >= 0) chosen = target{entry.event_player, -1};
        } else if (instruction.target == target_kind::targeting_object) {
            chosen.stack_id = entry.event_stack_id;
        } else if (instruction.target == target_kind::countered_source) {
            const permanent* source = progress.countered_source > 0 ? find_permanent(b, progress.countered_source)
                                                                    : nullptr;
            if (source && (instruction.filter.empty() ||
                           matches_filter(instruction.filter, permanent_filter_subject(b, *source), entry.controller)))
                for (int player = 0; player < 2; ++player) {
                    const auto& field = b.players[player].battlefield;
                    for (std::size_t i = 0; i < field.size(); ++i)
                        if (field[i].id == source->id) chosen = target{player, static_cast<int>(i)};
                }
        } else if (instruction.target == target_kind::self || instruction.target == target_kind::event_object ||
                   instruction.target == target_kind::created_token || instruction.target == target_kind::attached) {
            // The same object only: one that left and came back is new (rule 400.7). "Equipped
            // creature": what the source is attached to now, or was as it left the battlefield.
            int wanted = instruction.target == target_kind::self            ? entry.source_object_id
                       : instruction.target == target_kind::created_token ? created_token
                                                                            : entry.event_object_id;
            if (instruction.target == target_kind::attached) {
                const permanent* source = find_permanent(b, entry.source_object_id);
                const auto known = b.last_known_attachment.find(entry.source_object_id);
                wanted = source ? source->attached_to : known != b.last_known_attachment.end() ? known->second : 0;
            }
            for (int player = 0; player < 2; ++player) {
                const auto& field = b.players[player].battlefield;
                for (std::size_t i = 0; i < field.size(); ++i)
                    if (wanted > 0 && field[i].id == wanted) chosen = target{player, static_cast<int>(i)};
            }
        }
        if (declined || !condition_holds(b, entry, progress, instruction)) continue;
        if (instruction.condition == effect_condition::no_source_counters) {
            // As it is now, or as it was when it left the battlefield (rule 608.2h).
            if (source_counters(b, entry.source_object_id, instruction.counter_kind) > 0) continue;
        }
        if (instruction.condition == effect_condition::target_matches &&
            !target_still_matches(b, instruction, chosen, entry.controller))
            continue;
        // Lane T (backup): "If that's another creature": a permanent other than the source.
        if (instruction.condition == effect_condition::another_target &&
            (chosen.player_index < 0 || chosen.permanent_index < 0 ||
             b.players[chosen.player_index].battlefield[chosen.permanent_index].id == entry.source_object_id))
            continue;
        if (instruction.condition == effect_condition::controls_at_least &&
            controlled_matching(b, entry.controller, instruction.condition_filter,
                                // MTGO cube: a trigger's "if you control N other ...": other than what entered
                                if_controls_another(entry) ? entry.event_object_id : entry.source_object_id) <
                instruction.condition_count)
            continue;
        if (instruction.condition == effect_condition::source_matches) {
            const permanent* source = find_permanent(b, entry.source_object_id);
            const auto known = b.last_known_copiable.find(entry.source_object_id);
            if (!source && known == b.last_known_copiable.end()) continue;
            auto subject = source ? permanent_filter_subject(b, *source)
                                  : card_filter_subject(known->second.values, known->second.controller);
            if (!source) subject.tapped = b.last_known_tapped.count(entry.source_object_id) != 0;   // rule 608.2h
            if (!matches_filter(instruction.condition_filter, subject, entry.controller)) continue;
        }
        // "Sacrifice it unless it escaped": the same permanent, which didn't.
        if (instruction.condition == effect_condition::not_escaped) {
            const permanent* source = find_permanent(b, entry.source_object_id);
            if (!source || source->escaped) continue;
        }
        if (instruction.condition == effect_condition::target_card_matches &&
            (!progress.target_card ||
             !matches_filter(instruction.condition_filter, painted_subject(b, *progress.target_card, entry.controller),
                             entry.controller)))
            continue;
        // Converge: "if its mana value is less than or equal to the number of colors of mana spent".
        if (instruction.condition == effect_condition::target_mv_at_most_colors_spent &&
            (chosen.player_index < 0 || chosen.permanent_index < 0 ||
             b.players[chosen.player_index].battlefield[chosen.permanent_index].source->mana_value() >
                 entry.colors_spent))
            continue;
        if (instruction.condition == effect_condition::graveyard_at_least &&
            static_cast<int>(b.players[entry.controller].graveyard.size()) < instruction.condition_count)
            continue;
        if (instruction.action == effect_action::exile_graveyard_card)   // MTGO cube
            if (const auto at = locate_card(b, chosen.graveyard_id); at && at->area == zone::graveyard)
                progress.exiled_creatures += definition_at(b, *at).has_type(card_type::creature);
        // "Until this leaves the battlefield" does nothing once the source has left (rule 610.3c).
        if (instruction.link == exile_link::until_source_leaves && !still_exists(b, entry.source_object_id)) continue;
        // "Until an opponent becomes the monarch": one has since it triggered (rule 610.3b).
        if (instruction.link == exile_link::until_opponent_monarch &&
            b.times_monarch[1 - entry.controller] > entry.times_opponent_monarch)
            continue;
        // "If the token isn't a creature, it becomes ...": every token, if a replacement effect made more.
        if (instruction.target == target_kind::created_token && instruction.action == effect_action::apply_continuous)
            for (int player = 0; player < 2; ++player)
                for (std::size_t i = 0; i < b.players[player].battlefield.size(); ++i) {
                    const int id = b.players[player].battlefield[i].id;
                    const target each{player, static_cast<int>(i)};
                    if (id != created_token &&
                        std::count(progress.created_tokens.begin(), progress.created_tokens.end(), id) &&
                        (instruction.condition != effect_condition::target_matches ||
                         target_still_matches(b, instruction, each, entry.controller)))
                        resolve_instruction(b, entry, progress, adjusted, each);
                }
        if (instruction.target == target_kind::event_attackers) {   // MTGO cube: each of "those creatures" still there
            for (int id : entry.event_permanents)
                for (int player = 0; player < 2; ++player)
                    for (std::size_t i = 0; i < b.players[player].battlefield.size(); ++i)
                        if (b.players[player].battlefield[i].id == id)
                            resolve_instruction(b, entry, progress, adjusted, target{player, static_cast<int>(i)});
            continue;
        }
        if (resolve_instruction(b, entry, progress, adjusted, chosen)) return;
    }
    finish_resolution(b, entry, true);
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
    // One may pause again; those after it wait for it.
    while (!b.zone_moves && !b.after_zone_moves.empty()) {
        const auto followup = std::move(b.after_zone_moves.front());
        b.after_zone_moves.erase(b.after_zone_moves.begin());
        if (followup.what == zone_move_followup::kind::take_milled) {
            // A milled card is found in whatever public zone it went to (rule 701.17c).
            std::vector<zone_move> taken;
            for (const auto* cards : {&b.players[followup.player].graveyard, &b.exile})
                for (const auto& each : *cards)
                    if (std::count(followup.cards.begin(), followup.cards.end(), each.identity.id))
                        taken.push_back({each.id, {followup.to_battlefield ? zone::battlefield : zone::hand}});
            if (!taken.empty()) move_cards_simultaneously(b, taken);
        } else if (followup.what == zone_move_followup::kind::lose_milled) {
            // Only cards that are in a public zone now (rule 701.17c), not one shuffled into the library instead.
            int total = 0;
            const auto add = [&](const std::vector<card_instance>& cards) {
                for (const auto& each : cards)
                    if (std::count(followup.cards.begin(), followup.cards.end(), each.identity.id))
                        total += each.source->mana_value();
            };
            for (const auto& player : b.players) add(player.graveyard);
            add(b.exile);
            if (total > 0) lose_life(b.players[followup.player], total);
        } else if (followup.what == zone_move_followup::kind::spell_cast) {
            raise_spell_cast(b, followup.object_id);
        } else if (followup.what == zone_move_followup::kind::shuffle_library) {
            shuffle_library(b, followup.player);
        } else if (followup.what == zone_move_followup::kind::attach_returned) {
            attach_returned(b, followup.object_id, followup.card);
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
    if (run_zone_move_followups(b) || b.step == turn_step::game_over || pending_game_event(b)) {
        return;
    } else if (b.paying_player >= 0) {
        return;   // make_mana_while_paying goes on
    } else if (b.priority.resolving) {
        resume_resolution(b);
    } else if (b.priority.recipient >= 0) {
        grant_priority(b, b.priority.recipient);
    }
}
