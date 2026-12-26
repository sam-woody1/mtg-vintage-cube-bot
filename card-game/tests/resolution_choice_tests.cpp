// Engine tests for choices made as a spell resolves: putting cards from hand onto the
// battlefield, edicts ("sacrifices a creature"), "untap up to N lands", and life lost equal to a
// target's mana value. Uses original fixture cards 93–97.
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
    bool on_battlefield(int id) const { return find_permanent(const_cast<Battle&>(b), id) != nullptr; }
    int controller_of(int id) const {
        const permanent* object = find_permanent(const_cast<Battle&>(b), id);
        return object ? object->controller : -1;
    }
    // Casts the spell for free and passes priority until it starts resolving.
    bool cast(const std::string& name, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool_of(1, 1, 1, 1, 1, 3);
        const int id = b.players[0].hand[index].id;
        if (!apply_game_action(b, {0, play_action{id, targets, {}}})) return false;
        b.players[0].mana = {};
        return pass_pair(b);
    }
    bool in_graveyard(int player, const std::string& name) const {
        for (const auto& each : b.players[player].graveyard)
            if (each.source->card_name == name) return true;
        return false;
    }
};

void test_put_from_hand(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto mine = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Lightning Bolt"), f.get("Forest")});
    const auto theirs = set_hand(f.b, 1, {f.get("Ashen Hound")});
    CHECK(f.cast("Mutual Display"));
    // The active player chooses first. Only permanent cards may be picked, and none is fine.
    const auto first = hand_choice_for(f.b, 0);
    CHECK(first && first->put_onto_battlefield && first->count == 1 && first->min == 0 && !hand_choice_for(f.b, 1));
    CHECK(first && !first->cards[1].eligible && first->cards[0].eligible && first->cards[2].eligible);
    CHECK(current_decision(f.b).kind == decision_kind::hand_choice);
    CHECK(!choose_hand_cards(f.b, 0, first->request_id, {mine[1]}));             // an instant
    CHECK(!choose_hand_cards(f.b, 0, first->request_id, {mine[0], mine[2]}));    // only one
    CHECK(!choose_hand_cards(f.b, 1, first->request_id, {theirs[0]}));           // not their turn to choose
    CHECK(apply_game_action(f.b, {0, hand_choice_action{first->request_id, {mine[0]}}}));
    // Nothing enters until both have chosen.
    const auto second = hand_choice_for(f.b, 1);
    CHECK(second && second->owner == 1 && f.b.players[0].hand.size() == 3 && f.b.players[0].battlefield.empty());
    CHECK(second && choose_hand_cards(f.b, 1, second->request_id, {}));
    resolve_pending(f.b);
    CHECK(f.b.players[0].battlefield.size() == 1 && f.b.players[0].battlefield[0].source->card_name == "Grizzly Bear");
    CHECK(f.b.players[0].battlefield.size() == 1 && f.b.players[0].battlefield[0].controller == 0);
    CHECK(f.b.players[0].hand.size() == 2 && f.b.players[1].hand.size() == 1 && f.b.players[1].battlefield.empty());
    CHECK(f.in_graveyard(0, "Mutual Display"));

    // Both put a card in, at the same time; a player with nothing that fits isn't asked.
    fixture g(deck, all);
    set_hand(g.b, 0, {g.get("Lightning Bolt")});
    const auto hound = set_hand(g.b, 1, {g.get("Ashen Hound")});
    CHECK(g.cast("Mutual Display"));
    CHECK(g.b.players[0].hand.size() == 1 && !hand_choice_for(g.b, 0));
    const auto only = hand_choice_for(g.b, 1);
    CHECK(only && choose_hand_cards(g.b, 1, only->request_id, {hound[0]}));
    resolve_pending(g.b);
    CHECK(g.b.players[1].battlefield.size() == 1 && g.b.players[1].battlefield[0].controller == 1);
}

void test_edict(const std::vector<card>& deck, const std::vector<card>& all) {
    // One creature: no choice to make.
    fixture f(deck, all);
    const int mine = f.field(0, "Grizzly Bear");
    const int only = f.field(1, "Grizzly Bear");
    const int land = f.field(1, "Forest");
    CHECK(f.cast("Grim Decree"));
    CHECK(!permanent_choice_for(f.b, 1));
    resolve_pending(f.b);
    CHECK(!f.on_battlefield(only) && f.on_battlefield(land) && f.on_battlefield(mine) && f.in_graveyard(1, "Grizzly Bear"));

    // Two: the opponent chooses, from their creatures only.
    fixture g(deck, all);
    const int bear = g.field(1, "Grizzly Bear");
    const int hound = g.field(1, "Ashen Hound");
    g.field(1, "Forest");
    g.field(0, "Grizzly Bear");
    CHECK(g.cast("Grim Decree"));
    const auto view = permanent_choice_for(g.b, 1);
    CHECK(view && view->purpose == permanent_choice_purpose::sacrifice && view->count == 1 && view->min == 1);
    CHECK(view && view->options.size() == 2 && !permanent_choice_for(g.b, 0));
    CHECK(current_decision(g.b).kind == decision_kind::permanent_choice && current_decision(g.b).player == 1);
    CHECK(view && !choose_permanents(g.b, 1, view->request_id, {}));                // exactly one
    CHECK(view && !choose_permanents(g.b, 0, view->request_id, {bear}));            // their choice
    CHECK(view && !choose_permanents(g.b, 1, view->request_id, {g.b.players[1].battlefield[2].id}));   // a land
    CHECK(view && apply_game_action(g.b, {1, permanent_choice_action{view->request_id, {hound}}}));
    resolve_pending(g.b);
    CHECK(g.on_battlefield(bear) && !g.on_battlefield(hound) && g.b.players[0].life == 19);   // the Hound's trigger

    // None: nothing happens.
    fixture h(deck, all);
    h.field(0, "Grizzly Bear");
    CHECK(h.cast("Grim Decree"));
    resolve_pending(h.b);
    CHECK(h.b.players[0].battlefield.size() == 1 && h.in_graveyard(0, "Grim Decree"));
}

void test_each_player_sacrifices_together(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int a = f.field(0, "Grizzly Bear");
    const int b = f.field(0, "Ashen Hound");
    const int x = f.field(1, "Grizzly Bear");
    const int y = f.field(1, "Grizzly Bear");
    const int z = f.field(1, "Ashen Hound");
    CHECK(f.cast("Double Decree"));
    // Player 0 has exactly two: both are held, not sacrificed yet.
    const auto view = permanent_choice_for(f.b, 1);
    CHECK(view && view->count == 2 && view->options.size() == 3 && f.on_battlefield(a) && f.on_battlefield(b));
    CHECK(view && !choose_permanents(f.b, 1, view->request_id, {x}));
    CHECK(view && !choose_permanents(f.b, 1, view->request_id, {x, x}));
    CHECK(view && choose_permanents(f.b, 1, view->request_id, {x, z}));
    resolve_pending(f.b);
    CHECK(!f.on_battlefield(a) && !f.on_battlefield(b) && !f.on_battlefield(x) && !f.on_battlefield(z) &&
          f.on_battlefield(y));
    CHECK(f.b.players[0].life == 19 && f.b.players[1].life == 19);   // both Hounds died together

    // All four go at once, so a creature that dies with them still sees the others die.
    fixture g(deck, all);
    g.field(0, "Grizzly Bear");
    g.field(0, "Grizzly Bear");
    g.field(1, "Funeral Ember");
    g.field(1, "Grizzly Bear");
    CHECK(g.cast("Double Decree"));
    resolve_pending(g.b);
    CHECK(g.b.players[0].battlefield.empty() && g.b.players[1].battlefield.empty());
    CHECK(g.b.players[0].life == 17);   // three other creatures died
}

void test_untap_lands(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    std::vector<int> lands;
    for (int n = 0; n < 3; ++n) lands.push_back(f.field(0, "Forest"));
    const int untapped = f.field(0, "Forest");
    const int creature = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Forest");
    for (int id : {lands[0], lands[1], lands[2], creature, theirs}) find_permanent(f.b, id)->tapped = true;
    CHECK(f.cast("Lode Refresh"));
    const auto view = permanent_choice_for(f.b, 0);
    // Tapped lands, up to two of them, the opponent's too.
    CHECK(view && view->purpose == permanent_choice_purpose::untap && view->count == 2 && view->min == 0);
    CHECK(view && view->options.size() == 4);
    CHECK(view && !choose_permanents(f.b, 0, view->request_id, {untapped}));
    CHECK(view && !choose_permanents(f.b, 0, view->request_id, {creature}));
    CHECK(view && !choose_permanents(f.b, 0, view->request_id, {lands[0], lands[1], lands[2]}));
    CHECK(view && choose_permanents(f.b, 0, view->request_id, {lands[0], lands[2]}));
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, lands[0])->tapped && find_permanent(f.b, lands[1])->tapped &&
          !find_permanent(f.b, lands[2])->tapped && find_permanent(f.b, creature)->tapped &&
          find_permanent(f.b, theirs)->tapped);

    // With no more tapped lands than it allows, "up to" is still a choice.
    fixture g(deck, all);
    const int one = g.field(0, "Forest");
    find_permanent(g.b, one)->tapped = true;
    CHECK(g.cast("Lode Refresh"));
    const auto all_of_them = permanent_choice_for(g.b, 0);
    CHECK(all_of_them && all_of_them->min == 0 && all_of_them->count == 1);
    CHECK(all_of_them && default_permanent_choice(*all_of_them) == std::vector<int>{one});
    CHECK(all_of_them && choose_permanents(g.b, 0, all_of_them->request_id, {one}));
    resolve_pending(g.b);
    CHECK(!find_permanent(g.b, one)->tapped);
}

void test_life_by_mana_value(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    target dead;
    dead.graveyard_id = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    CHECK(f.cast("Grave Bargain", {dead}));
    resolve_pending(f.b);
    CHECK(f.b.players[0].battlefield.size() == 1 && f.b.players[0].battlefield[0].controller == 0);
    CHECK(f.b.players[0].life == 18 && f.b.players[1].graveyard.empty());

    // If the card is gone, the spell does nothing: no life is lost.
    fixture g(deck, all);
    target gone;
    gone.graveyard_id = add_to_graveyard(g.b, 1, g.get("Ashen Hound"));
    const int index = put_in_hand(g.b, 0, g.get("Grave Bargain"));
    g.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 1);
    CHECK(play_card(g.b, 0, index, {gone}));
    engine_detail::move_card(g.b, gone.graveyard_id, {zone::exile});
    CHECK(pass_pair(g.b));
    resolve_pending(g.b);
    CHECK(g.b.players[0].life == 20 && g.b.players[0].battlefield.empty());
}

void test_loader_rejects_bad_choices() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET choice_filter = 'creature' WHERE card_id = 97 AND position = 1",
         "a choice filter on another action"},
        {"UPDATE card_effects SET choice_filter = 'creature you_control' WHERE card_id = 94", "a controller term"},
        {"UPDATE card_effects SET choice_filter = 'tapped land' WHERE card_id = 96", "a tapped term"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 94", "sacrifice nothing"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 93", "put nothing"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 96", "untap for another player"},
        {"UPDATE card_effects SET target = 'each_player' WHERE card_id = 96", "untap for each player"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 94", "sacrifice a target"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 97 AND position = 2", "an amount and amount_from"},
        {"UPDATE card_effects SET action = 'gain_life' WHERE card_id = 97 AND position = 2", "amount_from on gain_life"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 97 AND position = 1", "a player as the target"},
    };
    expect_rejected_rows(cases, "bad resolution choice");
}
}

void run_resolution_choice_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Choices while resolving: put from hand, sacrifice, untap\n";
    test_put_from_hand(deck, all);
    test_edict(deck, all);
    test_each_player_sacrifices_together(deck, all);
    test_untap_lands(deck, all);
    test_life_by_mana_value(deck, all);
    test_loader_rejects_bad_choices();
}
