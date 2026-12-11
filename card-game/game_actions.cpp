#include "game_actions.h"

game_decision current_decision(const Battle& b) {
    if (b.step == turn_step::game_over) return {decision_kind::finished, -1};
    if (b.step == turn_step::opening_hand) {
        const int player = b.players[b.active_player].kept_hand ? 1 - b.active_player : b.active_player;
        return {decision_kind::opening_hand, player};
    }
    if (const int chooser = zone_choice_player(b); chooser >= 0)
        return {decision_kind::replacement, chooser};
    if (const int chooser = event_choice_player(b); chooser >= 0)
        return {decision_kind::game_event, chooser};
    if (const int chooser = library_search_player(b); chooser >= 0)
        return {decision_kind::library_search, chooser};
    if (const int chooser = library_look_player(b); chooser >= 0)
        return {decision_kind::library_look, chooser};
    if (const int chooser = hand_choice_player(b); chooser >= 0)
        return {decision_kind::hand_choice, chooser};
    if (const int chooser = trigger_choice_player(b); chooser >= 0)
        return {decision_kind::trigger, chooser};
    if (const int chooser = priority_player(b); chooser >= 0)
        return {decision_kind::priority, chooser};
    if (b.step == turn_step::declare_attackers) return {decision_kind::attackers, b.active_player};
    if (b.step == turn_step::declare_blockers) return {decision_kind::blockers, 1 - b.active_player};
    if (b.step == turn_step::combat_damage) return {decision_kind::combat_damage, b.active_player};
    if (b.step == turn_step::cleanup && b.players[b.active_player].hand.size() > max_hand_size)
        return {decision_kind::discard, b.active_player};
    return {decision_kind::advance, -1};
}

namespace {
struct dispatch {
    Battle& b;
    int player;
    decision_kind decision;

    bool operator()(keep_action) const {
        return decision == decision_kind::opening_hand && keep_hand(b, player);
    }
    bool operator()(mulligan_action) const {
        return decision == decision_kind::opening_hand && mulligan(b, player);
    }
    bool operator()(const bottom_action& action) const {
        return decision == decision_kind::opening_hand && put_on_bottom(b, player, action.hand_indexes);
    }
    bool operator()(advance_action) const {
        if (decision != decision_kind::advance || (b.step != turn_step::untap && b.step != turn_step::cleanup))
            return false;
        advance_step(b);
        return true;
    }
    bool operator()(replacement_action action) const {
        return decision == decision_kind::replacement &&
            choose_zone_replacement(b, player, action.request_id, action.choice);
    }
    bool operator()(const game_event_action& action) const {
        return decision == decision_kind::game_event &&
            choose_game_event(b, player, action.request_id, action.choice, action.distribution);
    }
    bool operator()(const search_action& action) const {
        return decision == decision_kind::library_search &&
            (action.decline ? !action.object_id && decline_library_search(b, player, action.request_id)
                            : choose_library_card(b, player, action.request_id, action.object_id));
    }
    bool operator()(const look_action& action) const {
        return decision == decision_kind::library_look &&
            choose_library_look(b, player, action.request_id, action.choice);
    }
    bool operator()(const hand_choice_action& action) const {
        return decision == decision_kind::hand_choice &&
            choose_hand_cards(b, player, action.request_id, action.object_ids);
    }
    bool operator()(const trigger_action& action) const {
        return decision == decision_kind::trigger &&
            choose_trigger(b, player, action.pending_index, action.targets);
    }
    bool operator()(pass_action) const { return decision == decision_kind::priority && pass_priority(b, player); }
    bool operator()(const play_action& action) const {
        return decision == decision_kind::priority && play_card(b, player, action.hand_index, action.targets,
                                                                 action.choice, action.allocation);
    }
    bool operator()(tap_action action) const {
        return decision == decision_kind::priority && tap_for_mana(b, player, action.permanent_index);
    }
    bool operator()(const mana_action& action) const {
        return decision == decision_kind::priority && activate_mana_ability(b, player, action.object_id,
            action.ability_index, action.option, action.allocation, action.choice);
    }
    bool operator()(const graveyard_cast_action& action) const {
        return decision == decision_kind::priority &&
            cast_from_graveyard(b, player, action.object_id, action.targets, action.allocation, action.choice);
    }
    bool operator()(const permitted_cast_action& action) const {
        return decision == decision_kind::priority && cast_with_permission(b, player, action.object_id,
            action.targets, action.allocation, action.permission_id, action.choice);
    }
    bool operator()(const activate_action& action) const {
        return decision == decision_kind::priority &&
            activate_ability(b, player, action.object_id, action.ability_index, action.targets, action.payment);
    }
    bool operator()(const attack_action& action) const {
        return decision == decision_kind::attackers && declare_attackers(b, action.attackers);
    }
    bool operator()(const block_action& action) const {
        return decision == decision_kind::blockers && declare_blockers(b, action.blockers);
    }
    bool operator()(const damage_action& action) const {
        return decision == decision_kind::combat_damage && assign_combat_damage(b, player, action.assignments);
    }
    bool operator()(const discard_action& action) const {
        return decision == decision_kind::discard && discard_to_hand_size(b, action.hand_indexes);
    }
};
}

bool apply_game_action(Battle& b, const game_action& action) {
    const auto decision = current_decision(b);
    return action.player == decision.player &&
        std::visit(dispatch{b, action.player, decision.kind}, action.payload);
}

bool is_legal_game_action(const Battle& b, const game_action& action) {
    Battle trial = b;
    return apply_game_action(trial, action);
}

std::optional<std::size_t> replay_game(Battle& b, const game_setup& setup,
                                       const std::vector<game_action>& actions) {
    start_battle(b, setup.decks[0], setup.decks[1], setup.seed, setup.starting_player);
    for (std::size_t i = 0; i < actions.size(); ++i)
        if (!apply_game_action(b, actions[i])) return i;
    return std::nullopt;
}
