// Engine tests for discards chosen from a hand, looking at a hand, and discarding whole hands.
// Uses original fixture cards from cards.sql.
#include "game_actions.h"
#include "sqlite3.h"
#include "test_support.h"

#include <filesystem>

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
    // Replaces a player's hand. Returns the new cards' object IDs in order.
    std::vector<int> set_hand(int player, const std::vector<std::string>& names) {
        b.players[player].hand.clear();
        std::vector<int> ids;
        for (const auto& name : names) ids.push_back(b.players[player].hand[put_in_hand(b, player, get(name))].id);
        return ids;
    }
    bool in_graveyard(int player, int object_count, const std::string& name) const {
        int found = 0;
        for (const auto& each : b.players[player].graveyard) found += each.source.card_name == name;
        return found == object_count;
    }
    // Casts from player 0's hand with enough mana and lets both players pass.
    bool cast(const std::string& name, std::vector<target> targets = {}, int x = 0) {
        const int index = put_in_hand(b, 0, get(name));
        auto& pool = b.players[0].mana;
        pool.black = pool.red = pool.blue = 1;
        pool.colorless = 2 + x;
        return play_card(b, 0, index, targets, cost_choice{x}) && pass_pair(b);
    }
    int request(int player) const { return hand_choice_for(b, player) ? hand_choice_for(b, player)->request_id : 0; }
};

const target player1{1, -1};

void test_opponent_chooses_nonland(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(1, {"Mountain", "Grizzly Bear", "Divination"});
    CHECK(known_hand_cards(f.b, 0).empty());
    CHECK(f.cast("Mindpry Hex", {player1}));
    CHECK(current_decision(f.b).kind == decision_kind::hand_choice && current_decision(f.b).player == 0);
    CHECK(hand_choice_player(f.b) == 0 && !hand_choice_for(f.b, 1) && priority_player(f.b) == -1);
    const auto view = hand_choice_for(f.b, 0);
    CHECK(view && view->owner == 1 && view->count == 1 && view->cards.size() == 3);
    if (!view) return;
    CHECK(!view->cards[0].eligible && view->cards[1].eligible && view->cards[2].eligible);
    // The whole hand is revealed to the caster.
    CHECK(known_hand_cards(f.b, 0) == hand);
    CHECK(!choose_hand_cards(f.b, 0, view->request_id, {hand[0]}));            // a land
    CHECK(!choose_hand_cards(f.b, 0, view->request_id, {hand[1], hand[2]}));   // only one
    CHECK(!choose_hand_cards(f.b, 0, view->request_id, {}));
    CHECK(!choose_hand_cards(f.b, 0, view->request_id + 1, {hand[1]}));
    CHECK(!choose_hand_cards(f.b, 1, view->request_id, {hand[1]}));            // the caster chooses
    CHECK(!apply_game_action(f.b, {1, hand_choice_action{view->request_id, {hand[1]}}}));
    CHECK(apply_game_action(f.b, {0, hand_choice_action{view->request_id, {hand[2]}}}));
    CHECK(f.in_graveyard(1, 1, "Divination") && f.b.players[1].hand.size() == 2);
    CHECK(f.b.priority.stack.empty() && priority_player(f.b) == 0);
    // The caster still knows the rest of the hand, but not a card drawn later.
    CHECK((known_hand_cards(f.b, 0) == std::vector<int>{hand[0], hand[1]}));
    engine_detail::draw_cards(f.b, 1, 1);
    CHECK(f.b.players[1].hand.size() == 3 && known_hand_cards(f.b, 0).size() == 2);
}

void test_forced_and_empty_choices(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // one nonland card: no choice to make
        fixture f(deck, all);
        f.set_hand(1, {"Mountain", "Grizzly Bear", "Forest"});
        CHECK(f.cast("Mindpry Hex", {player1}));
        CHECK(!hand_choice_for(f.b, 0) && f.in_graveyard(1, 1, "Grizzly Bear") && f.b.priority.stack.empty());
    }
    {   // only lands: nothing is discarded, but the hand is still revealed
        fixture f(deck, all);
        const auto hand = f.set_hand(1, {"Mountain", "Forest"});
        CHECK(f.cast("Mindpry Hex", {player1}));
        CHECK(!hand_choice_for(f.b, 0) && f.b.players[1].hand.size() == 2 && f.b.priority.stack.empty());
        CHECK(known_hand_cards(f.b, 0) == hand);
    }
    {   // an empty hand
        fixture f(deck, all);
        f.set_hand(1, {});
        CHECK(f.cast("Mindpry Hex", {player1}));
        CHECK(!hand_choice_for(f.b, 0) && f.b.priority.stack.empty() && priority_player(f.b) == 0);
    }
    {   // targeting yourself: you choose from your own hand, which needs no reveal
        fixture f(deck, all);
        const auto hand = f.set_hand(0, {"Grizzly Bear", "Divination"});
        CHECK(f.cast("Mindpry Hex", {target{0, -1}}));
        const auto view = hand_choice_for(f.b, 0);
        CHECK(view && view->owner == 0 && view->count == 1);
        CHECK(f.b.players[0].hand_seen_by_opponent.empty());
        CHECK(view && choose_hand_cards(f.b, 0, view->request_id, {hand[0]}));
        CHECK(f.in_graveyard(0, 1, "Grizzly Bear"));
    }
}

void test_draw_then_discard(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(0, {"Grizzly Bear", "Mountain"});
    CHECK(f.cast("Grim Rummage"));
    const auto view = hand_choice_for(f.b, 0);
    CHECK(view && view->owner == 0 && view->count == 2 && view->cards.size() == 4);
    if (!view) return;
    CHECK(std::all_of(view->cards.begin(), view->cards.end(), [](const auto& each) { return each.eligible; }));
    CHECK(!choose_hand_cards(f.b, 0, view->request_id, {hand[0], hand[0]}));   // two different cards
    CHECK(!choose_hand_cards(f.b, 0, view->request_id, {hand[0], 999}));
    const int drawn = view->cards[2].object_id;   // drawing made a new object
    CHECK(drawn != hand[0] && drawn != hand[1]);
    CHECK(choose_hand_cards(f.b, 0, view->request_id, {drawn, hand[1]}));   // a drawn card can go
    CHECK(f.b.players[0].hand.size() == 2 && f.b.players[0].hand.front().id == hand[0]);
    CHECK(f.in_graveyard(0, 1, "Mountain") && f.in_graveyard(0, 1, "Grim Rummage"));
    CHECK(f.b.priority.stack.empty() && priority_player(f.b) == 0);

    // With exactly two cards after drawing, both go without a choice.
    fixture g(deck, all);
    g.set_hand(0, {});
    CHECK(g.cast("Grim Rummage"));
    CHECK(!hand_choice_for(g.b, 0) && g.b.players[0].hand.empty() && g.b.players[0].graveyard.size() == 3);
}

void test_target_player_chooses(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(1, {"Grizzly Bear", "Mountain", "Divination", "Forest"});
    CHECK(f.cast("Emptied Mind", {player1}, 2));
    // The discarding player makes the choice, and nothing is revealed.
    CHECK(current_decision(f.b).kind == decision_kind::hand_choice && current_decision(f.b).player == 1);
    CHECK(!hand_choice_for(f.b, 0) && known_hand_cards(f.b, 0).empty());
    const auto view = hand_choice_for(f.b, 1);
    CHECK(view && view->count == 2 && view->owner == 1);
    if (!view) return;
    CHECK(!choose_hand_cards(f.b, 0, view->request_id, {hand[1], hand[3]}));
    CHECK(!choose_hand_cards(f.b, 1, view->request_id, {hand[1]}));
    CHECK(choose_hand_cards(f.b, 1, view->request_id, {hand[1], hand[3]}));
    CHECK(f.in_graveyard(1, 1, "Mountain") && f.in_graveyard(1, 1, "Forest") && f.b.players[1].hand.size() == 2);
    CHECK(f.b.priority.stack.empty());
}

void test_look_at_hand(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(1, {"Grizzly Bear", "Mountain"});
    const auto hand_size = f.b.players[0].hand.size();
    CHECK(f.cast("Peering Glimpse", {player1}));
    CHECK(f.b.priority.stack.empty() && f.b.players[0].hand.size() == hand_size + 1);
    CHECK(known_hand_cards(f.b, 0) == hand && known_hand_cards(f.b, 1).empty());
    CHECK(f.b.players[1].hand.size() == 2);   // nothing is discarded
}

void test_discard_every_hand(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.set_hand(0, {"Grizzly Bear", "Mountain"});
    f.set_hand(1, {"Divination", "Forest", "Mountain"});
    CHECK(f.cast("Ashen Reset"));
    CHECK(f.b.players[0].hand.size() == 3 && f.b.players[1].hand.size() == 3);
    CHECK(f.in_graveyard(0, 1, "Grizzly Bear") && f.in_graveyard(0, 1, "Mountain") && f.in_graveyard(0, 1, "Ashen Reset"));
    CHECK(f.in_graveyard(1, 1, "Divination") && f.in_graveyard(1, 1, "Forest") && f.in_graveyard(1, 1, "Mountain"));
    CHECK(f.b.priority.stack.empty());
}

void test_choose_several(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(1, {"Divination", "Grizzly Bear", "Mindpry Hex", "Grim Rummage"});
    CHECK(f.cast("Petty Extortion"));
    const auto view = hand_choice_for(f.b, 0);
    CHECK(view && view->count == 2 && !view->cards[1].eligible);
    if (!view) return;
    CHECK(!choose_hand_cards(f.b, 0, view->request_id, {hand[0], hand[1]}));
    CHECK(!choose_hand_cards(f.b, 0, view->request_id, {hand[0]}));
    CHECK(choose_hand_cards(f.b, 0, view->request_id, {hand[3], hand[0]}));
    CHECK(f.b.players[1].hand.size() == 2 && f.in_graveyard(1, 1, "Divination") && f.in_graveyard(1, 1, "Grim Rummage"));

    // Fewer qualifying cards than the count: the ones there are go.
    fixture g(deck, all);
    g.set_hand(1, {"Divination", "Grizzly Bear"});
    CHECK(g.cast("Petty Extortion"));
    CHECK(!hand_choice_for(g.b, 0) && g.in_graveyard(1, 1, "Divination") && g.b.players[1].hand.size() == 1);
}

void test_replay_default(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand = f.set_hand(1, {"Mountain", "Grizzly Bear", "Divination"});
    CHECK(f.cast("Mindpry Hex", {player1}));
    const auto view = hand_choice_for(f.b, 0);
    CHECK(view && (default_hand_choice(*view) == std::vector<int>{hand[1]}));
}

void test_loader_rejects_bad_hand_effects() {
    struct bad_row { const char* sql; const char* reason; };
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 62", "discard_chosen on yourself"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 62", "discard_chosen of nothing"},
        {"UPDATE card_effects SET look_filter = 'tapped' WHERE card_id = 62", "tapped hand filter"},
        {"UPDATE card_effects SET look_filter = 'you_control' WHERE card_id = 62", "controller hand filter"},
        {"UPDATE card_effects SET look_filter = 'land' WHERE card_id = 63 AND position = 2", "filter on discard"},
        {"UPDATE card_effects SET look_take = 1 WHERE card_id = 62", "look option on discard_chosen"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 63 AND position = 2", "discard of nothing"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 63 AND position = 2", "discard by a creature"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 64 AND position = 1", "look_hand with an amount"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 64 AND position = 1", "look at your own hand"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 66 AND position = 1", "discard_hand with an amount"},
        {"UPDATE card_effects SET target = 'each_player' WHERE card_id = 66 AND position = 2", "each_player draw"},
        {"UPDATE card_effects SET amount_x = NULL WHERE card_id = 65", "no amount or X"},
    };
    const std::filesystem::path copy = std::filesystem::temp_directory_path() / "card_game_hand_test.db";
    for (const auto& [sql, reason] : cases) {
        std::filesystem::remove(copy);   // MinGW's copy_file can't overwrite
        std::filesystem::copy_file("cards.db", copy);
        sqlite3* db = nullptr;
        const bool edited = sqlite3_open(copy.string().c_str(), &db) == SQLITE_OK &&
                            sqlite3_exec(db, sql, nullptr, nullptr, nullptr) == SQLITE_OK && sqlite3_changes(db) == 1;
        sqlite3_close(db);
        bool rejected = false;
        try {
            load_all_cards(copy.string());
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        if (!edited || !rejected) std::cout << "  bad hand effect accepted: " << reason << "\n";
        CHECK(edited && rejected);
    }
    std::filesystem::remove(copy);
}
}

void run_hand_choice_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Hand choices\n";
    test_opponent_chooses_nonland(deck, all);
    test_forced_and_empty_choices(deck, all);
    test_draw_then_discard(deck, all);
    test_target_player_chooses(deck, all);
    test_look_at_hand(deck, all);
    test_discard_every_hand(deck, all);
    test_choose_several(deck, all);
    test_replay_default(deck, all);
    test_loader_rejects_bad_hand_effects();
}
