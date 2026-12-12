#include "test_support.h"

static void test_priority(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Priority and stack\n";
    const card bolt = find_card(all, "Lightning Bolt");
    const card bear = find_card(all, "Grizzly Bear");
    const card mountain = find_card(all, "Mountain");
    Battle b = started_battle(deck);
    const int first_spell = put_in_hand(b, 0, bolt);
    const int response = put_in_hand(b, 1, bolt);
    const int land = put_on_battlefield(b, 1, mountain);
    CHECK(!play_card(b, 0, first_spell, {{1, -1}}));
    CHECK(!tap_for_mana(b, 1, land));
    CHECK(!pass_priority(b, -1));
    advance_to(b, turn_step::main1);
    b.players[0].mana.red = 1;
    CHECK(play_card(b, 0, first_spell, {{1, -1}}));
    CHECK(b.players[1].life == 20);
    CHECK(b.priority.stack.size() == 1);
    CHECK(priority_player(b) == 0);
    CHECK(!play_card(b, 0, put_in_hand(b, 0, bear)));
    advance_step(b);
    CHECK(b.step == turn_step::main1);
    CHECK(!pass_priority(b, 1));
    CHECK(pass_priority(b, 0));
    CHECK(tap_for_mana(b, 1, land));
    CHECK(b.players[1].mana.red == 1);
    CHECK(b.priority.stack.size() == 1);
    CHECK(!b.priority.one_pass);
    CHECK(play_card(b, 1, response, {{0, -1}}));
    CHECK(b.priority.stack.size() == 2);
    CHECK(pass_pair(b));
    CHECK(b.players[0].life == 17 && b.players[1].life == 20);
    CHECK(b.priority.stack.size() == 1);
    CHECK(priority_player(b) == 0 && b.step == turn_step::main1);
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 17 && b.priority.stack.empty());
    CHECK(pass_pair(b));
    CHECK(b.step == turn_step::begin_combat);
}

static void test_first_draw_window(const std::vector<card>& deck) {
    Battle b;
    start_battle(b, deck, deck, 42, 1);
    CHECK(keep_hand(b, 0) && keep_hand(b, 1));
    advance_step(b);
    CHECK(b.step == turn_step::upkeep && priority_player(b) == 1);
    CHECK(pass_pair(b));
    CHECK(b.step == turn_step::main1 && priority_player(b) == 1);
    CHECK(b.players[1].hand.size() == 7);
    advance_to(b, turn_step::draw);
    CHECK(b.turn_number == 2 && priority_player(b) == 0 && b.players[0].hand.size() == 8);
}

static void test_target_identity(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Target identity through responses\n";
    const card bear = find_card(all, "Grizzly Bear");
    const card bolt = find_card(all, "Lightning Bolt");
    card spell = bolt;
    spell.effects.push_back({effect_event::cast, effect_action::gain_life, 1, target_kind::you});
    for (const int lower_target : {0, 1}) {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        put_on_battlefield(b, 1, bear);
        const int second = put_on_battlefield(b, 1, bear);
        const int survivor_id = b.players[1].battlefield[second].id;
        b.players[0].mana.red = b.players[1].mana.red = 1;
        CHECK(play_card(b, 0, put_in_hand(b, 0, spell), {{1, lower_target}}));
        CHECK(pass_priority(b, 0));
        CHECK(play_card(b, 1, put_in_hand(b, 1, bolt), {{1, 0}}));
        CHECK(pass_pair(b));
        CHECK(b.players[1].battlefield.size() == 1);
        CHECK(b.players[1].battlefield.front().id == survivor_id);
        CHECK(pass_pair(b));
        CHECK(b.players[1].battlefield.size() == (lower_target == 0 ? 1 : 0));
        CHECK(b.players[0].life == (lower_target == 0 ? 20 : 21));
        CHECK(b.players[0].graveyard.size() == 1);
    }
}

static void test_trigger_order(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Simultaneous trigger placement\n";
    card a = find_card(all, "Ashen Hound");
    card other = a;
    other.card_name = "Second trigger";
    const card bolt = find_card(all, "Lightning Bolt");
    card sweeper = bolt;
    sweeper.effects = {{effect_event::cast, effect_action::damage, 1, target_kind::each_creature}};
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    put_on_battlefield(b, 0, a);
    put_on_battlefield(b, 0, other);
    put_on_battlefield(b, 1, a);
    b.players[0].mana.red = 1;
    CHECK(play_card(b, 0, put_in_hand(b, 0, sweeper)));
    CHECK(pass_pair(b));
    CHECK(b.players[0].battlefield.empty() && b.players[1].battlefield.empty());
    CHECK(priority_player(b) == -1 && trigger_choice_player(b) == 0);
    CHECK(!choose_trigger(b, 1, 2));
    CHECK(!choose_trigger(b, 0, 2));
    CHECK(choose_trigger(b, 0, 1));
    CHECK(b.priority.stack.size() == 3);
    CHECK(b.priority.stack.front().source->card_name == other.card_name);
    CHECK(b.priority.stack.back().controller == 1);
    CHECK(pass_pair(b));
    CHECK(b.players[0].life == 19 && b.players[1].life == 20);
}

static void test_independent_abilities(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    card owl = find_card(all, "Scholar Owl");
    owl.effects.push_back({effect_event::upkeep, effect_action::gain_life, 3, target_kind::player, 2});
    put_on_battlefield(b, 0, owl);
    advance_step(b);
    CHECK(trigger_choice_player(b) == 0 && b.priority.pending.size() == 2);
    CHECK(choose_trigger(b, 0, 1, {{0, -1}}));
    CHECK(b.priority.stack.size() == 2);
    CHECK(pass_pair(b));
    CHECK(b.players[0].hand.size() == 8 && b.players[0].life == 20);
    CHECK(pass_pair(b));
    CHECK(b.players[0].life == 23);
}

static void test_counter(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    const card bear = find_card(all, "Grizzly Bear");
    card interrupt;
    interrupt.card_name = "Test Interrupt";
    interrupt.types = {card_type::instant};
    interrupt.effects = {{effect_event::cast, effect_action::counter, 0, target_kind::spell}};
    advance_to(b, turn_step::main1);
    b.players[0].mana.green = 2;
    CHECK(play_card(b, 0, put_in_hand(b, 0, bear)));
    const int spell = b.priority.stack.back().id;
    const auto physical_spell = b.priority.stack.back().physical_card;
    CHECK(physical_spell.has_value());
    CHECK(pass_priority(b, 0));
    const int response = put_in_hand(b, 1, interrupt);
    CHECK(!play_card(b, 1, response, {{-1, -1, spell + 1}}));
    CHECK(play_card(b, 1, response, {{-1, -1, spell}}));
    CHECK(pass_pair(b));
    CHECK(b.priority.stack.empty() && b.players[0].battlefield.empty());
    CHECK(b.players[0].graveyard.size() == 1 && b.players[1].graveyard.size() == 1);
    if (physical_spell) {
        CHECK(b.players[0].graveyard.back().identity.id == physical_spell->id);
        CHECK(b.players[0].graveyard.back().id != spell);
    }
}

static void test_stat_modifiers(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    const card bear = find_card(all, "Grizzly Bear");
    const int index = put_on_battlefield(b, 0, bear);
    auto& object = b.players[0].battlefield[index];
    object.stat_modifiers = {
        {stat_operation::swap, {}},
        {stat_operation::set, {0, 1}},
        {stat_operation::adjust, {2, 3}, false},
        {stat_operation::set, {1, 3}},
    };
    CHECK(current_power(b, object) == 6 && current_toughness(b, object) == 3);
    advance_to(b, turn_step::main1);
    card boost;
    boost.types = {card_type::instant};
    boost.effects = {{effect_event::cast, effect_action::adjust_stats, 2, target_kind::creature}};
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, boost), {{0, index}}));
    CHECK(current_power(b, object) == 8 && current_toughness(b, object) == 5);
    object.damage_marked = 3;
    while (b.players[0].hand.size() <= max_hand_size) put_in_hand(b, 0, bear);
    advance_to(b, turn_step::cleanup);
    CHECK(current_toughness(b, object) == 5 && object.damage_marked == 3);
    CHECK(discard_to_hand_size(b, {max_hand_size}));
    CHECK(current_power(b, object) == 4 && current_toughness(b, object) == 5);
    CHECK(object.damage_marked == 0);
}

void run_stack_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_priority(deck, all);
    test_first_draw_window(deck);
    test_target_identity(deck, all);
    test_trigger_order(deck, all);
    test_independent_abilities(deck, all);
    test_counter(deck, all);
    test_stat_modifiers(deck, all);
}
