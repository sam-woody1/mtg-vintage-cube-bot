// Engine tests for "each player" and "each opponent" instructions. Draws and discard choices go one
// player at a time in APNAP order (rule 101.4), and the discarded cards then go together; damage,
// life and mills affect both players at once. Uses original fixture cards.
#include "game_actions.h"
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
    std::vector<int> set_hand(int player, const std::vector<std::string>& names) {
        std::vector<card> cards;
        for (const auto& name : names) cards.push_back(get(name));
        return ::set_hand(b, player, cards);
    }
    // Player 1 casts an instant during player 0's turn, so the caster is the nonactive player.
    bool opponent_casts(const std::string& name) {
        const int index = put_in_hand(b, 1, get(name));
        b.players[1].mana = pool_of(0, 1, 1, 1, 0, 1);
        return pass_priority(b, 0) && play_card(b, 1, index) && pass_pair(b);
    }
    bool cast(const std::string& name) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool_of(0, 1, 1, 1, 0, 1);
        return play_card(b, 0, index) && pass_pair(b);
    }
    bool in_hand(int player, int id) const {
        for (const auto& each : b.players[player].hand)
            if (each.id == id) return true;
        return false;
    }
    std::size_t graveyard_count(int player, const std::string& name) const {
        std::size_t found = 0;
        for (const auto& each : b.players[player].graveyard) found += each.source->card_name == name;
        return found;
    }
};

// The active player chooses first even when the other player cast the spell, and nothing is
// discarded until both have chosen.
void test_each_player_discards(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto active = f.set_hand(0, {"Mountain", "Grizzly Bear"});
    const auto other = f.set_hand(1, {"Forest", "Divination"});
    CHECK(f.opponent_casts("Mutual Purge"));
    CHECK(current_decision(f.b).kind == decision_kind::hand_choice && hand_choice_player(f.b) == 0);
    const auto first = hand_choice_for(f.b, 0);
    CHECK(first && first->owner == 0 && first->count == 1 && !hand_choice_for(f.b, 1));
    if (!first) return;
    CHECK(!choose_hand_cards(f.b, 0, first->request_id, {other[0]}));   // not your hand
    CHECK(choose_hand_cards(f.b, 0, first->request_id, {active[1]}));
    // The chosen card stays in hand until every player has chosen.
    CHECK(f.in_hand(0, active[1]) && hand_choice_player(f.b) == 1);
    const auto second = hand_choice_for(f.b, 1);
    CHECK(second && second->owner == 1 && second->request_id != first->request_id);
    if (!second) return;
    CHECK(!choose_hand_cards(f.b, 1, first->request_id, {other[1]}));   // the old request
    CHECK(apply_game_action(f.b, {1, hand_choice_action{second->request_id, {other[1]}}}));
    CHECK(!f.in_hand(0, active[1]) && !f.in_hand(1, other[1]) && f.in_hand(0, active[0]) && f.in_hand(1, other[0]));
    CHECK(f.graveyard_count(0, "Grizzly Bear") == 1 && f.graveyard_count(1, "Divination") == 1);
    CHECK(f.b.priority.stack.empty() && f.graveyard_count(1, "Mutual Purge") == 1);
    // Discarding your own cards reveals nothing to the other player.
    CHECK(known_hand_cards(f.b, 1).empty() && known_hand_cards(f.b, 0).empty());
}

// A player with one card (or none) has no choice; their card waits for the other player's choice.
void test_forced_discard_waits(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto active = f.set_hand(0, {"Mountain"});
    const auto other = f.set_hand(1, {"Forest", "Divination"});
    CHECK(f.opponent_casts("Mutual Purge"));
    CHECK(hand_choice_player(f.b) == 1 && f.in_hand(0, active[0]));
    const auto view = hand_choice_for(f.b, 1);
    CHECK(view && choose_hand_cards(f.b, 1, view->request_id, {other[0]}));
    CHECK(!f.in_hand(0, active[0]) && !f.in_hand(1, other[0]) && f.in_hand(1, other[1]));

    fixture g(deck, all);
    g.set_hand(0, {});
    const auto lone = g.set_hand(1, {"Forest"});
    CHECK(g.opponent_casts("Mutual Purge"));
    CHECK(hand_choice_player(g.b) == -1 && g.b.players[1].hand.empty() && g.graveyard_count(1, "Forest") == 1);
    CHECK(g.b.priority.stack.empty() && !lone.empty());
}

// The active player draws first. When their draw stops for a replacement choice, the other
// player's draw waits for it and then still happens.
void test_each_player_draws_in_order(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    CHECK(replace_next_draw(f.b, 0, {draw_rule_kind::skip}, "Skip"));
    CHECK(replace_next_draw(f.b, 0, {draw_rule_kind::gain_life, 2}, "Vigor"));
    const auto hand0 = f.b.players[0].hand.size();
    const auto hand1 = f.b.players[1].hand.size();
    CHECK(f.opponent_casts("Shared Insight"));
    const auto choice = event_choice_for(f.b, 0);
    CHECK(choice && choice->kind == event_choice_kind::draw_replacement);
    CHECK(f.b.players[1].hand.size() == hand1);   // Shared Insight came and went; nothing drawn yet
    if (!choice) return;
    std::size_t vigor = 0;
    while (vigor < choice->options.size() && choice->options[vigor].description.find("Vigor") == std::string::npos) ++vigor;
    CHECK(vigor < choice->options.size());
    CHECK(choose_game_event(f.b, 0, choice->id, static_cast<int>(vigor)));
    CHECK(f.b.players[0].life == 22 && f.b.players[0].hand.size() == hand0);
    CHECK(f.b.players[1].hand.size() == hand1 + 1);
    CHECK(f.b.priority.stack.empty() && priority_player(f.b) == 0);
}

void test_each_player_at_once(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.set_hand(0, {"Mountain", "Forest"});
    f.set_hand(1, {"Divination"});
    const auto library0 = f.b.players[0].library.size();
    const auto library1 = f.b.players[1].library.size();
    CHECK(f.cast("Grim Tithe"));
    CHECK(f.b.players[0].life == 18 && f.b.players[1].life == 18);
    CHECK(f.b.players[0].library.size() == library0 - 2 && f.b.players[1].library.size() == library1 - 2);
    CHECK(f.b.players[0].hand.size() == 1 && f.b.players[1].hand.empty());
    // Two milled, one discarded, plus the spell for its caster.
    CHECK(f.b.players[0].graveyard.size() == 4 && f.b.players[1].graveyard.size() == 3);

    fixture g(deck, all);
    CHECK(g.opponent_casts("Ember Tide"));
    CHECK(g.b.players[0].life == 22 && g.b.players[1].life == 22 && g.b.priority.stack.empty());
}

// "Each opponent" in a two-player game is the other player, whoever is active.
void test_each_opponent(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto mine = f.set_hand(0, {"Mountain", "Forest"});
    const auto theirs = f.set_hand(1, {"Divination", "Grizzly Bear"});
    CHECK(f.cast("Taxing Whisper"));
    CHECK(hand_choice_player(f.b) == 1);   // they choose their own discard
    const auto view = hand_choice_for(f.b, 1);
    CHECK(view && view->owner == 1 && choose_hand_cards(f.b, 1, view->request_id, {theirs[0]}));
    CHECK(!f.in_hand(1, theirs[0]) && f.in_hand(1, theirs[1]) && f.b.players[1].life == 19);
    CHECK(f.in_hand(0, mine[0]) && f.in_hand(0, mine[1]) && f.b.players[0].life == 20);
}

void test_wheel_of_fortune_draws_for_both(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.set_hand(1, {"Divination"});
    const int index = put_in_hand(f.b, 0, f.get("Wheel of Fortune"));
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 2);
    CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
    CHECK(f.b.players[0].hand.size() == 7 && f.b.players[1].hand.size() == 7);
    CHECK(f.graveyard_count(1, "Divination") == 1);
}

void test_loader_rejects_each_player() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'each_player' WHERE card_id = 51", "a library search for each player"},
        {"UPDATE card_effects SET target = 'each_player' WHERE card_id = 60", "a library look for each player"},
        {"UPDATE card_effects SET target = 'each_player', amount = 0 WHERE card_id = 74 AND position = 2",
         "losing no life"},
    };
    expect_rejected_rows(cases, "bad each-player effect");
}
}

void run_each_player_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Each player and each opponent\n";
    test_each_player_discards(deck, all);
    test_forced_discard_waits(deck, all);
    test_each_player_draws_in_order(deck, all);
    test_each_player_at_once(deck, all);
    test_each_opponent(deck, all);
    test_wheel_of_fortune_draws_for_both(deck, all);
    test_loader_rejects_each_player();
}
