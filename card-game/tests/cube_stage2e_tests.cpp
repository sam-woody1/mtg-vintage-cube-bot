// Behaviour tests for the Stage 2 counterspell variant and bounce cube cards: Spell Pierce, Mana
// Leak, Miscalculation, No More Lies, Memory Lapse, Remand, Reprieve, Aether Spellbomb and Karakas.
#include "game_actions.h"
#include "stack.h"
#include "test_support.h"

const std::vector<std::string> cube_stage2e_cards_with_tests = {
    "Spell Pierce", "Mana Leak", "Miscalculation", "No More Lies", "Memory Lapse", "Remand", "Reprieve",
    "Aether Spellbomb", "Karakas",
};

namespace {
struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int count_in(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    // Player 0 casts `spell` (Lightning Bolt at player 1, or a creature); player 1 answers with
    // `answer` from `pool`, aimed at it. Returns whether the answer was cast and started resolving.
    bool cast_and_answer(const std::string& spell, const std::string& answer, const mana_pool& pool) {
        const int index = put_in_hand(b, 0, get(spell));
        b.players[0].mana = pool_of(1, 1, 1, 1, 1, 3);
        const bool bolt = spell == "Lightning Bolt";
        if (!play_card(b, 0, index, bolt ? std::vector<target>{target{1, -1}} : std::vector<target>{})) return false;
        b.players[0].mana = {};
        target aimed;
        aimed.stack_id = b.priority.stack.back().id;
        if (!pass_priority(b, 0)) return false;
        const int counter = put_in_hand(b, 1, get(answer));
        b.players[1].mana = pool;
        if (!play_card(b, 1, counter, {aimed})) return false;
        b.players[1].mana = {};
        return pass_pair(b);
    }
    // Answers the payment request; `pool` is what player 0 has when deciding.
    bool pay(const mana_pool& pool, bool pay) {
        const auto request = mana_payment_for(b, 0);
        if (!request) return false;
        b.players[0].mana = pool;
        return apply_game_action(b, {0, payment_action{request->request_id, pay}});
    }
};

// "Unless its controller pays N": paying N keeps the spell, N-1 can't pay, declining counters it.
void test_tax_counter(const std::vector<card>& deck, const std::vector<card>& all, const std::string& name,
                      const mana_pool& pool, int tax, bool exiles) {
    {
        fixture f(deck, all);
        report(f.cast_and_answer("Lightning Bolt", name, pool), name, "targets a spell");
        const auto request = mana_payment_for(f.b, 0);
        report(request && request->cost.mana_value() == tax && current_decision(f.b).kind == decision_kind::mana_payment,
               name, "asks the spell's controller to pay");
        report(!f.pay(pool_of(0, 0, 0, 0, 0, tax - 1), true), name, "one short can't pay");
        report(f.pay(pool_of(0, 0, 0, 0, 0, tax), true) && f.b.players[0].mana.total() == 0, name, "pays the tax");
        resolve_pending(f.b);
        report(f.b.players[1].life == 17 && f.count_in(f.b.players[1].graveyard, name) == 1, name,
               "a paid spell resolves");
    }
    {
        fixture f(deck, all);
        f.cast_and_answer("Lightning Bolt", name, pool);
        report(f.pay(pool_of(0, 0, 0, 0, 0, tax), false), name, "may decline");
        resolve_pending(f.b);
        const bool in_graveyard = f.count_in(f.b.players[0].graveyard, "Lightning Bolt") == 1;
        const bool in_exile = f.count_in(f.b.exile, "Lightning Bolt") == 1;
        report(f.b.players[1].life == 20 && in_graveyard == !exiles && in_exile == exiles, name,
               exiles ? "counters and exiles" : "counters to the graveyard");
    }
}

void test_spell_pierce(const std::vector<card>& deck, const std::vector<card>& all) {
    test_tax_counter(deck, all, "Spell Pierce", pool_of(0, 1, 0, 0, 0, 0), 2, false);
    fixture f(deck, all);
    report(!f.cast_and_answer("Grizzly Bear", "Spell Pierce", pool_of(0, 1, 0, 0, 0, 0)), "Spell Pierce",
           "noncreature spells only");
}

void test_mana_leak(const std::vector<card>& deck, const std::vector<card>& all) {
    test_tax_counter(deck, all, "Mana Leak", pool_of(0, 1, 0, 0, 0, 1), 3, false);
    fixture f(deck, all);
    report(f.cast_and_answer("Grizzly Bear", "Mana Leak", pool_of(0, 1, 0, 0, 0, 1)), "Mana Leak", "any spell");
}

void test_miscalculation(const std::vector<card>& deck, const std::vector<card>& all) {
    test_tax_counter(deck, all, "Miscalculation", pool_of(0, 1, 0, 0, 0, 1), 2, false);
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get("Miscalculation"));
    const int id = f.b.players[0].hand[index].id;
    const auto hand = f.b.players[0].hand.size();
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(!activate_ability(f.b, 0, id, 1), "Miscalculation", "cycling costs {2}");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    report(activate_ability(f.b, 0, id, 1) && f.count_in(f.b.players[0].graveyard, "Miscalculation") == 1,
           "Miscalculation", "cycling discards it");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand, "Miscalculation", "cycling draws a card");
}

void test_no_more_lies(const std::vector<card>& deck, const std::vector<card>& all) {
    test_tax_counter(deck, all, "No More Lies", pool_of(1, 1, 0, 0, 0, 0), 3, true);
}

void test_memory_lapse(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    report(f.cast_and_answer("Lightning Bolt", "Memory Lapse", pool_of(0, 1, 0, 0, 0, 1)), "Memory Lapse", "casts");
    report(f.b.players[0].library.back().source->card_name == "Lightning Bolt" &&
           f.count_in(f.b.players[0].graveyard, "Lightning Bolt") == 0 && f.b.players[1].life == 20,
           "Memory Lapse", "puts the spell on top of its owner's library");
}

void test_remand(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand0 = f.b.players[0].hand.size(), hand1 = f.b.players[1].hand.size();
    report(f.cast_and_answer("Lightning Bolt", "Remand", pool_of(0, 1, 0, 0, 0, 1)), "Remand", "casts");
    report(f.b.players[0].hand.size() == hand0 + 1 && f.count_in(f.b.players[0].hand, "Lightning Bolt") >= 1 &&
           f.b.players[1].life == 20, "Remand", "returns the spell to its owner's hand");
    report(f.b.players[1].hand.size() == hand1 + 1 && f.count_in(f.b.players[1].graveyard, "Remand") == 1,
           "Remand", "draws a card");
    // An uncounterable spell isn't countered, so it isn't returned; Remand still draws.
    fixture g(deck, all);
    const int index = put_in_hand(g.b, 0, g.get("Lightning Bolt"));
    g.b.players[0].mana.red = 1;
    play_card(g.b, 0, index, {target{1, -1}});
    g.b.priority.stack.back().uncounterable = true;
    target aimed;
    aimed.stack_id = g.b.priority.stack.back().id;
    pass_priority(g.b, 0);
    const auto hand = g.b.players[1].hand.size();
    const int remand = put_in_hand(g.b, 1, g.get("Remand"));
    g.b.players[1].mana = pool_of(0, 1, 0, 0, 0, 1);
    report(play_card(g.b, 1, remand, {aimed}) && pass_pair(g.b) && g.b.priority.stack.size() == 1 &&
           g.b.players[1].hand.size() == hand + 1, "Remand", "an uncounterable spell stays");
}

void test_reprieve(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand0 = f.b.players[0].hand.size(), hand1 = f.b.players[1].hand.size();
    report(f.cast_and_answer("Grizzly Bear", "Reprieve", pool_of(1, 0, 0, 0, 0, 1)), "Reprieve", "casts");
    report(f.b.players[0].hand.size() == hand0 + 1 && f.b.players[0].battlefield.empty() && f.b.priority.stack.empty(),
           "Reprieve", "returns the spell to its owner's hand");
    report(f.b.players[1].hand.size() == hand1 + 1, "Reprieve", "draws a card");
}

void test_aether_spellbomb(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bomb = f.b.players[0].battlefield[put_on_battlefield(f.b, 0, f.get("Aether Spellbomb"))].id;
    const int bear = put_on_battlefield(f.b, 1, f.get("Grizzly Bear"));
    const auto hand = f.b.players[1].hand.size();
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(!activate_ability(f.b, 0, bomb, 1, {target{1, bear}}), "Aether Spellbomb", "bounce costs {U}");
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
    report(activate_ability(f.b, 0, bomb, 1, {target{1, bear}}) &&
           f.count_in(f.b.players[0].graveyard, "Aether Spellbomb") == 1, "Aether Spellbomb", "sacrifices itself");
    resolve_pending(f.b);
    report(f.b.players[1].battlefield.empty() && f.b.players[1].hand.size() == hand + 1, "Aether Spellbomb",
           "returns the creature to its owner's hand");
    fixture g(deck, all);
    const int other = g.b.players[0].battlefield[put_on_battlefield(g.b, 0, g.get("Aether Spellbomb"))].id;
    const auto drawn = g.b.players[0].hand.size();
    g.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(activate_ability(g.b, 0, other, 2), "Aether Spellbomb", "draw costs {1}");
    resolve_pending(g.b);
    report(g.b.players[0].hand.size() == drawn + 1 && g.b.players[0].battlefield.empty(), "Aether Spellbomb",
           "draws a card");
}

void test_karakas(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int karakas_index = put_on_battlefield(f.b, 0, f.get("Karakas"));
    const int karakas = f.b.players[0].battlefield[karakas_index].id;
    report(tap_for_mana(f.b, 0, karakas_index) && f.b.players[0].mana.white == 1, "Karakas", "taps for {W}");
    f.b.players[0].battlefield[karakas_index].tapped = false;
    card legend = f.get("Grizzly Bear");
    legend.supertypes.push_back(card_supertype::legendary);
    const int plain = put_on_battlefield(f.b, 1, f.get("Grizzly Bear"));
    report(!activate_ability(f.b, 0, karakas, 1, {target{1, plain}}), "Karakas", "only legendary creatures");
    const int bounced = put_on_battlefield(f.b, 1, legend);
    const auto hand = f.b.players[1].hand.size();
    report(activate_ability(f.b, 0, karakas, 1, {target{1, bounced}}) &&
           f.b.players[0].battlefield[karakas_index].tapped, "Karakas", "taps to bounce");
    resolve_pending(f.b);
    report(f.b.players[1].battlefield.size() == 1 && f.b.players[1].hand.size() == hand + 1, "Karakas",
           "returns the legendary creature to its owner's hand");
}
}

void run_cube_stage2e_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 2 counterspell variants and bounce\n";
    test_spell_pierce(deck, all);
    test_mana_leak(deck, all);
    test_miscalculation(deck, all);
    test_no_more_lies(deck, all);
    test_memory_lapse(deck, all);
    test_remand(deck, all);
    test_reprieve(deck, all);
    test_aether_spellbomb(deck, all);
    test_karakas(deck, all);
}
