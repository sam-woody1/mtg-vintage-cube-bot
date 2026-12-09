#include "abilities.h"
#include "battle.h"
#include "effects.h"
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
            if (object && object->controller == source.controller && object->source.has_type(card_type::creature))
                return choice;
            return std::nullopt;
    }
    return std::nullopt;
}
}

bool activate_ability(Battle& b, int player, int source_id, int ability_index,
                      const std::vector<target>& targets, const activation_payment& payment) {
    if (player < 0 || priority_player(b) != player || ability_index <= 0) return false;
    permanent* source = find_permanent(b, source_id);
    if (!source || source->controller != player) return false;
    const auto& definitions = source->source.activated_abilities;
    const auto ability = std::find_if(definitions.begin(), definitions.end(), [ability_index](const auto& item) {
        return item.index == ability_index;
    });
    if (ability == definitions.end()) return false;
    if (ability->tap_source && !can_tap_as_cost(*source)) return false;
    const auto& instructions = source->source.effects;
    if (std::none_of(instructions.begin(), instructions.end(), [ability_index](const effect& item) {
        return item.event == effect_event::activated && item.ability_index == ability_index;
    })) return false;
    auto captured = capture_targets(b, targets_needed(source->source, effect_event::activated, ability_index),
                                    targets, player);
    if (!captured) return false;
    const auto sacrifice = choose_sacrifice(b, *source, ability->sacrifice, payment.sacrifice_id);
    if (!sacrifice) return false;

    auto& mana = b.players[player].mana;
    mana_pool remaining = mana;
    const bool paid = payment.mana ? pay(remaining, ability->mana, *payment.mana) : pay(remaining, ability->mana);
    if (!paid) return false;

    engine_detail::push_stack(b, {stack_entry_kind::activated_ability, player, source->source,
                                  effect_event::activated, std::move(*captured), ability_index});
    mana = remaining;
    if (ability->tap_source) source->tapped = true;
    if (*sacrifice != 0) engine_detail::move_card(b, *sacrifice, {zone::graveyard});
    engine_detail::grant_priority(b, player);
    return true;
}
