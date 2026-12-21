#include "replay_policy.h"
#include "continuous_effects.h"
#include "effects.h"
#include "static_abilities.h"

#include <algorithm>
#include <numeric>

namespace {
std::optional<std::vector<target>> choose_targets(const Battle& b, int player,
    const std::vector<target_spec>& specs, int casting_id = 0) {
    std::vector<target> choices{{1 - player}, {player}};
    std::vector<int> permanent_ids{0, 0};   // the object ID behind each choice, for the game action
    for (int seat : {1 - player, player}) {
        const auto& field = b.players[seat].battlefield;
        for (std::size_t i = 0; i < field.size(); ++i) {
            choices.push_back({seat, static_cast<int>(i)});
            permanent_ids.push_back(field[i].id);
        }
        permanent_ids.resize(choices.size(), 0);
        for (const auto& object : b.players[seat].graveyard)
            if (object.id != casting_id) choices.push_back({-1, -1, 0, object.id});
    }
    for (const auto& object : b.priority.stack) choices.push_back({-1, -1, object.id});
    for (const auto& object : b.exile)
        if (object.id != casting_id) choices.push_back({-1, -1, 0, 0, object.id});
    std::vector<target> result;
    for (const auto& spec : specs) {
        const auto selected = std::find_if(choices.begin(), choices.end(), [&](const auto& choice) {
            return is_valid_target(b, spec, choice, player);
        });
        if (selected == choices.end()) return std::nullopt;
        target pick = *selected;
        if (pick.permanent_index >= 0) {
            pick.permanent_id = permanent_ids[selected - choices.begin()];
            pick.player_index = -1;
            pick.permanent_index = -1;
        }
        result.push_back(pick);
    }
    return result;
}

std::optional<game_action> priority_action(Battle& b, int player) {
    const bool main = b.active_player == player &&
        (b.step == turn_step::main1 || b.step == turn_step::main2) && b.priority.stack.empty();
    const auto attempt = [&](action_payload payload) -> std::optional<game_action> {
        game_action action{player, std::move(payload)};
        return apply_game_action(b, action) ? std::optional<game_action>{std::move(action)} : std::nullopt;
    };
    if (main) {
        const auto& state = b.players[player];
        for (std::size_t i = 0; i < state.hand.size(); ++i)
            if (state.hand[i].source->has_type(card_type::land))
                if (auto result = attempt(play_action{state.hand[i].id})) return result;
        for (std::size_t i = 0; i < state.battlefield.size(); ++i)
            if (auto result = attempt(tap_action{state.battlefield[i].id})) return result;
        for (std::size_t i = 0; i < state.hand.size(); ++i)
            if (auto picks = choose_targets(b, player, targets_needed(state.hand[i].source)))
                if (auto result = attempt(play_action{state.hand[i].id, std::move(*picks)})) return result;
        for (const auto& object : state.hand) {   // an adventure (rule 715.3) or an MDFC's back face
            const auto face = object.source->face;
            if ((face != face_kind::adventure && face != face_kind::modal) || !object.source->face_card) continue;
            cost_choice adventure;
            adventure.adventure = face == face_kind::adventure;
            adventure.back_face = face == face_kind::modal;
            if (auto picks = choose_targets(b, player, targets_needed(*object.source->face_card)))
                if (auto result = attempt(play_action{object.id, std::move(*picks), adventure})) return result;
        }
        for (const auto& object : state.battlefield) {   // a prepared permanent's spell
            if (!object.prepared || !object.source->face_card) continue;
            if (auto picks = choose_targets(b, player, targets_needed(*object.source->face_card)))
                if (auto result = attempt(prepared_cast_action{object.id, std::move(*picks)})) return result;
        }
        // A flashback or escape spell, a land (Crucible of Worlds), or any card while the player
        // may play from their graveyard (Yawgmoth's Will).
        for (const auto& object : state.graveyard) {
            const auto& own = object.source->cast_from_graveyard;
            // Lane Q: escape granted by a static ability (Underworld Breach), when the card has none.
            const int granted = own ? 0 : granted_escape_exiles(b, player, object.source);
            const bool lurrus = !own && graveyard_cast_source(b, player, object.source) != 0;   // lane U
            if (!own && granted == 0 && !lurrus && !object.source->has_type(card_type::land) &&
                !may_play_from_graveyard(b, player))
                continue;
            cost_choice choice;
            const int exiles = own ? own->escape_exiles : may_play_from_graveyard(b, player) || lurrus ? 0 : granted;
            // escape: the first other cards there are exiled
            for (const auto& other : state.graveyard)
                if (other.id != object.id && static_cast<int>(choice.exile_ids.size()) < exiles)
                    choice.exile_ids.push_back(other.id);
            if (auto picks = choose_targets(b, player, targets_needed(object.source), object.id))
                if (auto result = attempt(graveyard_cast_action{object.id, std::move(*picks), {}, choice}))
                    return result;
        }
        for (const auto& option : b.cast_permissions) {
            const auto location = engine_detail::locate_card(b, option.object_id);
            if (!location) continue;
            const auto* object = engine_detail::spell_cast_card_at(b, *location);
            if (!object) continue;
            if (auto picks = choose_targets(b, player, targets_needed(object->source), object->id))
                if (auto result = attempt(permitted_cast_action{object->id, option.id, std::move(*picks), {}}))
                    return result;
        }
    }
    return attempt(pass_action{});
}

block_action choose_blocks(const Battle& b, int defender) {
    block_action result;
    const auto& field = b.players[defender].battlefield;
    for (const auto& attacker : b.players[1 - defender].battlefield) {
        if (!attacker.attacking) continue;
        for (std::size_t i = 0; i < field.size(); ++i) {
            const auto& blocker = field[i];
            if (current_power(b, blocker) < current_toughness(b, attacker) &&
                !current_has_keyword(b, blocker, keyword::deathtouch)) continue;
            result.blocks.push_back({blocker.id, attacker.id});
            if (is_legal_game_action(b, {defender, result})) break;
            result.blocks.pop_back();
        }
    }
    return result;
}

damage_action choose_damage(const Battle& b) {
    damage_action result;
    for (const auto& choice : pending_combat_damage(b)) {
        combat_damage_assignment assignment{choice.attacker_id, {}};
        int remaining = choice.damage;
        for (const auto& blocker : choice.blockers) {
            const int damage = choice.can_damage_defender ? std::min(remaining, blocker.lethal_damage) : remaining;
            assignment.blockers.push_back({blocker.id, damage});
            remaining -= damage;
        }
        assignment.to_defender = remaining;
        result.assignments.push_back(std::move(assignment));
    }
    return result;
}
}

std::optional<game_action> play_demo_action(Battle& b) {
    const auto decision = current_decision(b);
    const int player = decision.player;
    game_action action{player, advance_action{}};
    switch (decision.kind) {
        case decision_kind::finished: return std::nullopt;
        case decision_kind::opening_hand: action.payload = keep_action{}; break;
        case decision_kind::advance: break;
        case decision_kind::replacement: {
            const auto choice = zone_choice_for(b, player);
            // Pay life while it is cheap; discard the first land card for "you may discard a land card instead";
            // enter as a copy of the first listed object (lane S).
            int selection = choice->kind == zone_choice_kind::discard_land || choice->kind == zone_choice_kind::copy
                                ? 1
                            : choice->kind == zone_choice_kind::pay_life && b.players[player].life > 6 ? 1 : 0;
            // Lane V, "as this enters, choose ...": the opponent, or the name of a permanent they
            // control (else the first option).
            if (choice->kind == zone_choice_kind::entry_choice) {
                selection = 0;
                for (std::size_t i = 0; i < choice->options.size(); ++i) {
                    const auto& option = choice->options[i];
                    const auto& theirs = b.players[1 - player].battlefield;
                    const bool wanted =
                        choice->entry_kind == entry_choice_kind::player ? option.source_id == 1 - player
                        : choice->entry_kind == entry_choice_kind::card_name &&
                              std::any_of(theirs.begin(), theirs.end(), [&](const permanent& each) {
                                  return each.source->card_name == option.source_name;
                              });
                    if (wanted) {
                        selection = static_cast<int>(i);
                        break;
                    }
                }
            }
            action.payload = replacement_action{choice->id, selection};
            break;
        }
        case decision_kind::game_event: {
            const auto choice = event_choice_for(b, player);
            game_event_action event{choice->id, 0};
            int remaining = choice->amount_to_distribute;
            if (choice->kind == event_choice_kind::damage_distribution) {
                for (const auto& source : choice->options) {
                    const int amount = std::min(source.limit, remaining);
                    event.distribution.push_back(amount);
                    remaining -= amount;
                }
            }
            action.payload = std::move(event);
            break;
        }
        case decision_kind::library_search: {
            const auto search = library_search_for(b, player);
            std::optional<int> picked;
            if (!search->options.empty()) picked = search->options.front().object_id;
            action.payload = search_action{search->request_id, picked};
            break;
        }
        case decision_kind::library_look: {
            const auto look = library_look_for(b, player);
            action.payload = look_action{look->request_id, default_library_look(*look)};
            break;
        }
        case decision_kind::copy_targets: {   // a copy keeps its targets
            const auto view = copy_targets_for(b, player);
            action.payload = copy_action{view->request_id, std::vector<target>(view->specs.size())};
            break;
        }
        case decision_kind::color_choice:   // the first color allowed
            action.payload = color_action{color_choice_for(b, player)->request_id, color_bit(card_color::white)};
            break;
        case decision_kind::optional_choice: {   // "you may": always yes (but "you may cast that card": no)
            const auto view = optional_choice_for(b, player);
            action.payload = optional_action{view->request_id, view->cast_object_id == 0};
            break;
        }
        case decision_kind::mana_payment: {   // pay from the pool if it can
            const auto request = mana_payment_for(b, player);
            action.payload = payment_action{request->request_id, can_pay(b.players[player].mana, request->cost)};
            break;
        }
        case decision_kind::hand_choice: {
            const auto choice = hand_choice_for(b, player);
            action.payload = hand_choice_action{choice->request_id, default_hand_choice(*choice)};
            break;
        }
        case decision_kind::permanent_choice: {
            const auto choice = permanent_choice_for(b, player);
            auto picks = default_permanent_choice(*choice);
            // Lane V: proliferate only its own permanents.
            if (choice->purpose == permanent_choice_purpose::proliferate)
                picks.erase(std::remove_if(picks.begin(), picks.end(), [&](int id) {
                                const permanent* object = find_permanent(b, id);
                                return !object || object->controller != player;
                            }),
                            picks.end());
            action.payload = permanent_choice_action{choice->request_id, std::move(picks)};
            break;
        }
        case decision_kind::trigger: {
            // A modal ability: the first choice of modes whose targets can be chosen (rule 603.3c).
            const auto entry = b.priority.pending.front();
            for (const auto& modes : mode_choices(mode_rule_of(entry.source, entry.event, entry.ability_index), 96, entry.x)) {
                auto picks = choose_targets(b, player, targets_needed(entry.source, entry.event, entry.ability_index,
                                                                      entry.source_object_id, modes,
                                                                      engine_detail::counted_targets(entry)));
                if (!picks) continue;
                action.payload = trigger_action{0, std::move(*picks), {}, modes};
                if (apply_game_action(b, action)) return action;
            }
            return std::nullopt;
        }
        case decision_kind::priority: return priority_action(b, player);
        case decision_kind::attackers: {
            attack_action attacks;
            const auto& field = b.players[player].battlefield;
            for (std::size_t i = 0; i < field.size(); ++i)
                if (can_attack(b, field[i])) attacks.attacker_ids.push_back(field[i].id);
            action.payload = std::move(attacks);
            break;
        }
        case decision_kind::blockers: action.payload = choose_blocks(b, player); break;
        case decision_kind::combat_damage: action.payload = choose_damage(b); break;
        case decision_kind::discard: {
            discard_action discard;
            const auto& hand = b.players[player].hand;
            for (std::size_t i = hand_size_limit(b, player); i < hand.size(); ++i) discard.object_ids.push_back(hand[i].id);
            action.payload = std::move(discard);
            break;
        }
    }
    return apply_game_action(b, action) ? std::optional<game_action>{std::move(action)} : std::nullopt;
}
