#include "abilities.h"
#include "continuous_effects.h"
#include "battle.h"
#include "effects.h"
#include "mana_abilities.h"
#include "zones.h"

#include <algorithm>
#include <utility>

namespace {
std::optional<int> choose_sacrifice(Battle& b, const permanent& source, sacrifice_cost cost, int choice) {
    switch (cost) {
        case sacrifice_cost::none: return choice == 0 ? std::optional<int>{0} : std::nullopt;
        case sacrifice_cost::source:
            return choice == 0 || choice == source.id ? std::optional<int>{source.id} : std::nullopt;
        case sacrifice_cost::another_creature:
            if (choice == source.id) return std::nullopt;
            [[fallthrough]];
        case sacrifice_cost::creature:
            const permanent* object = find_permanent(b, choice);
            if (object && object->controller == source.controller && current_has_type(b, *object, card_type::creature))
                return choice;
            return std::nullopt;
    }
    return std::nullopt;
}
}

bool activate_ability(Battle& b, int player, int source_id, int ability_index,
                      const std::vector<target>& targets, const activation_payment& payment) {
    if (player < 0 || player > 1 || priority_player(b) != player || ability_index <= 0) return false;
    const auto location = engine_detail::locate_card(b, source_id);
    if (!location) return false;
    permanent* source = nullptr;
    card definition;
    if (location->area == zone::battlefield) {
        source = find_permanent(b, source_id);
        if (!source || source->controller != player || !has_printed_abilities(b, *source)) return false;
        definition = source->source;
    } else if (location->area == zone::hand && location->player == player) {
        definition = b.players[player].hand[location->index].source;
    } else {
        return false;
    }
    const auto& definitions = definition.activated_abilities;
    const auto ability = std::find_if(definitions.begin(), definitions.end(), [ability_index](const auto& item) {
        return item.index == ability_index;
    });
    if (ability == definitions.end() || ability->from_hand != (source == nullptr)) return false;
    if (ability->tap_source && !can_tap_as_cost(b, *source)) return false;
    if (!engine_detail::activation_condition_met(b, player, source, ability->condition)) return false;
    const auto& instructions = definition.effects;
    if (std::none_of(instructions.begin(), instructions.end(), [ability_index](const effect& item) {
        return item.event == effect_event::activated && item.ability_index == ability_index;
    })) return false;
    auto captured = capture_targets(b, targets_needed(definition, effect_event::activated, ability_index),
                                    targets, player);
    if (!captured) return false;
    std::optional<int> sacrifice = 0;
    if (source) sacrifice = choose_sacrifice(b, *source, ability->sacrifice, payment.sacrifice_id);
    else if (payment.sacrifice_id != 0) sacrifice.reset();
    if (!sacrifice) return false;

    auto& state = b.players[player];
    const auto cost = choose_payment(state.mana, state.life - ability->life, ability->mana, payment.choice,
                                     payment.mana);
    if (!cost || ability->life > state.life) return false;   // rule 119.4
    mana_pool remaining = state.mana;
    if (!(payment.mana ? pay(remaining, cost->mana, *payment.mana) : pay(remaining, cost->mana))) return false;

    stack_entry entry{stack_entry_kind::activated_ability, player, definition,
                      effect_event::activated, std::move(*captured), ability_index};
    entry.source_object_id = source ? source_id : 0;
    engine_detail::push_stack(b, std::move(entry));
    state.mana = remaining;
    if (ability->life + cost->life > 0) lose_life(state, ability->life + cost->life);
    if (ability->tap_source) source->tapped = true;
    if (*sacrifice != 0) engine_detail::move_card(b, *sacrifice, {zone::graveyard});
    if (ability->from_hand)   // discarding the card is the cost
        engine_detail::move_cards_simultaneously(b, {{source_id, {zone::graveyard}, true}});
    engine_detail::grant_priority(b, player);
    return true;
}
