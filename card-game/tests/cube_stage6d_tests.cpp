// Behaviour tests for the Stage 6 part 4 cube cards: transform.
#include "combat.h"
#include "continuous_effects.h"
#include "draws.h"
#include "effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage6d_cards_with_tests = {
    "Concealing Curtains // Revealing Eye", "Ulvenwald Oddity // Ulvenwald Behemoth",
    "King T'Challa // Black Panther, Hope Enduring", "Monica Rambeau // Photon, Living Light"};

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
    bool activate(int player_index, int source, int index, const mana_pool& pool) {
        b.players[player_index].mana = pool;
        engine_detail::grant_priority(b, player_index);
        return apply_game_action(b, {player_index, activate_action{source, index, {}, {}}});
    }
    // Each is safe on a permanent that isn't there (a broken engine must fail a check, not crash).
    std::string name(int id) const {
        const auto* object = find_permanent(b, id);
        return object ? object->source->card_name : "";
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const {
        return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100;
    }
    bool has(int id, keyword ability) const {
        return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), ability);
    }
    int mana_value(int id) const {
        return find_permanent(b, id) ? permanent_filter_subject(b, *find_permanent(b, id)).mana_value : -100;
    }
    // Casts it from hand as its back face and resolves it; returns the permanent's ID.
    int cast_back(const std::string& card_name, const mana_pool& pool) {
        const int index = put_in_hand(b, 0, get(card_name));
        b.players[0].mana = pool;
        cost_choice choice;
        choice.back_face = true;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {}, choice}})) return 0;
        resolve_pending(b);
        return b.players[0].battlefield.empty() ? 0 : b.players[0].battlefield.back().id;
    }
};

void test_concealing_curtains(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Concealing Curtains";
    for (const int pick : {1, 0, -1}) {   // choose the creature card, choose nothing, no nonland card
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 0, 1, 0, 0, 0)), name, "cast for {B}");
        const int curtains = f.first(0, name);
        report(f.power(curtains) == 0 && f.toughness(curtains) == 4 && f.has(curtains, keyword::defender), name,
               "a 0/4 defender");
        f.b.players[1].hand.clear();
        if (pick >= 0) put_in_hand(f.b, 1, f.get("Grizzly Bear"));
        put_in_hand(f.b, 1, f.get("Mountain"));
        const auto hand = f.b.players[1].hand.size();
        const auto library = f.b.players[1].library.size();
        // {2}{B}: transform, only as a sorcery.
        report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "a spell on the stack");
        report(!f.activate(0, curtains, 1, pool_of(0, 0, 1, 0, 0, 2)), name, "transform is sorcery speed");
        resolve_pending(f.b);
        report(!f.activate(0, curtains, 1, pool_of(0, 0, 0, 0, 0, 3)), name, "transform costs {2}{B}");
        report(f.activate(0, curtains, 1, pool_of(0, 0, 1, 0, 0, 2)), name, "transform");
        resolve_pending(f.b);   // the transform resolves; the trigger goes on the stack
        const auto trigger = trigger_choice_player(f.b);
        if (trigger >= 0) report(choose_trigger(f.b, 0, 0, {player(1)}), name, "target opponent");
        resolve_pending(f.b);
        report(f.name(curtains) == "Revealing Eye" && f.power(curtains) == 3 && f.toughness(curtains) == 4 &&
               f.has(curtains, keyword::menace) && !f.has(curtains, keyword::defender), name, "a 3/4 menace");
        report(f.mana_value(curtains) == 1, name, "Revealing Eye has mana value 1");
        const auto choice = hand_choice_for(f.b, 0);
        if (pick < 0) {
            report(!choice && f.b.players[1].hand.size() == hand && f.b.players[1].library.size() == library, name,
                   "no nonland card: nothing chosen, no draw");
            continue;
        }
        report(choice && choice->min == 0 && choice->count == 1, name, "you may choose one card");
        if (!choice) continue;
        const auto eligible = std::count_if(choice->cards.begin(), choice->cards.end(),
                                            [](const auto& each) { return each.eligible; });
        report(eligible == 1, name, "only the nonland card");
        std::vector<int> ids;
        if (pick == 1)
            for (const auto& each : choice->cards)
                if (each.eligible) ids.push_back(each.object_id);
        report(choose_hand_cards(f.b, 0, choice->request_id, ids), name, "choose");
        resolve_pending(f.b);
        const bool discarded = std::any_of(f.b.players[1].graveyard.begin(), f.b.players[1].graveyard.end(),
                                           [](const auto& each) { return each.source->card_name == "Grizzly Bear"; });
        if (pick == 1)
            report(discarded && f.b.players[1].hand.size() == hand && f.b.players[1].library.size() == library - 1,
                   name, "chosen: discards it, then draws a card");
        else
            report(!discarded && f.b.players[1].hand.size() == hand && f.b.players[1].library.size() == library, name,
                   "nothing chosen: no discard, no draw");
    }
}

void test_ulvenwald_oddity(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ulvenwald Oddity";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 2, 2)), name, "cast for {2}{G}{G}");
    const int oddity = f.first(0, name);
    report(f.power(oddity) == 4 && f.has(oddity, keyword::trample) && f.has(oddity, keyword::haste), name,
           "a 4/4 with trample and haste");
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    // {5}{G}{G}: transform at any time, even in the opponent's turn.
    f.next_upkeep_of(1);
    report(!f.activate(0, oddity, 1, pool_of(0, 0, 0, 0, 1, 6)), name, "transform costs {5}{G}{G}");
    report(f.activate(0, oddity, 1, pool_of(0, 0, 0, 0, 2, 5)), name, "transform in the opponent's turn");
    resolve_pending(f.b);
    report(f.name(oddity) == "Ulvenwald Behemoth" && f.power(oddity) == 8 && f.toughness(oddity) == 8, name,
           "an 8/8 (not boosting itself)");
    report(f.power(bear) == 3 && f.toughness(bear) == 3 && f.has(bear, keyword::trample) && f.has(bear, keyword::haste),
           name, "other creatures you control get +1/+1, trample and haste");
    report(f.power(theirs) == 2 && !f.has(theirs, keyword::trample) && !f.has(theirs, keyword::haste), name,
           "not the opponent's creatures");
    report(f.mana_value(oddity) == 4, name, "Ulvenwald Behemoth has mana value 4");
}

void test_king_tchalla(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "King T'Challa";
    {
        fixture f(deck, all);
        f.next_upkeep_of(1);
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(1, 1, 0, 0, 0, 1)) > 0, name, "flash: cast in the opponent's upkeep");
        resolve_pending(f.b);
        const int king = f.first(0, name);
        report(king > 0 && f.power(king) == 3 && f.toughness(king) == 2, name, "a 3/2");
        // A player's second card each turn: you draw. Their first doesn't.
        const auto hand = f.b.players[0].hand.size();
        advance_to(f.b, turn_step::draw);   // the opponent's draw step: their first card
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == hand, name, "the first card: no draw");
        engine_detail::draw_cards(f.b, 1, 1);
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == hand + 1, name, "the second card: you draw");
        engine_detail::draw_cards(f.b, 1, 1);
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == hand + 1, name, "the third card: no draw");
        // {4}{W}{U}: transform, as a sorcery.
        report(!f.activate(0, king, 2, pool_of(1, 1, 0, 0, 0, 4)), name, "not in the opponent's turn");
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        report(!f.activate(0, king, 2, pool_of(0, 1, 0, 0, 0, 5)), name, "transform costs {4}{W}{U}");
        report(f.activate(0, king, 2, pool_of(1, 1, 0, 0, 0, 4)), name, "transform");
        resolve_pending(f.b);
        report(f.name(king) == "Black Panther, Hope Enduring" && f.power(king) == 3 && f.toughness(king) == 3 &&
               f.has(king, keyword::double_strike), name, "Black Panther: a 3/3 double striker");
        // Prevent all damage that would be dealt to it.
        report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(king)}) && find_permanent(f.b, king) &&
               find_permanent(f.b, king)->damage_marked == 0, name, "damage to Black Panther is prevented");
        // Combat damage to a player: draw a card (once per damage step: double strike draws twice).
        const auto before = f.b.players[0].hand.size();
        const int life = f.b.players[1].life;
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {0, attack_action{{king}}}), name, "attacks");
        advance_to(f.b, turn_step::end);
        report(f.b.players[1].life == life - 6 && f.b.players[0].hand.size() == before + 2, name,
               "double strike: 6 damage and two cards");
    }
    {   // Its back face cast from hand, with flash, for {4}{W}{U}.
        fixture f(deck, all);
        f.next_upkeep_of(1);
        engine_detail::grant_priority(f.b, 0);
        const int panther = f.cast_back(name, pool_of(1, 1, 0, 0, 0, 4));
        report(panther > 0 && f.name(panther) == "Black Panther, Hope Enduring" && f.mana_value(panther) == 6, name,
               "Black Panther cast from hand with flash");
    }
}

void test_monica_rambeau(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Monica Rambeau";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(1, 0, 0, 0, 0, 2)), name, "cast for {2}{W}");
        const int monica = f.first(0, name);
        report(f.power(monica) == 3 && f.has(monica, keyword::flying), name, "a 3/3 flier");
        report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) && f.power(monica) == 4, name,
               "prowess");
        report(!f.activate(0, monica, 1, pool_of(1, 1, 0, 1, 0, 2)), name, "transform costs {2}{R}{W}{W}");
        report(f.activate(0, monica, 1, pool_of(2, 0, 0, 1, 0, 2)), name, "transform");
        resolve_pending(f.b);
        report(f.name(monica) == "Photon, Living Light" && f.has(monica, keyword::hexproof) &&
               f.has(monica, keyword::flying), name, "Photon: flying and hexproof");
        report(f.power(monica) == 5, name, "Photon is 4/4 (still +1/+1 from prowess this turn)");
        const int bear = f.field(0, "Grizzly Bear");
        const int theirs = f.field(1, "Grizzly Bear");
        // A noncreature spell: a +1/+1 counter on each other creature you control.
        report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}), name, "a noncreature spell");
        report(f.counters(bear, "+1/+1") == 1 && f.counters(monica, "+1/+1") == 0 && f.counters(theirs, "+1/+1") == 0,
               name, "a counter on each other creature you control");
        report(f.power(monica) == 6, name, "prowess still works on Photon");
        report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)) && f.counters(bear, "+1/+1") == 1, name,
               "a creature spell: no counters");
    }
    {   // Its back face cast from hand for {2}{R}{W}{W}.
        fixture f(deck, all);
        const int photon = f.cast_back(name, pool_of(2, 0, 0, 1, 0, 2));
        report(photon > 0 && f.name(photon) == "Photon, Living Light" && f.power(photon) == 4 &&
               f.mana_value(photon) == 5, name, "Photon cast from hand");
    }
}
}

void run_cube_stage6d_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 6 part 4\n";
    test_concealing_curtains(deck, all);
    test_ulvenwald_oddity(deck, all);
    test_king_tchalla(deck, all);
    test_monica_rambeau(deck, all);
}
