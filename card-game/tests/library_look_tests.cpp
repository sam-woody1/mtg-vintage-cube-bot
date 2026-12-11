// Engine tests for looking at the top of the library: scry, surveil, putting cards back in any
// order (with an optional shuffle), taking cards to hand, and putting an artifact on top of its
// owner's library. Uses original fixture cards from cards.sql.
#include "abilities.h"
#include "game_actions.h"
#include "sqlite3.h"
#include "test_support.h"

#include <filesystem>
#include <set>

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
    int hand(int player, const std::string& name) { return put_in_hand(b, player, get(name)); }
    // Puts a card on top of a library. Returns its object ID.
    int on_top(int player, const std::string& name) {
        b.players[player].library.push_back(engine_detail::make_card_instance(b, player, get(name)));
        return b.players[player].library.back().id;
    }
    const std::vector<card_instance>& library(int player = 0) const { return b.players[player].library; }
    int from_top(std::size_t depth, int player = 0) const {
        const auto& cards = library(player);
        return cards[cards.size() - 1 - depth].id;
    }
    std::vector<int> look_ids() const {
        std::vector<int> ids;
        if (const auto view = library_look_for(b, 0))
            for (const auto& each : view->cards) ids.push_back(each.object_id);
        return ids;
    }
    int request() const { return library_look_for(b, 0) ? library_look_for(b, 0)->request_id : 0; }
    bool choose(const library_look_choice& choice) { return choose_library_look(b, 0, request(), choice); }
    void cast(const std::string& name, int x = 0) {
        const int index = hand(0, name);
        b.players[0].mana.blue = b.players[0].mana.green = 1;
        b.players[0].mana.colorless = 1 + x;
        CHECK(play_card(b, 0, index, {}, cost_choice{x}) && pass_pair(b));
    }
};

void test_scry(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int lower = f.on_top(0, "Grizzly Bear");
    const int upper = f.on_top(0, "Divination");
    const auto size = f.library().size();
    f.cast("Tidewatch Glance");
    // The engine waits for the looking player; nobody has priority meanwhile.
    CHECK(current_decision(f.b).kind == decision_kind::library_look && current_decision(f.b).player == 0);
    CHECK(priority_player(f.b) == -1 && !library_look_for(f.b, 1));
    CHECK((f.look_ids() == std::vector<int>{upper, lower}));
    CHECK(!f.choose({{lower}, {}, {upper}}));             // scry can't put a card in the graveyard
    CHECK(!f.choose({{lower}, {}}));                      // every card needs a place
    CHECK(!f.choose({{lower, upper}, {upper}}));          // and only one
    CHECK(!f.choose({{lower}, {upper}, {}, {}, true}));   // no shuffle
    CHECK(!f.choose({{lower, 999}, {upper}}));
    CHECK(apply_game_action(f.b, {0, look_action{f.request(), {{lower}, {upper}}}}));
    // The scried card went to the bottom and the kept card was drawn.
    CHECK(f.b.players[0].hand.back().id != 0 && f.b.players[0].hand.back().source.card_name == "Grizzly Bear");
    CHECK(f.library().front().id == upper && f.library().size() == size - 1);
    CHECK(f.b.priority.stack.empty() && priority_player(f.b) == 0);
}

// Bottom cards are listed from the top down: the last one listed ends up at the very bottom.
void test_bottom_order(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int lower = f.on_top(0, "Grizzly Bear");
    const int upper = f.on_top(0, "Divination");
    const int old_bottom = f.library().front().id;
    f.cast("Tidewatch Glance");
    CHECK(f.choose({{}, {lower, upper}}));
    CHECK(f.library()[0].id == upper && f.library()[1].id == lower && f.library()[2].id == old_bottom);
}

void test_surveil(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int lower = f.on_top(0, "Grizzly Bear");
    const int upper = f.on_top(0, "Divination");
    f.cast("Silt Reading");
    CHECK(!f.choose({{lower}, {upper}}));                  // surveil can't use the bottom
    CHECK(f.choose({{lower}, {}, {upper}}));
    CHECK(f.from_top(0) == lower && f.b.players[0].graveyard.size() == 2);   // with Silt Reading
    CHECK(!f.b.players[0].graveyard.empty() && f.b.players[0].graveyard.front().source.card_name == "Divination");
}

void test_arrange(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool shuffle : {false, true}) {
        fixture f(deck, all);
        const int c = f.on_top(0, "Grizzly Bear");
        const int b2 = f.on_top(0, "Divination");
        const int a = f.on_top(0, "Mire Adder");
        f.cast("Shuffled Augury");
        CHECK((f.look_ids() == std::vector<int>{a, b2, c}));
        CHECK(!f.choose({{c, a}, {b2}}));                  // everything goes back on top
        const auto rng = f.b.rng;
        CHECK(f.choose({{c, a, b2}, {}, {}, {}, shuffle}));
        if (shuffle) {
            CHECK(f.b.rng != rng);
        } else {
            CHECK(f.from_top(0) == c && f.from_top(1) == a && f.from_top(2) == b2 && f.b.rng == rng);
        }
        CHECK(f.b.priority.stack.empty());
    }
}

void test_take_with_filter(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const int taken : {0, 1}) {
        fixture f(deck, all);
        const int artifact = f.on_top(0, "Ruin Ledger");
        const int sorcery = f.on_top(0, "Divination");
        const int land = f.on_top(0, "Mountain");
        const int creature = f.on_top(0, "Grizzly Bear");
        const auto hand_size = f.b.players[0].hand.size();
        f.cast("Rootdig Survey");
        const auto view = library_look_for(f.b, 0);
        CHECK(view && view->must_take == 1 && view->cards.size() == 4);
        if (!view) continue;
        CHECK(view->cards[0].can_take && view->cards[1].can_take && !view->cards[2].can_take && !view->cards[3].can_take);
        CHECK(!f.choose({{creature}, {land, sorcery, artifact}}));                    // nothing stays on top
        CHECK(!f.choose({{}, {creature, land}, {}, {sorcery, artifact}}));            // not a creature or land
        CHECK(!f.choose({{}, {sorcery, artifact}, {}, {creature, land}}));            // only one
        if (taken == 0) {
            CHECK(f.choose({{}, {creature, land, sorcery, artifact}}));   // "you may"
            CHECK(f.b.players[0].hand.size() == hand_size);
        } else {
            CHECK(f.choose({{}, {land, sorcery, artifact}, {}, {creature}}));
            CHECK(f.b.players[0].hand.size() == hand_size + 1 && f.b.players[0].hand.back().source.card_name == "Grizzly Bear");
        }
        // The rest are at the bottom, in some order.
        const auto& library = f.library();
        std::set<std::string> bottom;
        for (std::size_t i = 0; i < 4u - static_cast<std::size_t>(taken); ++i) bottom.insert(library[i].source.card_name);
        const std::set<std::string> expected = taken == 0
            ? std::set<std::string>{"Grizzly Bear", "Mountain", "Divination", "Ruin Ledger"}
            : std::set<std::string>{"Mountain", "Divination", "Ruin Ledger"};
        CHECK(bottom == expected);
    }
}

void test_take_exact_with_x(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int third = f.on_top(0, "Ruin Ledger");
    const int second = f.on_top(0, "Divination");
    const int first = f.on_top(0, "Grizzly Bear");
    const int below = f.from_top(3);
    f.cast("Archivist's Cut", 3);
    CHECK((f.look_ids() == std::vector<int>{first, second, third}));
    const auto view = library_look_for(f.b, 0);
    CHECK(view && view->must_take == 2 && !view->spec.take_optional);
    CHECK(!f.choose({{}, {second, third}, {}, {first}}));          // exactly two
    CHECK(!f.choose({{}, {}, {}, {first, second, third}}));
    CHECK(f.choose({{}, {third}, {}, {first, second}}));
    CHECK(f.library().front().id == third && f.from_top(0) == below);
}

void test_short_and_empty_library(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.b.players[0].library.resize(1);
    f.cast("Tidewatch Glance");
    CHECK(f.look_ids().size() == 1);
    CHECK(f.choose({f.look_ids()}));
    CHECK(f.library().empty() && f.b.priority.stack.empty());

    // With no cards there is nothing to look at; the draw still happens (from an empty library).
    fixture g(deck, all);
    g.b.players[0].library.clear();
    g.cast("Tidewatch Glance");
    CHECK(!library_look_for(g.b, 0) && g.b.priority.stack.empty() && g.b.players[0].drew_from_empty);
}

void test_source_to_library_top(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int index = put_on_battlefield(f.b, 0, f.get("Spinning Lens"));
    const int lens = f.b.players[0].battlefield[index].id;
    const auto hand_size = f.b.players[0].hand.size();
    const auto library_size = f.library().size();
    CHECK(activate_ability(f.b, 0, lens, 1));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == hand_size + 1 && !find_permanent(f.b, lens));
    CHECK(f.library().size() == library_size && f.library().back().source.card_name == "Spinning Lens");
}

// Each bad row must stop the database from loading.
void test_loader_rejects_bad_looks() {
    struct bad_row { const char* sql; const char* reason; };
    const bad_row cases[] = {
        {"UPDATE card_effects SET look_take = 1 WHERE card_id = 56 AND position = 1", "take on scry"},
        {"UPDATE card_effects SET look_shuffle = 1 WHERE card_id = 56 AND position = 1", "shuffle on scry"},
        {"UPDATE card_effects SET look_shuffle = 1 WHERE card_id = 59", "shuffle on take"},
        {"UPDATE card_effects SET look_take = NULL WHERE card_id = 59", "take without a count"},
        {"UPDATE card_effects SET look_take = 0 WHERE card_id = 59", "take zero"},
        {"UPDATE card_effects SET look_filter = 'tapped' WHERE card_id = 59", "tapped filter"},
        {"UPDATE card_effects SET look_filter = 'land' WHERE card_id = 56 AND position = 2", "look option on draw"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 57", "no amount"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 57", "another player's library"},
        {"UPDATE card_effects SET amount_x = NULL WHERE card_id = 60", "no amount or X"},
        {"UPDATE card_effects SET event = 'enters' WHERE card_id = 61 AND position = 2", "source move off an ability"},
    };
    const std::filesystem::path copy = std::filesystem::temp_directory_path() / "card_game_look_test.db";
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
        if (!edited || !rejected) std::cout << "  bad look accepted: " << reason << "\n";
        CHECK(edited && rejected);
    }
    std::filesystem::remove(copy);
}
}

void run_library_look_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Library looks\n";
    test_scry(deck, all);
    test_bottom_order(deck, all);
    test_surveil(deck, all);
    test_arrange(deck, all);
    test_take_with_filter(deck, all);
    test_take_exact_with_x(deck, all);
    test_short_and_empty_library(deck, all);
    test_source_to_library_top(deck, all);
    test_loader_rejects_bad_looks();
}
