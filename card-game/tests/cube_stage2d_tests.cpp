// Behaviour tests for the Stage 2 hand and discard cube cards: Gitaxian Probe, Duress, Inquisition
// of Kozilek, Thoughtseize, Hymn to Tourach, Faithless Looting, Wheel of Fortune, Traumatic
// Critique and Relic of Sauron.
#include "game_actions.h"
#include "mana_abilities.h"
#include "test_support.h"

#include <set>

const std::vector<std::string> cube_stage2d_cards_with_tests = {
    "Gitaxian Probe", "Duress", "Inquisition of Kozilek", "Thoughtseize", "Hymn to Tourach",
    "Faithless Looting", "Wheel of Fortune", "Traumatic Critique", "Relic of Sauron",
};

namespace {
mana_pool pool_of(int w, int u, int b, int r, int g, int c) {
    mana_pool pool;
    pool.white = w;
    pool.blue = u;
    pool.black = b;
    pool.red = r;
    pool.green = g;
    pool.colorless = c;
    return pool;
}

bool same_pool(const mana_pool& a, const mana_pool& b) {
    return a.white == b.white && a.blue == b.blue && a.black == b.black && a.red == b.red && a.green == b.green &&
           a.colorless == b.colorless;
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
    std::vector<int> set_hand(int player, const std::vector<std::string>& names) {
        b.players[player].hand.clear();
        std::vector<int> ids;
        for (const auto& name : names) ids.push_back(b.players[player].hand[put_in_hand(b, player, get(name))].id);
        return ids;
    }
    int count_in(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const auto& each) { return each.source.card_name == name; }));
    }
    // Casts from player 0's hand with `pool` and lets both players pass.
    bool cast(const std::string& name, const mana_pool& pool, std::vector<target> targets = {},
              cost_choice choice = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return play_card(b, 0, index, targets, choice) && pass_pair(b);
    }
    std::vector<bool> eligibility(int chooser) const {
        std::vector<bool> result;
        if (const auto view = hand_choice_for(b, chooser))
            for (const auto& each : view->cards) result.push_back(each.eligible);
        return result;
    }
    bool pick_default(int chooser) {
        const auto view = hand_choice_for(b, chooser);
        return view && choose_hand_cards(b, chooser, view->request_id, default_hand_choice(*view));
    }
    bool pick(int chooser, const std::vector<int>& ids) {
        const auto view = hand_choice_for(b, chooser);
        return view && choose_hand_cards(b, chooser, view->request_id, ids);
    }
};

void report(bool ok, const std::string& name, const char* what) {
    if (!ok) std::cout << "  " << name << ": " << what << "\n";
    CHECK(ok);
}

const target opponent{1, -1};

void test_gitaxian_probe(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool pay_life : {true, false}) {
        fixture f(deck, all);
        const auto hand = f.set_hand(1, {"Grizzly Bear", "Mountain"});
        const auto my_hand = f.b.players[0].hand.size();
        CHECK(known_hand_cards(f.b, 0).empty());
        // {U/P}: blue mana or 2 life.
        CHECK(f.cast("Gitaxian Probe", pay_life ? mana_pool{} : pool_of(0, 1, 0, 0, 0, 0), {opponent},
                     cost_choice{0, {}, {pay_life}}));
        report(f.b.players[0].life == (pay_life ? 18 : 20), "Gitaxian Probe", "pays U or 2 life");
        report(known_hand_cards(f.b, 0) == hand, "Gitaxian Probe", "sees the target's hand");
        report(f.b.players[0].hand.size() == my_hand + 1, "Gitaxian Probe", "draws a card");
        report(f.b.players[1].hand.size() == 2 && f.b.priority.stack.empty(), "Gitaxian Probe", "nothing else");
    }
    fixture f(deck, all);   // it needs its target
    const int index = put_in_hand(f.b, 0, f.get("Gitaxian Probe"));
    CHECK(!play_card(f.b, 0, index, {}));
}

void test_duress(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(1, {"Grizzly Bear", "Mountain", "Divination", "Ruin Ledger", "Quiet Lantern Ward"});
    CHECK(f.cast("Duress", pool_of(0, 0, 1, 0, 0, 0)));   // "target opponent" in a two-player game
    report((f.eligibility(0) == std::vector<bool>{false, false, true, true, true}), "Duress",
           "noncreature, nonland cards only");
    report(current_decision(f.b).player == 0 && known_hand_cards(f.b, 0) == hand, "Duress", "caster sees and picks");
    CHECK(!f.pick(0, {hand[0]}));
    CHECK(f.pick(0, {hand[3]}));
    report(f.count_in(f.b.players[1].graveyard, "Ruin Ledger") == 1 && f.b.players[1].hand.size() == 4, "Duress",
           "discards the chosen card");
    CHECK(f.b.priority.stack.empty());

    fixture g(deck, all);   // only creatures and lands: nothing to take
    g.set_hand(1, {"Grizzly Bear", "Mountain"});
    CHECK(g.cast("Duress", pool_of(0, 0, 1, 0, 0, 0)));
    report(!hand_choice_for(g.b, 0) && g.b.players[1].hand.size() == 2 && g.b.priority.stack.empty(), "Duress",
           "whiffs on creatures and lands");
}

void test_inquisition(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(1, {"Divination", "Venomhide Brute", "Final Index", "Mountain", "Ruin Ledger"});
    CHECK(f.cast("Inquisition of Kozilek", pool_of(0, 0, 1, 0, 0, 0), {opponent}));
    report((f.eligibility(0) == std::vector<bool>{true, false, false, false, true}), "Inquisition of Kozilek",
           "nonland, mana value 3 or less");
    CHECK(!f.pick(0, {hand[2]}));
    CHECK(f.pick(0, {hand[0]}));
    report(f.count_in(f.b.players[1].graveyard, "Divination") == 1, "Inquisition of Kozilek", "discards it");
    report(f.b.players[0].life == 20, "Inquisition of Kozilek", "costs no life");
}

void test_thoughtseize(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(1, {"Mountain", "Venomhide Brute", "Final Index"});
    CHECK(f.cast("Thoughtseize", pool_of(0, 0, 1, 0, 0, 0), {opponent}));
    report((f.eligibility(0) == std::vector<bool>{false, true, true}), "Thoughtseize", "any nonland card");
    report(f.b.players[0].life == 20, "Thoughtseize", "life is lost after the discard");
    CHECK(f.pick(0, {hand[1]}));
    report(f.count_in(f.b.players[1].graveyard, "Venomhide Brute") == 1, "Thoughtseize", "discards it");
    report(f.b.players[0].life == 18 && f.b.players[1].life == 20, "Thoughtseize", "you lose 2 life");
    CHECK(f.b.priority.stack.empty());

    fixture g(deck, all);   // the life loss happens even with nothing to take
    g.set_hand(1, {"Mountain"});
    CHECK(g.cast("Thoughtseize", pool_of(0, 0, 1, 0, 0, 0), {opponent}));
    report(g.b.players[0].life == 18 && g.b.players[1].hand.size() == 1, "Thoughtseize", "whiff still costs life");
}

void test_hymn(const std::vector<card>& deck, const std::vector<card>& all) {
    std::set<std::string> kept_cards;
    for (unsigned seed = 1; seed <= 12; ++seed) {
        fixture f(deck, all);
        f.b.rng.seed(seed);
        f.set_hand(1, {"Grizzly Bear", "Mountain", "Divination"});
        CHECK(f.cast("Hymn to Tourach", pool_of(0, 0, 2, 0, 0, 0), {opponent}));
        report(f.b.players[1].hand.size() == 1 && f.b.players[1].graveyard.size() == 2, "Hymn to Tourach",
               "two cards");
        report(!hand_choice_for(f.b, 0) && !hand_choice_for(f.b, 1), "Hymn to Tourach", "at random, not chosen");
        if (!f.b.players[1].hand.empty()) kept_cards.insert(f.b.players[1].hand.front().source.card_name);
    }
    report(kept_cards.size() > 1, "Hymn to Tourach", "the cards vary");
    fixture f(deck, all);
    f.set_hand(1, {"Grizzly Bear"});
    CHECK(f.cast("Hymn to Tourach", pool_of(0, 0, 2, 0, 0, 0), {opponent}));
    report(f.b.players[1].hand.empty(), "Hymn to Tourach", "a short hand");
}

void test_faithless_looting(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(0, {"Grizzly Bear", "Mountain", "Divination"});
    CHECK(f.cast("Faithless Looting", pool_of(0, 0, 0, 1, 0, 0)));
    const auto view = hand_choice_for(f.b, 0);
    report(view && view->owner == 0 && view->count == 2 && view->cards.size() == 5, "Faithless Looting",
           "draw two, then discard two of your choice");
    CHECK(!f.pick(0, {hand[0]}));
    CHECK(f.pick(0, {hand[0], hand[2]}));
    report(f.b.players[0].hand.size() == 3 && f.count_in(f.b.players[0].graveyard, "Grizzly Bear") == 1, "Faithless Looting",
           "discards the chosen two");
    CHECK(f.b.priority.stack.empty());

    // Flashback {2}{R}, then it is exiled.
    const auto& graveyard = f.b.players[0].graveyard;
    const auto found = std::find_if(graveyard.begin(), graveyard.end(),
                                    [](const auto& each) { return each.source.card_name == "Faithless Looting"; });
    CHECK(found != graveyard.end());
    if (found == graveyard.end()) return;
    const int looting = found->id;
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 1);
    report(!cast_from_graveyard(f.b, 0, looting), "Faithless Looting", "flashback costs {2}{R}");
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 2);
    report(cast_from_graveyard(f.b, 0, looting) && pass_pair(f.b), "Faithless Looting", "flashback");
    CHECK(f.pick_default(0));
    report(f.count_in(f.b.exile, "Faithless Looting") == 1 && f.count_in(f.b.players[0].graveyard, "Faithless Looting") == 0,
           "Faithless Looting", "exiled after flashback");
}

void test_wheel_of_fortune(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.set_hand(0, {"Grizzly Bear", "Mountain"});
    f.set_hand(1, {"Divination", "Forest", "Mountain", "Ruin Ledger"});
    CHECK(f.cast("Wheel of Fortune", pool_of(0, 0, 0, 1, 0, 2)));
    report(f.b.players[0].hand.size() == 7 && f.b.players[1].hand.size() == 7, "Wheel of Fortune", "each draws seven");
    report(f.count_in(f.b.players[0].graveyard, "Grizzly Bear") == 1 && f.count_in(f.b.players[0].graveyard, "Mountain") == 1 &&
               f.b.players[1].graveyard.size() == 4,
           "Wheel of Fortune", "each discards their hand");
    CHECK(f.b.priority.stack.empty());
}

void test_traumatic_critique(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(0, {"Grizzly Bear"});
    CHECK(f.cast("Traumatic Critique", pool_of(0, 1, 0, 1, 0, 3), {opponent}, cost_choice{3}));
    report(f.b.players[1].life == 17, "Traumatic Critique", "X damage to a player");
    const auto view = hand_choice_for(f.b, 0);
    report(view && view->count == 1 && view->cards.size() == 3, "Traumatic Critique", "draw two, discard one");
    CHECK(f.pick(0, {hand[0]}));
    report(f.b.players[0].hand.size() == 2 && f.count_in(f.b.players[0].graveyard, "Grizzly Bear") == 1,
           "Traumatic Critique", "discards the chosen card");

    fixture g(deck, all);   // any target, including a creature
    const int index = put_on_battlefield(g.b, 1, g.get("Venomhide Brute"));
    const int brute = g.b.players[1].battlefield[index].id;
    CHECK(g.cast("Traumatic Critique", pool_of(0, 1, 0, 1, 0, 4), {target{1, index}}, cost_choice{4}));
    CHECK(g.pick_default(0));
    report(!find_permanent(g.b, brute) && g.b.players[1].life == 20, "Traumatic Critique", "kills a 4/4 with X=4");
}

void test_relic_of_sauron(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int relic = f.b.players[0].battlefield[put_on_battlefield(f.b, 0, f.get("Relic of Sauron"))].id;
    const auto abilities = mana_abilities_of(f.b, *find_permanent(f.b, relic));
    report(abilities.size() == 1 && abilities.front().options.size() == 6, "Relic of Sauron", "six combinations");
    const mana_pool expected[] = {pool_of(0, 2, 0, 0, 0, 0), pool_of(0, 1, 1, 0, 0, 0), pool_of(0, 1, 0, 1, 0, 0),
                                  pool_of(0, 0, 2, 0, 0, 0), pool_of(0, 0, 1, 1, 0, 0), pool_of(0, 0, 0, 2, 0, 0)};
    std::set<int> produced;
    for (int option = 0; option < 6; ++option) {
        f.b.players[0].mana = {};
        find_permanent(f.b, relic)->tapped = false;
        CHECK(activate_mana_ability(f.b, 0, relic, 1, option));
        for (int i = 0; i < 6; ++i)
            if (same_pool(f.b.players[0].mana, expected[i])) produced.insert(i);
    }
    report(produced.size() == 6, "Relic of Sauron", "two mana in any combination of U, B and R");
    CHECK(!activate_mana_ability(f.b, 0, relic, 1, 0));   // it taps

    // {3}, {T}: Draw two cards, then discard a card.
    find_permanent(f.b, relic)->tapped = false;
    const auto hand = f.set_hand(0, {"Grizzly Bear"});
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    report(!activate_ability(f.b, 0, relic, 1), "Relic of Sauron", "costs {3}");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
    CHECK(activate_ability(f.b, 0, relic, 1));
    report(find_permanent(f.b, relic)->tapped, "Relic of Sauron", "taps");
    resolve_pending(f.b);
    const auto view = hand_choice_for(f.b, 0);
    report(view && view->count == 1 && view->cards.size() == 3, "Relic of Sauron", "draw two, discard one");
    CHECK(f.pick(0, {hand[0]}));
    report(f.b.players[0].hand.size() == 2 && f.b.priority.stack.empty(), "Relic of Sauron", "resolves");
}
}

void run_cube_stage2d_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube Stage 2 hand and discard cards\n";
    test_gitaxian_probe(deck, all);
    test_duress(deck, all);
    test_inquisition(deck, all);
    test_thoughtseize(deck, all);
    test_hymn(deck, all);
    test_faithless_looting(deck, all);
    test_wheel_of_fortune(deck, all);
    test_traumatic_critique(deck, all);
    test_relic_of_sauron(deck, all);
}
