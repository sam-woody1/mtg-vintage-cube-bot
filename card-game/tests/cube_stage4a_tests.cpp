// Behaviour tests for the Stage 4 part 1 cube cards: linked exile (Portable Hole, Deep-Cavern Bat,
// Tidehollow Sculler) and the Baubles' draws at the next turn's upkeep.
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "optional_choice.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage4a_cards_with_tests = {
    "Portable Hole", "Deep-Cavern Bat", "Mishra's Bauble", "Urza's Bauble", "Tidehollow Sculler"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
const target opponent{1, -1};
const target me{0, -1};

struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        const int id = b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
        find_permanent(b, id)->summoning_sick = false;
        return id;
    }
    std::vector<int> hand(int player, const std::vector<std::string>& names) {
        std::vector<card> cards;
        for (const auto& name : names) cards.push_back(get(name));
        return set_hand(b, player, cards);
    }
    // Casts from player 0's hand; the spell resolves and its enters trigger waits.
    bool cast(const std::string& name, const mana_pool& pool) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return play_card(b, 0, index, {}) && pass_pair(b);
    }
    bool aim(std::vector<target> targets) {
        const bool ok = apply_game_action(b, {0, trigger_action{0, std::move(targets)}});
        resolve_pending(b, true);
        return ok;
    }
    int first(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int count(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    bool pick(const std::vector<int>& ids) {
        const auto view = hand_choice_for(b, 0);
        const bool ok = view && choose_hand_cards(b, 0, view->request_id, ids);
        resolve_pending(b, true);
        return ok;
    }
    bool answer(bool accept) {
        const auto ask = optional_choice_for(b, 0);
        const bool ok = ask && apply_game_action(b, {0, optional_action{ask->request_id, accept}});
        resolve_pending(b, true);
        return ok;
    }
    // Leaves the battlefield; its own leaves trigger, if any, resolves.
    void remove(int id) {
        engine_detail::move_card(b, id, {zone::graveyard});
        engine_detail::grant_priority(b, 0);
        resolve_pending(b, true);
    }
};

void test_portable_hole(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Portable Hole";
    fixture f(deck, all);
    const int cheap = f.field(1, "Sol Ring");
    const int costly = f.field(1, "Eternal Witness");   // mana value 3
    const int land = f.field(1, "Mountain");
    const int mine = f.field(0, "Grizzly Bear");
    CHECK(f.cast(name, pool_of(1, 0, 0, 0, 0, 0)));
    report(!apply_game_action(f.b, {0, trigger_action{0, {at(costly)}}}), name, "mana value 2 or less");
    report(!apply_game_action(f.b, {0, trigger_action{0, {at(land)}}}), name, "nonland");
    report(!apply_game_action(f.b, {0, trigger_action{0, {at(mine)}}}), name, "an opponent's permanent");
    CHECK(f.aim({at(cheap)}));
    report(!find_permanent(f.b, cheap) && f.count(f.b.exile, "Sol Ring") == 1, name, "exiles it");
    f.remove(f.first(0, name));
    report(f.first(1, "Sol Ring") != 0 && f.b.exile.empty(), name, "returns it when the Hole leaves");
}

void test_deep_cavern_bat(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Deep-Cavern Bat";
    {
        fixture f(deck, all);
        const auto hand = f.hand(1, {"Grizzly Bear", "Mountain", "Divination"});
        CHECK(f.cast(name, pool_of(0, 0, 1, 0, 0, 1)));
        resolve_pending(f.b, true);
        const int bat = f.first(0, name);
        report(find_permanent(f.b, bat) && current_has_keyword(f.b, *find_permanent(f.b, bat), keyword::flying) &&
                   current_has_keyword(f.b, *find_permanent(f.b, bat), keyword::lifelink),
               name, "flying, lifelink");
        report(known_hand_cards(f.b, 0) == hand, name, "looks at the hand");
        CHECK(f.answer(true));
        report(!f.pick({hand[1]}), name, "a nonland card");
        CHECK(f.pick({hand[0]}));
        report(f.count(f.b.exile, "Grizzly Bear") == 1 && f.b.players[1].hand.size() == 2, name, "exiles it");
        f.remove(bat);
        report(f.count(f.b.players[1].hand, "Grizzly Bear") == 1 && f.b.exile.empty(), name,
               "back to the hand when the Bat leaves");
    }
    {
        fixture f(deck, all);
        const auto hand = f.hand(1, {"Grizzly Bear"});
        CHECK(f.cast(name, pool_of(0, 0, 1, 0, 0, 1)));
        resolve_pending(f.b, true);
        CHECK(f.answer(false));
        report(known_hand_cards(f.b, 0) == hand && f.b.exile.empty() && f.b.players[1].hand.size() == 1, name,
               "may exile nothing, still looks");
    }
}

void test_baubles(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const std::string name : {"Mishra's Bauble", "Urza's Bauble"}) {
        fixture f(deck, all);
        const auto theirs = f.hand(1, {"Grizzly Bear", "Mountain"});
        const int bauble = f.field(0, name);
        const int top = f.b.players[1].library.back().id;
        const auto mine = f.b.players[0].hand.size();
        CHECK(apply_game_action(f.b, {0, activate_action{bauble, 1, {opponent}, {}}}));
        report(!find_permanent(f.b, bauble) && f.count(f.b.players[0].graveyard, name) == 1, name,
               "{T}, sacrifice it");
        resolve_pending(f.b, true);
        if (name == "Mishra's Bauble") {
            report(known_library_cards(f.b, 0, 1) == std::vector<int>{top} && known_hand_cards(f.b, 0).empty(), name,
                   "sees the top of the library");
        } else {
            const auto seen = known_hand_cards(f.b, 0);
            report(seen.size() == 1 && std::find(theirs.begin(), theirs.end(), seen[0]) != theirs.end() &&
                       known_library_cards(f.b, 0, 1).empty(),
                   name, "sees one card at random");
        }
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b, true);
        report(f.b.players[0].hand.size() == mine, name, "no draw this turn");
        advance_to(f.b, turn_step::upkeep);
        resolve_pending(f.b, true);
        report(f.b.active_player == 1 && f.b.players[0].hand.size() == mine + 1, name,
               "you draw at the next turn's upkeep");
    }
    fixture f(deck, all);   // "target player": you may look at your own
    const int bauble = f.field(0, "Mishra's Bauble");
    const int top = f.b.players[0].library.back().id;
    CHECK(apply_game_action(f.b, {0, activate_action{bauble, 1, {me}, {}}}));
    resolve_pending(f.b, true);
    report(known_library_cards(f.b, 0, 0) == std::vector<int>{top}, "Mishra's Bauble", "your own library");
}

void test_tidehollow_sculler(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tidehollow Sculler";
    {
        fixture f(deck, all);
        const auto hand = f.hand(1, {"Grizzly Bear", "Mountain", "Divination"});
        CHECK(f.cast(name, pool_of(1, 0, 1, 0, 0, 0)));
        resolve_pending(f.b, true);
        report(current_decision(f.b).player == 0 && known_hand_cards(f.b, 0) == hand, name, "reveals; you choose");
        report(!f.pick({hand[1]}), name, "a nonland card");
        CHECK(f.pick({hand[2]}));
        report(f.count(f.b.exile, "Divination") == 1, name, "exiles it");
        f.remove(f.first(0, name));
        report(f.count(f.b.players[1].hand, "Divination") == 1 && f.b.exile.empty(), name,
               "returns it to its owner's hand when it leaves");
    }
    {   // Leaves in response to its enters trigger: the card is exiled for good.
        fixture f(deck, all);
        f.hand(1, {"Divination"});
        CHECK(f.cast(name, pool_of(1, 0, 1, 0, 0, 0)));
        f.remove(f.first(0, name));
        resolve_pending(f.b, true);
        report(f.count(f.b.exile, "Divination") == 1 && f.b.players[1].hand.empty(), name,
               "leaving first exiles the card for good");
    }
}
}

void run_cube_stage4a_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 4 part 1\n";
    test_portable_hole(deck, all);
    test_deep_cavern_bat(deck, all);
    test_baubles(deck, all);
    test_tidehollow_sculler(deck, all);
}
