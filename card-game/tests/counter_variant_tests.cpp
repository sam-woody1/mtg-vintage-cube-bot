// Engine tests for counterspell variants ("unless its controller pays", where a countered spell
// goes) and return_to_hand. Uses original fixture cards 82–87.
#include "game_actions.h"
#include "stack.h"
#include "zones.h"
#include "test_support.h"

namespace {
struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);   // player 0's turn
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    // Player 0 casts `spell`; player 1 answers with `answer` aimed at it. Both resolve as far as
    // they go. Returns the countered spell's card name.
    bool cast_and_answer(const std::string& spell, const std::string& answer) {
        const int index = put_in_hand(b, 0, get(spell));
        b.players[0].mana = pool_of(1, 1, 1, 1, 1, 3);
        if (!play_card(b, 0, index, spell == "Grizzly Bear" ? std::vector<target>{} : std::vector<target>{target{1, -1}}))
            return false;
        const int spell_id = b.priority.stack.back().id;
        b.players[0].mana = {};
        if (!pass_priority(b, 0)) return false;
        const int counter = put_in_hand(b, 1, get(answer));
        b.players[1].mana = pool_of(0, 2, 0, 0, 0, 1);
        target aimed;
        aimed.stack_id = spell_id;
        if (!play_card(b, 1, counter, {aimed})) return false;
        b.players[1].mana = {};
        return pass_pair(b);   // the answer starts resolving
    }
    int lands(int player, int count) {
        for (int i = 0; i < count; ++i) put_on_battlefield(b, player, get("Forest"));
        return count;
    }
    bool in(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const card_instance& c) { return c.source->card_name == name; });
    }
};

// The spell's controller decides; they can tap lands while deciding, but nothing else.
void test_unless_pays(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool pay : {true, false}) {
        fixture f(deck, all);
        const int forest = f.lands(0, 2);
        (void)forest;
        CHECK(f.cast_and_answer("Grizzly Bear", "Toll Ward"));
        const auto request = mana_payment_for(f.b, 0);
        CHECK(request && request->source_name == "Toll Ward" && request->spell_name == "Grizzly Bear");
        CHECK(request && request->cost.generic_cost == 2);
        CHECK(!mana_payment_for(f.b, 1) && mana_payment_player(f.b) == 0 && priority_player(f.b) == -1);
        CHECK(current_decision(f.b).kind == decision_kind::mana_payment && current_decision(f.b).player == 0);
        if (!request) continue;
        // An empty pool can't pay; mana abilities fill it. Only the payer may use them.
        CHECK(!choose_mana_payment(f.b, 0, request->request_id, true));
        const int first = f.b.players[0].battlefield[0].id, second = f.b.players[0].battlefield[1].id;
        CHECK(!apply_game_action(f.b, {1, mana_action{first, 0}}));
        const int theirs = put_on_battlefield(f.b, 1, f.get("Forest"));
        CHECK(!tap_for_mana(f.b, 1, theirs) && f.b.players[1].mana.green == 0);   // not their payment
        CHECK(apply_game_action(f.b, {0, mana_action{first, 0}}));
        CHECK(apply_game_action(f.b, {0, tap_action{second}}));
        CHECK(f.b.players[0].mana.green == 2);
        CHECK(!apply_game_action(f.b, {0, pass_action{}}));
        const int bolt = put_in_hand(f.b, 0, f.get("Lightning Bolt"));
        f.b.players[0].mana.red = 1;
        CHECK(!play_card(f.b, 0, bolt, {target{1, -1}}));   // no spells while paying
        f.b.players[0].mana.red = 0;
        CHECK(!choose_mana_payment(f.b, 1, request->request_id, pay));
        CHECK(apply_game_action(f.b, {0, payment_action{request->request_id, pay}}));
        CHECK(f.b.players[0].mana.green == (pay ? 0 : 2));
        resolve_pending(f.b);
        bool bear = false;
        for (const auto& each : f.b.players[0].battlefield) bear |= each.source->card_name == "Grizzly Bear";
        CHECK(bear == pay);
        CHECK(f.in(f.b.players[0].graveyard, "Grizzly Bear") == !pay);
    }
}

// Mana abilities used to pay don't run state-based actions mid-resolution (rule 704.3): a player
// a Talisman takes to 0 life loses only once the counterspell has finished.
void test_paying_mid_resolution(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.lands(0, 1);
    const int talisman = f.b.players[0].battlefield[put_on_battlefield(f.b, 0, f.get("Talisman of Creativity"))].id;
    f.b.players[0].life = 1;
    CHECK(f.cast_and_answer("Lightning Bolt", "Toll Ward"));
    const auto request = mana_payment_for(f.b, 0);
    CHECK(request.has_value());
    CHECK(activate_mana_ability(f.b, 0, talisman, 1, 0) && f.b.players[0].life == 0);
    CHECK(f.b.step != turn_step::game_over && mana_payment_player(f.b) == 0);
    CHECK(apply_game_action(f.b, {0, tap_action{f.b.players[0].battlefield[0].id}}));
    if (request) CHECK(choose_mana_payment(f.b, 0, request->request_id, true));
    CHECK(f.b.step == turn_step::game_over);
}

// Nothing to ask when the spell can't be countered or has gone.
void test_unless_pays_not_asked(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get("Grizzly Bear"));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 1);
    CHECK(play_card(f.b, 0, index) && pass_priority(f.b, 0));
    f.b.priority.stack.back().uncounterable = true;
    target aimed;
    aimed.stack_id = f.b.priority.stack.back().id;
    const int ward = put_in_hand(f.b, 1, f.get("Toll Ward"));
    f.b.players[1].mana = pool_of(0, 1, 0, 0, 0, 1);
    CHECK(play_card(f.b, 1, ward, {aimed}) && pass_pair(f.b));
    CHECK(mana_payment_player(f.b) == -1 && f.b.priority.stack.size() == 1);
}

void test_countered_destinations(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        CHECK(f.cast_and_answer("Lightning Bolt", "Recall Rebuke"));
        CHECK(f.b.players[0].library.back().source->card_name == "Lightning Bolt" && f.b.players[1].life == 20);
        CHECK(!f.in(f.b.players[0].graveyard, "Lightning Bolt"));
    }
    {
        fixture f(deck, all);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_and_answer("Lightning Bolt", "Tidal Refusal"));
        CHECK(f.b.players[0].hand.size() == hand + 1 && f.in(f.b.players[0].hand, "Lightning Bolt"));
        CHECK(f.in(f.b.players[1].graveyard, "Tidal Refusal"));
    }
    {   // unless pays, then exile; a creature spell isn't a legal target
        fixture f(deck, all);
        CHECK(f.cast_and_answer("Lightning Bolt", "Banishing Toll"));
        const auto request = mana_payment_for(f.b, 0);
        CHECK(request && request->cost.generic_cost == 1);
        if (request) CHECK(choose_mana_payment(f.b, 0, request->request_id, false));
        CHECK(f.in(f.b.exile, "Lightning Bolt") && !f.in(f.b.players[0].graveyard, "Lightning Bolt"));
        fixture g(deck, all);
        CHECK(!g.cast_and_answer("Grizzly Bear", "Banishing Toll"));
    }
    {   // Flashback's exile wins over "put it on top of its owner's library".
        fixture f(deck, all);
        const int echo = put_in_hand(f.b, 0, f.get("Emberline Echo"));
        CHECK(engine_detail::move_card(f.b, f.b.players[0].hand[echo].id, {zone::graveyard}));
        f.b.players[0].mana = pool_of(0, 0, 0, 2, 0, 0);
        CHECK(cast_from_graveyard(f.b, 0, f.b.players[0].graveyard.back().id, {target{1, -1}}));
        CHECK(pass_priority(f.b, 0));
        target aimed;
        aimed.stack_id = f.b.priority.stack.back().id;
        const int rebuke = put_in_hand(f.b, 1, f.get("Recall Rebuke"));
        f.b.players[1].mana = pool_of(0, 2, 0, 0, 0, 0);
        CHECK(play_card(f.b, 1, rebuke, {aimed}) && pass_pair(f.b));
        CHECK(f.in(f.b.exile, "Emberline Echo") && f.b.players[0].library.back().source->card_name != "Emberline Echo");
    }
    {   // An uncounterable spell stays on the stack and resolves.
        fixture f(deck, all);
        const int index = put_in_hand(f.b, 0, f.get("Lightning Bolt"));
        f.b.players[0].mana.red = 1;
        CHECK(play_card(f.b, 0, index, {target{1, -1}}) && pass_priority(f.b, 0));
        f.b.priority.stack.back().uncounterable = true;
        target aimed;
        aimed.stack_id = f.b.priority.stack.back().id;
        const int rebuke = put_in_hand(f.b, 1, f.get("Recall Rebuke"));
        f.b.players[1].mana = pool_of(0, 2, 0, 0, 0, 0);
        CHECK(play_card(f.b, 1, rebuke, {aimed}) && pass_pair(f.b));
        CHECK(f.b.priority.stack.size() == 1);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 17);
    }
}

void test_return_to_hand(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // A spell goes back to its owner's hand, even one that can't be countered.
        fixture f(deck, all);
        const int index = put_in_hand(f.b, 0, f.get("Lightning Bolt"));
        f.b.players[0].mana.red = 1;
        CHECK(play_card(f.b, 0, index, {target{1, -1}}) && pass_priority(f.b, 0));
        f.b.priority.stack.back().uncounterable = true;
        target aimed;
        aimed.stack_id = f.b.priority.stack.back().id;
        const int gust = put_in_hand(f.b, 1, f.get("Wayward Gust"));
        f.b.players[1].mana.blue = 1;
        CHECK(play_card(f.b, 1, gust, {aimed}) && pass_pair(f.b));
        CHECK(f.b.priority.stack.empty() && f.in(f.b.players[0].hand, "Lightning Bolt") && f.b.players[1].life == 20);
    }
    {   // A creature goes to its owner's hand untapped, as a new object, even from another
        // player's control.
        fixture f(deck, all);
        const int index = put_on_battlefield(f.b, 1, f.get("Grizzly Bear"));
        auto& bear = f.b.players[1].battlefield[index];
        bear.tapped = true;
        const int old_id = bear.id;
        CHECK(engine_detail::change_control(f.b, old_id, 0));
        const auto owner_hand = f.b.players[1].hand.size(), controller_hand = f.b.players[0].hand.size();
        const int drift = put_in_hand(f.b, 0, f.get("Driftback"));
        f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 1);
        CHECK(play_card(f.b, 0, drift, {target{0, static_cast<int>(f.b.players[0].battlefield.size()) - 1}}));
        resolve_pending(f.b);
        CHECK(f.b.players[1].hand.size() == owner_hand + 1 && f.b.players[0].hand.size() == controller_hand);
        CHECK(f.b.players[1].hand.back().source->card_name == "Grizzly Bear" && f.b.players[1].hand.back().id != old_id);
        CHECK(f.b.players[0].battlefield.empty() && f.b.players[1].battlefield.empty());
    }
}

void test_loader_rejects_bad_counters() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET unless_pays = '{2}' WHERE card_id = 87", "unless_pays on return_to_hand"},
        {"UPDATE card_effects SET spell_destination = 'hand' WHERE card_id = 86", "a destination on return_to_hand"},
        {"UPDATE card_effects SET unless_pays = '{X}' WHERE card_id = 82", "an X payment"},
        {"UPDATE card_effects SET unless_pays = '{R/G}' WHERE card_id = 82", "a hybrid payment"},
        {"UPDATE card_effects SET unless_pays = '{0}' WHERE card_id = 82", "paying nothing"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 82", "an optional counter with a payment"},
        {"UPDATE card_effects SET action = 'draw' WHERE card_id = 86", "a spell target on draw"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 87", "return_to_hand on a player"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 87", "return_to_hand with an amount"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 83", "counter on a creature"},
    };
    expect_rejected_rows(cases, "bad counter");
}
}

void run_counter_variant_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Counterspell variants and return to hand\n";
    test_unless_pays(deck, all);
    test_unless_pays_not_asked(deck, all);
    test_paying_mid_resolution(deck, all);
    test_countered_destinations(deck, all);
    test_return_to_hand(deck, all);
    test_loader_rejects_bad_counters();
}
