#include "mana_abilities.h"
#include "continuous_effects.h"
#include "damage.h"
#include "effects.h"
#include "sacrifice_costs.h"
#include "static_abilities.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>
#include <array>
#include <utility>

namespace {
struct basic_land_type {
    const char* subtype;
    mana_cost mana;
};

mana_cost one_of(int mana_cost::* color) {
    mana_cost result;
    result.*color = 1;
    return result;
}

const std::array<basic_land_type, 5>& basic_land_types() {
    static const std::array<basic_land_type, 5> types{{
        {"Plains", one_of(&mana_cost::w_cost)}, {"Island", one_of(&mana_cost::u_cost)},
        {"Swamp", one_of(&mana_cost::b_cost)}, {"Mountain", one_of(&mana_cost::r_cost)},
        {"Forest", one_of(&mana_cost::g_cost)},
    }};
    return types;
}

mana_cost to_cost(const mana_pool& pool) {
    mana_cost cost;
    cost.w_cost = pool.white;
    cost.u_cost = pool.blue;
    cost.b_cost = pool.black;
    cost.r_cost = pool.red;
    cost.g_cost = pool.green;
    cost.colorless_cost = pool.colorless;
    return cost;
}

void add_option(std::vector<mana_cost>& options, const mana_cost& mana) {
    if (std::find(options.begin(), options.end(), mana) == options.end()) options.push_back(mana);
}

bool controls(const Battle& b, int player, bool (*matches)(const permanent&, const activation_condition&),
              const activation_condition& condition) {
    const auto& field = b.players[player].battlefield;
    return std::any_of(field.begin(), field.end(), [&](const permanent& object) {
        return matches(object, condition);
    });
}

// Its current subtypes: "Each land is a Swamp" counts (rule 305.6).
bool has_listed_subtype(const Battle& b, int player, const activation_condition& condition) {
    const auto& field = b.players[player].battlefield;
    return std::any_of(field.begin(), field.end(), [&](const permanent& object) {
        return std::any_of(condition.subtypes.begin(), condition.subtypes.end(), [&](const std::string& subtype) {
            return current_has_subtype(b, object, subtype);
        });
    });
}

bool is_basic_land(const permanent& object, const activation_condition&) {
    return object.source->has_type(card_type::land) && object.source->has_supertype(card_supertype::basic);
}
}

int engine_detail::count_controlled(const Battle& b, int player, card_type type) {
    const auto& field = b.players[player].battlefield;
    return static_cast<int>(std::count_if(field.begin(), field.end(), [&](const permanent& object) {
        return current_has_type(b, object, type);
    }));
}

bool engine_detail::activation_condition_met(const Battle& b, int player, const permanent* source,
                                             const activation_condition& condition) {
    switch (condition.kind) {
        case activation_condition_kind::none:
            return true;
        case activation_condition_kind::control_subtype:
            return has_listed_subtype(b, player, condition);
        case activation_condition_kind::entered_this_turn_or_control_basic:
            return (source && source->entered_turn == b.turn_number) || controls(b, player, is_basic_land, condition);
        case activation_condition_kind::exactly_seven_cards_in_hand:
            return b.players[player].hand.size() == 7;
        case activation_condition_kind::control_artifacts_at_least:
            return count_controlled(b, player, card_type::artifact) >= condition.count;
        case activation_condition_kind::your_turn:
            return b.active_player == player;
        case activation_condition_kind::attached:   // lane R
            return source && source->attached_to != 0;
        case activation_condition_kind::delirium:   // lane S
            return has_delirium(b, player);
        case activation_condition_kind::attacked_this_turn:   // lane T
            return source && source->attacked_turn == b.turn_number && b.turn_number > 0;
        case activation_condition_kind::no_charge_counters:   // MTGO cube
            return source && source->counter_count("charge") == 0;
        case activation_condition_kind::control_matching:   // lane T (ferocious)
            return std::any_of(b.players[player].battlefield.begin(), b.players[player].battlefield.end(),
                               [&](const permanent& object) {
                                   return matches_filter(condition.filter, permanent_filter_subject(b, object), player);
                               });
    }
    return false;
}

std::vector<mana_ability> mana_abilities_of(const Battle& b, const permanent& object) {
    // The options of an ability that depend on this permanent.
    const auto read_variable = [&](mana_ability& ability) {
        auto& options = ability.options;
        if (ability.variable == mana_variable::imprinted_colors) {
            // "One mana of any of the exiled card's colors": the colors of the cards exiled with it.
            color_mask colors = 0;
            for (const auto& link : b.linked_exiles)
                if (link.source_object_id == object.id)
                    for (const auto& exiled : b.exile)
                        if (exiled.identity.id == link.card) colors |= printed_colors(*exiled.source) | painted_colors(b);
            options.erase(std::remove_if(options.begin(), options.end(), [colors](const mana_cost& option) {
                return (cost_colors(option) & colors) == 0;
            }), options.end());
        } else if (ability.variable == mana_variable::noted_mana) {   // MTGO cube (Jeweled Amulet)
            options.erase(std::remove_if(options.begin(), options.end(), [&](const mana_cost& option) {
                const int amounts[] = {option.w_cost, option.u_cost, option.b_cost, option.r_cost, option.g_cost,
                                       option.colorless_cost};
                return object.noted_mana == 0 || amounts[object.noted_mana - 1] == 0;
            }), options.end());
        } else if (ability.variable == mana_variable::luck_counter) {   // lane Y (Gemstone Caverns)
            if (object.counter_count("luck") > 0) options.erase(options.begin());
            else options.resize(1);
        } else if (ability.variable == mana_variable::source_power) {
            // "X mana in any combination of {U} and/or {R}, where X is its power": option k is X-k
            // of the first and k of the second. With power 0 or less there is nothing to add.
            const auto first = options[0], second = options[1];
            const int power = current_power(b, object);
            options.clear();
            for (int k = 0; power > 0 && k <= power; ++k) {
                mana_pool mix;
                for (int i = 0; i < power; ++i) add_mana(mix, i < power - k ? first : second);
                options.push_back(to_cost(mix));
            }
        }
    };
    std::vector<mana_ability> result;
    // Lane X: abilities an effect gave it this turn (Rain of Filth), after its own.
    const auto granted = [&] {
        for (const auto& source : lending_cards(b, object)) {   // MTGO cube: those of cards exiled with a Cauldron
            mana_ability own;
            if (source->produces.mana_value() > 0) add_option(own.options, source->produces);
            own.index = lent_index(source, 0);
            if (!own.options.empty()) result.push_back(std::move(own));
            for (const auto& ability : source->mana_abilities) {
                if (ability.exile_from_hand || ability.gained != 0) continue;
                result.push_back(ability);
                result.back().index = lent_index(source, ability.index);
                read_variable(result.back());
            }
        }
        for (const auto& each : b.granted_mana_abilities)
            if (each.object_id == object.id && !lost_abilities_since(b, object, each.timestamp)) result.push_back(each.ability);
        return result;
    };
    const bool printed = has_printed_abilities(b, object);
    if (!printed && object.gained_abilities.empty()) return granted();
    mana_ability intrinsic;
    intrinsic.index = 0;
    if (printed && object.source->produces.mana_value() > 0) add_option(intrinsic.options, object.source->produces);
    // Options from basic land types come in WUBRG order. A land type gained from an effect
    // brings its mana ability (rule 305.6).
    if (printed && current_has_type(b, object, card_type::land))
        for (const auto& basic : basic_land_types())
            if (current_has_subtype(b, object, basic.subtype)) add_option(intrinsic.options, basic.mana);
    if (!intrinsic.options.empty()) result.push_back(std::move(intrinsic));
    for (const auto& ability : object.source->mana_abilities) {
        if (ability.exile_from_hand) continue;
        // Lane R: one gained from its own gain_ability instruction works only once gained.
        if (ability.gained == 0 ? !printed : !has_ability_now(b, object, ability.gained)) continue;
        result.push_back(ability);
        read_variable(result.back());
    }
    return granted();
}

std::vector<mana_ability> hand_mana_abilities(const card& definition) {
    std::vector<mana_ability> result;
    for (const auto& ability : definition.mana_abilities)
        if (ability.exile_from_hand) result.push_back(ability);
    return result;
}

bool may_activate_mana_abilities(const Battle& b, int player) {
    if (player < 0 || player > 1) return false;
    if (b.paying_player >= 0) return b.paying_player == player;
    // Also while casting a card as an ability resolves ("You may cast that card").
    const auto casting = optional_choice_for(b, player);
    return priority_player(b) == player || mana_payment_player(b) == player ||
           (casting && casting->cast_object_id != 0);
}

bool activate_mana_ability(Battle& b, int player, int object_id, int ability_index, int option,
                           const std::optional<mana_pool>& allocation, const cost_choice& choice) {
    if (!may_activate_mana_abilities(b, player) || option < 0 || choice.counter_kind != 0 || !choice.mana.empty()) return false;
    const auto location = engine_detail::locate_card(b, object_id);
    if (!location) return false;

    permanent* source = nullptr;
    std::vector<mana_ability> abilities;
    std::string source_name;
    if (location->area == zone::battlefield) {
        source = find_permanent(b, object_id);
        if (!source || source->controller != player) return false;
        abilities = mana_abilities_of(b, *source);
        source_name = source->source->card_name;
    } else if (location->area == zone::hand && location->player == player) {
        const card& definition = b.players[player].hand[location->index].source;
        abilities = hand_mana_abilities(definition);
        source_name = definition.card_name;
    } else {
        return false;
    }

    if (activation_forbidden(b, source_name)) return false;   // lane V: Phyrexian Revoker
    // "Activate only as an instant" (Lion's Eye Diamond, the one that discards the hand): never while
    // a spell is being cast or something is being paid for.
    const auto lion = std::find_if(abilities.begin(), abilities.end(), [&](const mana_ability& item) {
        return item.index == ability_index && item.discard_hand;
    });
    if (lion != abilities.end() && (b.paying_player >= 0 || priority_player(b) != player)) return false;
    const auto ability = std::find_if(abilities.begin(), abilities.end(), [&](const mana_ability& item) {
        return item.index == ability_index;
    });
    if (ability == abilities.end() || static_cast<std::size_t>(option) >= ability->options.size()) return false;
    if (!engine_detail::activation_condition_met(b, player, source, ability->condition)) return false;
    if (ability->tap_source && (!source || !can_tap_as_cost(b, *source))) return false;
    // Exhaust: once per permanent. "Activate only once each turn."
    if (ability->exhaust && (!source || std::count(source->exhausted_mana_abilities.begin(),
                                                   source->exhausted_mana_abilities.end(), ability_index) > 0))
        return false;
    if (ability->once_per_turn) {
        if (!source) return false;
        const auto last = source->mana_ability_turns.find(ability_index);
        if (last != source->mana_ability_turns.end() && last->second == b.turn_number) return false;
    }
    // "Remove a charge counter from this artifact": only counters it has.
    if (ability->remove_counter_count > 0 &&
        (!source || source->counter_count(ability->remove_counter_kind) < ability->remove_counter_count))
        return false;
    // Lane W: "Tap an untapped artifact you control": exactly one, chosen in tap_ids.
    permanent* tapping = nullptr;
    if (ability->tap_cost) {
        if (choice.tap_ids.size() != 1) return false;
        tapping = find_permanent(b, choice.tap_ids.front());
        if (!tapping || tapping->controller != player || tapping->tapped ||
            !matches_filter(*ability->tap_cost, permanent_filter_subject(b, *tapping), player))
            return false;
    } else if (!choice.tap_ids.empty()) {
        return false;
    }
    const auto sacrifices = engine_detail::check_sacrifices(b, player, object_id, ability->sacrifices,
                                                           choice.sacrifice_ids);
    if (!sacrifices) return false;
    auto& state = b.players[player];
    if (ability->life > state.life) return false;   // rule 119.4: a player can pay only life they have
    mana_cost total = source ? reduced_ability_cost(b, player, source, ability->cost) : ability->cost;
    cost_choice paying = choice;
    if (source && any_color_activates(b, *source)) engine_detail::loosen_mana(total, paying, false);   // MTGO cube
    const auto cost = engine_detail::plan_cost_payment(state, state.life - ability->life, total, paying, allocation);
    if (!cost) return false;

    if (ability->discard_hand) {
        b.before_mana.reset();   // "only as an instant": before any cast that follows
    } else if ((ability->sacrifice_source || !sacrifices->empty()) && b.paying_player < 0 && locked_battle(b, player) == nullptr &&
               (priority_player(b) == player || optional_choice_player(b) == player)) {
        b.before_mana.reset();
        b.before_mana = std::make_shared<const Battle>(b);
        b.before_mana_player = player;
    }
    // Pay every cost, then produce the mana and apply the rest of the ability.
    state.mana = cost->mana;
    spend_combat_mana(state);
    state.restricted_mana = cost->restricted;
    // Lane P: "Whenever you tap a Forest for mana, add an additional {G}": judged as it is tapped, before
    // the rest of the cost can move it.
    mana_cost additional;
    int same_types = 0;   // MTGO cube (Kinnan)
    if (ability->tap_source) {
        engine_detail::tap_permanent(b, object_id);
        additional = extra_mana_when_tapped(b, player, *source);
        same_types = extra_produced_mana(b, player, *source);
    }
    if (ability->exert) source->exerted_by = player;   // lane Y
    if (tapping) engine_detail::tap_permanent(b, tapping->id);   // lane W
    if (ability->exhaust) source->exhausted_mana_abilities.push_back(ability_index);
    if (ability->once_per_turn) source->mana_ability_turns[ability_index] = b.turn_number;
    if (ability->remove_counter_count > 0) {
        const auto found = source->counters.find(ability->remove_counter_kind);
        if ((found->second -= ability->remove_counter_count) == 0) source->counters.erase(found);
    }
    // "If there are no mining counters on this land, sacrifice it": checked as the cost is paid,
    // before anything moves, so the source is still here.
    const bool sacrifice_empty = ability->sacrifice_if_no_counters && source &&
                                 source->counter_count(ability->remove_counter_kind) == 0;
    const int life = ability->life + cost->life;
    if (life > 0) lose_life(state, life);
    bool moved = false;
    std::vector<zone_move> to_graveyard;
    if (ability->discard_hand)
        for (const auto& card_in_hand : state.hand) to_graveyard.push_back({card_in_hand.id, {zone::graveyard}, true});
    const int charge = source ? source->counter_count("charge") : 0;   // MTGO cube: before the source moves
    if (ability->sacrifice_source) to_graveyard.push_back({object_id, engine_detail::sacrifice_destination()});
    for (int id : *sacrifices) to_graveyard.push_back({id, engine_detail::sacrifice_destination()});
    if (to_graveyard.size() == 1) {
        moved = engine_detail::request_card_move(b, to_graveyard.front().object_id, to_graveyard.front().destination);
    } else if (!to_graveyard.empty()) {
        engine_detail::move_cards_simultaneously(b, to_graveyard);
        moved = true;
    }
    if (ability->exile_from_hand) moved = engine_detail::request_card_move(b, object_id, {zone::exile});

    int times = 1;
    if (ability->multiplier == mana_multiplier::creatures_you_control)
        times = engine_detail::count_controlled(b, player, card_type::creature);
    else if (ability->multiplier == mana_multiplier::artifacts_you_control)
        times = engine_detail::count_controlled(b, player, card_type::artifact);
    else if (ability->multiplier == mana_multiplier::charge_counters)
        times = charge;
    mana_pool produced;
    for (int i = 0; i < times; ++i) add_mana(produced, ability->options[static_cast<std::size_t>(option)]);
    // A triggered mana ability resolves at once (rule 605.1b), and its mana has no restriction.
    if (produced.total() > 0) add_mana(state.mana, additional);   // "tapped for mana" only if it made some (106.12a)
    if (ability->restriction == mana_restriction::none) {
        add_mana(state.mana, to_cost(produced));
    } else if (produced.total() > 0) {
        state.restricted_mana.push_back({produced, ability->restriction});
    }
    if (ability->self_damage > 0)
        engine_detail::deal_damage(b, {{{player, 0}, ability->self_damage, object_id, source_name}});
    // The rest of the ability: sacrificing the emptied source (Gemstone Mine).
    if (sacrifice_empty && find_permanent(b, object_id) && find_permanent(b, object_id)->controller == player)
        moved = engine_detail::request_card_move(b, object_id, engine_detail::sacrifice_destination()) || moved;

    // MTGO cube (Kinnan): one mana of any type the permanent produced: the player's choice if there are several.
    if (same_types > 0 && produced.total() > 0) {
        std::vector<mana_cost> types;
        const mana_cost made = to_cost(produced);
        for (int mana_cost::*each : {&mana_cost::w_cost, &mana_cost::u_cost, &mana_cost::b_cost, &mana_cost::r_cost,
                                     &mana_cost::g_cost, &mana_cost::colorless_cost})
            if (made.*each > 0) {
                types.emplace_back();
                types.back().*each = 1;
            }
        if (types.size() == 1 || engine_detail::pending_game_event(b))
            for (int i = 0; i < same_types; ++i) add_mana(state.mana, types.front());
        else
            engine_detail::start_mana_choice(b, player, types, same_types);
    }
    // Paying for something mid-resolution: triggers wait until a player next gets priority.
    if (b.priority.resolving || b.paying_player >= 0) return true;
    b.priority.one_pass = false;
    if (engine_detail::pending_game_event(b)) {   // a choice about a card moved to pay for it comes first
        engine_detail::grant_priority(b, player);
        return true;
    }
    // Mana is made before the spell it is for is cast, where the rules let it be made during the cast
    // (605.3a). So whatever triggered waits, as it would then, until that spell is on the stack or the
    // player passes (pass_priority, grant_priority): it never blocks a sorcery-speed spell.
    if (moved || ability->life > 0 || ability->self_damage > 0) check_state_based_actions(b);
    if (engine_detail::pending_game_event(b)) engine_detail::grant_priority(b, player);
    return true;
}

bool engine_detail::make_mana_while_paying(Battle& b, int player, const std::vector<mana_step>& steps) {
    b.paying_player = player;
    const auto use = [&](const mana_step& step) {
        if (!activate_mana_ability(b, player, step.object_id, step.ability_index, step.option, step.allocation, step.choice))
            return false;
        for (const int answer : step.answers) {
            if (zone_choice_player(b) == player) {
                if (!choose_zone_replacement(b, player, zone_choice_for(b, player)->id, answer)) return false;
            } else if (event_choice_player(b) == player) {
                if (!choose_game_event(b, player, event_choice_for(b, player)->id, answer)) return false;
            } else {
                return false;
            }
        }
        return !pending_game_event(b);
    };
    const bool made = std::all_of(steps.begin(), steps.end(), use);
    b.paying_player = -1;
    return made;
}
