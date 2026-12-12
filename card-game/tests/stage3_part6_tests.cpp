// Engine tests for Stage 3 part 6: exalted ("attacks alone"), "that creature" (the event's
// object), lands that enter tapped unless you control a basic land, and putting a permanent into
// its owner's library at a depth. Fixture cards 121-124.
#include "combat.h"
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

namespace {
int field(Battle& b, int player, const card& c) { return b.players[player].battlefield[put_on_battlefield(b, player, c)].id; }
int index_of(const Battle& b, int player, int id) {
    const auto& objects = b.players[player].battlefield;
    for (std::size_t i = 0; i < objects.size(); ++i)
        if (objects[i].id == id) return static_cast<int>(i);
    return -1;
}
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
int ready(Battle& b, int player, const card& c) {
    const int id = field(b, player, c);
    find_permanent(b, id)->summoning_sick = false;
    return id;
}
// The active player declares these attackers; triggers resolve.
void attack(Battle& b, const std::vector<int>& attackers) {
    advance_to(b, turn_step::declare_attackers);
    std::vector<int> indexes;
    for (int id : attackers) indexes.push_back(index_of(b, b.active_player, id));
    CHECK(declare_attackers(b, indexes));
    resolve_pending(b);
}
int power(const Battle& b, int id) { return current_power(b, *find_permanent(b, id)); }

void test_exalted(const std::vector<card>& deck, const std::vector<card>& all) {
    const card champion = find_card(all, "Lone Champion");
    const card bear = find_card(all, "Grizzly Bear");
    {   // Each instance triggers: two exalted permanents give +2/+2 to a lone attacker.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        field(b, 0, champion);
        field(b, 0, champion);
        field(b, 1, champion);   // an opponent's exalted doesn't trigger for your attack
        const int attacker = ready(b, 0, bear);
        attack(b, {attacker});
        CHECK(power(b, attacker) == 4 && current_toughness(b, *find_permanent(b, attacker)) == 4);
        advance_to(b, turn_step::cleanup);
        CHECK(power(b, attacker) == 2);   // until end of turn
    }
    {   // Two attackers: nobody attacks alone.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        field(b, 0, champion);
        const int one = ready(b, 0, bear);
        const int two = ready(b, 0, bear);
        attack(b, {one, two});
        CHECK(power(b, one) == 2 && power(b, two) == 2);
    }
    {   // The exalted creature itself can attack alone.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int self = ready(b, 0, champion);
        attack(b, {self});
        CHECK(power(b, self) == 2);
    }
}

void test_event_object(const std::vector<card>& deck, const std::vector<card>& all) {
    const card sergeant = find_card(all, "Drill Sergeant");
    const card bear = find_card(all, "Grizzly Bear");
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int watcher = ready(b, 0, sergeant);
    const int one = ready(b, 0, bear);
    const int two = ready(b, 0, bear);
    const int resting = ready(b, 0, bear);
    attack(b, {watcher, one, two});
    const auto plus = [&](int id) { return find_permanent(b, id)->counter_count("+1/+1"); };
    CHECK(plus(one) == 1 && plus(two) == 1 && plus(watcher) == 0 && plus(resting) == 0);
    // A filter on "attacks alone" sees the attacker: green, not red.
    for (const char* name : {"Grizzly Bear", "Raiding Hound"}) {
        Battle c = started_battle(deck);
        advance_to(c, turn_step::main1);
        ready(c, 0, find_card(all, "Lone Hunter"));
        const int attacker = ready(c, 0, find_card(all, name));
        attack(c, {attacker});
        CHECK(current_has_keyword(c, *find_permanent(c, attacker), keyword::trample) == (name[0] == 'G'));
    }
}

void test_basic_land_condition(const std::vector<card>& deck, const std::vector<card>& all) {
    const card outpost = find_card(all, "Ridge Outpost");
    const auto enters_tapped = [&](bool mine, bool theirs) {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        b.players[0].battlefield.clear();
        b.players[1].battlefield.clear();
        if (mine) field(b, 0, find_card(all, "Mountain"));
        if (theirs) field(b, 1, find_card(all, "Mountain"));
        field(b, 0, find_card(all, "Ridge Outpost"));   // a nonbasic land doesn't count
        const int index = put_in_hand(b, 0, outpost);
        CHECK(apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {}, {}}}));
        return b.players[0].battlefield.back().tapped;
    };
    CHECK(!enters_tapped(true, false));
    CHECK(enters_tapped(false, false));
    CHECK(enters_tapped(false, true));
}

void test_into_library(const std::vector<card>& deck, const std::vector<card>& all) {
    const card burial = find_card(all, "Deep Burial");
    const card bear = find_card(all, "Grizzly Bear");
    const auto bury = [&](Battle& b, int id) {
        const int index = put_in_hand(b, 0, burial);
        b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
        CHECK(apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {at(id)}, {}}}));
        resolve_pending(b);
    };
    {   // Third from the top of its owner's library.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int theirs = field(b, 1, bear);
        const auto size = b.players[1].library.size();
        const int card = find_permanent(b, theirs)->identity.id;   // the same card, whatever else is a Bear
        bury(b, theirs);
        const auto& library = b.players[1].library;
        CHECK(!find_permanent(b, theirs) && library.size() == size + 1 &&
              library[library.size() - 3].identity.id == card && b.players[0].library.size() > 0);
    }
    {   // A short library: as deep as it goes, at the bottom.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int mine = field(b, 0, bear);
        b.players[0].library.resize(1);
        bury(b, mine);
        const auto& library = b.players[0].library;
        CHECK(library.size() == 2 && library.front().source->card_name == "Grizzly Bear");
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'event_object' WHERE card_id = 5", "that creature on a spell"},
        {"UPDATE card_triggers SET event = 'step_begins', subject = 'any', step = 'upkeep', filter = NULL "
         "WHERE card_id = 124", "that creature on a step trigger"},
        {"UPDATE card_effects SET action = 'destroy', amount = 0, counter_kind = NULL WHERE card_id = 124",
         "destroying that creature"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 123", "into_library at no position"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 123", "a player into a library"},
        {"INSERT INTO card_keywords VALUES (5, 'exalted')", "exalted on an instant"},
        {"UPDATE card_triggers SET player = 'you' WHERE card_id = 124", "a player on an attacks trigger"},
    };
    expect_rejected_rows(cases, "stage 3 part 6 rows");
}
}

void run_stage3_part6_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Exalted, that creature, basic-land entry, into library\n";
    test_exalted(deck, all);
    test_event_object(deck, all);
    test_basic_land_condition(deck, all);
    test_into_library(deck, all);
    test_rejected_rows();
}
