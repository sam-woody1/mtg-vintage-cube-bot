#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "optional_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool has(int id, keyword ability) const {
        return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), ability);
    }
    bool tapped(int id) const { return find_permanent(b, id) && find_permanent(b, id)->tapped; }
    bool cast_now(const std::string& name, const mana_pool& pool, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, 0);
        if (start(0, name, pool, std::move(targets)) <= 0) return false;
        resolve_pending(b);
        return true;
    }
    bool answer(bool accept, const std::string& action = {}) {
        engine_detail::grant_priority(b, 0);
        resolve_pending(b);
        const auto ask = optional_choice_for(b, 0);
        if (!ask || (!action.empty() && ask->action != action)) return false;
        CHECK(apply_game_action(b, {0, optional_action{ask->request_id, accept}}));
        resolve_pending(b);
        return true;
    }
    void lose_permanent(const std::string& name, int who = 0) { engine_detail::move_card(b, field(who, name), {zone::graveyard}); }
};

void test_revolt(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Grudging Reprisal";
    const mana_pool cost = pool_of(0, 0, 1, 0, 0, 1);
    {
        fixture f(deck, all);
        const int one = f.field(1, "Lonely Scholar");
        const int two = f.field(1, "Grizzly Bear");
        report(f.cast_now(name, cost, {at(one)}) && !find_permanent(f.b, one), name, "mana value 1 is destroyed");
        report(f.cast_now(name, cost, {at(two)}) && find_permanent(f.b, two), name, "no revolt: mana value 2 survives");
    }
    {
        fixture f(deck, all);
        const int two = f.field(1, "Grizzly Bear");
        const int three = f.field(1, "Raging Boar");
        const int four = f.field(1, "Venomhide Brute");
        f.lose_permanent("Ruin Ledger");
        report(f.cast_now(name, cost, {at(two)}) && !find_permanent(f.b, two), name, "revolt: mana value 2 dies");
        report(f.cast_now(name, cost, {at(three)}) && !find_permanent(f.b, three), name, "revolt: mana value 3 dies");
        report(f.cast_now(name, cost, {at(four)}) && find_permanent(f.b, four), name, "revolt: mana value 4 survives");
    }
    {
        fixture f(deck, all);
        const int two = f.field(1, "Grizzly Bear");
        engine_detail::move_card(f.b, f.field(0, "Squire"), {zone::exile});
        report(f.cast_now(name, cost, {at(two)}) && !find_permanent(f.b, two), name, "a token leaving is revolt");
    }
    {
        fixture f(deck, all);
        const int two = f.field(1, "Grizzly Bear");
        f.lose_permanent("Ruin Ledger", 1);
        report(f.cast_now(name, cost, {at(two)}) && find_permanent(f.b, two), name, "not the opponent's permanent");
    }
    {
        fixture f(deck, all);
        f.lose_permanent("Ruin Ledger");
        f.next_upkeep_of(1);
        const int two = f.field(1, "Grizzly Bear");
        report(f.cast_now(name, cost, {at(two)}) && find_permanent(f.b, two), name, "revolt is this turn only");
    }
}

void test_nth_resolution(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tally Totem";
    fixture f(deck, all);
    const int totem = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    const auto use = [&](int source, int creature) {
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        const bool ok = f.activate(0, source, 1, {at(creature)});
        resolve_pending(f.b);
        return ok;
    };
    const int life = f.b.players[0].life;
    report(use(totem, bear) && f.counters(bear, "+1/+1") == 1, name, "first: a +1/+1 counter");
    report(use(totem, bear) && f.counters(bear, "+1/+1") == 2, name, "second: doubled instead (1 -> 2)");
    report(f.b.players[0].life == life, name, "no life before the third");
    report(use(totem, bear) && f.counters(bear, "+1/+1") == 3 && f.b.players[0].life == life + 3, name,
           "third: a counter and 3 life");
    report(use(totem, bear) && f.counters(bear, "+1/+1") == 4 && f.b.players[0].life == life + 3, name,
           "fourth: a counter only");
    const int other = f.field(0, name);
    const int bear2 = f.field(0, "Grizzly Bear");
    report(use(other, bear2) && f.counters(bear2, "+1/+1") == 1, name, "each object counts its own");
    report(use(other, bear2) && f.counters(bear2, "+1/+1") == 2, name, "... its second doubles");
    f.next_upkeep_of(1);
    report(use(totem, bear) && f.counters(bear, "+1/+1") == 5, name, "a new turn: first again");
    const int gone = f.field(0, "Grizzly Bear");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(f.activate(0, totem, 1, {at(gone)}), name, "target a creature");
    engine_detail::move_card(f.b, gone, {zone::graveyard});
    resolve_pending(f.b);
    report(use(totem, bear) && f.counters(bear, "+1/+1") == 10, name, "the failed one didn't count: second doubles");
    const int life_now = f.b.players[0].life;
    const auto spark = [&](int who) {
        engine_detail::grant_priority(f.b, who);
        report(f.start(who, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 0), {player(1 - who)}) > 0, name, "cast a spell");
        resolve_pending(f.b);
    };
    spark(0);
    report(f.b.players[0].life == life_now, name, "the trigger's first resolution: no life");
    spark(1);
    report(f.b.players[0].life == life_now - 1, name, "the opponent's spell doesn't trigger it");
    spark(0);
    report(f.b.players[0].life == life_now + 1, name, "its second: 1 life from each Totem's own second");
}

void test_hand_condition(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lonely Scholar";
    fixture f(deck, all);
    const int scholar = f.field(0, name);
    set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Grizzly Bear")});
    set_hand(f.b, 1, {});
    report(f.power(scholar) == 1 && f.toughness(scholar) == 1 && !f.has(scholar, keyword::flying), name,
           "two cards: a 1/1 (the opponent's empty hand doesn't count)");
    set_hand(f.b, 0, {f.get("Grizzly Bear")});
    report(f.power(scholar) == 3 && f.toughness(scholar) == 3 && f.has(scholar, keyword::flying), name,
           "one card: 3/3 with flying");
    set_hand(f.b, 0, {});
    report(f.power(scholar) == 3 && f.has(scholar, keyword::flying), name, "no cards: still");
}

void test_control_condition(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Guarded Smith";
    fixture f(deck, all);
    const int smith = f.field(0, name);
    f.field(0, "Ruin Ledger");
    f.field(0, "Grizzly Bear");
    f.field(1, "Brass Sentry");
    f.field(1, "Quiet Shrine");
    report(!f.has(smith, keyword::indestructible), name,
           "an artifact, a creature, and the opponent's artifact creature and Shrine: no");
    const int servo = f.field(0, "Brass Sentry");
    report(f.has(smith, keyword::indestructible), name, "your artifact creature: indestructible");
    engine_detail::move_card(f.b, servo, {zone::exile});
    report(!f.has(smith, keyword::indestructible), name, "only while you control it");
    f.field(0, "Quiet Shrine");
    report(f.has(smith, keyword::indestructible), name, "your Shrine: indestructible");
    report(f.cast_now("Grudging Reprisal", pool_of(0, 0, 1, 0, 0, 1), {at(smith)}) && find_permanent(f.b, smith),
           name, "and not destroyed");
}

void test_win_game(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Final Ledger";
    for (const int cards : {2, 3}) {
        fixture f(deck, all);
        f.b.players[0].library.resize(cards);
        report(f.cast_now(name, pool_of(0, 1, 0, 0, 0, 0)), name, "cast for {U}");
        if (cards == 2)
            report(f.b.step == turn_step::game_over && f.b.winner == 0, name, "the library is empty: you win");
        else
            report(f.b.step != turn_step::game_over && f.b.players[0].library.size() == 1, name,
                   "a card left: no win");
    }
}

void test_tap_untap(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        const std::string name = "Shift Gears";
        fixture f(deck, all);
        const int theirs = f.field(1, "Grizzly Bear");
        const int mine = f.field(0, "Grizzly Bear");
        const int land = f.field(0, "Ruin Ledger");
        find_permanent(f.b, land)->tapped = true;
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 1), {at(mine), at(land)}) == 0, name,
               "the tap target is an opponent's creature");
        report(f.cast_now(name, pool_of(0, 1, 0, 0, 0, 1), {at(theirs), at(land)}), name, "cast");
        report(f.tapped(theirs) && !f.tapped(land), name, "taps theirs and untaps yours");
        find_permanent(f.b, land)->tapped = true;
        find_permanent(f.b, land)->counters["stun"] = 1;
        report(f.cast_now(name, pool_of(0, 1, 0, 0, 0, 1), {at(theirs), at(land)}), name, "cast again");
        report(f.tapped(land) && f.counters(land, "stun") == 0 && f.tapped(theirs), name,
               "stunned: a stun counter goes instead");
    }
    {
        const std::string name = "Tidal Toggle";
        for (const bool start_tapped : {false, true})
            for (const bool accept : {true, false}) {
                fixture f(deck, all);
                const int bear = f.field(1, "Grizzly Bear");
                find_permanent(f.b, bear)->tapped = start_tapped;
                engine_detail::grant_priority(f.b, 0);
                report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 0), {at(bear)}) > 0, name, "cast");
                report(f.answer(accept, "tap_or_untap"), name, "you may tap or untap it");
                report(f.tapped(bear) == (start_tapped != accept), name,
                       accept ? "yes: it switches" : "no: it stays as it was");
            }
    }
}

void test_keyword_counters(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Rune Engraver";
    const keyword granted[] = {keyword::flying, keyword::lifelink, keyword::hexproof, keyword::indestructible};
    const char* kinds[] = {"flying", "lifelink", "hexproof", "indestructible"};
    for (const bool layered : {false, true})
        for (int i = 0; i < 4; ++i) {
            fixture f(deck, all);
            if (layered) f.field(1, "Lonely Scholar");
            const int engraver = f.field(0, name);
            const int bear = f.field(0, "Grizzly Bear");
            report(!f.has(bear, granted[i]), name, "no keyword before");
            f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, i + 1);
            report(f.activate(0, engraver, i + 1, {at(bear)}), name, "put a keyword counter");
            resolve_pending(f.b);
            report(f.counters(bear, kinds[i]) == 1 && f.has(bear, granted[i]), name, "the counter gives the keyword");
            for (int j = 0; j < 4; ++j)
                if (j != i) report(!f.has(bear, granted[j]), name, "only that keyword");
            find_permanent(f.b, bear)->counters.clear();
            report(!f.has(bear, granted[i]), name, "gone with the counter");
        }
    {
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        auto& counters = find_permanent(f.b, bear)->counters;
        counters["lifelink"] = 1;
        counters["hexproof"] = 1;
        counters["indestructible"] = 1;
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) == 0, name,
               "hexproof: the opponent can't target it");
        report(f.cast_now("Grudging Reprisal", pool_of(0, 0, 1, 0, 0, 1), {at(bear)}), name, "you can");
        f.lose_permanent("Ruin Ledger");
        report(f.cast_now("Grudging Reprisal", pool_of(0, 0, 1, 0, 0, 1), {at(bear)}) && find_permanent(f.b, bear),
               name, "indestructible: not destroyed");
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {0, attack_action{{bear}}}), name, "attack");
        advance_to(f.b, turn_step::main2);
        report(f.b.players[1].life == 18 && f.b.players[0].life == 22, name, "lifelink: 2 damage, 2 life");
    }
}

void test_counter_of_choice(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Molting Wurm";
    struct answers { bool plus; bool hexproof; int plus_left; int hexproof_left; bool draws; };
    for (const auto& each : {answers{true, false, 0, 1, true}, answers{false, true, 1, 0, true},
                             answers{false, false, 1, 1, false}}) {
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 0, 0, 0, 1, 3)), name, "cast for {3}{G}");
        const int wurm = f.first(0, name);
        report(f.counters(wurm, "hexproof") == 1 && f.counters(wurm, "+1/+1") == 1 && f.power(wurm) == 4, name,
               "enters with a hexproof and a +1/+1 counter");
        report(f.has(wurm, keyword::hexproof), name, "hexproof from its counter");
        find_permanent(f.b, wurm)->summoning_sick = false;
        const auto hand = f.b.players[0].hand.size();
        report(f.activate(0, wurm, 1), name, "{T}");
        report(f.answer(each.plus, "remove a +1/+1 counter"), name, "asked about the +1/+1 counter first");
        if (!each.plus) report(f.answer(each.hexproof, "remove a hexproof counter"), name, "then the hexproof one");
        report(!optional_choice_for(f.b, 0), name, "nothing more is asked");
        report(f.counters(wurm, "+1/+1") == each.plus_left && f.counters(wurm, "hexproof") == each.hexproof_left,
               name, "one counter of the chosen kind is removed");
        report(f.b.players[0].hand.size() == hand + (each.draws ? 1 : 0), name,
               each.draws ? "when you do: draw a card" : "none removed: no card");
    }
    {
        fixture f(deck, all);
        const int wurm = f.field(0, name);
        const auto hand = f.b.players[0].hand.size();
        report(f.activate(0, wurm, 1), name, "{T} with no counters");
        report(!f.answer(true), name, "nothing to ask");
        report(f.b.players[0].hand.size() == hand, name, "no card");
    }
}

void test_optional_discard(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Pondering Scout";
    for (const int cards : {1, 0}) {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        if (cards) put_in_hand(f.b, 0, f.get("Grizzly Bear"));
        f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 1);
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 1)) > 0, name, "cast");
        f.b.players[0].hand.clear();
        if (cards) put_in_hand(f.b, 0, f.get("Grizzly Bear"));
        report(f.answer(true, "discard"), name, "you may discard a card");
        report(f.b.players[0].hand.size() == (cards ? 2u : 0u), name,
               cards ? "discarded one: drew two" : "no card to discard: no draw");
    }
    {
        fixture f(deck, all);
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 1)) > 0, name, "cast");
        f.b.players[0].hand.clear();
        put_in_hand(f.b, 0, f.get("Grizzly Bear"));
        report(f.answer(false, "discard"), name, "decline");
        report(f.b.players[0].hand.size() == 1, name, "declined: no draw");
    }
}

void test_each_permanent_damage(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Wide Flare";
    fixture f(deck, all);
    const int theirs = f.field(1, "Grizzly Bear");
    const int walker = f.field(1, "Ashen Tactician");
    find_permanent(f.b, walker)->counters["loyalty"] = 3;
    const int mine = f.field(0, "Grizzly Bear");
    const int my_walker = f.field(0, "Ashen Tactician");
    find_permanent(f.b, my_walker)->counters["loyalty"] = 3;
    const int land = f.field(1, "Ruin Ledger");
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 1)), name, "cast for {1}{R}");
    report(find_permanent(f.b, theirs)->damage_marked == 1 && f.counters(walker, "loyalty") == 2, name,
           "their creature and planeswalker are dealt 1");
    report(find_permanent(f.b, mine)->damage_marked == 0 && f.counters(my_walker, "loyalty") == 3 &&
           find_permanent(f.b, land)->damage_marked == 0, name, "not yours, nor their noncreature");
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 205 AND position = 2", "win_game for a player"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 205 AND position = 2", "win_game amount"},
        {"UPDATE card_effects SET optional = NULL WHERE card_id = 207", "tap_or_untap that isn't a 'you may'"},
        {"UPDATE card_effects SET target = 'you', target_filter = NULL WHERE card_id = 206 AND position = 1",
         "tap a player"},
        {"UPDATE card_effects SET target = 'self', target_filter = NULL WHERE card_id = 206 AND position = 2",
         "untap 'self'"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 206 AND position = 2", "untap amount"},
        {"UPDATE card_effects SET target = 'each_creature' WHERE card_id = 207", "tap_or_untap each creature"},
        {"UPDATE card_effects SET condition_count = 0 WHERE card_id = 201 AND position = 2", "nth_resolution count 0"},
        {"UPDATE card_effects SET condition_count = 0 WHERE card_id = 201 AND position = 1 AND event = 'activated'",
         "not_nth_resolution count 0"},
        {"UPDATE card_effects SET condition = 'nth_resolution', condition_count = 1 WHERE card_id = 205 AND position = 2",
         "nth_resolution on a spell"},
        {"UPDATE card_effects SET condition = 'nth_resolution', condition_count = 1 WHERE card_id = 209 AND "
         "event = 'reflexive'", "nth_resolution on a reflexive trigger"},
        {"UPDATE card_effects SET condition_count = 1 WHERE card_id = 205 AND position = 2", "library_empty count"},
        {"UPDATE card_effects SET condition_filter = 'creature' WHERE card_id = 200 AND position = 2",
         "revolt with a filter"},
        {"UPDATE card_effects SET target_filter = 'another mv<=3' WHERE card_id = 200 AND position = 2",
         "previous_target filter with 'another'"},
        {"UPDATE card_effects SET action = 'exile' WHERE card_id = 200 AND position = 2", "previous_target exile"},
        {"UPDATE card_effects SET counter_kind = 'any' WHERE card_id = 208 AND ability_index = 1",
         "put_counters 'any'"},
        {"UPDATE card_effects SET optional = NULL WHERE card_id = 209 AND position = 1 AND event = 'activated'",
         "removing any counter that isn't a 'you may'"},
        {"UPDATE card_effects SET action = 'remove_counters', target = 'self', counter_kind = 'any' WHERE "
         "card_id = 208 AND ability_index = 1", "removing any counter, not as a 'you may', with no 'if you do'"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 209 AND position = 1 AND event = 'activated'",
         "removing two counters of any kind"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 209 AND position = 1 AND event = 'activated'",
         "removing any counter from a target"},
        {"UPDATE card_effects SET target = 'each_permanent', target_filter = 'creature' WHERE card_id = 207",
         "each_permanent tapped or untapped"},
        {"UPDATE card_static_abilities SET condition_filter = NULL WHERE card_id = 203", "control without a filter"},
        {"UPDATE card_static_abilities SET condition_count = 1 WHERE card_id = 203", "control with a count"},
        {"UPDATE card_static_abilities SET condition_filter = 'creature' WHERE card_id = 202 AND position = 1",
         "hand_at_most with a filter"},
        {"UPDATE card_static_abilities SET condition_count = NULL WHERE card_id = 202 AND position = 1",
         "hand_at_most without a count"},
        {"UPDATE card_static_abilities SET condition_count = -1 WHERE card_id = 202 AND position = 1",
         "hand_at_most with a negative count"},
        {"UPDATE card_static_abilities SET condition_filter = 'tapped artifact' WHERE card_id = 203",
         "control filter with a tapped term"},
        {"UPDATE card_static_abilities SET condition_filter = 'artifact you_control' WHERE card_id = 203",
         "control filter with a controller term"},
        {"UPDATE card_static_abilities SET condition_filter = 'another artifact' WHERE card_id = 203",
         "control filter with 'another'"},
        {"UPDATE card_static_abilities SET condition_filter = 'artifact mv<=x' WHERE card_id = 203",
         "control filter with X"},
        {"UPDATE card_static_abilities SET condition_filter = 'attacking creature' WHERE card_id = 203",
         "control filter with an attacking term"},
    };
    expect_rejected_rows(cases, "condition, tap and counter rows");
}
}

void run_condition_tap_counter_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Conditions, tap and untap, keyword counters\n";
    test_revolt(deck, all);
    test_nth_resolution(deck, all);
    test_hand_condition(deck, all);
    test_control_condition(deck, all);
    test_win_game(deck, all);
    test_tap_untap(deck, all);
    test_keyword_counters(deck, all);
    test_counter_of_choice(deck, all);
    test_optional_discard(deck, all);
    test_each_permanent_damage(deck, all);
    test_rejected_rows();
}
