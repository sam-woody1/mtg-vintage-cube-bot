// Behaviour tests for the Stage 5 part 2 cube cards: alternative costs, evoke, kicker and flashback.
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "mana_payment.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage5b_cards_with_tests = {
    "Force of Will", "Force of Negation", "Daze", "Snuff Out", "Burst Lightning",
    "Solitude", "Grief", "Endurance", "Echo of Eons"};

namespace {
target spell(int id) {
    target t;
    t.stack_id = id;
    return t;
}
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target player_target(int player) {
    target t;
    t.player_index = player;
    return t;
}
cost_choice alternative(std::vector<int> pitch = {}, std::vector<int> returns = {}) {
    cost_choice choice;
    choice.option = 1;
    choice.pitch_ids = std::move(pitch);
    choice.return_ids = std::move(returns);
    return choice;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int cast_with(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets,
                  const cost_choice& choice) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        if (!apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), choice}}))
            return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    int in_hand(int player, const std::string& name) {
        return b.players[player].hand[put_in_hand(b, player, get(name))].id;
    }
    int named(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    // Player 1 casts Lightning Bolt at player 0 on player 0's turn; returns its stack ID.
    int their_bolt() {
        engine_detail::grant_priority(b, 1);
        return start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(0)});
    }
    // Puts the pending enters trigger (the card's own, not the evoke sacrifice) on the stack with
    // these targets, then lets everything resolve.
    bool enters_trigger(std::vector<target> targets) {
        const int chooser = trigger_choice_player(b);
        if (chooser < 0) return false;
        for (std::size_t i = 0; i < b.priority.pending.size(); ++i)
            if (b.priority.pending[i].event == effect_event::enters) {
                if (!apply_game_action(b, {chooser, trigger_action{i, std::move(targets)}})) return false;
                resolve_pending(b);
                return true;
            }
        return false;
    }
};

void test_force_of_will(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Force of Will";
    fixture f(deck, all);
    const int bolt = f.their_bolt();
    CHECK(bolt > 0);
    engine_detail::grant_priority(f.b, 0);
    const int blue = f.in_hand(0, "Ponder");
    const int white = f.in_hand(0, "Swords to Plowshares");
    report(!f.cast_with(0, name, {}, {spell(bolt)}, alternative({white})), name, "the exiled card must be blue");
    report(!f.cast_with(0, name, {}, {spell(bolt)}, {}), name, "{3}{U}{U} without the alternative");
    const int life = f.b.players[0].life;
    report(f.cast_with(0, name, {}, {spell(bolt)}, alternative({blue})) > 0 && f.b.players[0].life == life - 1 &&
               f.named(f.b.exile, "Ponder") == 1,
           name, "pay 1 life and exile a blue card from your hand");
    resolve_pending(f.b);
    report(f.b.players[0].life == life - 1 && f.named(f.b.players[1].graveyard, "Lightning Bolt") == 1, name,
           "counter target spell");
    fixture g(deck, all);
    const int other = g.their_bolt();
    engine_detail::grant_priority(g.b, 0);
    report(g.cast_with(0, name, pool_of(0, 2, 0, 0, 0, 3), {spell(other)}, {}) > 0, name, "or its mana cost");
    fixture h(deck, all);   // any spell, creatures too
    h.next_upkeep_of(1);
    advance_to(h.b, turn_step::main1);
    const int bear = h.start(1, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    engine_detail::grant_priority(h.b, 0);
    report(h.cast_with(0, name, {}, {spell(bear)}, alternative({h.in_hand(0, "Ponder")})) > 0, name,
           "counters a creature spell");
}

void test_force_of_negation(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Force of Negation";
    {   // On your own turn: only the mana cost.
        fixture f(deck, all);
        const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)});
        const int blue = f.in_hand(0, "Ponder");
        report(!f.cast_with(0, name, {}, {spell(bolt)}, alternative({blue})), name, "not on your turn for free");
        report(f.cast_with(0, name, pool_of(0, 2, 0, 0, 0, 1), {spell(bolt)}, {}) > 0, name, "{1}{U}{U} any time");
    }
    {   // On an opponent's turn: exile a blue card; their noncreature spell is exiled.
        fixture f(deck, all);
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        const int bear = f.start(1, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
        engine_detail::grant_priority(f.b, 0);
        const int blue = f.in_hand(0, "Ponder");
        report(!f.cast_with(0, name, {}, {spell(bear)}, alternative({blue})), name, "noncreature spells only");
        resolve_pending(f.b);
        const int bolt = f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(0)});
        engine_detail::grant_priority(f.b, 0);
        const int life = f.b.players[0].life;
        report(f.cast_with(0, name, {}, {spell(bolt)}, alternative({blue})) > 0, name,
               "not your turn: exile a blue card instead");
        resolve_pending(f.b);
        report(f.b.players[0].life == life && f.named(f.b.exile, "Lightning Bolt") == 1 &&
                   f.named(f.b.players[1].graveyard, "Lightning Bolt") == 0,
               name, "the countered spell is exiled");
    }
}

void test_daze(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Daze";
    for (const bool they_pay : {false, true}) {
        fixture f(deck, all);
        const int sea = f.field(0, "Underground Sea");
        const int forest = f.field(0, "Forest");
        const int bolt = f.their_bolt();
        engine_detail::grant_priority(f.b, 0);
        report(!f.cast_with(0, name, {}, {spell(bolt)}, alternative({}, {forest})), name, "an Island, not a Forest");
        report(f.cast_with(0, name, {}, {spell(bolt)}, alternative({}, {sea})) > 0 &&
                   f.named(f.b.players[0].hand, "Underground Sea") == 1 && !find_permanent(f.b, sea),
               name, "return an Island you control instead of paying");
        CHECK(pass_pair(f.b));
        const auto request = mana_payment_for(f.b, 1);
        CHECK(request.has_value());
        if (!request) return;
        f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(apply_game_action(f.b, {1, payment_action{request->request_id, they_pay}}));
        resolve_pending(f.b);
        const bool countered = f.named(f.b.players[1].graveyard, "Lightning Bolt") == 1 && f.b.players[0].life == 20;
        report(they_pay ? !countered && f.b.players[0].life == 17 : countered, name,
               they_pay ? "paying {1} keeps the spell" : "counter target spell unless its controller pays {1}");
    }
}

void test_snuff_out(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Snuff Out";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int black = f.field(1, "Grief");
    report(!f.cast_with(0, name, {}, {at(bear)}, alternative()), name, "needs a Swamp you control");
    f.field(0, "Volcanic Island");
    report(!f.cast_with(0, name, {}, {at(bear)}, alternative()), name, "an Island is not a Swamp");
    f.field(0, "Badlands");
    report(!f.cast_with(0, name, {}, {at(black)}, alternative()), name, "nonblack creatures only");
    const int life = f.b.players[0].life;
    report(f.cast_with(0, name, {}, {at(bear)}, alternative()) > 0 && f.b.players[0].life == life - 4, name,
           "pay 4 life instead");
    resolve_pending(f.b);
    report(!find_permanent(f.b, bear), name, "destroy target nonblack creature");
    report(f.cast_with(0, name, pool_of(0, 0, 1, 0, 0, 3), {at(f.field(1, "Grizzly Bear"))}, {}) > 0, name,
           "or {3}{B}");
}

void test_burst_lightning(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Burst Lightning";
    fixture f(deck, all);
    CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}, {}) > 0);
    resolve_pending(f.b);
    report(f.b.players[1].life == 18, name, "2 damage to any target");
    cost_choice kicked;
    kicked.kicked = true;
    report(!f.cast_with(0, name, pool_of(0, 0, 0, 1, 0, 3), {player_target(1)}, kicked), name, "kicker {4}");
    CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 0, 4), {player_target(1)}, kicked) > 0);
    resolve_pending(f.b);
    report(f.b.players[1].life == 14, name, "kicked: 4 damage instead");
}

void test_solitude(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Solitude";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        f.next_upkeep_of(1);   // flash: on an opponent's turn (this empties both hands)
        engine_detail::grant_priority(f.b, 0);
        const int white = f.in_hand(0, "Swords to Plowshares");
        const int blue = f.in_hand(0, "Ponder");
        report(!f.cast_with(0, name, {}, {}, alternative({blue})), name, "evoke: the card must be white");
        report(f.cast_with(0, name, {}, {}, alternative({white})) > 0, name, "flash; evoke: exile a white card");
        CHECK(pass_pair(f.b));
        const int their_life = f.b.players[1].life;
        const int solitude = f.first(0, name);
        report(!f.enters_trigger({at(solitude)}), name, "another creature, not itself");
        CHECK(f.enters_trigger({at(bear)}));
        report(!find_permanent(f.b, bear) && f.named(f.b.exile, "Grizzly Bear") == 1 &&
                   f.b.players[1].life == their_life + 2,
               name, "exile it; its controller gains life equal to its power");
        report(f.count(0, name) == 0 && f.named(f.b.players[0].graveyard, name) == 1, name,
               "evoked: sacrificed as it enters");
    }
    {   // Hard cast it stays, with lifelink, and "up to one" allows no target.
        fixture f(deck, all);
        CHECK(f.cast_with(0, name, pool_of(2, 0, 0, 0, 0, 3), {}, {}) > 0);
        CHECK(pass_pair(f.b));
        report(f.enters_trigger({target{}}) && f.b.priority.stack.empty() && f.count(0, name) == 1, name,
               "up to one: no target is fine");
        const int solitude = f.first(0, name);
        report(solitude && current_has_keyword(f.b, *find_permanent(f.b, solitude), keyword::lifelink), name,
               "cast for its mana cost it stays, with lifelink");
    }
}

void test_grief(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Grief";
    fixture f(deck, all);
    set_hand(f.b, 1, {f.get("Grizzly Bear"), f.get("Lightning Bolt"), f.get("Forest")});
    const int black = f.in_hand(0, "Duress");
    CHECK(f.cast_with(0, name, {}, {}, alternative({black})) > 0);
    CHECK(pass_pair(f.b));
    CHECK(f.enters_trigger({player_target(1)}));
    const auto view = hand_choice_for(f.b, 0);
    report(view.has_value(), name, "target opponent reveals their hand; you choose");
    if (!view) return;
    const auto& cards = view->cards;
    report(std::count_if(cards.begin(), cards.end(), [](const auto& each) { return each.eligible; }) == 2, name,
           "a nonland card");
    const auto bolt = std::find_if(cards.begin(), cards.end(), [&](const auto& each) {
        return each.eligible && f.b.players[1].hand[static_cast<std::size_t>(&each - &cards[0])].source->card_name ==
                                    "Lightning Bolt";
    });
    CHECK(bolt != cards.end() && choose_hand_cards(f.b, 0, view->request_id, {bolt->object_id}));
    resolve_pending(f.b);
    report(f.named(f.b.players[1].graveyard, "Lightning Bolt") == 1 && f.b.players[1].hand.size() == 2, name,
           "that player discards that card");
    report(f.count(0, name) == 0 && f.named(f.b.exile, "Duress") == 1, name, "evoke: exile a black card; sacrificed");
    report(current_has_keyword(f.b, *find_permanent(f.b, f.field(0, name)), keyword::menace), name, "menace");
}

void test_endurance(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Endurance";
    fixture f(deck, all);
    f.b.players[1].graveyard.clear();
    for (const char* card_name : {"Grizzly Bear", "Forest", "Lightning Bolt"}) add_to_graveyard(f.b, 1, f.get(card_name));
    const auto library = f.b.players[1].library.size();
    const int green = f.in_hand(0, "Eternal Witness");
    CHECK(f.cast_with(0, name, {}, {}, alternative({green})) > 0);
    CHECK(pass_pair(f.b));
    CHECK(f.enters_trigger({player_target(1)}));
    report(f.b.players[1].graveyard.empty() && f.b.players[1].library.size() == library + 3, name,
           "target player's graveyard goes to the bottom of their library");
    report(f.count(0, name) == 0 && f.named(f.b.exile, "Eternal Witness") == 1, name,
           "evoke: exile a green card; sacrificed");
    const int kept = f.field(0, name);
    report(current_has_keyword(f.b, *find_permanent(f.b, kept), keyword::reach) &&
               current_has_keyword(f.b, *find_permanent(f.b, kept), keyword::flash),
           name, "flash and reach");
}

void test_echo_of_eons(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Echo of Eons";
    fixture f(deck, all);
    const int echo = add_to_graveyard(f.b, 0, f.get(name));
    add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 1);
    report(!apply_game_action(f.b, {0, graveyard_cast_action{echo, {}, std::nullopt}}), name, "flashback {2}{U}");
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    CHECK(apply_game_action(f.b, {0, graveyard_cast_action{echo, {}, std::nullopt}}));
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == 7 && f.b.players[1].hand.size() == 7 && f.b.players[1].graveyard.empty(),
           name, "each player shuffles hand and graveyard into their library and draws seven");
    report(f.named(f.b.exile, name) == 1 && f.named(f.b.players[0].graveyard, name) == 0, name,
           "flashback: exiled as it leaves the stack");
}
}

void run_cube_stage5b_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 5 part 2\n";
    test_force_of_will(deck, all);
    test_force_of_negation(deck, all);
    test_daze(deck, all);
    test_snuff_out(deck, all);
    test_burst_lightning(deck, all);
    test_solitude(deck, all);
    test_grief(deck, all);
    test_endurance(deck, all);
    test_echo_of_eons(deck, all);
}
