#include "effects.h"
#include "game_actions.h"
#include "test_support.h"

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
            return object.source->card_name == name;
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
    CHECK(!optional_choice_for(f.b, 0));
    const auto view = library_search_for(f.b, 0);
    CHECK(view && view->options.size() == f.b.players[0].library.size());
    if (!view) return;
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
    const int physical = engine_detail::identity_at(f.b, *engine_detail::locate_card(f.b, sorcery)).id;
    CHECK(choose_library_card(f.b, 0, view->request_id, sorcery));
    const auto& library = f.b.players[0].library;
    CHECK(library.size() == size && library.back().identity.id == physical);
    CHECK(f.b.priority.stack.empty());
    CHECK(engine_detail::draw_card(f.b, 0) && f.b.players[0].hand.back().source->card_name == "Divination");
}

void test_optional_search(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool decline : {true, false}) {
        fixture f(deck, all);
        const int cheap = f.library(0, "Ruin Ledger");
        const int costly = f.library(0, "Echo Reservoir");
        const int index = f.hand(0, "Tinkerer's Scout");
        f.b.players[0].mana.blue = 1;
        f.b.players[0].mana.colorless = 2;
        CHECK(play_card(f.b, 0, index));
        resolve_pending(f.b);
        const auto ask = optional_choice_for(f.b, 0);
        CHECK(ask && ask->source_name == "Tinkerer's Scout" && ask->action == "search_library");
        CHECK(current_decision(f.b).kind == decision_kind::optional_choice && !optional_choice_for(f.b, 1));
        CHECK(!library_search_for(f.b, 0) && priority_player(f.b) == -1);
        if (!ask) continue;
        CHECK(!choose_optional(f.b, 1, ask->request_id, true));
        CHECK(!choose_optional(f.b, 0, ask->request_id + 1, true));
        const auto before = f.library_ids(0);
        const auto rng = f.b.rng;
        if (decline) {
            CHECK(apply_game_action(f.b, {0, optional_action{ask->request_id, false}}));
            CHECK(f.library_ids(0) == before && f.b.rng == rng);
            CHECK(!f.in(f.b.players[0].hand, "Ruin Ledger") && !library_search_for(f.b, 0));
        } else {
            CHECK(apply_game_action(f.b, {0, optional_action{ask->request_id, true}}));
            const auto view = library_search_for(f.b, 0);
            CHECK(view && f.offered(*view, cheap) && !f.offered(*view, costly));
            if (!view) continue;
            CHECK(apply_game_action(f.b, {0, search_action{view->request_id, cheap}}));
            CHECK(f.in(f.b.players[0].hand, "Ruin Ledger"));
        }
        CHECK(!library_search_for(f.b, 0) && f.b.priority.stack.empty() && priority_player(f.b) == 0);
    }
}

void test_target_controller_search(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const int owner : {1, 0}) {
        for (const bool accept : {true, false}) {
            fixture f(deck, all);
            const int bear = f.b.players[owner].battlefield[put_on_battlefield(f.b, owner, f.get("Grizzly Bear"))].id;
            const int forest = f.library(owner, "Forest");
            const int mine = f.library(0, "Forest");
            const auto other_library = f.library_ids(1 - owner);
            const auto field = f.b.players[owner].battlefield.size();
            const int index = f.hand(0, "Waystone Banishment");
            f.b.players[0].mana.white = 1;
            target creature;
            creature.permanent_id = bear;
            CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {creature}, {}}}));
            resolve_pending(f.b);
            CHECK(!find_permanent(f.b, bear) && f.in(f.b.exile, "Grizzly Bear"));
            const auto ask = optional_choice_for(f.b, owner);
            CHECK(ask && ask->action == "search_library");
            CHECK(!optional_choice_for(f.b, 1 - owner));
            if (!ask) continue;
            CHECK(!choose_optional(f.b, 1 - owner, ask->request_id, true));
            const auto before = f.library_ids(owner);
            CHECK(apply_game_action(f.b, {owner, optional_action{ask->request_id, accept}}));
            if (!accept) {
                CHECK(f.library_ids(owner) == before && !library_search_for(f.b, owner));
                CHECK(f.b.players[owner].battlefield.size() == field - 1);
            } else {
                CHECK(!library_search_for(f.b, 1 - owner));
                const auto view = library_search_for(f.b, owner);
                CHECK(view && f.offered(*view, forest) && !f.offered(*view, bear));
                if (!view) continue;
                for (const auto& option : view->options) {
                    const auto location = engine_detail::locate_card(f.b, option.object_id);
                    CHECK(location && location->player == owner);
                    if (owner == 1) CHECK(option.object_id != mine);
                }
                CHECK(!choose_library_card(f.b, 1 - owner, view->request_id, forest));
                CHECK(apply_game_action(f.b, {owner, search_action{view->request_id, forest}}));
                const permanent* land = &f.b.players[owner].battlefield.back();
                CHECK(land->source->card_name == "Forest" && !engine_detail::locate_card(f.b, forest));
                CHECK(land && land->controller == owner && land->tapped);
                CHECK(f.b.players[owner].battlefield.size() == field);
            }
            CHECK(f.library_ids(1 - owner) == other_library);
            CHECK(f.b.priority.stack.empty() && f.in(f.b.players[0].graveyard, "Waystone Banishment"));
        }
    }
}

void test_loader_rejects_bad_searches() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET search_filter = 'you_control' WHERE card_id = 51", "controller term"},
        {"UPDATE card_effects SET search_filter = 'tapped' WHERE card_id = 51", "tapped term"},
        {"UPDATE card_effects SET search_filter = 'instnat' WHERE card_id = 53", "unknown term"},
        {"UPDATE card_effects SET search_destination = 'battlefield' WHERE card_id = 53", "nonpermanents onto the battlefield"},
        {"UPDATE card_effects SET search_destination = 'battlefield' WHERE card_id = 51", "any card onto the battlefield"},
        {"UPDATE card_effects SET search_enters_tapped = 1 WHERE card_id = 52", "tapped into a graveyard"},
        {"UPDATE card_effects SET search_filter = 'land' WHERE card_id = 43 AND position = 1", "search filter on draw"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 191 AND position = 2", "opponent searches"},
        {"UPDATE card_effects SET target = 'target_controller' WHERE card_id = 51", "no earlier target"},
    };
    expect_rejected_rows(cases, "bad search");
}
}

void run_search_filter_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Library search filters and destinations\n";
    test_any_card_to_hand(deck, all);
    test_graveyard_destination(deck, all);
    test_library_top(deck, all);
    test_optional_search(deck, all);
    test_target_controller_search(deck, all);
    test_loader_rejects_bad_searches();
}
