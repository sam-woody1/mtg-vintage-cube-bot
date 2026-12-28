#include "game_actions.h"
#include "endless_loops.h"

game_decision current_decision(const Battle& b) {
    if (b.step == turn_step::game_over) return {decision_kind::finished, -1};
    if (b.step == turn_step::opening_hand) {
        // (With both hands kept, that is Battle::begin_choice, lane Y.)
        const auto& starting = b.players[b.active_player];
        const auto& other = b.players[1 - b.active_player];
        // In rounds, the starting player first (rule 103.5).
        const int player = starting.kept_hand || (!other.kept_hand && other.mulligans < starting.mulligans)
                               ? 1 - b.active_player : b.active_player;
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
    if (const int chooser = permanent_choice_player(b); chooser >= 0)
        return {decision_kind::permanent_choice, chooser};
    if (const int chooser = optional_choice_player(b); chooser >= 0)
        return {decision_kind::optional_choice, chooser};
    if (const int chooser = color_choice_player(b); chooser >= 0)
        return {decision_kind::color_choice, chooser};
    if (const int chooser = mana_payment_player(b); chooser >= 0)
        return {decision_kind::mana_payment, chooser};
    if (const int chooser = copy_targets_player(b); chooser >= 0)
        return {decision_kind::copy_targets, chooser};
    if (const int chooser = trigger_choice_player(b); chooser >= 0)
        return {decision_kind::trigger, chooser};
    if (const int chooser = priority_player(b); chooser >= 0)
        return {decision_kind::priority, chooser};
    if (b.step == turn_step::declare_attackers) return {decision_kind::attackers, b.active_player};
    if (b.step == turn_step::declare_blockers) return {decision_kind::blockers, 1 - b.active_player};
    if (b.step == turn_step::combat_damage) return {decision_kind::combat_damage, b.active_player};
    if (b.step == turn_step::cleanup && b.players[b.active_player].hand.size() > hand_size_limit(b, b.active_player))
        return {decision_kind::discard, b.active_player};
    return {decision_kind::advance, -1};
}

namespace {
// The positions of these objects in a zone, or nothing if any is missing or repeated.
std::optional<std::vector<int>> positions(const std::vector<int>& ids, const std::vector<card_instance>& zone) {
    std::vector<int> result;
    for (std::size_t n = 0; n < ids.size(); ++n) {
        if (std::find(ids.begin(), ids.begin() + n, ids[n]) != ids.begin() + n) return std::nullopt;
        const auto found = std::find_if(zone.begin(), zone.end(), [&](const card_instance& each) {
            return each.id == ids[n];
        });
        if (found == zone.end()) return std::nullopt;
        result.push_back(static_cast<int>(found - zone.begin()));
    }
    return result;
}
std::optional<std::vector<int>> positions(const std::vector<int>& ids, const std::vector<permanent>& zone) {
    std::vector<int> result;
    for (std::size_t n = 0; n < ids.size(); ++n) {
        if (std::find(ids.begin(), ids.begin() + n, ids[n]) != ids.begin() + n) return std::nullopt;
        const auto found = std::find_if(zone.begin(), zone.end(), [&](const permanent& each) {
            return each.id == ids[n];
        });
        if (found == zone.end()) return std::nullopt;
        result.push_back(static_cast<int>(found - zone.begin()));
    }
    return result;
}
std::optional<int> position(int id, const std::vector<card_instance>& zone) {
    const auto found = positions({id}, zone);
    return found ? std::optional<int>{found->front()} : std::nullopt;
}
std::optional<int> position(int id, const std::vector<permanent>& zone) {
    const auto found = positions({id}, zone);
    return found ? std::optional<int>{found->front()} : std::nullopt;
}

// Turns permanent_id targets into positions. A target that names a permanent by position is refused.
std::optional<std::vector<target>> located(const Battle& b, std::vector<target> targets) {
    for (auto& each : targets) {
        if (each.permanent_index != -1) return std::nullopt;
        if (each.permanent_id == 0) continue;
        if (each.player_index != -1 || each.stack_id || each.graveyard_id || each.exile_id) return std::nullopt;
        bool found = false;
        for (int seat = 0; seat < 2 && !found; ++seat) {
            if (const auto index = position(each.permanent_id, b.players[seat].battlefield)) {
                each.player_index = seat;
                each.permanent_index = *index;
                found = true;
            }
        }
        if (!found) return std::nullopt;
        each.permanent_id = 0;
    }
    return targets;
}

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
    bool operator()(const turn_up_action& action) const {
        return decision == decision_kind::priority &&
               turn_face_up(b, player, action.object_id, action.allocation, action.choice);
    }
    bool operator()(const begin_action& action) const {
        return decision == decision_kind::opening_hand && begin_with_card(b, player, action.object_id, action.exile_id);
    }
    bool operator()(const bottom_action& action) const {
        const auto indexes = positions(action.object_ids, b.players[player].hand);
        return decision == decision_kind::opening_hand && indexes && put_on_bottom(b, player, *indexes);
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
            choose_library_card(b, player, action.request_id, action.object_id);
    }
    bool operator()(const look_action& action) const {
        return decision == decision_kind::library_look &&
            choose_library_look(b, player, action.request_id, action.choice);
    }
    bool operator()(const hand_choice_action& action) const {
        return decision == decision_kind::hand_choice &&
            choose_hand_cards(b, player, action.request_id, action.object_ids);
    }
    bool operator()(const permanent_choice_action& action) const {
        return decision == decision_kind::permanent_choice &&
            choose_permanents(b, player, action.request_id, action.object_ids);
    }
    bool operator()(const optional_action& action) const {
        return decision == decision_kind::optional_choice &&
            choose_optional(b, player, action.request_id, action.accept);
    }
    bool operator()(const color_action& action) const {
        return decision == decision_kind::color_choice && choose_color(b, player, action.request_id, action.color);
    }
    bool operator()(const payment_action& action) const {
        return decision == decision_kind::mana_payment &&
            choose_mana_payment(b, player, action.request_id, action.pay);
    }
    // "You may cast that card" while an ability resolves: the card it asks about, or 0.
    int resolution_cast() const {
        if (decision != decision_kind::optional_choice) return 0;
        const auto view = optional_choice_for(b, player);
        return view ? view->cast_object_id : 0;
    }
    // Mana abilities may be activated while paying a cost (rule 605.3a).
    bool paying_or_priority() const {
        return decision == decision_kind::priority || decision == decision_kind::mana_payment ||
               resolution_cast() != 0;
    }
    bool operator()(const trigger_action& action) const {
        const auto targets = located(b, action.targets);
        return decision == decision_kind::trigger && targets &&
            choose_trigger(b, player, action.pending_index, *targets, action.division, action.modes);
    }
    bool operator()(const copy_action& action) const {
        const auto targets = located(b, action.targets);
        return decision == decision_kind::copy_targets && targets &&
            choose_copy_targets(b, player, action.request_id, *targets);
    }
    bool operator()(pass_action) const { return decision == decision_kind::priority && pass_priority(b, player); }
    bool operator()(const play_action& action) const {
        const auto index = position(action.object_id, b.players[player].hand);
        const auto targets = located(b, action.targets);
        return decision == decision_kind::priority && index && targets &&
            play_card(b, player, *index, *targets, action.choice, action.allocation);
    }
    bool operator()(tap_action action) const {
        const auto index = position(action.object_id, b.players[player].battlefield);
        return paying_or_priority() && index && tap_for_mana(b, player, *index);
    }
    bool operator()(const mana_action& action) const {
        return paying_or_priority() && activate_mana_ability(b, player, action.object_id,
            action.ability_index, action.option, action.allocation, action.choice);
    }
    bool operator()(const graveyard_cast_action& action) const {
        const auto targets = located(b, action.targets);
        return decision == decision_kind::priority && targets &&
            cast_from_graveyard(b, player, action.object_id, *targets, action.allocation, action.choice);
    }
    bool operator()(const permitted_cast_action& action) const {
        const auto targets = located(b, action.targets);
        if (targets && resolution_cast() != 0)
            return cast_during_resolution(b, player, action.object_id, *targets, action.allocation,
                                          action.permission_id, action.choice);
        return decision == decision_kind::priority && targets && cast_with_permission(b, player, action.object_id,
            *targets, action.allocation, action.permission_id, action.choice);
    }
    bool operator()(const plot_action& action) const {   // lane U
        return decision == decision_kind::priority && plot_card(b, player, action.object_id, action.allocation);
    }
    bool operator()(const companion_action& action) const {
        return decision == decision_kind::priority && companion_to_hand(b, player, action.allocation);
    }
    bool operator()(const prepared_cast_action& action) const {
        const auto targets = located(b, action.targets);
        return decision == decision_kind::priority && targets &&
            cast_prepared(b, player, action.object_id, *targets, action.allocation, action.choice);
    }
    bool operator()(const activate_action& action) const {
        const auto targets = located(b, action.targets);
        return decision == decision_kind::priority && targets &&
            activate_ability(b, player, action.object_id, action.ability_index, *targets, action.payment);
    }
    bool operator()(const attack_action& action) const {
        const auto indexes = positions(action.attacker_ids, b.players[player].battlefield);
        return decision == decision_kind::attackers && indexes &&
               declare_attackers(b, *indexes, action.planeswalker_ids);
    }
    bool operator()(const block_action& action) const {
        std::vector<block> blocks;
        for (const auto& each : action.blocks) {
            const auto index = position(each.blocker_id, b.players[player].battlefield);
            if (!index) return false;
            blocks.push_back({*index, each.attacker_id});
        }
        return decision == decision_kind::blockers && declare_blockers(b, blocks);
    }
    bool operator()(const damage_action& action) const {
        return decision == decision_kind::combat_damage && assign_combat_damage(b, player, action.assignments);
    }
    bool operator()(const discard_action& action) const {
        const auto indexes = positions(action.object_ids, b.players[player].hand);
        return decision == decision_kind::discard && indexes && discard_to_hand_size(b, *indexes);
    }
};
}

// graveyard_source names a permission to cast or play from the graveyard, and belongs to nothing else.
static bool names_unused_permission(const action_payload& payload) {
    return std::visit([](const auto& each) {
        using T = std::decay_t<decltype(each)>;
        if constexpr (std::is_same_v<T, activate_action>) return each.payment.choice.graveyard_source != 0;
        else if constexpr (std::is_same_v<T, play_action> || std::is_same_v<T, turn_up_action> ||
                           std::is_same_v<T, permitted_cast_action> || std::is_same_v<T, mana_action> ||
                           std::is_same_v<T, prepared_cast_action>)
            return each.choice.graveyard_source != 0;
        else return false;
    }, payload);
}

bool engine_detail::carry_out_action(Battle& b, const game_action& action) {
    if (names_unused_permission(action.payload)) return false;
    if (const auto barred = b.barred_results) {   // it may not go on with a loop
        Battle after = b;
        after.barred_results.reset();
        if (!carry_out_action(after, action) || goes_on_looping(*barred, after)) return false;
        after.barred_results = barred;
        b = std::move(after);
        return true;
    }
    const auto decision = current_decision(b);
    return action.player == decision.player &&
        std::visit(dispatch{b, action.player, decision.kind}, action.payload);
}

bool apply_game_action(Battle& b, const game_action& action) {
    if (!engine_detail::carry_out_action(b, action)) return false;
    engine_detail::watch_for_loops(b, action);
    return true;
}

bool is_legal_game_action(const Battle& b, const game_action& action) {
    Battle trial = b;
    return engine_detail::carry_out_action(trial, action);
}

std::optional<std::size_t> replay_game(Battle& b, const game_setup& setup,
                                       const std::vector<game_action>& actions) {
    start_battle(b, setup.decks[0], setup.decks[1], setup.seed, setup.starting_player, setup.companions);
    for (std::size_t i = 0; i < actions.size(); ++i)
        if (!apply_game_action(b, actions[i])) return i;
    return std::nullopt;
}
