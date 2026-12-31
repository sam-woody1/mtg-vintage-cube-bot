#include "effects.h"
#include "static_abilities.h"
#include "rng.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "graveyard_effects.h"
#include "zones.h"
#include "triggers.h"
#include "sagas.h"
#include <algorithm>
#include <utility>
#include <vector>

static std::vector<int> permanent_ids(const Battle& b, const std::vector<target>& targets) {
    std::vector<int> ids;
    ids.reserve(targets.size());
    for (const auto& selection : targets)
        if (selection.permanent_index >= 0)
            ids.push_back(b.players[selection.player_index].battlefield[selection.permanent_index].id);
    return ids;
}

static void apply_timed_change(Battle& b, const std::vector<target>& targets,
                               const continuous_change& change, int until_turn_of = -1) {
    for (int id : permanent_ids(b, targets))
        add_continuous_effect(b, {id, {}, change, until_turn_of < 0, until_turn_of});
}

static void apply_lasting_change(Battle& b, int controller, const effect& e, const std::vector<target>& targets,
                                 const continuous_change& change) {
    if (e.duration == continuous_duration::end_of_turn) {
        apply_timed_change(b, targets, change, e.until_your_next_turn ? controller : -1);
        return;
    }
    for (int id : permanent_ids(b, targets)) {
        continuous_effect lasting{id, {}, change, false};
        if (e.duration == continuous_duration::while_source) lasting.while_source_id = e.while_source_id;
        add_continuous_effect(b, lasting);
    }
}

bool engine_detail::untap_permanent(permanent& object) {
    if (!object.tapped) return false;
    if (auto stun = object.counters.find("stun"); stun != object.counters.end()) {
        if (--stun->second == 0) object.counters.erase(stun);
        return false;
    }
    object.tapped = false;
    return true;
}

static std::vector<target> affected(const Battle& b, int controller, const effect& e, const target& chosen) {
    const target_kind kind = e.target;
    if (engine_detail::is_chosen_target(kind)) {
        target_spec spec{kind, e.filter};
        spec.settled = true;
        if (is_valid_target(b, spec, chosen, controller)) return {chosen};
        return {};
    }
    std::vector<target> result;
    switch (kind) {
        case target_kind::you:
            result.push_back(target{controller, -1});
            break;
        case target_kind::event_player:
        case target_kind::target_controller:
            if (chosen.player_index >= 0 && chosen.permanent_index < 0) result.push_back(chosen);
            break;
        case target_kind::opponent:
        case target_kind::each_opponent:
            result.push_back(target{1 - controller, -1});
            break;
        case target_kind::self:
        case target_kind::created_token:
        case target_kind::event_attackers:
        case target_kind::event_targets:
        case target_kind::event_object:
        case target_kind::countered_source:
        case target_kind::attached:
            if (chosen.permanent_index >= 0) result.push_back(chosen);
            break;
        case target_kind::targeting_object:
            if (chosen.stack_id > 0) result.push_back(chosen);
            break;
        case target_kind::each_player:
            result.push_back(target{b.active_player, -1});
            result.push_back(target{1 - b.active_player, -1});
            break;
        case target_kind::each_permanent:
            for (int p = 0; p < 2; ++p) {
                const auto& field = b.players[p].battlefield;
                for (std::size_t i = 0; i < field.size(); ++i)
                    if (e.filter.empty() || matches_filter(e.filter, b, field[i], controller))
                        result.push_back(target{p, static_cast<int>(i)});
            }
            break;
        case target_kind::each_creature:
            for (int p = 0; p < 2; ++p) {
                const auto& field = b.players[p].battlefield;
                for (std::size_t i = 0; i < field.size(); ++i) {
                    if (e.filter.another && field[i].id == chosen.permanent_id) continue;
                    if (current_has_type(b, field[i], card_type::creature) &&
                        (e.filter.empty() || matches_filter(e.filter, b, field[i], controller))) {
                        result.push_back(target{p, static_cast<int>(i)});
                    }
                }
            }
            break;
        default:
            break;
    }
    return result;
}

void engine_detail::apply_effect(Battle& b, int controller, const effect& e, const target& t,
                                 int source_id, const std::string& source_name) {
    const std::vector<target> targets = affected(b, controller, e, t);

    switch (e.action) {
        case effect_action::damage_unpreventable:
        case effect_action::damage: {
            std::vector<damage_hit> hits;
            for (const auto& each : targets)
                if (const auto recipient = capture_damage_recipient(b, each))
                    hits.push_back({*recipient, e.amount, source_id, source_name, false, false,
                                    e.action != effect_action::damage_unpreventable});
            deal_damage(b, std::move(hits));
            break;
        }
        case effect_action::prevent_damage:
            for (const auto& each : targets)
                if (const auto recipient = capture_damage_recipient(b, each))
                    add_damage_shield(b, *recipient, e.amount, source_name);
            break;
        case effect_action::prevent_combat_damage:
            prevent_combat_damage_this_turn(b, source_name);
            break;
        case effect_action::skip_next_draw:
        case effect_action::replace_next_draw_with_life: {
            const auto kind = e.action == effect_action::skip_next_draw ? draw_rule_kind::skip : draw_rule_kind::gain_life;
            for (const auto& each : targets) replace_next_draw(b, each.player_index, {kind, e.amount}, source_name);
            break;
        }
        case effect_action::gain_life:
            for(const target& each : targets)
                if(each.player_index >= 0 && each.permanent_index == -1)
                    engine_detail::player_gains_life(b, each.player_index, e.amount);
            break;
        case effect_action::add_mana:
            for (const auto& each : targets)
                if (each.player_index >= 0 && each.permanent_index == -1 && e.mana().size() == 1)
                    for (int i = 0; i < (e.amount_is_x ? e.amount : 1); ++i) {
                        add_mana(b.players[each.player_index].mana, e.mana().front());
                        if (e.mana_until_end_of_combat)
                            add_mana(b.players[each.player_index].combat_mana, e.mana().front());
                    }
            break;
        case effect_action::shuffle_hand_graveyard: {
            std::vector<zone_move> moves;
            std::vector<int> players;
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                players.push_back(each.player_index);
                for (const auto& object : b.players[each.player_index].hand) moves.push_back({object.id, {zone::library}});
                for (const auto& object : b.players[each.player_index].graveyard) moves.push_back({object.id, {zone::library}});
            }
            if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
            for (int player : players) engine_detail::shuffle_library(b, player);
            break;
        }
        case effect_action::extra_turn:
            for (const auto& each : targets)
                if (each.player_index >= 0 && each.permanent_index == -1) b.extra_turns.push_back(each.player_index);
            break;
        case effect_action::discard_random: {
            std::vector<zone_move> moves;
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                if (cant_be_forced(b, each.player_index, controller)) continue;
                std::vector<int> hand;
                for (const auto& card_in_hand : b.players[each.player_index].hand) hand.push_back(card_in_hand.id);
                engine_rng::shuffle(hand, b.rng);
                hand.resize(std::min(hand.size(), static_cast<std::size_t>(std::max(e.amount, 0))));
                for (int id : hand) moves.push_back({id, {zone::graveyard}, true});
            }
            if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
            break;
        }
        case effect_action::mill: {
            std::vector<zone_move> moves;
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                const auto& library = b.players[each.player_index].library;
                int count = e.amount;
                for (auto it = library.rbegin(); count > 0 && it != library.rend(); ++it, --count)
                    moves.push_back({it->id, {zone::graveyard}});
            }
            if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
            break;
        }
        case effect_action::discard_hand: {
            std::vector<zone_move> moves;
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                if (cant_be_forced(b, each.player_index, controller)) continue;
                for (const auto& card_in_hand : b.players[each.player_index].hand)
                    moves.push_back({card_in_hand.id, {zone::graveyard}, true});
            }
            if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
            break;
        }
        case effect_action::look_hand:
            for (const auto& each : targets)
                if (each.player_index >= 0 && each.permanent_index == -1)
                    engine_detail::reveal_hand(b, controller, each.player_index);
            break;
        case effect_action::untap_source:
        case effect_action::attach:
        case effect_action::prepare:
        case effect_action::transform:
        case effect_action::exile_return_transformed:
        case effect_action::create_emblem:
        case effect_action::reflexive_trigger:
        case effect_action::sacrifice_unchosen:
        case effect_action::no_maximum_hand_size:
        case effect_action::sacrifice_source:
        case effect_action::source_to_opponent:
        case effect_action::top_to_hand:
        case effect_action::exile_chosen:
        case effect_action::shuffle_self_into_library:
        case effect_action::exile_self:
        case effect_action::exile_hand:
        case effect_action::grant_trigger:
        case effect_action::remove_counter_or_sacrifice:
        case effect_action::sorceries_as_flash:
        case effect_action::copy_spell:
        case effect_action::flip_coin:
        case effect_action::pay_mana:
        case effect_action::remove_counters_for_mana:
        case effect_action::player_protection:
        case effect_action::become_monarch:
        case effect_action::create_linked_token:
        case effect_action::create_token_copy:
        case effect_action::become_copy:
        case effect_action::return_linked:
        case effect_action::schedule:
        case effect_action::source_to_library_top:
        case effect_action::library_look:
        case effect_action::discard:
        case effect_action::discard_chosen:
        case effect_action::put_from_hand:
        case effect_action::sacrifice:
        case effect_action::untap_chosen:
        case effect_action::tap_chosen_for_damage:
        case effect_action::hand_to_library_top:
        case effect_action::return_top_graveyard_creature:
        case effect_action::sacrifice_it:
        case effect_action::exile_it:
        case effect_action::return_it:
        case effect_action::return_it_to_hand:
        case effect_action::warp_exile:
        case effect_action::exile_library_top:
        case effect_action::exile_library:
        case effect_action::exile_graveyard_random:
        case effect_action::cast_exiled:
        case effect_action::cascade:
        case effect_action::miracle:
        case effect_action::graveyard_retrace:
        case effect_action::separate_piles:
        case effect_action::gain_level:
        case effect_action::event_object_damage:
        case effect_action::vote_exile:
        case effect_action::destroy_chosen_random:
        case effect_action::oath_reveal:
        case effect_action::weld:
        case effect_action::keep_cards_exile_rest:
        case effect_action::let_controller_draw:
        case effect_action::mill_for_life_loss:
        case effect_action::enter_attacking:
        case effect_action::cast_discarded:
        case effect_action::additional_combat:
        case effect_action::incubate:
        case effect_action::return_this_card:
        case effect_action::unearth:
        case effect_action::graveyard_choice_to_hand:
        case effect_action::cast_or_take_searched:
        case effect_action::random_permanent_copy:
        case effect_action::copy_new_tokens:
        case effect_action::reveal_top_land:
        case effect_action::copy_chosen_token:
        case effect_action::nantuko_landfall:
        case effect_action::manifest_dread:
        case effect_action::copy_trigger:
        case effect_action::name_card_reveal:
        case effect_action::widow_exile:
        case effect_action::exile_hand_or_chosen:
        case effect_action::adapt:
        case effect_action::permanent_to_library:
        case effect_action::pay_one_repeatedly:
        case effect_action::choose_fighter:
        case effect_action::fighters_fight:
        case effect_action::animate_lands:
        case effect_action::airbend:
        case effect_action::reveal_two_opponent_chooses:
        case effect_action::silver_to_hand:
        case effect_action::extra_land_play:
        case effect_action::mill_repeat:
        case effect_action::exile_three_cast_one:
        case effect_action::exile_copyable:
        case effect_action::cast_copy_of_this:
        case effect_action::grist_mill:
        case effect_action::note_mana:
        case effect_action::exhume:
        case effect_action::split_top_three:
        case effect_action::cast_from_own_graveyard:
        case effect_action::untap_put:
        case effect_action::exile_until_nonland_cast:
        case effect_action::poison_event_amount:
        case effect_action::roll_for_red_mana:
        case effect_action::return_it_tapped:
        case effect_action::grant_lasting_trigger:
        case effect_action::exile_own_graveyard:
        case effect_action::enchant:
        case effect_action::return_and_attach:
        case effect_action::sacrifice_returned:
        case effect_action::create_token_attach:
        case effect_action::endure:
        case effect_action::amass:
        case effect_action::proliferate:
        case effect_action::play_hidden:
        case effect_action::exile_it_from_graveyard:
        case effect_action::linked_to_battlefield:
        case effect_action::linked_to_graveyard:
        case effect_action::play_marked_exiled:
        case effect_action::spell_to_library:
        case effect_action::sacrifice_put_unless_pays:
        case effect_action::attach_to_source:
        case effect_action::return_self_attach:
        case effect_action::gain_ability:
        case effect_action::unattach:
        case effect_action::exchange_control:
        case effect_action::emblem_grant_keyword:
        case effect_action::pay_energy:
        case effect_action::monstrosity:
        case effect_action::return_it_from_graveyard:
        case effect_action::shuffle_it_into_library:
        case effect_action::owner_shuffles_graveyard:
        case effect_action::play_from_graveyard:
        case effect_action::exile_instead_of_graveyard:
            break;
        case effect_action::no_life_gain:
            for (const auto& each : targets)
                if (each.player_index >= 0 && each.permanent_index == -1) b.players[each.player_index].cant_gain_life = true;
            break;
        case effect_action::get_energy:
            for (const auto& each : targets)
                if (each.player_index >= 0 && each.permanent_index == -1) b.players[each.player_index].energy += e.amount;
            break;
        case effect_action::get_experience:
            for (const auto& each : targets)
                if (each.player_index >= 0 && each.permanent_index == -1) b.players[each.player_index].experience += e.amount;
            break;
        case effect_action::top_to_bottom:
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                auto& library = b.players[each.player_index].library;
                if (library.size() > 1) std::rotate(library.begin(), library.end() - 1, library.end());
            }
            break;
        case effect_action::grant_sacrifice_mana:
            for (const auto& object : b.players[controller].battlefield) {
                if (!matches_filter(e.count_filter, b, object, controller)) continue;
                mana_ability granted;
                granted.index = Battle::granted_mana_index;
                for (const auto& each : b.granted_mana_abilities)
                    if (each.object_id == object.id) granted.index = std::max(granted.index, each.ability.index + 1);
                granted.tap_source = false;
                granted.sacrifice_source = true;
                granted.options = e.mana();
                b.granted_mana_abilities.push_back({object.id, granted, b.next_timestamp});
            }
            break;
        case effect_action::attacks_player_this_combat:
            for (int id : permanent_ids(b, targets)) b.must_attack_player.push_back(id);
            break;
        case effect_action::assigns_damage_by_toughness:
            for (int id : permanent_ids(b, targets)) b.damage_by_toughness.push_back(id);
            break;
        case effect_action::damage_cant_be_prevented:
            b.damage_unpreventable_turn = b.turn_number;
            break;
        case effect_action::shuffle_library:
            for (const auto& each : targets)
                if (each.player_index >= 0 && each.permanent_index == -1) engine_detail::shuffle_library(b, each.player_index);
            break;
        case effect_action::shuffle_hand_into_library: {
            std::vector<zone_move> moves;
            std::vector<int> players;
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                players.push_back(each.player_index);
                for (const auto& object : b.players[each.player_index].hand) moves.push_back({object.id, {zone::library}});
            }
            if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
            for (int player : players) engine_detail::shuffle_library(b, player);
            break;
        }
        case effect_action::become_saddled:
            for (int id : permanent_ids(b, targets))
                if (permanent* object = find_permanent(b, id)) object->saddled_turn = b.turn_number;
            break;
        case effect_action::cant_block:
        case effect_action::cant_be_blocked:
            for (const auto& each : targets) {
                combat_restriction restriction{e.action == effect_action::cant_block};
                if (each.permanent_index >= 0)
                    restriction.object_id = b.players[each.player_index].battlefield[each.permanent_index].id;
                else if (each.player_index >= 0)
                    restriction.controller = each.player_index;
                else
                    continue;
                b.combat_restrictions.push_back(restriction);
            }
            break;
        case effect_action::lose_life:
            for (const auto& each : targets)
                if (each.player_index >= 0 && each.permanent_index == -1)
                    lose_life(b.players[each.player_index], e.amount);
            break;
        case effect_action::draw:
            break;
        case effect_action::destroy: {
            std::vector<int> destroyed;
            for (int id : permanent_ids(b, targets))
                if (const permanent* object = find_permanent(b, id);
                    object && !current_has_keyword(b, *object, keyword::indestructible))
                    destroyed.push_back(id);
            engine_detail::move_battlefield_to_graveyard(b, destroyed);
            break;
        }
        case effect_action::adjust_stats: {
            continuous_change change{continuous_operation::adjust_stats};
            change.stats = {e.amount, e.amount};
            apply_timed_change(b, targets, change, e.until_your_next_turn ? controller : -1);
            break;
        }
        case effect_action::counter:
            for (const target& each : targets)
                engine_detail::counter_spell(b, each.stack_id, e.counter().destination);
            break;
        case effect_action::phase_out:
            for (int id : permanent_ids(b, targets)) engine_detail::phase_out(b, id);
            break;
        case effect_action::tap_stun:
            for (const target& each : targets) {
                const int id = b.players[each.player_index].battlefield[each.permanent_index].id;
                engine_detail::tap_permanent(b, id);
                if (permanent* object = find_permanent(b, id)) ++object->counters["stun"];
            }
            break;
        case effect_action::return_to_hand: {
            std::vector<zone_move> moves;
            for (const target& each : targets)
                if (each.stack_id > 0 && engine_detail::find_spell(b, each.stack_id))
                    moves.push_back({each.stack_id, {zone::hand}});
            for (int id : permanent_ids(b, targets)) moves.push_back({id, {zone::hand}});
            if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
            break;
        }
        case effect_action::exile:
        {
            std::vector<zone_move> moves;
            for (int id : permanent_ids(b, targets)) moves.push_back({id, {zone::exile}});
            engine_detail::move_cards_simultaneously(b, moves);
            break;
        }
        case effect_action::look_library_top:
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                const auto& library = b.players[each.player_index].library;
                if (!library.empty())
                    b.players[each.player_index].library_seen_by[controller].push_back(library.back().id);
            }
            break;
        case effect_action::look_random_hand:
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                auto& owner = b.players[each.player_index];
                if (owner.hand.empty() || each.player_index == controller) continue;
                const int id = owner.hand[engine_rng::below(b.rng, static_cast<std::uint32_t>(owner.hand.size()))].id;
                if (std::find(owner.hand_seen_by_opponent.begin(), owner.hand_seen_by_opponent.end(), id) ==
                    owner.hand_seen_by_opponent.end())
                    owner.hand_seen_by_opponent.push_back(id);
            }
            break;
        case effect_action::into_library: {
            zone_destination destination{zone::library};
            destination.library_depth = e.amount - 1;
            for (int id : permanent_ids(b, targets)) engine_detail::move_card(b, id, destination);
            break;
        }
        case effect_action::exile_return: {
            std::vector<zone_move> exiles, returns;
            std::vector<int> cards;
            for (int id : permanent_ids(b, targets)) {
                const permanent* object = find_permanent(b, id);
                if (object && !object->source->token) cards.push_back(object->identity.id);
                exiles.push_back({id, {zone::exile}});
            }
            engine_detail::move_cards_simultaneously(b, exiles);
            for (const auto& each : b.exile)
                if (std::find(cards.begin(), cards.end(), each.identity.id) != cards.end())
                    returns.push_back({each.id, {zone::battlefield}});
            engine_detail::move_cards_simultaneously(b, returns);
            break;
        }
        case effect_action::change_control:
            for (int id : permanent_ids(b, targets)) {
                const bool ends = e.duration == continuous_duration::while_source;
                if (ends) {
                    const permanent* object = find_permanent(b, id);
                    if (!object || !find_permanent(b, e.while_source_id)) continue;
                    b.borrowed.push_back({id, e.while_source_id, controller, object->controller});
                }
                engine_detail::change_control(b, id, controller, !ends);
            }
            break;
        case effect_action::return_graveyard_to_battlefield:
        case effect_action::return_graveyard_to_owner_battlefield:
        case effect_action::return_graveyard_to_hand:
        case effect_action::exile_graveyard_card:
        case effect_action::graveyard_to_library_top:
        case effect_action::graveyard_to_library_bottom:
        case effect_action::exile_graveyard:
        case effect_action::graveyard_to_bottom:
            for (const target& each : targets) apply_graveyard_effect(b, controller, e, each);
            break;
        case effect_action::grant_temporary_cast:
            if (const auto* cast = e.temporary_cast()) {
                for (const target& each : targets) {
                    const int id = each.graveyard_id > 0 ? each.graveyard_id : each.exile_id;
                    play_permission_terms terms;
                    terms.alternatives = cast->plain_cast;
                    terms.only_graveyard_exiled = cast->plain_cast && cast->exile_on_leave_stack;
                    grant_temporary_cast_permission(b, controller, id, cast->alternate_cost,
                                                    cast->exile_on_leave_stack, false, terms);
                }
            }
            break;
        case effect_action::apply_continuous:
            if (const auto* change = e.continuous()) {
                if (e.amount_is_count || e.amount_is_graveyard_types) {
                    continuous_change scaled = *change;
                    scaled.stats = {change->stats.power * e.amount, change->stats.toughness * e.amount};
                    if (e.amount != 0) apply_lasting_change(b, controller, e, targets, scaled);
                } else {
                    apply_lasting_change(b, controller, e, targets, *change);
                }
            }
            break;
        case effect_action::create_token:
            if (e.token)
                for (const target& each : targets)
                    if (each.player_index >= 0 && each.permanent_index == -1)
                        engine_detail::create_tokens(b, each.player_index, card_ref(e.token), e.amount,
                                                     e.token_tapped, e.token_attacking);
            break;
        case effect_action::remove_counters:
            for (int id : permanent_ids(b, targets))
                if (permanent* object = find_permanent(b, id)) {
                    auto found = object->counters.find(e.counter_kind);
                    if (found == object->counters.end()) continue;
                    found->second -= std::min(found->second, e.amount);
                    if (found->second == 0) object->counters.erase(found);
                }
            break;
        case effect_action::put_counters:
        case effect_action::double_counters:
            for (int id : permanent_ids(b, targets))
                if (permanent* object = find_permanent(b, id)) {
                    const int added = e.action == effect_action::put_counters ? e.amount
                                                                              : object->counter_count(e.counter_kind);
                    const int before = object->counter_count(e.counter_kind);
                    if (added > 0) {
                        object->counters[e.counter_kind] += added;
                        object->counter_timestamps[e.counter_kind] = b.next_timestamp++;
                    }
                    if (added > 0 && e.counter_kind == "lore") engine_detail::raise_lore_counters(b, id, before);
                }
            break;
        case effect_action::search_library:
            break;
        case effect_action::win_game:
            break;
        case effect_action::tap:
        case effect_action::untap:
        case effect_action::tap_or_untap:
            for (int id : permanent_ids(b, targets))
                if (permanent* object = find_permanent(b, id)) {
                    const bool untapping = e.action == effect_action::untap ||
                                           (e.action == effect_action::tap_or_untap && object->tapped);
                    if (untapping) engine_detail::untap_permanent(*object);
                    else engine_detail::tap_permanent(b, id);
                }
            break;
        case effect_action::explore:
        case effect_action::fight:
            break;
    }
}

