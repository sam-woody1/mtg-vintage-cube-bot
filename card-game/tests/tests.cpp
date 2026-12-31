#include <cstdlib>
#include "battle.h"
#include "combat.h"
#include "effects.h"

#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include "test_support.h"

int passed = 0;
int failed = 0;

void stop_if_fail_fast() {
    static const bool fail_fast = std::getenv("CARD_TESTS_FAIL_FAST") != nullptr;
    if (!fail_fast) return;
    std::cout << "\n" << passed << " passed, " << failed << " failed\n" << std::flush;
    std::exit(1);
}

static const std::string database = "cards.db";
static const std::string deck_name = "Red Green Starter";

static void test_load_deck(const std::vector<card>& deck) {
    std::cout << "load_deck\n";
    CHECK(deck.size() == 40);

    int forests = 0, bears = 0;
    for (const card& c : deck) {
        if (c.card_name == "Forest") ++forests;
        if (c.card_name == "Grizzly Bear") ++bears;
    }
    CHECK(forests == 10);
    CHECK(bears == 12);

    bool threw = false;
    try { load_deck(database, "No Such Deck"); } catch (const std::exception&) { threw = true; }
    CHECK(threw);
}

static void test_start_battle(const std::vector<card>& deck) {
    std::cout << "start_battle\n";
    Battle a, b;
    start_battle(a, deck, deck, 42);
    start_battle(b, deck, deck, 42);

    CHECK(a.step == turn_step::opening_hand);
    for (int p = 0; p < 2; ++p) {
        CHECK(a.players[p].hand.size() == 7);
        CHECK(a.players[p].library.size() == 33);
    }

    bool same = true;
    for (int p = 0; p < 2; ++p)
        for (std::size_t i = 0; i < 7; ++i)
            if (a.players[p].hand[i].source->card_name != b.players[p].hand[i].source->card_name) same = false;
    CHECK(same);
}

static void test_mulligan_and_bottom(const std::vector<card>& deck) {
    std::cout << "mulligan / put_on_bottom\n";
    Battle b;
    start_battle(b, deck, deck, 42);
    Player& p = b.players[0];

    CHECK(mulligan(b, 0));
    CHECK(p.hand.size() == 7 && p.library.size() == 33 && p.mulligans == 1);

    CHECK(!put_on_bottom(b, 0, {}));
    CHECK(!put_on_bottom(b, 0, {9}));
    CHECK(!put_on_bottom(b, 0, {0, 0}));
    CHECK(p.hand.size() == 7);

    CHECK(mulligan(b, 0));
    CHECK(!put_on_bottom(b, 0, {3, 3}));
    const std::string card1 = p.hand[1].source->card_name;
    const std::string card4 = p.hand[4].source->card_name;
    const std::string card2 = p.hand[2].source->card_name;
    CHECK(put_on_bottom(b, 0, {1, 4}));
    CHECK(p.hand.size() == 5 && p.library.size() == 35);
    CHECK(p.hand[1].source->card_name == card2);
    const bool both_on_bottom =
        p.library[0].source->card_name == card1 && p.library[1].source->card_name == card4;
    CHECK(both_on_bottom);

    CHECK(!mulligan(b, 5));
}

static void test_keep_hand(const std::vector<card>& deck) {
    std::cout << "keep_hand\n";
    Battle b;
    start_battle(b, deck, deck, 42);

    CHECK(mulligan(b, 0));
    CHECK(!keep_hand(b, 0));
    CHECK(put_on_bottom(b, 0, {0}));
    CHECK(keep_hand(b, 0));
    CHECK(b.step == turn_step::opening_hand);
    CHECK(!keep_hand(b, 0));
    CHECK(!mulligan(b, 0));
    CHECK(!keep_hand(b, 7));

    CHECK(keep_hand(b, 1));
    CHECK(b.step == turn_step::untap);
    CHECK(b.turn_number == 1 && b.active_player == 0);
    CHECK(!mulligan(b, 1));
}

static void test_opening_hand_guards(const std::vector<card>& deck) {
    std::cout << "nothing else happens during opening_hand\n";
    Battle b;
    start_battle(b, deck, deck, 42);

    advance_step(b);
    CHECK(b.step == turn_step::opening_hand);

    b.players[1].mana.red = 1;
    const int bolt = put_in_hand(b, 1, find_card(deck, "Lightning Bolt"));
    CHECK(!play_card(b, 1, bolt, {target{0, -1}}));
    CHECK(b.players[0].life == 20);
}

static void test_turn_one(const std::vector<card>& deck) {
    std::cout << "turn 1, lands and mana\n";
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    Player& p = b.players[0];
    CHECK(p.hand.size() == 7);

    const int forest = put_in_hand(b, 0, find_card(deck, "Forest"));
    CHECK(play_card(b, 0, forest));
    const int mountain = put_in_hand(b, 0, find_card(deck, "Mountain"));
    CHECK(!play_card(b, 0, mountain));

    const int land_index = static_cast<int>(p.battlefield.size()) - 1;
    CHECK(tap_for_mana(b, 0, land_index));
    CHECK(p.mana.green == 1);
    CHECK(!tap_for_mana(b, 0, land_index));

    advance_one(b);
    CHECK(p.mana.green == 0);
}

static void test_lightning_bolt(const std::vector<card>& deck) {
    std::cout << "Lightning Bolt\n";
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const card bolt = find_card(deck, "Lightning Bolt");

    b.players[0].mana.red = 1;
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, bolt), {target{1, -1}}));
    CHECK(b.players[1].life == 17);

    const int bear = put_on_battlefield(b, 1, find_card(deck, "Grizzly Bear"));
    b.players[0].mana.red = 1;
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, bolt), {target{1, bear}}));
    CHECK(b.players[1].battlefield.empty());
    CHECK(b.players[1].graveyard.size() == 1);

    b.players[0].mana.red = 0;
    CHECK(!play_card(b, 0, put_in_hand(b, 0, bolt), {target{1, -1}}));
    b.players[0].mana.red = 1;
    CHECK(!play_card(b, 0, static_cast<int>(b.players[0].hand.size()) - 1, {}));
}

static void test_combat(const std::vector<card>& deck) {
    std::cout << "combat\n";
    const card bear = find_card(deck, "Grizzly Bear");

    {
        Battle b = started_battle(deck);
        const int attacker = put_on_battlefield(b, 0, bear);
        const int blocker  = put_on_battlefield(b, 1, bear);
        advance_to(b, turn_step::declare_attackers);
        CHECK(declare_attackers(b, {attacker}));
        CHECK(!declare_attackers(b, {attacker}));
        advance_one(b);
        CHECK(declare_blockers(b, {block{blocker, b.players[0].battlefield[attacker].id}}));
        advance_one(b);
        CHECK(b.players[0].battlefield.empty());
        CHECK(b.players[1].battlefield.empty());
        CHECK(b.players[1].life == 20);
    }
    {
        Battle b = started_battle(deck);
        const int attacker = put_on_battlefield(b, 0, bear);
        advance_to(b, turn_step::declare_attackers);
        CHECK(declare_attackers(b, {attacker}));
        advance_one(b);
        CHECK(declare_blockers(b, {}));
        advance_one(b);
        CHECK(b.players[1].life == 18);
        CHECK(b.players[0].battlefield.size() == 1);
    }
    {
        Battle b = started_battle(deck);
        const int attacker = put_on_battlefield(b, 0, bear);
        b.players[0].battlefield[attacker].summoning_sick = true;
        advance_to(b, turn_step::declare_attackers);
        CHECK(!declare_attackers(b, {attacker}));
    }
}

static void test_game_end(const std::vector<card>& deck) {
    std::cout << "winning and losing\n";
    {
        Battle b = started_battle(deck);
        b.players[1].library.clear();
        advance_to(b, turn_step::game_over);
        CHECK(b.step == turn_step::game_over);
        CHECK(b.winner == 0);
        CHECK(b.turn_number == 2);
    }
    {
        Battle b = started_battle(deck);
        b.players[0].life = 0;
        b.players[1].life = 0;
        check_state_based_actions(b);
        CHECK(b.winner == draw_result);
    }
    {
        Battle b = started_battle(deck);
        b.players[1].life = 0;
        check_state_based_actions(b);
        CHECK(b.winner == 0);
        advance_step(b);
        CHECK(b.step == turn_step::game_over);
    }
}

struct fight_setup {
    const card* blocker = nullptr;
    int blocker_damage = 0;
    bool remove_blocker = false;
};

static Battle fight(const std::vector<card>& deck, const card& attacker, fight_setup setup = {}) {
    Battle b = started_battle(deck);
    const int a = put_on_battlefield(b, 0, attacker);
    const int bl = setup.blocker ? put_on_battlefield(b, 1, *setup.blocker) : -1;

    advance_to(b, turn_step::declare_attackers);
    CHECK(declare_attackers(b, {a}));
    advance_one(b);
    if (setup.blocker) {
        b.players[1].battlefield[bl].damage_marked = setup.blocker_damage;
        CHECK(declare_blockers(b, {block{bl, b.players[0].battlefield[a].id}}));
        if (setup.remove_blocker) {
            engine_detail::move_battlefield_to_graveyard(b, {b.players[1].battlefield[bl].id});
            check_state_based_actions(b);
        }
    } else {
        CHECK(declare_blockers(b, {}));
    }
    advance_one(b);
    resolve_pending(b);
    return b;
}

static bool on_battlefield(const Player& p, const std::string& name) {
    for (const permanent& perm : p.battlefield)
        if (perm.source->card_name == name) return true;
    return false;
}

static void test_deathtouch(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "deathtouch\n";
    const card bear    = find_card(all, "Grizzly Bear");
    const card adder   = find_card(all, "Mire Adder");
    const card charger = find_card(all, "Tusked Charger");

    {
        Battle b = fight(deck, bear, {&adder});
        CHECK(!on_battlefield(b.players[0], "Grizzly Bear"));
        CHECK(!on_battlefield(b.players[1], "Mire Adder"));
        CHECK(b.players[1].life == 20);
    }
    {
        Battle b = fight(deck, adder, {&charger});
        CHECK(!on_battlefield(b.players[1], "Tusked Charger"));
        CHECK(!on_battlefield(b.players[0], "Mire Adder"));
    }
    {
        Battle b = fight(deck, adder);
        CHECK(b.players[1].life == 19);
        CHECK(on_battlefield(b.players[0], "Mire Adder"));
    }
    {
        Battle b = started_battle(deck);
        const int c = put_on_battlefield(b, 1, charger);
        mark_damage(b, target{1, c}, 0, true);
        check_state_based_actions(b);
        CHECK(on_battlefield(b.players[1], "Tusked Charger"));
    }
    {
        Battle b = started_battle(deck);
        const int c = put_on_battlefield(b, 1, charger);
        mark_damage(b, target{1, c}, 3);
        check_state_based_actions(b);
        CHECK(on_battlefield(b.players[1], "Tusked Charger"));
    }
}

static void test_trample(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "trample\n";
    const card bear    = find_card(all, "Grizzly Bear");
    const card charger = find_card(all, "Tusked Charger");
    const card brute   = find_card(all, "Venomhide Brute");

    {
        Battle b = fight(deck, charger, {&bear});
        CHECK(!on_battlefield(b.players[1], "Grizzly Bear"));
        CHECK(b.players[1].life == 17);
        CHECK(on_battlefield(b.players[0], "Tusked Charger"));
    }
    {
        fight_setup s;
        s.blocker = &bear;
        s.blocker_damage = 1;
        Battle b = fight(deck, charger, s);
        CHECK(!on_battlefield(b.players[1], "Grizzly Bear"));
        CHECK(b.players[1].life == 16);
    }
    {
        fight_setup s;
        s.blocker = &bear;
        s.remove_blocker = true;
        Battle b = fight(deck, charger, s);
        CHECK(b.players[1].life == 15);
    }
    {
        Battle b = fight(deck, charger);
        CHECK(b.players[1].life == 15);
    }
    {
        Battle b = fight(deck, brute, {&charger});
        CHECK(!on_battlefield(b.players[1], "Tusked Charger"));
        CHECK(b.players[1].life == 18);
        CHECK(!on_battlefield(b.players[0], "Venomhide Brute"));
    }
    {
        fight_setup s;
        s.blocker = &charger;
        s.remove_blocker = true;
        Battle b = fight(deck, bear, s);
        CHECK(b.players[1].life == 20);
    }
}

static void test_enters(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Enters the battlefield\n";
    const card whelp  = find_card(all, "Ember Whelp");
    const card sprite = find_card(all, "Curious Sprite");
    const card warden = find_card(all, "Hearth Warden");
    const card bear   = find_card(deck, "Grizzly Bear");

    CHECK(targets_needed(whelp).empty());
    CHECK(targets_needed(whelp, effect_event::enters).size() == 1);
    CHECK(targets_needed(sprite).empty());
    CHECK(targets_needed(bear).empty());

    {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        Player& p = b.players[0];
        const int index = put_in_hand(b, 0, sprite);
        const std::size_t hand = p.hand.size(), library = p.library.size();
        p.mana.blue = 2;
        CHECK(cast_and_resolve(b, 0, index));
        CHECK(p.hand.size() == hand);
        CHECK(p.library.size() == library - 1);
        CHECK(on_battlefield(p, "Curious Sprite"));
    }
    {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        b.players[0].mana.white = 3;
        CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, warden)));
        CHECK(b.players[0].life == 23);
    }
    {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        b.players[0].mana.red = 3;
        CHECK(play_card(b, 0, put_in_hand(b, 0, whelp)));
        CHECK(pass_pair(b));
        CHECK(trigger_choice_player(b) == 0);
        CHECK(choose_trigger(b, 0, 0, {{1, -1}}));
        CHECK(pass_pair(b));
        CHECK(b.players[1].life == 18);
        CHECK(on_battlefield(b.players[0], "Ember Whelp"));
    }
    {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int target_bear = put_on_battlefield(b, 1, bear);
        b.players[0].mana.red = 3;
        CHECK(play_card(b, 0, put_in_hand(b, 0, whelp)));
        CHECK(pass_pair(b));
        CHECK(choose_trigger(b, 0, 0, {{1, target_bear}}));
        CHECK(pass_pair(b));
        CHECK(!on_battlefield(b.players[1], "Grizzly Bear"));
        CHECK(b.players[1].graveyard.size() == 1);
        CHECK(on_battlefield(b.players[0], "Ember Whelp"));
    }
    {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int index = put_in_hand(b, 0, whelp);
        const std::size_t hand = b.players[0].hand.size();
        b.players[0].mana.red = 3;
        CHECK(!play_card(b, 0, index, {{1, -1}}));
        CHECK(b.players[0].hand.size() == hand);
        CHECK(b.players[0].mana.red == 3);
        CHECK(!on_battlefield(b.players[0], "Ember Whelp"));
    }
    {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        b.players[0].mana.green = 2;
        CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, bear)));
        CHECK(on_battlefield(b.players[0], "Grizzly Bear"));
    }
}

static void test_discard(const std::vector<card>& deck) {
    std::cout << "Discard to hand size\n";
    const card forest = find_card(deck, "Forest");

    Battle b = started_battle(deck);
    const auto kept = b.players[0].hand;
    for (int i = 0; i < 3; ++i) put_in_hand(b, 0, forest);
    advance_to(b, turn_step::cleanup);
    CHECK(b.step == turn_step::cleanup);
    advance_step(b);
    CHECK(b.step == turn_step::cleanup);

    CHECK(!discard_to_hand_size(b, {7, 8}));
    CHECK(!discard_to_hand_size(b, {7, 8, 9, 0}));
    CHECK(!discard_to_hand_size(b, {7, 7, 8}));
    CHECK(!discard_to_hand_size(b, {7, 8, 99}));
    CHECK(!discard_to_hand_size(b, {7, 8, -1}));
    CHECK(b.players[0].hand.size() == 10);
    CHECK(b.players[0].graveyard.empty());

    CHECK(discard_to_hand_size(b, {8, 7, 9}));
    CHECK(b.players[0].hand.size() == 7);
    CHECK(b.players[0].graveyard.size() == 3);
    bool same = b.players[0].hand.size() == kept.size();
    for (std::size_t i = 0; same && i < kept.size(); ++i)
        same = b.players[0].hand[i].identity.id == kept[i].identity.id;
    CHECK(same);
    for (const auto& c : b.players[0].graveyard) CHECK(c.source->card_name == "Forest");

    CHECK(!discard_to_hand_size(b, {0}));
    advance_step(b);
    CHECK(b.step == turn_step::untap && b.active_player == 1);

    Battle c = started_battle(deck);
    advance_to(c, turn_step::main1);
    for (int i = 0; i < 3; ++i) put_in_hand(c, 0, forest);
    CHECK(!discard_to_hand_size(c, {7, 8, 9}));
    CHECK(c.players[0].hand.size() == 10);
}

static void test_upkeep(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Upkeep\n";
    const card owl = find_card(all, "Scholar Owl");

    {
        Battle b = started_battle(deck);
        put_on_battlefield(b, 0, owl);
        const std::size_t hand = b.players[0].hand.size();
        advance_step(b);
        CHECK(b.step == turn_step::upkeep);
        CHECK(b.players[0].hand.size() == hand);
        CHECK(pass_pair(b));
        CHECK(b.players[0].hand.size() == hand + 1);
    }
    {
        Battle b = started_battle(deck);
        put_on_battlefield(b, 1, owl);
        const std::size_t hand0 = b.players[0].hand.size(), hand1 = b.players[1].hand.size();
        advance_step(b);
        CHECK(b.players[0].hand.size() == hand0);
        CHECK(b.players[1].hand.size() == hand1);
    }
}

static void test_dies(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Dies\n";
    const card hound = find_card(all, "Ashen Hound");
    const card bear  = find_card(deck, "Grizzly Bear");
    const card bolt  = find_card(deck, "Lightning Bolt");
    const card grasp = find_card(all, "Infernal Grasp");

    {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int h = put_on_battlefield(b, 0, hound);
        b.players[1].mana.red = 1;
        CHECK(cast_and_resolve(b, 1, put_in_hand(b, 1, bolt), {target{0, h}}));
        CHECK(!on_battlefield(b.players[0], "Ashen Hound"));
        CHECK(b.players[1].life == 19);
        CHECK(b.players[0].life == 20);
    }
    {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int h = put_on_battlefield(b, 0, hound);
        b.players[1].mana.black = 2;
        CHECK(cast_and_resolve(b, 1, put_in_hand(b, 1, grasp), {target{0, h}}));
        CHECK(!on_battlefield(b.players[0], "Ashen Hound"));
        CHECK(b.players[1].life == 17);
    }
    {
        Battle b = fight(deck, hound, fight_setup{&bear});
        CHECK(!on_battlefield(b.players[0], "Ashen Hound"));
        CHECK(!on_battlefield(b.players[1], "Grizzly Bear"));
        CHECK(b.players[1].life == 19);
        CHECK(b.players[0].life == 20);
    }
    {
        Battle b = fight(deck, bear, fight_setup{&bear});
        CHECK(b.players[0].battlefield.empty() && b.players[1].battlefield.empty());
        CHECK(b.players[0].life == 20 && b.players[1].life == 20);
    }
    {
        card husk = hound;
        husk.card_name = "Husk";
        husk.effects[0].target = target_kind::each_creature;
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int first = put_on_battlefield(b, 0, husk);
        put_on_battlefield(b, 1, husk);
        put_on_battlefield(b, 1, hound);
        put_on_battlefield(b, 0, bear);
        b.players[1].mana.red = 1;
        CHECK(cast_and_resolve(b, 1, put_in_hand(b, 1, bolt), {target{0, first}}));
        CHECK(b.players[0].battlefield.empty());
        CHECK(b.players[1].battlefield.empty());
        CHECK(b.players[0].life == 19);
        CHECK(b.step == turn_step::main1);
    }
}

static void test_attacks(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Attacks\n";
    const card boar = find_card(all, "Raging Boar");

    {
        Battle b = started_battle(deck);
        const int a = put_on_battlefield(b, 0, boar);
        advance_to(b, turn_step::declare_attackers);
        CHECK(declare_attackers(b, {a}));
        CHECK(b.players[1].life == 20);
        CHECK(pass_pair(b));
        CHECK(b.players[1].life == 19);
        advance_one(b);
        CHECK(declare_blockers(b, {}));
        advance_one(b);
        CHECK(b.players[1].life == 16);
    }
    {
        Battle b = started_battle(deck);
        put_on_battlefield(b, 0, boar);
        advance_to(b, turn_step::declare_attackers);
        CHECK(declare_attackers(b, {}));
        CHECK(b.players[1].life == 20);
    }
    {
        Battle b = started_battle(deck);
        const int a = put_on_battlefield(b, 0, boar);
        advance_to(b, turn_step::declare_attackers);
        CHECK(!declare_attackers(b, {a, a}));
        CHECK(b.players[1].life == 20);
        CHECK(!b.players[0].battlefield[a].attacking);
    }
}

static void run_mtgo_tests(const std::vector<card>& deck, const std::vector<card>& all) {
        run_cube_mtgo1_tests(deck, all);
        run_cube_mtgo2_tests(deck, all);
        run_cube_mtgo3_tests(deck, all);
        run_cube_mtgo4_tests(deck, all);
        run_cube_mtgo5_tests(deck, all);
        run_cube_mtgo6_tests(deck, all);
        run_cube_mtgo7_tests(deck, all);
        run_cube_mtgo8_tests(deck, all);
        run_companion_tests(all);
        run_rules_gaps_tests(deck, all);
        run_exact_rules_tests(deck, all);
}

int main() {
    std::vector<card> deck;
    std::vector<card> all;
    try {
        deck = load_deck(database, deck_name);
        all = load_all_cards(database);
    } catch (const std::exception& e) {
        std::cout << "Could not load " << database << ": " << e.what()
                  << "\n(Run the tests from the card-game folder, after building cards.db.)\n";
        return 1;
    }

    const char* only = std::getenv("CARD_TESTS_ONLY");
    const bool cube_only = only && std::string(only) == "cube";
    if (only && std::string(only) == "mtgo") {
        run_mtgo_tests(deck, all);
        std::cout << "\n" << passed << " passed, " << failed << " failed\n";
        return failed == 0 ? 0 : 1;
    }
    try {
      if (!cube_only) {
        test_load_deck(deck);
        test_start_battle(deck);
        test_mulligan_and_bottom(deck);
        test_keep_hand(deck);
        test_opening_hand_guards(deck);
        test_turn_one(deck);
        test_lightning_bolt(deck);
        test_combat(deck);
        test_deathtouch(deck, all);
        test_trample(deck, all);
        test_discard(deck);
        test_enters(deck, all);
        test_upkeep(deck, all);
        test_dies(deck, all);
        test_attacks(deck, all);
        test_game_end(deck);
        run_stack_tests(deck, all);
        run_combat_damage_tests(deck, all);
        run_zone_tests(deck, all);
        run_ability_tests(deck, all);
        run_library_search_tests(deck);
        run_battlefield_search_tests(all);
        run_graveyard_effect_tests(deck, all);
        run_graveyard_cast_tests(deck, all);
        run_casting_permission_tests(deck, all);
        run_continuous_effect_tests(deck, all);
        run_effects_catalog_tests(deck, all);
        run_zone_replacement_tests(deck, all);
        run_zone_event_tests(deck, all);
        run_damage_prevention_tests(deck, all);
        run_draw_replacement_tests(deck, all);
        run_target_filter_tests(deck, all);
        run_search_filter_tests(deck, all);
        run_library_look_tests(deck, all);
        run_hand_choice_tests(deck, all);
        run_optional_choice_tests(deck, all);
        run_each_player_tests(deck, all);
        run_trigger_event_tests(deck, all);
        run_counter_variant_tests(deck, all);
        run_sacrifice_cost_tests(deck, all);
        run_resolution_choice_tests(deck, all);
        run_delayed_trigger_tests(deck, all);
        run_keyword_tests(deck, all);
        run_counter_tests(deck, all);
        run_token_tests(deck, all);
        run_stage3_extra_tests(deck, all);
        run_stage3_combat_tests(deck, all);
        run_stage3_part6_tests(deck, all);
        run_stage4_part1_tests(deck, all);
        run_stage4_part2_tests(deck, all);
        run_stage4_part3_tests(deck, all);
        run_stage4_part4_tests(deck, all);
        run_stage4_part5_tests(deck, all);
        run_rng_tests();
        run_static_ability_tests(deck, all);
        run_alternative_cost_tests(deck, all);
        run_modal_spell_tests(deck, all);
        run_planeswalker_tests(deck, all);
        run_equipment_tests(deck, all);
        run_card_face_tests(deck, all);
        run_transform_tests(deck, all);
        run_planeswalker_face_tests(deck, all);
        run_legal_actions_tests(deck, all);
        run_condition_tap_counter_tests(deck, all);
        run_cost_and_library_tests(deck, all);
        run_converge_explore_fight_tests(deck, all);
        run_player_rule_static_tests(deck, all);
        run_subtype_effect_tests(deck, all);
        run_combat_restriction_tests(deck, all);
        run_impulse_tests(deck, all);
        run_artifact_mana_tests(deck, all);
        run_divided_copy_tests(deck, all);
        run_emblem_spellcount_tests(deck, all);
        run_monarch_blink_tests(deck, all);
        run_graveyard_finisher_tests(deck, all);
        run_hand_land_ability_tests(deck, all);
        run_aura_tests(deck, all);
        run_saga_modal_trigger_tests(deck, all);
        run_planeswalker_extra_tests(deck, all);
        run_classic_spell_tests(deck, all);
        run_equipment_extra_tests(deck, all);
        run_copy_token_tests(deck, all);
        run_creature_trigger_tests(deck, all);
        run_keyword_mechanic_tests(deck, all);
        run_entry_choice_tests(deck, all);
        run_replacement_exile_tests(deck, all);
        run_one_off_tests(deck, all);
      }
        run_cube_card_tests(deck, all);
        run_cube_stage1_tests(deck, all);
        run_cube_stage1b_tests(deck, all);
        run_cube_stage2_tests(deck, all);
        run_cube_stage2b_tests(deck, all);
        run_cube_stage2c_tests(deck, all);
        run_cube_stage2d_tests(deck, all);
        run_cube_stage2e_tests(deck, all);
        run_cube_stage2f_tests(deck, all);
        run_cube_stage2g_tests(deck, all);
        run_cube_stage2h_tests(deck, all);
        run_cube_stage3a_tests(deck, all);
        run_cube_stage3b_tests(deck, all);
        run_cube_stage3c_tests(deck, all);
        run_cube_stage3d_tests(deck, all);
        run_cube_stage3e_tests(deck, all);
        run_cube_stage3f_tests(deck, all);
        run_cube_stage4a_tests(deck, all);
        run_cube_stage4b_tests(deck, all);
        run_cube_stage4c_tests(deck, all);
        run_cube_stage4d_tests(deck, all);
        run_cube_stage4e_tests(deck, all);
        run_cube_stage5a_tests(deck, all);
        run_cube_stage5b_tests(deck, all);
        run_cube_stage5c_tests(deck, all);
        run_cube_stage6a_tests(deck, all);
        run_cube_stage6b_tests(deck, all);
        run_cube_stage6c_tests(deck, all);
        run_cube_stage6d_tests(deck, all);
        run_cube_stage6e_tests(deck, all);
        run_cube_stage7a_tests(deck, all);
        run_cube_stage7b_tests(deck, all);
        run_cube_stage7c_tests(deck, all);
        run_cube_stage7d_tests(deck, all);
        run_cube_stage7e_tests(deck, all);
        run_cube_stage7f_tests(deck, all);
        run_cube_stage7g_tests(deck, all);
        run_cube_stage7h_tests(deck, all);
        run_cube_stage7i_tests(deck, all);
        run_cube_stage7j_tests(deck, all);
        run_cube_stage7k_tests(deck, all);
        run_cube_stage7o_tests(deck, all);
        run_cube_stage7m_tests(deck, all);
        run_cube_stage7l_tests(deck, all);
        run_cube_stage7n_tests(deck, all);
        run_cube_stage7r_tests(deck, all);
        run_cube_stage7p_tests(deck, all);
        run_cube_stage7q_tests(deck, all);
        run_cube_stage7s_tests(deck, all);
        run_cube_stage7t_tests(deck, all);
        run_cube_stage7u_tests(deck, all);
        run_cube_stage7v_tests(deck, all);
        run_cube_stage7w_tests(deck, all);
        run_cube_stage7x_tests(deck, all);
        run_cube_stage7y_tests(deck, all);
        run_cube_stage7z_tests(deck, all);
        run_cube_stage8a_tests(deck, all);
        run_cube_stage8b_tests(deck, all);
        run_mtgo_tests(deck, all);
        run_cube_catalog_tests();
    } catch (const std::exception& e) {
        std::cout << "  FAIL  a test threw: " << e.what() << "\n";
        ++failed;
        stop_if_fail_fast();
    }

    std::cout << "\n" << passed << " passed, " << failed << " failed\n";
    return failed == 0 ? 0 : 1;
}
