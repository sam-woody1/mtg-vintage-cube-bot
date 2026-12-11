#include "continuous_effects.h"
#include "test_support.h"

namespace {
card object_definition(card_type type, int power = 0, int toughness = 0) {
    card result;
    result.card_name = "Layer test fixture";
    result.types = {type};
    result.power = power;
    result.toughness = toughness;
    return result;
}

continuous_effect change(continuous_operation operation, int target = 0) {
    continuous_effect result;
    result.target_id = target;
    result.change.operation = operation;
    return result;
}

void test_layer_order(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    auto artifact = object_definition(card_type::artifact);
    const int slot = put_on_battlefield(b, 0, artifact);
    const auto& object = b.players[0].battlefield[slot];
    const int id = object.id;

    auto boost = change(continuous_operation::adjust_stats);
    boost.filter.type = card_type::creature;
    boost.filter.color = card_color::blue;
    boost.change.stats = {1, 2};
    CHECK(add_continuous_effect(b, boost));
    CHECK(add_continuous_effect(b, change(continuous_operation::swap_stats, id)));
    auto base = change(continuous_operation::set_stats, id);
    base.change.stats = {2, 4};
    CHECK(add_continuous_effect(b, base));
    auto blue = change(continuous_operation::set_colors, id);
    blue.change.colors = color_bit(card_color::blue);
    CHECK(add_continuous_effect(b, blue));
    auto animate = change(continuous_operation::add_type, id);
    animate.change.type = card_type::creature;
    CHECK(add_continuous_effect(b, animate));
    const auto view = current_characteristics(b, object);
    CHECK(view.has_type(card_type::artifact) && view.has_type(card_type::creature));
    CHECK(view.colors == color_bit(card_color::blue));
    CHECK(view.stats.power == 6 && view.stats.toughness == 3);
    CHECK(current_power(b, object) == 6 && current_toughness(b, object) == 3);
    advance_to(b, turn_step::cleanup);
    CHECK(b.continuous_effects.empty());
    CHECK(!current_has_type(b, object, card_type::creature) && current_has_type(b, object, card_type::artifact));
}

void test_same_layer_dependency(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    const int slot = put_on_battlefield(b, 0, object_definition(card_type::artifact));
    const auto& object = b.players[0].battlefield[slot];

    auto remove_artifact = change(continuous_operation::remove_type);
    remove_artifact.filter.type = card_type::creature;
    remove_artifact.change.type = card_type::artifact;
    CHECK(add_continuous_effect(b, remove_artifact));
    auto animate = change(continuous_operation::add_type);
    animate.filter.type = card_type::artifact;
    animate.change.type = card_type::creature;
    CHECK(add_continuous_effect(b, animate));
    const auto view = current_characteristics(b, object);
    CHECK(view.has_type(card_type::creature));
    CHECK(!view.has_type(card_type::artifact));

    auto green = change(continuous_operation::set_colors);
    green.filter.color = card_color::blue;
    green.change.colors = color_bit(card_color::green);
    CHECK(add_continuous_effect(b, green));
    auto blue = change(continuous_operation::set_colors, object.id);
    blue.change.colors = color_bit(card_color::blue);
    CHECK(add_continuous_effect(b, blue));
    CHECK(current_characteristics(b, object).colors == color_bit(card_color::green));
}

void test_cycle_uses_timestamps(const std::vector<card>& deck) {
    for (bool reverse : {false, true}) {
        Battle b = started_battle(deck);
        auto green_card = object_definition(card_type::artifact);
        green_card.cost.g_cost = 1;
        auto blue_card = object_definition(card_type::artifact);
        blue_card.cost.u_cost = 1;
        put_on_battlefield(b, 0, green_card);
        put_on_battlefield(b, 1, blue_card);

        auto to_blue = change(continuous_operation::set_colors);
        to_blue.filter.color = card_color::green;
        to_blue.change.colors = color_bit(card_color::blue);
        auto to_green = change(continuous_operation::set_colors);
        to_green.filter.color = card_color::blue;
        to_green.change.colors = color_bit(card_color::green);
        CHECK(add_continuous_effect(b, reverse ? to_green : to_blue));
        CHECK(add_continuous_effect(b, reverse ? to_blue : to_green));
        const color_mask expected = color_bit(reverse ? card_color::blue : card_color::green);
        CHECK(current_characteristics(b, b.players[0].battlefield.front()).colors == expected);
        CHECK(current_characteristics(b, b.players[1].battlefield.front()).colors == expected);
    }
}

void test_ability_layers_and_combat(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    auto attacker = object_definition(card_type::creature, 2, 2);
    attacker.keywords = {keyword::flying, keyword::trample};
    attacker.effects = {{effect_event::attacks, effect_action::damage, 4, target_kind::opponent}};
    const int index = put_on_battlefield(b, 0, attacker);
    put_on_battlefield(b, 1, object_definition(card_type::creature, 1, 1));
    auto& object = b.players[0].battlefield[index];
    CHECK(add_continuous_effect(b, change(continuous_operation::remove_abilities, object.id)));
    auto grant = change(continuous_operation::grant_keyword, object.id);
    grant.change.ability = keyword::flying;
    CHECK(add_continuous_effect(b, grant));
    grant.change.ability = keyword::vigilance;
    CHECK(add_continuous_effect(b, grant));
    CHECK(!has_printed_abilities(b, object));
    CHECK(current_has_keyword(b, object, keyword::flying) && !current_has_keyword(b, object, keyword::trample));
    advance_to(b, turn_step::declare_attackers);
    CHECK(declare_attackers(b, {index}));
    CHECK(!object.tapped && b.priority.stack.empty());
    advance_to(b, turn_step::declare_blockers);
    CHECK(!declare_blockers(b, {{0, object.id}}));
    auto remove_flying = change(continuous_operation::remove_keyword, object.id);
    remove_flying.change.ability = keyword::flying;
    CHECK(add_continuous_effect(b, remove_flying));
    CHECK(declare_blockers(b, {{0, object.id}}));
    advance_to(b, turn_step::combat_damage);
    CHECK(b.players[1].battlefield.empty() && b.players[1].life == 20);
    CHECK(object.damage_marked == 1);
}

void test_object_identity_and_state_based_actions(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    auto creature = object_definition(card_type::creature, 2, 2);
    const int slot = put_on_battlefield(b, 0, creature);
    const int old_id = b.players[0].battlefield[slot].id;
    auto flying = change(continuous_operation::grant_keyword, old_id);
    flying.change.ability = keyword::flying;
    flying.expires_at_cleanup = false;
    CHECK(add_continuous_effect(b, flying));
    CHECK(current_has_keyword(b, b.players[0].battlefield[slot], keyword::flying));
    const auto exiled = engine_detail::move_card(b, old_id, {zone::exile});
    CHECK(exiled.has_value());
    if (!exiled) return;
    const auto returned = engine_detail::move_card(b, *exiled, {zone::battlefield});
    CHECK(returned && *returned != old_id);
    if (!returned) return;
    auto& object = b.players[0].battlefield.front();
    CHECK(!current_has_keyword(b, object, keyword::flying));
    auto shrink = change(continuous_operation::adjust_stats, object.id);
    shrink.change.stats = {0, -2};
    CHECK(add_continuous_effect(b, shrink));
    CHECK(check_state_based_actions(b));
    CHECK(b.players[0].battlefield.empty() && b.players[0].graveyard.size() == 1);
}

void test_losing_type_removes_attacker_from_combat(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    const int slot = put_on_battlefield(b, 0, object_definition(card_type::creature, 2, 2));
    advance_to(b, turn_step::declare_attackers);
    CHECK(declare_attackers(b, {slot}));
    auto& object = b.players[0].battlefield[slot];
    CHECK(object.attacking);
    auto change_type = change(continuous_operation::set_type, object.id);
    change_type.change.type = card_type::artifact;
    CHECK(add_continuous_effect(b, change_type));
    CHECK(!object.attacking);
    change_type.change.type = card_type::creature;
    CHECK(add_continuous_effect(b, change_type));
    CHECK(current_has_type(b, object, card_type::creature) && !object.attacking);
    advance_to(b, turn_step::combat_damage);
    CHECK(b.players[1].life == 20);
}

void test_zone_events_see_current_abilities(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    auto creature = object_definition(card_type::creature, 2, 2);
    creature.effects = {
        {effect_event::enters, effect_action::gain_life, 1, target_kind::you},
        {effect_event::dies, effect_action::gain_life, 2, target_kind::you}
    };
    auto suppress = change(continuous_operation::remove_abilities);
    suppress.filter.type = card_type::creature;
    suppress.filter.controller = 0;
    suppress.expires_at_cleanup = false;
    CHECK(add_continuous_effect(b, suppress));

    const int first = put_in_hand(b, 0, creature);
    CHECK(play_card(b, 0, first));
    CHECK(pass_pair(b));
    CHECK(b.players[0].battlefield.size() == 1 && b.priority.stack.empty());
    if (b.players[0].battlefield.empty()) return;
    CHECK(!has_printed_abilities(b, b.players[0].battlefield.front()));
    mark_damage(b, {0, 0}, 2);
    engine_detail::grant_priority(b, 0);
    CHECK(b.players[0].battlefield.empty() && b.priority.stack.empty() && b.players[0].life == 20);

    const int second = put_in_hand(b, 1, creature);
    const auto entered = engine_detail::move_card(b, b.players[1].hand[second].id, {zone::battlefield});
    CHECK(entered.has_value());
    engine_detail::grant_priority(b, 0);
    CHECK(!b.priority.stack.empty());
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 21);
    if (b.players[1].battlefield.empty()) return;
    mark_damage(b, {1, 0}, 2);
    engine_detail::grant_priority(b, 0);
    CHECK(b.players[1].battlefield.empty());
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 23);
}

void test_simultaneous_deaths_use_one_board(const std::vector<card>& deck, bool destroy) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    auto green_card = object_definition(card_type::creature, 2, 2);
    green_card.cost.g_cost = 1;
    green_card.effects = {{effect_event::dies, effect_action::gain_life, 1, target_kind::you}};
    auto blue_card = green_card;
    blue_card.cost = {};
    blue_card.cost.u_cost = 1;
    put_on_battlefield(b, 0, green_card);
    put_on_battlefield(b, 1, blue_card);

    auto to_blue = change(continuous_operation::set_colors);
    to_blue.filter.color = card_color::green;
    to_blue.change.colors = color_bit(card_color::blue);
    auto to_green = change(continuous_operation::set_colors);
    to_green.filter.color = card_color::blue;
    to_green.change.colors = color_bit(card_color::green);
    auto suppress_blue = change(continuous_operation::remove_abilities);
    suppress_blue.filter.color = card_color::blue;
    CHECK(add_continuous_effect(b, to_blue));
    CHECK(add_continuous_effect(b, to_green));
    CHECK(add_continuous_effect(b, suppress_blue));
    CHECK(has_printed_abilities(b, b.players[0].battlefield.front()));
    CHECK(has_printed_abilities(b, b.players[1].battlefield.front()));

    // A lone blue creature would be blue after the two color effects. Both
    // creatures die in one event, so suppression sees the original board.
    if (destroy) {
        card sweeper;
        sweeper.types = {card_type::sorcery};
        sweeper.effects = {{effect_event::cast, effect_action::destroy, 0, target_kind::each_creature}};
        CHECK(play_card(b, 0, put_in_hand(b, 0, sweeper)));
        CHECK(pass_pair(b));
    } else {
        mark_damage(b, {0, 0}, 2);
        mark_damage(b, {1, 0}, 2);
        engine_detail::grant_priority(b, 0);
    }
    CHECK(b.players[0].battlefield.empty() && b.players[1].battlefield.empty());
    CHECK(b.priority.stack.size() == 2);
    CHECK(pass_pair(b));
    CHECK(pass_pair(b));
    CHECK(b.players[0].life == 21 && b.players[1].life == 21);
}
}

void run_continuous_effect_tests(const std::vector<card>& deck, const std::vector<card>&) {
    std::cout << "Continuous effects, layers, dependencies, and combat\n";
    test_layer_order(deck);
    test_same_layer_dependency(deck);
    test_cycle_uses_timestamps(deck);
    test_ability_layers_and_combat(deck);
    test_object_identity_and_state_based_actions(deck);
    test_losing_type_removes_attacker_from_combat(deck);
    test_zone_events_see_current_abilities(deck);
    test_simultaneous_deaths_use_one_board(deck, false);
    test_simultaneous_deaths_use_one_board(deck, true);
}
