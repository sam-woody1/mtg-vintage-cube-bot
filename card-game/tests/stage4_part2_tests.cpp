// Engine tests for Stage 4 part 2: variable amounts. "Pay X life" as an additional cost, "mana
// value X or less" filters, X on permanents (entering counters, ravenous), amounts from the
// source's power (last known once it has left) or from a count, multipliers, "just beneath the top
// X cards" and spells that shuffle themselves into their owner's library. Fixture cards 130-137.
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_search.h"
#include "effects.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        const int id = b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
        find_permanent(b, id)->summoning_sick = false;
        return id;
    }
    // Casts from player 0's hand with X; the spell resolves.
    bool cast(const std::string& name, const mana_pool& pool, int x, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        cost_choice choice;
        choice.x = x;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}}))
            return false;
        resolve_pending(b);
        return true;
    }
    int first(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int count(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    int count_on(int player, const std::string& name) const {
        const auto& field = b.players[player].battlefield;
        return static_cast<int>(std::count_if(field.begin(), field.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
};

void test_x_life(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // X = 2: pay 2 life; creatures with mana value 2 or less are destroyed.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int caller = f.field(1, "Pack Caller");   // mana value 3
        const int mine = f.field(0, "Grizzly Bear");
        const int ring = f.field(1, "Sol Ring");          // not a creature
        CHECK(f.cast("Measured Purge", pool_of(0, 0, 1, 0, 0, 1), 2));
        CHECK(f.b.players[0].life == 18 && !find_permanent(f.b, bear) && !find_permanent(f.b, mine));
        CHECK(find_permanent(f.b, caller) && find_permanent(f.b, ring));
    }
    {   // No more life than you have; X = 0 pays nothing.
        fixture f(deck, all);
        f.b.players[0].life = 3;
        CHECK(!f.cast("Measured Purge", pool_of(0, 0, 1, 0, 0, 1), 4));
        const int golem = f.field(1, "Charged Golem");   // mana value 0 off the stack
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast("Measured Purge", pool_of(0, 0, 1, 0, 0, 1), 0));
        CHECK(f.b.players[0].life == 3 && !find_permanent(f.b, golem) && find_permanent(f.b, bear));
    }
    {   // All creatures get -X/-X until end of turn.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int caller = f.field(0, "Pack Caller");
        CHECK(f.cast("Withering Toll", pool_of(0, 0, 1, 0, 0, 0), 1));
        CHECK(f.b.players[0].life == 19 && current_power(f.b, *find_permanent(f.b, bear)) == 1 &&
              current_toughness(f.b, *find_permanent(f.b, caller)) == 1);
        advance_to(f.b, turn_step::cleanup);
        CHECK(current_power(f.b, *find_permanent(f.b, bear)) == 2);
    }
}

void test_x_filter_and_shuffle(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    auto& library = f.b.players[0].library;
    library.clear();
    for (const char* name : {"Grizzly Bear", "Pack Caller", "Mountain"}) {
        add_to_graveyard(f.b, 0, f.get(name));
        engine_detail::move_card(f.b, f.b.players[0].graveyard.back().id, {zone::library});
    }
    const int shuffles = f.b.players[0].times_shuffled;
    CHECK(f.cast("Seedling Call", pool_of(0, 0, 0, 0, 1, 2), 2));
    const auto view = library_search_for(f.b, 0);
    CHECK(view && view->options.size() == 1 && view->options[0].name == "Grizzly Bear");   // mana value 2 or less
    if (!view || view->options.size() != 1) return;
    CHECK(choose_library_card(f.b, 0, view->request_id, view->options[0].object_id));
    resolve_pending(f.b);
    CHECK(f.first(0, "Grizzly Bear") != 0 && f.count(library, "Seedling Call") == 1 && library.size() == 3);
    CHECK(f.b.players[0].graveyard.empty());
    CHECK(f.b.players[0].times_shuffled == shuffles + 2);   // after the search, then with the spell in it
}

void test_x_permanents(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        CHECK(f.cast("Charged Golem", pool_of(0, 0, 0, 0, 0, 6), 3));
        const permanent* golem = find_permanent(f.b, f.first(0, "Charged Golem"));
        CHECK(golem && golem->counter_count("+1/+1") == 3 && golem->x == 3);
        if (!golem) return;
    }
    for (const int x : {4, 5}) {   // ravenous: a card when X is 5 or more
        fixture f(deck, all);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast("Swelling Ooze", pool_of(0, 0, 0, 0, 1, x), x));
        const permanent* ooze = find_permanent(f.b, f.first(0, "Swelling Ooze"));
        CHECK(ooze && ooze->counter_count("+1/+1") == x);
        if (!ooze) continue;
        CHECK(f.b.players[0].hand.size() == hand + (x >= 5 ? 1 : 0));
    }
    {   // A permanent put onto the battlefield another way has X = 0.
        fixture f(deck, all);
        const int ooze = f.field(0, "Swelling Ooze");
        CHECK(find_permanent(f.b, ooze) == nullptr || find_permanent(f.b, ooze)->counter_count("+1/+1") == 0);
    }
}

void test_source_power(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // As many tokens as its power.
        fixture f(deck, all);
        const int caller = f.field(0, "Pack Caller");
        CHECK(f.cast("Withering Toll", pool_of(0, 0, 1, 0, 0, 0), 1));   // now 1/1
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {0}));
        resolve_pending(f.b);
        CHECK(f.count_on(0, "Squire") == 1 && find_permanent(f.b, caller));
    }
    {   // It left before its trigger resolved: its last known power.
        fixture f(deck, all);
        const int caller = f.field(0, "Pack Caller");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {0}));
        engine_detail::move_card(f.b, caller, {zone::graveyard});
        resolve_pending(f.b);
        CHECK(f.count_on(0, "Squire") == 2);
    }
}

void test_count_and_multiplier(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int reckoner = f.field(0, "Blood Reckoner");
    f.field(0, "Sol Ring");
    f.field(0, "Sol Ring");
    f.field(1, "Sol Ring");   // an opponent's artifact doesn't count
    const int caller = f.field(1, "Pack Caller");
    const int bear = f.field(1, "Grizzly Bear");
    CHECK(apply_game_action(f.b, {0, activate_action{reckoner, 1, {at(bear)}, {}}}));
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, bear) && find_permanent(f.b, caller));   // -4/-4
    fixture g(deck, all);
    const int other = g.field(0, "Blood Reckoner");
    const int target_bear = g.field(1, "Grizzly Bear");
    CHECK(apply_game_action(g.b, {0, activate_action{other, 1, {at(target_bear)}, {}}}));
    resolve_pending(g.b);
    CHECK(current_power(g.b, *find_permanent(g.b, target_bear)) == 2);   // no artifacts: -0/-0
}

void test_beneath_top_x(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const int x : {0, 2}) {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast("Sinking Tide", pool_of(0, 1, 0, 0, 0, x), x, {at(bear)}));
        const auto& library = f.b.players[1].library;
        CHECK(!find_permanent(f.b, bear) && library.size() > static_cast<std::size_t>(x) &&
              library[library.size() - 1 - x].source->card_name == "Grizzly Bear");
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'creature', target_filter = 'mv<=x' WHERE card_id = 135",
         "X in a chosen target's filter"},
        {"UPDATE card_effects SET target_filter = 'creature mv<=x' WHERE card_id = 133", "X on a permanent's ability"},
        {"UPDATE card_effects SET amount_multiplier = 0 WHERE card_id = 134", "a multiplier of 0"},
        {"UPDATE card_effects SET amount_multiplier = 2 WHERE card_id = 130", "a multiplier with a fixed amount"},
        {"UPDATE card_effects SET count_filter = NULL WHERE card_id = 134", "a count with nothing to count"},
        {"UPDATE card_effects SET count_filter = 'artifact' WHERE card_id = 133", "count_filter without a count"},
        {"UPDATE card_effects SET amount_from = 'source_power', amount_x = NULL, amount_multiplier = NULL "
         "WHERE card_id = 136", "source power on a spell"},
        {"UPDATE card_entering_counters SET amount = 2 WHERE card_id = 137", "per_x with an amount"},
        {"INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (133, 'charge', 1)",
         "per_x without {X}"},
        {"INSERT INTO card_additional_costs (card_id, position, kind) VALUES (131, 1, 'x_life')",
         "X life on a spell with {X}"},
        {"INSERT INTO card_additional_costs (card_id, position, kind) VALUES (130, 2, 'x_life')", "X life twice"},
        {"INSERT INTO card_additional_costs (card_id, position, kind) VALUES (133, 1, 'x_life')",
         "X life on a creature"},
        {"UPDATE card_effects SET event = 'activated' WHERE card_id = 131 AND position = 2",
         "shuffling itself away from a permanent's ability"},
        {"UPDATE card_effects SET action = 'draw', amount = 1 WHERE card_id = 130", "each_permanent drawing"},
        {"UPDATE card_effects SET action = 'adjust_stats', amount = -1 WHERE card_id = 130",
         "each_permanent changing stats"},
        {"INSERT INTO card_keywords VALUES (133, 'ravenous')", "ravenous without {X}"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 135", "into_library with X and a position"},
    };
    expect_rejected_rows(cases, "stage 4 part 2 rows");
}
}

void run_stage4_part2_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Variable amounts: X life, X filters, X permanents, power and counts\n";
    test_x_life(deck, all);
    test_x_filter_and_shuffle(deck, all);
    test_x_permanents(deck, all);
    test_source_power(deck, all);
    test_count_and_multiplier(deck, all);
    test_beneath_top_x(deck, all);
    test_rejected_rows();
}
