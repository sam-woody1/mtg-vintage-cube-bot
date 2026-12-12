// Engine tests for follow-ups and delayed triggers: "That creature gains haste [until end of
// turn]", "at the beginning of the next end step, sacrifice / exile / return it", and "another
// target". Uses original fixture cards 98–101.
#include "continuous_effects.h"
#include "game_actions.h"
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
    int field(int player, const std::string& name) {
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    permanent* named(int player, const std::string& name) {
        for (auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return &each;
        return nullptr;
    }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const card_instance& each) { return each.source->card_name == name; });
    }
    bool cast(const std::string& name, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool_of(3, 3, 3, 3, 3, 3);
        const int id = b.players[0].hand[index].id;
        if (!apply_game_action(b, {0, play_action{id, targets, {}}})) return false;
        b.players[0].mana = {};
        return pass_pair(b);
    }
    // Activates Ambush Gate and puts `pick` (an object in hand, or nothing) onto the battlefield.
    bool sneak(int gate, std::optional<int> pick) {
        b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
        if (!activate_ability(b, 0, gate, 1, {}, {}) || !pass_pair(b)) return false;
        const auto view = hand_choice_for(b, 0);
        if (!view) return !pick;
        return choose_hand_cards(b, 0, view->request_id, pick ? std::vector<int>{*pick} : std::vector<int>{});
    }
};

void test_haste_and_sacrifice(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int gate = f.field(0, "Ambush Gate");
    const auto hand = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Lightning Bolt")});
    CHECK(f.sneak(gate, hand[0]));
    resolve_pending(f.b);
    permanent* bear = f.named(0, "Grizzly Bear");
    CHECK(bear && bear->summoning_sick && current_has_keyword(f.b, *bear, keyword::haste));
    CHECK(bear && can_tap_as_cost(f.b, *bear));
    CHECK(f.b.delayed_triggers.size() == 1 && f.b.continuous_effects.size() == 1 &&
          !f.b.continuous_effects[0].expires_at_cleanup);   // "gains haste" has no duration
    advance_to(f.b, turn_step::end);
    CHECK(f.b.delayed_triggers.empty() && f.named(0, "Grizzly Bear"));   // triggered, not resolved yet
    resolve_pending(f.b);
    CHECK(!f.named(0, "Grizzly Bear") && f.in_zone(f.b.players[0].graveyard, "Grizzly Bear"));
    CHECK(f.named(0, "Ambush Gate"));

    // Putting nothing sets nothing up.
    fixture g(deck, all);
    const int other = g.field(0, "Ambush Gate");
    set_hand(g.b, 0, {g.get("Grizzly Bear")});
    CHECK(g.sneak(other, std::nullopt));
    resolve_pending(g.b);
    CHECK(g.b.delayed_triggers.empty() && g.b.players[0].battlefield.size() == 1 && g.b.players[0].hand.size() == 1);
}

void test_follows_only_that_object(const std::vector<card>& deck, const std::vector<card>& all) {
    // It left and came back: a new object, so the delayed trigger does nothing to it.
    fixture f(deck, all);
    const int gate = f.field(0, "Ambush Gate");
    const auto hand = set_hand(f.b, 0, {f.get("Grizzly Bear")});
    CHECK(f.sneak(gate, hand[0]));
    resolve_pending(f.b);
    engine_detail::move_card(f.b, f.named(0, "Grizzly Bear")->id, {zone::hand});
    put_on_battlefield(f.b, 0, f.get("Grizzly Bear"));
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    CHECK(f.named(0, "Grizzly Bear") && f.b.players[0].graveyard.empty());

    // Set up during an end step, it waits for the next one (the opponent's).
    fixture g(deck, all);
    const int other = g.field(0, "Ambush Gate");
    advance_to(g.b, turn_step::end);
    const auto cards = set_hand(g.b, 0, {g.get("Grizzly Bear")});
    CHECK(g.sneak(other, cards[0]));
    resolve_pending(g.b);
    CHECK(g.b.delayed_triggers.size() == 1);
    advance_to(g.b, turn_step::main1);
    CHECK(g.b.active_player == 1 && g.named(0, "Grizzly Bear") && g.b.delayed_triggers.size() == 1);
    advance_to(g.b, turn_step::end);
    resolve_pending(g.b);
    CHECK(!g.named(0, "Grizzly Bear") && g.b.delayed_triggers.empty());
}

void test_control_and_zone_checks(const std::vector<card>& deck, const std::vector<card>& all) {
    // Another player gained control: the trigger's controller can't sacrifice it.
    fixture f(deck, all);
    const int gate = f.field(0, "Ambush Gate");
    const auto hand = set_hand(f.b, 0, {f.get("Grizzly Bear")});
    CHECK(f.sneak(gate, hand[0]));
    resolve_pending(f.b);
    CHECK(engine_detail::change_control(f.b, f.named(0, "Grizzly Bear")->id, 1));
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    CHECK(f.named(1, "Grizzly Bear") && f.b.players[0].graveyard.empty());

    // The exiled card left exile first: it stays where it went.
    fixture g(deck, all);
    const int theirs = g.field(1, "Grizzly Bear");
    CHECK(g.cast("Blink Warden"));
    target bear;
    bear.permanent_id = theirs;
    CHECK(apply_game_action(g.b, {0, trigger_action{0, {bear}}}));
    resolve_pending(g.b);
    CHECK(g.b.exile.size() == 1);
    engine_detail::move_card(g.b, g.b.exile[0].id, {zone::graveyard});
    advance_to(g.b, turn_step::end);
    resolve_pending(g.b);
    CHECK(!g.named(1, "Grizzly Bear") && g.in_zone(g.b.players[1].graveyard, "Grizzly Bear"));

    // The move paused for a replacement choice ("pay 2 life or it enters tapped"): the card is
    // followed once it has entered.
    fixture h(deck, all);
    card any_card = h.get("Ambush Gate");
    for (auto& e : any_card.effects)
        if (e.event == effect_event::activated) e.details = card_choice_spec{};
    const int open_gate = h.b.players[0].battlefield[put_on_battlefield(h.b, 0, any_card)].id;
    const auto land = set_hand(h.b, 0, {h.get("Thornwater Ford")});
    CHECK(h.sneak(open_gate, land[0]));
    const auto pay = zone_choice_for(h.b, 0);
    CHECK(pay && h.b.delayed_triggers.empty() && choose_zone_replacement(h.b, 0, pay->id, 1));
    resolve_pending(h.b);
    permanent* ford = h.named(0, "Thornwater Ford");
    CHECK(ford && !ford->tapped && current_has_keyword(h.b, *ford, keyword::haste) && h.b.delayed_triggers.size() == 1);
}

void test_top_creature_exiled(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    add_to_graveyard(f.b, 0, f.get("Ashen Hound"));
    add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));   // the top card, but not a creature
    CHECK(f.cast("Fleeting Rise"));
    resolve_pending(f.b);
    permanent* hound = f.named(0, "Ashen Hound");
    CHECK(hound && current_has_keyword(f.b, *hound, keyword::haste) && !f.named(0, "Grizzly Bear"));
    CHECK(f.b.continuous_effects.size() == 1 && f.b.continuous_effects[0].expires_at_cleanup);
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    // Exiled, not destroyed: its "when this dies" doesn't trigger.
    CHECK(!f.named(0, "Ashen Hound") && f.in_zone(f.b.exile, "Ashen Hound") && f.b.players[1].life == 20);

    // No creature card: nothing happens.
    fixture g(deck, all);
    add_to_graveyard(g.b, 0, g.get("Lightning Bolt"));
    CHECK(g.cast("Fleeting Rise"));
    resolve_pending(g.b);
    CHECK(g.b.players[0].battlefield.empty() && g.b.delayed_triggers.empty());
}

void test_another_target_and_return(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int theirs = f.field(1, "Grizzly Bear");
    CHECK(f.cast("Blink Warden"));   // the creature spell resolves; its trigger waits for a target
    const permanent* warden = f.named(0, "Blink Warden");
    CHECK(warden && trigger_choice_player(f.b) == 0);
    target self;
    self.permanent_id = warden ? warden->id : 0;
    CHECK(!apply_game_action(f.b, {0, trigger_action{0, {self}}}));   // "another"
    target bear;
    bear.permanent_id = theirs;
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {bear}}}));
    resolve_pending(f.b);
    CHECK(!f.named(1, "Grizzly Bear") && f.in_zone(f.b.exile, "Grizzly Bear") && f.b.delayed_triggers.size() == 1);
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    permanent* back = f.named(1, "Grizzly Bear");
    CHECK(back && back->controller == 1 && back->id != theirs && f.b.exile.empty());   // owner's control, a new object

    // The only other permanent is your own land: it comes back to you.
    fixture g(deck, all);
    const int land = g.field(0, "Forest");
    CHECK(g.cast("Blink Warden"));
    target forest;
    forest.permanent_id = land;
    CHECK(apply_game_action(g.b, {0, trigger_action{0, {forest}}}));
    resolve_pending(g.b);
    CHECK(!g.named(0, "Forest"));
    advance_to(g.b, turn_step::end);
    resolve_pending(g.b);
    CHECK(g.named(0, "Forest"));

    // Alone, the Warden has no legal target and the trigger is removed.
    fixture h(deck, all);
    CHECK(h.cast("Blink Warden"));
    CHECK(trigger_choice_player(h.b) == -1 && h.b.priority.stack.empty());
}

void test_targeted_return_gains(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    target dead;
    dead.graveyard_id = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    CHECK(f.cast("Swift Recall", {dead}));
    resolve_pending(f.b);
    permanent* bear = f.named(0, "Grizzly Bear");
    CHECK(bear && current_has_keyword(f.b, *bear, keyword::trample) && f.b.delayed_triggers.empty());
    advance_to(f.b, turn_step::upkeep);   // through cleanup
    bear = f.named(0, "Grizzly Bear");
    CHECK(bear && !current_has_keyword(f.b, *bear, keyword::trample));
}

void test_loader_rejects_bad_follow_ups() {
    const bad_row cases[] = {
        {"DELETE FROM card_effects WHERE card_id = 98 AND event = 'delayed'", "then_delayed without delayed rows"},
        {"UPDATE card_effects SET then_delayed = 0 WHERE card_id = 98 AND event = 'activated'", "delayed rows alone"},
        {"UPDATE card_effects SET action = 'return_it' WHERE card_id = 98 AND event = 'delayed'",
         "return_it after a move onto the battlefield"},
        {"UPDATE card_effects SET action = 'sacrifice_it' WHERE card_id = 100 AND event = 'delayed'",
         "sacrifice_it after an exile"},
        {"UPDATE card_effects SET then_gains = 'haste' WHERE card_id = 100 AND event = 'enters'", "gains after an exile"},
        {"UPDATE card_effects SET then_gains = NULL WHERE card_id = 99 AND event = 'cast'",
         "until end of turn without a keyword"},
        {"UPDATE card_effects SET event = 'activated', position = 2 WHERE card_id = 98 AND action = 'sacrifice_it'",
         "a delayed action outside 'delayed'"},
        {"UPDATE card_effects SET action = 'draw', target = 'you', amount = 1 WHERE card_id = 98 AND event = 'delayed'",
         "another action in 'delayed'"},
        {"UPDATE card_effects SET target = 'creature', target_filter = 'another' WHERE card_id = 101",
         "'another' on a spell"},
        {"UPDATE card_effects SET choice_filter = 'creature another' WHERE card_id = 98 AND event = 'activated'",
         "'another' outside target_filter"},
        {"UPDATE card_effects SET then_gains = 'haste', then_delayed = NULL WHERE card_id = 96",
         "then_gains on an untap"},
        {"UPDATE card_effects SET then_gains = 'flight' WHERE card_id = 98 AND event = 'activated'", "an unknown keyword"},
    };
    expect_rejected_rows(cases, "bad follow-up");
}
}

void run_delayed_trigger_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Follow-ups and delayed triggers\n";
    test_haste_and_sacrifice(deck, all);
    test_follows_only_that_object(deck, all);
    test_control_and_zone_checks(deck, all);
    test_top_creature_exiled(deck, all);
    test_another_target_and_return(deck, all);
    test_targeted_return_gains(deck, all);
    test_loader_rejects_bad_follow_ups();
}
