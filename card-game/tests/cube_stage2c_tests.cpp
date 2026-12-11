// Behaviour tests for the Stage 2 library look cube cards: the surveil lands, Preordain, Ponder,
// Stock Up and Sensei's Divining Top.
#include "abilities.h"
#include "game_actions.h"
#include "mana_abilities.h"
#include "test_support.h"

#include <set>

const std::vector<std::string> cube_stage2c_cards_with_tests = {
    "Meticulous Archive", "Undercity Sewers", "Raucous Theater", "Commercial District", "Lush Portico",
    "Shadowy Backstreet", "Thundering Falls", "Underground Mortuary", "Elegant Parlor", "Hedge Maze",
    "Preordain", "Ponder", "Stock Up", "Sensei's Divining Top",
};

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
    int on_top(const std::string& name) {
        b.players[0].library.push_back(engine_detail::make_card_instance(b, 0, get(name)));
        return b.players[0].library.back().id;
    }
    const std::vector<card_instance>& library() const { return b.players[0].library; }
    int from_top(std::size_t depth) const { return library()[library().size() - 1 - depth].id; }
    std::vector<int> look_ids() const {
        std::vector<int> ids;
        if (const auto view = library_look_for(b, 0))
            for (const auto& each : view->cards) ids.push_back(each.object_id);
        return ids;
    }
    bool choose(const library_look_choice& choice) {
        const auto view = library_look_for(b, 0);
        return view && choose_library_look(b, 0, view->request_id, choice);
    }
};

void report(bool ok, const std::string& name, const char* what) {
    if (!ok) std::cout << "  " << name << ": " << what << "\n";
    CHECK(ok);
}

std::string colors_made(const mana_ability& ability) {
    std::string result;
    for (const auto& option : ability.options) {
        if (option.w_cost) result += 'W';
        if (option.u_cost) result += 'U';
        if (option.b_cost) result += 'B';
        if (option.r_cost) result += 'R';
        if (option.g_cost) result += 'G';
    }
    std::sort(result.begin(), result.end());
    return result;
}

void test_surveil_lands(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> lands[] = {
        {"Meticulous Archive", "UW"}, {"Undercity Sewers", "BU"}, {"Raucous Theater", "BR"},
        {"Commercial District", "GR"}, {"Lush Portico", "GW"}, {"Shadowy Backstreet", "BW"},
        {"Thundering Falls", "RU"}, {"Underground Mortuary", "BG"}, {"Elegant Parlor", "RW"},
        {"Hedge Maze", "GU"},
    };
    for (const auto& [name, pair] : lands) {
        for (const bool to_graveyard : {true, false}) {
            fixture f(deck, all);
            const int top = f.on_top("Grizzly Bear");
            const int index = f.hand(0, name);
            CHECK(play_card(f.b, 0, index));
            const auto& land = f.b.players[0].battlefield.back();
            report(land.source.card_name == name && land.tapped, name, "enters tapped");
            const auto abilities = mana_abilities_of(f.b, land);
            report(abilities.size() == 1 && colors_made(abilities.front()) == pair, name, "taps for its two colors");
            resolve_pending(f.b);
            report((f.look_ids() == std::vector<int>{top}), name, "surveils 1 as it enters");
            CHECK(!f.choose({{}, {top}}));   // surveil has no bottom
            if (to_graveyard) {
                CHECK(f.choose({{}, {}, {top}}));
                const auto& graveyard = f.b.players[0].graveyard;
                report(!graveyard.empty() && graveyard.back().source.card_name == "Grizzly Bear", name,
                       "into the graveyard");
            } else {
                CHECK(f.choose({{top}}));
                report(f.from_top(0) == top, name, "stays on top");
            }
            CHECK(f.b.priority.stack.empty() && priority_player(f.b) == 0);
        }
    }
}

void test_preordain(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int third = f.on_top("Ruin Ledger");
    const int second = f.on_top("Divination");
    const int first = f.on_top("Grizzly Bear");
    const int index = f.hand(0, "Preordain");
    f.b.players[0].mana.blue = 1;
    CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
    CHECK((f.look_ids() == std::vector<int>{first, second}));   // scry 2, not 3
    CHECK(!f.choose({{first}, {}, {second}}));
    CHECK(f.choose({{}, {first, second}}));
    // Both went to the bottom, so the draw is the third card.
    CHECK(f.b.players[0].hand.back().source.card_name == "Ruin Ledger" && f.library().front().id == second);
    CHECK(std::none_of(f.library().begin(), f.library().end(), [&](const auto& c) { return c.id == third; }));
    CHECK(f.b.priority.stack.empty());
}

void test_ponder(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool shuffle : {false, true}) {
        fixture f(deck, all);
        const int third = f.on_top("Ruin Ledger");
        const int second = f.on_top("Divination");
        const int first = f.on_top("Grizzly Bear");
        const auto size = f.library().size();
        const int index = f.hand(0, "Ponder");
        f.b.players[0].mana.blue = 1;
        CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
        CHECK((f.look_ids() == std::vector<int>{first, second, third}));
        CHECK(!f.choose({{third, second}, {first}}));   // all of them go back on top
        const auto rng = f.b.rng;
        CHECK(f.choose({{third, first, second}, {}, {}, {}, shuffle}));
        CHECK(f.library().size() == size - 1 && f.b.priority.stack.empty());
        if (shuffle) {
            CHECK(f.b.rng != rng);
        } else {
            // Ruin Ledger was put on top and drawn; Grizzly Bear is next.
            CHECK(f.b.players[0].hand.back().source.card_name == "Ruin Ledger" && f.from_top(0) == first &&
                  f.from_top(1) == second);
        }
    }
}

void test_stock_up(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    std::vector<int> top;
    for (const char* name : {"Tusked Charger", "Mountain", "Ruin Ledger", "Divination", "Grizzly Bear"})
        top.insert(top.begin(), f.on_top(name));   // top.front() is the top card
    const auto hand_size = f.b.players[0].hand.size();
    const int index = f.hand(0, "Stock Up");
    f.b.players[0].mana.blue = 1;
    f.b.players[0].mana.colorless = 2;
    CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
    CHECK(f.look_ids() == top);
    const auto view = library_look_for(f.b, 0);
    CHECK(view && view->must_take == 2);
    CHECK(!f.choose({{}, {top[1], top[2], top[3], top[4]}, {}, {top[0]}}));      // exactly two
    CHECK(!f.choose({{top[2]}, {top[3], top[4]}, {}, {top[0], top[1]}}));        // the rest go to the bottom
    CHECK(f.choose({{}, {top[4], top[2], top[3]}, {}, {top[0], top[1]}}));
    CHECK(f.b.players[0].hand.size() == hand_size + 2);
    // Bottom, top down as chosen: Tusked Charger, Ruin Ledger, then Mountain at the very bottom.
    CHECK(f.library()[0].id == top[3] && f.library()[1].id == top[2] && f.library()[2].id == top[4]);
}

void test_divining_top(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int third = f.on_top("Ruin Ledger");
    const int second = f.on_top("Divination");
    const int first = f.on_top("Grizzly Bear");
    const int top = f.b.players[0].battlefield[put_on_battlefield(f.b, 0, f.get("Sensei's Divining Top"))].id;
    CHECK(!activate_ability(f.b, 0, top, 1));   // {1}
    f.b.players[0].mana.colorless = 2;
    CHECK(activate_ability(f.b, 0, top, 1));
    resolve_pending(f.b);
    CHECK((f.look_ids() == std::vector<int>{first, second, third}));
    CHECK(!f.choose({{second, first, third}, {}, {}, {}, true}));   // no shuffle
    CHECK(f.choose({{third, second, first}}));
    CHECK(f.from_top(0) == third && !find_permanent(f.b, top)->tapped);
    // It doesn't tap, so it can be activated again.
    CHECK(activate_ability(f.b, 0, top, 1));
    resolve_pending(f.b);
    CHECK(f.choose({f.look_ids()}));

    // {T}: Draw a card, then put this artifact on top of its owner's library.
    const auto hand_size = f.b.players[0].hand.size();
    CHECK(activate_ability(f.b, 0, top, 2));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == hand_size + 1 && f.b.players[0].hand.back().source.card_name == "Ruin Ledger");
    CHECK(!find_permanent(f.b, top) && f.library().back().source.card_name == "Sensei's Divining Top");
    CHECK(f.b.priority.stack.empty());
}
}

void run_cube_stage2c_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube Stage 2 library look cards\n";
    test_surveil_lands(deck, all);
    test_preordain(deck, all);
    test_ponder(deck, all);
    test_stock_up(deck, all);
    test_divining_top(deck, all);
}
