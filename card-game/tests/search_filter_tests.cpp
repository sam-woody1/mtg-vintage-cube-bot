// Engine tests for broader library search: any card, filters, graveyard and library-top
// destinations, and optional ("you may") searches. Uses original fixture cards from cards.sql.
#include "effects.h"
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
    int hand(int player, const std::string& name) { return put_in_hand(b, player, get(name)); }
    // Puts a card somewhere in the middle of a library. Returns its object ID.
    int library(int player, const std::string& name) {
        auto& cards = b.players[player].library;
        auto object = engine_detail::make_card_instance(b, player, get(name));
        const int id = object.id;
        cards.insert(cards.begin() + static_cast<std::ptrdiff_t>(cards.size() / 2), std::move(object));
        return id;
    }
    std::vector<int> library_ids(int player) const {
        std::vector<int> ids;
        for (const auto& object : b.players[player].library) ids.push_back(object.identity.id);
        return ids;
    }
    bool offered(const library_search_view& view, int id) const {
        return std::any_of(view.options.begin(), view.options.end(), [&](const auto& option) {
            return option.object_id == id;
        });
    }
    bool in(const std::vector<card_instance>& objects, const std::string& name) const {
        return std::any_of(objects.begin(), objects.end(), [&](const auto& object) {
            return object.source.card_name == name;
        });
    }
};

void test_any_card_to_hand(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int target_card = f.library(0, "Tusked Charger");
    const int index = f.hand(0, "Archive Delve");
    f.b.players[0].mana.black = 1;
    f.b.players[0].mana.colorless = 1;
    CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
    const auto view = library_search_for(f.b, 0);
    CHECK(view && !view->may_decline && view->options.size() == f.b.players[0].library.size());
    if (!view) return;
    CHECK(!decline_library_search(f.b, 0, view->request_id));   // a mandatory search
    CHECK(!apply_game_action(f.b, {0, search_action{view->request_id, std::nullopt, true}}));
    const auto size = f.b.players[0].library.size();
    CHECK(apply_game_action(f.b, {0, search_action{view->request_id, target_card}}));
    CHECK(f.in(f.b.players[0].hand, "Tusked Charger") && f.b.players[0].library.size() == size - 1);
    CHECK(f.b.priority.stack.empty() && f.in(f.b.players[0].graveyard, "Archive Delve"));
}

void test_graveyard_destination(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int chosen = f.library(0, "Silt Compass");
    const int index = f.hand(0, "Ossuary Pull");
    f.b.players[0].mana.black = 1;
    CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
    const auto view = library_search_for(f.b, 0);
    CHECK(view && f.offered(*view, chosen));
    if (!view) return;
    CHECK(choose_library_card(f.b, 0, view->request_id, chosen));
    CHECK(f.in(f.b.players[0].graveyard, "Silt Compass") && !f.in(f.b.players[0].library, "Silt Compass"));
    CHECK(f.b.priority.stack.empty());
}

void test_library_top(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int sorcery = f.library(0, "Divination");
    const int creature = f.library(0, "Grizzly Bear");
    const int index = f.hand(0, "Stacked Omen");
    f.b.players[0].mana.blue = 1;
    CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
    const auto view = library_search_for(f.b, 0);
    CHECK(view && f.offered(*view, sorcery) && !f.offered(*view, creature));
    if (!view) return;
    for (const auto& option : view->options) {
        const auto location = engine_detail::locate_card(f.b, option.object_id);
        const auto& source = engine_detail::definition_at(f.b, *location);
        CHECK(source.has_type(card_type::instant) || source.has_type(card_type::sorcery));
    }
    const auto size = f.b.players[0].library.size();
    CHECK(!choose_library_card(f.b, 0, view->request_id, creature));
    CHECK(choose_library_card(f.b, 0, view->request_id, sorcery));
    const auto& library = f.b.players[0].library;
    // The card stays in the library (same object) and is now on top, above a shuffled library.
    CHECK(library.size() == size && library.back().id == sorcery);
    CHECK(f.b.priority.stack.empty());
    CHECK(engine_detail::draw_card(f.b, 0) && f.b.players[0].hand.back().source.card_name == "Divination");
}

void test_optional_search(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool decline : {true, false}) {
        fixture f(deck, all);
        const int cheap = f.library(0, "Ruin Ledger");        // {1}
        const int costly = f.library(0, "Echo Reservoir");    // {3}
        const int index = f.hand(0, "Tinkerer's Scout");
        f.b.players[0].mana.blue = 1;
        f.b.players[0].mana.colorless = 2;
        CHECK(play_card(f.b, 0, index));
        resolve_pending(f.b);
        const auto view = library_search_for(f.b, 0);
        CHECK(view && view->may_decline && f.offered(*view, cheap) && !f.offered(*view, costly));
        if (!view) continue;
        const auto before = f.library_ids(0);
        const auto rng = f.b.rng;
        if (decline) {
            CHECK(!apply_game_action(f.b, {0, search_action{view->request_id, cheap, true}}));
            CHECK(apply_game_action(f.b, {0, search_action{view->request_id, std::nullopt, true}}));
            // Not searching means no shuffle: the library order and the random state are untouched.
            CHECK(f.library_ids(0) == before && f.b.rng == rng);
            CHECK(!f.in(f.b.players[0].hand, "Ruin Ledger"));
        } else {
            CHECK(apply_game_action(f.b, {0, search_action{view->request_id, cheap}}));
            CHECK(f.in(f.b.players[0].hand, "Ruin Ledger"));
        }
        CHECK(!library_search_for(f.b, 0) && f.b.priority.stack.empty() && priority_player(f.b) == 0);
    }
}

// Each bad search row must stop the database from loading.
void test_loader_rejects_bad_searches() {
    struct bad_row { const char* sql; const char* reason; };
    const bad_row cases[] = {
        {"UPDATE card_effects SET search_filter = 'you_control' WHERE card_id = 51", "controller term"},
        {"UPDATE card_effects SET search_filter = 'tapped' WHERE card_id = 51", "tapped term"},
        {"UPDATE card_effects SET search_filter = 'instnat' WHERE card_id = 53", "unknown term"},
        {"UPDATE card_effects SET search_destination = 'battlefield' WHERE card_id = 53", "nonpermanents onto the battlefield"},
        {"UPDATE card_effects SET search_destination = 'battlefield' WHERE card_id = 51", "any card onto the battlefield"},
        {"UPDATE card_effects SET search_enters_tapped = 1 WHERE card_id = 52", "tapped into a graveyard"},
        {"UPDATE card_effects SET search_optional = 1 WHERE card_id = 43 AND position = 1", "search option on draw"},
        {"UPDATE card_effects SET search_filter = 'land' WHERE card_id = 43 AND position = 1", "search filter on draw"},
    };
    const std::filesystem::path copy = std::filesystem::temp_directory_path() / "card_game_search_test.db";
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
        if (!edited || !rejected) std::cout << "  bad search accepted: " << reason << "\n";
        CHECK(edited && rejected);
    }
    std::filesystem::remove(copy);
}
}

void run_search_filter_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Library search filters and destinations\n";
    test_any_card_to_hand(deck, all);
    test_graveyard_destination(deck, all);
    test_library_top(deck, all);
    test_optional_search(deck, all);
    test_loader_rejects_bad_searches();
}
