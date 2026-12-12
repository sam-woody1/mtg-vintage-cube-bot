// Engine tests for the general trigger events (card_triggers). Uses original fixture cards 75–81.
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
    int field(int player, const std::string& name) {
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    int hand(int player, const std::string& name) { return b.players[player].hand[put_in_hand(b, player, get(name))].id; }
    // A direct move doesn't give anyone priority; this does, so its triggers go on the stack.
    void settle() {
        engine_detail::grant_priority(b, b.active_player);
        resolve_pending(b);
    }
    bool cast(int player, const std::string& name, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool_of(1, 1, 1, 1, 1, 3);
        return play_card(b, player, index, targets);
    }
};

void test_cast_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int familiar = f.field(0, "Ember Familiar");
    f.field(1, "Ember Familiar");   // the opponent's sees only its controller's spells
    CHECK(f.cast(0, "Divination"));
    // The trigger waits above the spell and resolves first.
    CHECK(f.b.priority.stack.size() == 2 && f.b.priority.stack.back().kind == stack_entry_kind::trigger);
    CHECK(f.b.priority.stack.back().source_object_id == familiar);
    CHECK(f.b.priority.stack.back().event_object_id == f.b.priority.stack.front().id);
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 19 && f.b.players[0].life == 20);
    CHECK(f.cast(0, "Grizzly Bear"));   // a creature spell
    CHECK(f.b.priority.stack.size() == 1);
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 19);
}

void test_second_draw(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);   // player 0 drew in their draw step already
    f.field(0, "Second Wind Sprite");
    f.b.players[0].cards_drawn_this_turn = 1;   // as after a draw step
    CHECK(f.cast(0, "Divination"));   // draws the second and third cards
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == 22 && f.b.players[0].cards_drawn_this_turn == 3);
    CHECK(f.cast(0, "Divination"));   // the fourth and fifth: no second trigger
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == 22);
    // The count restarts each turn, for both players.
    set_hand(f.b, 0, {});   // no cleanup discard
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::main1);
    CHECK(f.b.active_player == 1 && f.b.players[1].cards_drawn_this_turn == 1 && f.b.players[0].cards_drawn_this_turn == 0);
}

void test_step_triggers(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.field(0, "Vigil Banner");
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(f.b.players[0].life == 21);   // beginning of combat on your turn
    advance_to(f.b, turn_step::cleanup);
    CHECK(f.b.players[0].life == 21);   // not your opponent's end step
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(f.b.active_player == 1 && f.b.players[0].life == 21);   // not your combat
    advance_to(f.b, turn_step::cleanup);
    CHECK(f.b.players[0].life == 23);
}

// "Put into a graveyard from anywhere": from the battlefield, a hand and a library, once each.
void test_graveyard_from_anywhere(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int ghoul = f.field(0, "Restless Ghoul");
    engine_detail::move_battlefield_to_graveyard(f.b, {ghoul});
    f.settle();
    CHECK(f.b.players[1].life == 18);
    const int in_hand = f.hand(0, "Restless Ghoul");
    engine_detail::move_cards_simultaneously(f.b, {{in_hand, {zone::graveyard}, true}});
    f.settle();
    CHECK(f.b.players[1].life == 16);
    put_on_library_top(f.b, 0, f.get("Restless Ghoul"));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 0);
    CHECK(engine_detail::move_card(f.b, f.b.players[0].library.back().id, {zone::graveyard}));
    f.settle();
    CHECK(f.b.players[1].life == 14);
    // Exile is not a graveyard.
    const int exiled = f.hand(0, "Restless Ghoul");
    CHECK(engine_detail::move_card(f.b, exiled, {zone::exile}));
    f.settle();
    CHECK(f.b.players[1].life == 14 && f.b.priority.stack.empty());
}

void test_discard_and_land_triggers(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.field(0, "Gravemind Scribe");
    set_hand(f.b, 0, {f.get("Mountain"), f.get("Forest")});
    CHECK(f.cast(0, "Grim Rummage"));   // draw two, then discard two: one trigger per card
    resolve_pending(f.b);
    if (const auto view = hand_choice_for(f.b, 0)) {
        CHECK(choose_hand_cards(f.b, 0, view->request_id, {view->cards[0].object_id, view->cards[1].object_id}));
    } else {
        CHECK(false);
    }
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 18);
    // Only the source's own abilities about itself work off the battlefield: a discarded Scribe
    // doesn't see its own discard.
    fixture alone(deck, all);
    const int scribe = alone.hand(0, "Gravemind Scribe");
    engine_detail::move_cards_simultaneously(alone.b, {{scribe, {zone::graveyard}, true}});
    CHECK(alone.b.priority.pending.empty());
    // A card moved from hand without being discarded doesn't count.
    const int returned = f.hand(0, "Mountain");
    CHECK(engine_detail::move_card(f.b, returned, {zone::graveyard}));
    f.settle();
    CHECK(f.b.players[1].life == 18);
    // The opponent's land play.
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::main1);
    CHECK(f.b.active_player == 1);
    const int land = put_in_hand(f.b, 1, f.get("Forest"));
    const int life = f.b.players[0].life;
    CHECK(play_card(f.b, 1, land));
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == life + 1);
}

void test_cast_this_spell(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.b.players[0].hand.size();
    CHECK(f.cast(0, "Hollow Echo"));
    CHECK(f.b.priority.stack.size() == 2 && f.b.priority.stack.back().kind == stack_entry_kind::trigger);
    CHECK(pass_pair(f.b));   // the trigger: draw a card, before the spell resolves
    CHECK(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].life == 20 && f.b.priority.stack.size() == 1);
    CHECK(pass_pair(f.b));
    CHECK(f.b.players[0].life == 23 && f.b.priority.stack.empty());
    // Not from the graveyard or a hand: only while it is being cast.
    fixture g(deck, all);
    const int other = g.hand(0, "Hollow Echo");
    CHECK(engine_detail::move_card(g.b, other, {zone::graveyard}));
    CHECK(g.b.priority.pending.empty());
}

void test_leaves_and_enters_watchers(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int sentry = f.field(0, "Tidal Sentry");
    const int bear = f.field(1, "Grizzly Bear");
    CHECK(engine_detail::move_card(f.b, bear, {zone::exile}));   // any destination counts
    f.settle();
    CHECK(f.b.players[0].life == 21);
    // Simultaneous: the Sentry sees the creature that leaves with it.
    const int other = f.field(0, "Grizzly Bear");
    engine_detail::move_battlefield_to_graveyard(f.b, {sentry, other});
    f.settle();
    CHECK(f.b.players[0].life == 22);
    // An opponent's creature entering: that player loses 1. Your own doesn't count.
    f.field(0, "Tidal Sentry");
    const int theirs = f.hand(1, "Grizzly Bear");
    CHECK(engine_detail::move_card(f.b, theirs, {zone::battlefield, 1}));
    f.settle();
    CHECK(f.b.players[1].life == 19);
    const int mine = f.hand(0, "Grizzly Bear");
    CHECK(engine_detail::move_card(f.b, mine, {zone::battlefield, 0}));
    f.settle();
    CHECK(f.b.players[1].life == 19 && f.b.players[0].life == 22);
}

void test_loader_rejects_bad_triggers() {
    const bad_row cases[] = {
        {"UPDATE card_triggers SET step = 'upkeep' WHERE card_id = 75", "a step on a cast trigger"},
        {"UPDATE card_triggers SET step = NULL WHERE card_id = 77 AND ability_index = 1", "step_begins without a step"},
        {"UPDATE card_triggers SET subject = 'self' WHERE card_id = 76", "a draw about the source"},
        {"UPDATE card_triggers SET nth_this_turn = 2 WHERE card_id = 78", "nth on a zone change"},
        {"UPDATE card_triggers SET player = 'you' WHERE card_id = 81 AND ability_index = 1", "player on a zone change"},
        {"UPDATE card_triggers SET to_zone = 'graveyard' WHERE card_id = 78", "a destination graveyard twice"},
        {"UPDATE card_triggers SET from_zone = 'hand' WHERE card_id = 75", "zones on a cast"},
        {"UPDATE card_triggers SET filter = 'creature' WHERE card_id = 77 AND ability_index = 1", "a filter on a step"},
        {"UPDATE card_triggers SET filter = 'tapped' WHERE card_id = 75", "tapped on a spell"},
        {"UPDATE card_triggers SET ability_index = 5 WHERE card_id = 76", "no effect rows"},
        {"UPDATE card_effects SET ability_index = 2 WHERE card_id = 76", "effect rows without a trigger"},
        {"UPDATE card_triggers SET subject = 'any' WHERE card_id = 80", "a battlefield trigger on a sorcery"},
        {"UPDATE card_triggers SET filter = 'wizard' WHERE card_id = 75", "an unknown filter term"},
    };
    expect_rejected_rows(cases, "bad trigger");
}
}

void run_trigger_event_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "General trigger events\n";
    test_cast_trigger(deck, all);
    test_second_draw(deck, all);
    test_step_triggers(deck, all);
    test_graveyard_from_anywhere(deck, all);
    test_discard_and_land_triggers(deck, all);
    test_cast_this_spell(deck, all);
    test_leaves_and_enters_watchers(deck, all);
    test_loader_rejects_bad_triggers();
}
