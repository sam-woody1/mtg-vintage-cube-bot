#include "abilities.h"
#include "test_support.h"

namespace {
activation_payment paying(int sacrifice_id, const mana_pool& mana) {
    activation_payment payment;
    payment.mana = mana;
    payment.choice.sacrifice_ids = {sacrifice_id};
    return payment;
}

target_filter parse_test_filter(const char* type) {
    target_filter filter;
    target_alternative alternative;
    if (std::string(type) == "creature") alternative.types = {card_type::creature};
    filter.alternatives.push_back(alternative);
    return filter;
}

enum class sacrifice_kind { source, another_creature };
card costed_ability(sacrifice_kind sacrifice, card_type type, bool tap) {
    card source;
    source.card_name = "Activation fixture";
    source.types = {type};
    if (type == card_type::creature) {
        source.power = 2;
        source.toughness = 2;
    }
    activated_ability ability;
    ability.index = 2;
    ability.tap_source = tap;
    if (sacrifice == sacrifice_kind::source) ability.sacrifice_source = true;
    else ability.sacrifices.push_back({parse_test_filter("creature"), true});
    source.activated_abilities = {ability};
    source.effects = {{effect_event::activated, effect_action::gain_life, 3, target_kind::player, 2}};
    return source;
}

void test_cost_choice(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    card fixture = costed_ability(sacrifice_kind::another_creature, card_type::creature, true);
    fixture.activated_abilities.front().mana.generic_cost = 1;
    fixture.activated_abilities.front().mana.g_cost = 1;
    put_on_battlefield(b, 0, fixture);
    put_on_battlefield(b, 0, find_card(all, "Ashen Hound"));
    put_on_battlefield(b, 1, find_card(deck, "Grizzly Bear"));
    auto& player = b.players[0];
    const int source = player.battlefield[0].id;
    const int victim = player.battlefield[1].id;
    const int victim_card = player.battlefield[1].identity.id;
    const int enemy = b.players[1].battlefield.front().id;
    player.mana.green = player.mana.blue = player.mana.red = 1;
    const mana_pool green_red{0, 0, 0, 1, 1, 0};
    const mana_pool blue_red{0, 1, 0, 1, 0, 0};
    const mana_pool too_much{0, 1, 0, 1, 1, 0};
    CHECK(!activate_ability(b, 1, source, 2, {{0, -1}}, paying(victim, green_red)));
    CHECK(!activate_ability(b, 0, source, 1, {{0, -1}}, paying(victim, green_red)));
    CHECK(!activate_ability(b, 0, source, 2, {{0, -1}}, paying(source, green_red)));
    CHECK(!activate_ability(b, 0, source, 2, {{0, -1}}, paying(enemy, green_red)));
    CHECK(!activate_ability(b, 0, source, 2, {}, paying(victim, green_red)));
    CHECK(!activate_ability(b, 0, source, 2, {{0, -1}}, paying(victim, blue_red)));
    CHECK(!activate_ability(b, 0, source, 2, {{0, -1}}, paying(victim, too_much)));
    player.battlefield[0].summoning_sick = true;
    CHECK(!activate_ability(b, 0, source, 2, {{0, -1}}, paying(victim, green_red)));
    player.battlefield[0].summoning_sick = false;
    CHECK(player.mana.total() == 3 && !player.battlefield[0].tapped && player.graveyard.empty());
    CHECK(b.priority.stack.empty() && b.priority.pending.empty());
    CHECK(activate_ability(b, 0, source, 2, {{0, -1}}, paying(victim, green_red)));
    CHECK(player.mana.blue == 1 && player.mana.total() == 1);
    CHECK(player.battlefield.size() == 1 && player.battlefield.front().tapped);
    CHECK(player.graveyard.size() == 1 && player.graveyard.front().identity.id == victim_card);
    CHECK(!engine_detail::locate_card(b, victim));
    CHECK(b.priority.stack.size() == 2 && b.priority.stack.back().kind == stack_entry_kind::trigger);
    CHECK(b.priority.stack.front().kind == stack_entry_kind::activated_ability);
    CHECK(!b.priority.stack.front().physical_card);
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 19 && player.life == 20);
    CHECK(pass_pair(b));
    CHECK(player.life == 23);
}

void test_self_sacrifice(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    auto fixture = costed_ability(sacrifice_kind::source, card_type::artifact, true);
    put_on_battlefield(b, 0, fixture);
    auto& player = b.players[0];
    const int source = player.battlefield.front().id;
    player.battlefield.front().summoning_sick = true;
    CHECK(activate_ability(b, 0, source, 2, {{0, -1}}));
    CHECK(player.battlefield.empty() && player.graveyard.size() == 1);
    CHECK(b.priority.stack.size() == 1 && player.life == 20);
    CHECK(pass_pair(b));
    CHECK(player.life == 23 && b.priority.stack.empty());
}
}

void run_ability_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Activated abilities and cost choices\n";
    test_cost_choice(deck, all);
    test_self_sacrifice(deck);
}
