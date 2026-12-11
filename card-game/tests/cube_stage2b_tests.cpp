// Behaviour tests for the Stage 2 library search cube cards: the tutors, Entomb, the optional
// enters-the-battlefield searches and Islandcycling.
#include "abilities.h"
#include "game_actions.h"
#include "test_support.h"

const std::vector<std::string> cube_stage2b_cards_with_tests = {
    "Demonic Tutor", "Vampiric Tutor", "Imperial Seal", "Entomb", "Enlightened Tutor", "Mystical Tutor",
    "Spellseeker", "Trinket Mage", "Environmental Scientist", "Lórien Revealed",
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
    int library(int player, const std::string& name) {
        auto& cards = b.players[player].library;
        auto object = engine_detail::make_card_instance(b, player, get(name));
        const int id = object.id;
        cards.insert(cards.begin() + static_cast<std::ptrdiff_t>(cards.size() / 2), std::move(object));
        return id;
    }
    bool offered(int id) const {
        const auto view = library_search_for(b, 0);
        return view && std::any_of(view->options.begin(), view->options.end(), [&](const auto& option) {
            return option.object_id == id;
        });
    }
    int request() const { return library_search_for(b, 0) ? library_search_for(b, 0)->request_id : 0; }
    template <typename Zone>
    bool in(const Zone& objects, const std::string& name) const {
        return std::any_of(objects.begin(), objects.end(), [&](const auto& object) {
            return object.source.card_name == name;
        });
    }
};

void report(bool ok, const std::string& name, const char* what) {
    if (!ok) std::cout << "  " << name << ": " << what << "\n";
    CHECK(ok);
}

void test_demonic_tutor(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int wanted = f.library(0, "Black Lotus");
    const int index = f.hand(0, "Demonic Tutor");
    f.b.players[0].mana.black = 1;
    f.b.players[0].mana.colorless = 1;
    CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
    const auto view = library_search_for(f.b, 0);
    CHECK(view && !view->may_decline && view->options.size() == f.b.players[0].library.size());
    CHECK(choose_library_card(f.b, 0, f.request(), wanted));
    CHECK(f.in(f.b.players[0].hand, "Black Lotus") && !f.in(f.b.players[0].library, "Black Lotus"));
    CHECK(f.b.priority.stack.empty() && f.b.players[0].life == 20);
}

// Vampiric Tutor (instant) and Imperial Seal (sorcery): any card on top, and 2 life.
void test_top_tutors(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const std::string name : {"Vampiric Tutor", "Imperial Seal"}) {
        fixture f(deck, all);
        const int wanted = f.library(0, "Tusked Charger");
        const auto size = f.b.players[0].library.size();
        const int index = f.hand(0, name);
        f.b.players[0].mana.black = 1;
        CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
        report(f.offered(wanted) && !library_search_for(f.b, 0)->may_decline, name, "offers any card");
        CHECK(choose_library_card(f.b, 0, f.request(), wanted));
        const auto& library = f.b.players[0].library;
        report(library.size() == size && library.back().id == wanted, name, "puts the card on top");
        report(f.b.players[0].life == 18, name, "costs 2 life");
        CHECK(f.b.priority.stack.empty() && f.in(f.b.players[0].graveyard, name));
    }
    // Only the instant can be cast while a spell is on the stack.
    fixture f(deck, all);
    const int divination = f.hand(0, "Divination");
    f.b.players[0].mana.blue = 1;
    f.b.players[0].mana.colorless = 2;
    CHECK(play_card(f.b, 0, divination));
    const int seal = f.hand(0, "Imperial Seal");
    const int vampiric = f.hand(0, "Vampiric Tutor");
    f.b.players[0].mana.black = 1;
    CHECK(!play_card(f.b, 0, seal));
    CHECK(play_card(f.b, 0, vampiric));
}

void test_entomb(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int wanted = f.library(0, "Tusked Charger");
    const int index = f.hand(0, "Entomb");
    f.b.players[0].mana.black = 1;
    CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
    CHECK(f.offered(wanted) && choose_library_card(f.b, 0, f.request(), wanted));
    CHECK(f.in(f.b.players[0].graveyard, "Tusked Charger") && !f.in(f.b.players[0].library, "Tusked Charger"));
    CHECK(!f.in(f.b.players[0].hand, "Tusked Charger") && f.b.priority.stack.empty());
}

void test_type_tutors(const std::vector<card>& deck, const std::vector<card>& all) {
    struct tutor_case { const char* tutor; const char* found; const char* also_found; const char* third;
                        const char* not_found; };
    const tutor_case cases[] = {
        // An artifact creature counts; Quiet Lantern Ward is an original fixture enchantment.
        {"Enlightened Tutor", "Sol Ring", "Haywire Mite", "Quiet Lantern Ward", "Grizzly Bear"},
        {"Mystical Tutor", "Ancestral Recall", "Divination", "Night's Whisper", "Sol Ring"},
    };
    for (const auto& [tutor, found, also_found, third, not_found] : cases) {
        fixture f(deck, all);
        const int wanted = f.library(0, found);
        const int other = f.library(0, also_found);
        const int another = f.library(0, third);
        const int excluded = f.library(0, not_found);
        const auto size = f.b.players[0].library.size();
        const int index = f.hand(0, tutor);
        f.b.players[0].mana.white = f.b.players[0].mana.blue = 1;
        CHECK(play_card(f.b, 0, index) && pass_pair(f.b));
        report(f.offered(wanted) && f.offered(other) && f.offered(another) && !f.offered(excluded), tutor,
               "card choices");
        CHECK(!choose_library_card(f.b, 0, f.request(), excluded));
        CHECK(choose_library_card(f.b, 0, f.request(), wanted));
        report(f.b.players[0].library.size() == size && f.b.players[0].library.back().id == wanted, tutor,
               "puts the card on top");
        CHECK(f.b.priority.stack.empty() && f.b.players[0].life == 20);
    }
}

// Spellseeker, Trinket Mage and Environmental Scientist: "you may search" when they enter.
void test_enter_searches(const std::vector<card>& deck, const std::vector<card>& all) {
    struct search_case { const char* creature; const char* found; const char* also; const char* too_big; };
    const search_case cases[] = {
        {"Spellseeker", "Counterspell", "Night's Whisper", "Divination"},      // mana value 2 / 3
        {"Trinket Mage", "Sol Ring", "Black Lotus", "Mind Stone"},             // 1 / 2
        {"Environmental Scientist", "Mountain", "Forest", "Cinderbank Road"},  // basic / nonbasic land
    };
    for (const auto& [creature, found, also, too_big] : cases) {
        for (const bool decline : {false, true}) {
            fixture f(deck, all);
            const int wanted = f.library(0, found);
            const int also_found = f.library(0, also);
            const int excluded = f.library(0, too_big);
            const int index = f.hand(0, creature);
            f.b.players[0].mana.blue = f.b.players[0].mana.green = 1;
            f.b.players[0].mana.colorless = 2;
            CHECK(play_card(f.b, 0, index));
            resolve_pending(f.b);
            const auto view = library_search_for(f.b, 0);
            report(view && view->may_decline, creature, "the search is optional");
            report(f.offered(wanted) && f.offered(also_found) && !f.offered(excluded), creature, "card choices");
            const auto hand_size = f.b.players[0].hand.size();
            std::vector<int> order;
            for (const auto& object : f.b.players[0].library) order.push_back(object.id);
            if (decline) {
                CHECK(apply_game_action(f.b, {0, search_action{f.request(), std::nullopt, true}}));
                std::vector<int> after;
                for (const auto& object : f.b.players[0].library) after.push_back(object.id);
                report(after == order && f.b.players[0].hand.size() == hand_size, creature,
                       "declining skips the shuffle");
            } else {
                CHECK(choose_library_card(f.b, 0, f.request(), wanted));
                report(f.b.players[0].hand.size() == hand_size + 1 && f.b.players[0].hand.back().id != 0 &&
                       f.b.players[0].hand.back().source.card_name == found, creature, "finds the card");
            }
            CHECK(f.b.priority.stack.empty() && f.in(f.b.players[0].battlefield, creature));
        }
    }
}

void test_lorien_revealed(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto hand_size = f.b.players[0].hand.size();
    const int index = f.hand(0, "Lórien Revealed");
    f.b.players[0].mana.blue = 2;
    f.b.players[0].mana.colorless = 3;
    CHECK(cast_and_resolve(f.b, 0, index));
    CHECK(f.b.players[0].hand.size() == hand_size + 3 && f.in(f.b.players[0].graveyard, "Lórien Revealed"));

    // Islandcycling {1}: any card with the Island subtype, such as a dual land.
    fixture g(deck, all);
    const int island = g.library(0, "Underground Sea");
    const int other = g.library(0, "Badlands");
    const int cycled = g.hand(0, "Lórien Revealed");
    const int card_id = g.b.players[0].hand[cycled].id;
    CHECK(!activate_ability(g.b, 0, card_id, 1));
    g.b.players[0].mana.colorless = 1;
    CHECK(activate_ability(g.b, 0, card_id, 1));
    CHECK(g.in(g.b.players[0].graveyard, "Lórien Revealed"));
    resolve_pending(g.b);
    CHECK(g.offered(island) && !g.offered(other) && !library_search_for(g.b, 0)->may_decline);
    CHECK(choose_library_card(g.b, 0, g.request(), island));
    CHECK(g.in(g.b.players[0].hand, "Underground Sea") && g.b.priority.stack.empty());
}
}

void run_cube_stage2b_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube Stage 2 library search cards\n";
    test_demonic_tutor(deck, all);
    test_top_tutors(deck, all);
    test_entomb(deck, all);
    test_type_tutors(deck, all);
    test_enter_searches(deck, all);
    test_lorien_revealed(deck, all);
}
