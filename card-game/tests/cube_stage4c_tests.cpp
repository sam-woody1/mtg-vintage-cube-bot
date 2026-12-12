// Behaviour tests for the Stage 4 part 3 cube cards: mass effects, wheels and turns.
#include "game_actions.h"
#include "permanent_choice.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage4c_cards_with_tests = {
    "Upheaval", "Timetwister", "Time Spiral", "Memory Jar", "Mana Drain", "Time Walk", "Time Warp"};

namespace {
target spell(int id) {
    target t;
    t.stack_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int count(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    int cards_of(int player) const {
        const auto& p = b.players[player];
        return static_cast<int>(p.hand.size() + p.graveyard.size() + p.library.size() + p.battlefield.size());
    }
    void next_turn() {
        b.players[0].hand.clear();
        b.players[1].hand.clear();
        advance_to(b, turn_step::cleanup);
        advance_to(b, turn_step::upkeep);
    }
};

void test_upheaval(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Upheaval";
    fixture f(deck, all);
    set_hand(f.b, 0, {});
    set_hand(f.b, 1, {});
    f.field(0, "Grizzly Bear");
    f.field(0, "Forest");
    f.field(1, "Sol Ring");
    f.field(1, "Mountain");
    CHECK(f.cast(name, pool_of(0, 2, 0, 0, 0, 4)));
    report(f.b.players[0].battlefield.empty() && f.b.players[1].battlefield.empty(), name, "every permanent, lands too");
    report(f.b.players[0].hand.size() == 2 && f.count(f.b.players[1].hand, "Sol Ring") == 1 &&
               f.count(f.b.players[1].hand, "Mountain") == 1,
           name, "to their owners' hands");
}

void test_wheels(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const std::string name : {"Timetwister", "Time Spiral"}) {
        fixture f(deck, all);
        add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        add_to_graveyard(f.b, 1, f.get("Mountain"));
        const bool spiral = name == "Time Spiral";
        std::vector<int> lands;
        for (int i = 0; i < 7; ++i) {
            lands.push_back(f.field(0, "Forest"));
            find_permanent(f.b, lands.back())->tapped = true;
        }
        const int creature = f.field(0, "Eternal Witness");
        find_permanent(f.b, creature)->tapped = true;
        const int before[2] = {f.cards_of(0), f.cards_of(1)};
        CHECK(f.cast(name, spiral ? pool_of(0, 2, 0, 0, 0, 4) : pool_of(0, 1, 0, 0, 0, 2)));
        bool shuffled = true;
        for (int p = 0; p < 2; ++p)
            shuffled = shuffled && f.b.players[p].hand.size() == 7 && f.b.players[p].graveyard.size() == (p == 0 && !spiral ? 1u : 0u) &&
                       f.cards_of(p) == before[p] + (p == 0 && !spiral ? 1 : 0);
        report(shuffled, name, "hands and graveyards shuffled in; each draws seven");
        if (!spiral) {
            report(f.count(f.b.players[0].graveyard, name) == 1, name, "then into its owner's graveyard");
            continue;
        }
        // "You untap up to six lands": the choice comes last.
        if (const auto view = permanent_choice_for(f.b, 0)) {
            std::vector<int> six(lands.begin(), lands.begin() + 6);
            CHECK(!choose_permanents(f.b, 0, view->request_id, lands));
            std::vector<int> with_creature(lands.begin(), lands.begin() + 5);
            with_creature.push_back(creature);
            report(!choose_permanents(f.b, 0, view->request_id, with_creature), name, "only lands");
            CHECK(choose_permanents(f.b, 0, view->request_id, six));
        } else {
            CHECK(false);
        }
        resolve_pending(f.b);
        const auto untapped = std::count_if(lands.begin(), lands.end(), [&](int id) { return !find_permanent(f.b, id)->tapped; });
        report(untapped == 6, name, "untaps up to six lands");
        report(f.count(f.b.exile, name) == 1 && f.count(f.b.players[0].graveyard, name) == 0, name, "exiles itself");
    }
}

void test_memory_jar(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Memory Jar";
    fixture f(deck, all);
    set_hand(f.b, 0, {f.get("Grizzly Bear")});
    set_hand(f.b, 1, {f.get("Divination"), f.get("Mountain")});
    const int jar = f.field(0, name);
    CHECK(apply_game_action(f.b, {0, activate_action{jar, 1, {}, {}}}));
    resolve_pending(f.b);
    report(!find_permanent(f.b, jar) && f.count(f.b.players[0].graveyard, name) == 1, name, "{T}, sacrifice it");
    report(f.b.exile.size() == 3 && std::all_of(f.b.exile.begin(), f.b.exile.end(), [](const auto& each) { return each.face_down; }),
           name, "hands exiled face down");
    report(f.b.players[0].hand.size() == 7 && f.b.players[1].hand.size() == 7, name, "each draws seven");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(f.b.exile.empty() && f.b.players[0].hand.size() == 1 && f.b.players[1].hand.size() == 2 &&
               f.count(f.b.players[1].hand, "Divination") == 1,
           name, "at the next end step: discard, then the old hands return");
    report(f.b.players[1].graveyard.size() == 7, name, "the seven drawn are discarded");
}

void test_mana_drain(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mana Drain";
    fixture f(deck, all);
    f.b.players[0].hand.clear();
    f.b.players[1].hand.clear();
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::main1);
    const int theirs = f.start(1, "Sheoldred, the Apocalypse", pool_of(0, 0, 2, 0, 0, 2));   // mana value 4
    CHECK(theirs && pass_priority(f.b, 1));
    const int index = put_in_hand(f.b, 0, f.get(name));
    f.b.players[0].mana = pool_of(0, 2, 0, 0, 0, 0);
    CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {spell(theirs)}, {}}}));
    resolve_pending(f.b);
    report(f.count(f.b.players[1].graveyard, "Sheoldred, the Apocalypse") == 1, name, "counters target spell");
    advance_to(f.b, turn_step::main2);
    resolve_pending(f.b);
    report(f.b.players[0].mana.colorless == 0 && f.b.players[1].mana.colorless == 0, name, "not in their main phase");
    f.b.players[1].hand.clear();
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(f.b.active_player == 0 && f.b.players[0].mana.colorless == 4, name,
           "your next main phase: {C} equal to its mana value");
}

void test_extra_turns(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        const std::string name = "Time Walk";
        fixture f(deck, all);
        CHECK(f.cast(name, pool_of(0, 1, 0, 0, 0, 1)));
        f.next_turn();
        report(f.b.active_player == 0, name, "you take the next turn");
        f.next_turn();
        report(f.b.active_player == 1, name, "then the opponent");
    }
    {
        const std::string name = "Time Warp";
        fixture f(deck, all);
        CHECK(f.cast(name, pool_of(0, 2, 0, 0, 0, 3), {target{0, -1}}));
        f.next_turn();
        report(f.b.active_player == 0, name, "target player (you) takes the next turn");
        fixture g(deck, all);
        CHECK(g.cast(name, pool_of(0, 2, 0, 0, 0, 3), {target{1, -1}}));
        g.next_turn();
        g.next_turn();
        report(g.b.active_player == 1, name, "an opponent can take two turns in a row");
        g.next_turn();
        report(g.b.active_player == 0, name, "then the usual order");
    }
}
}

void run_cube_stage4c_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 4 part 3\n";
    test_upheaval(deck, all);
    test_wheels(deck, all);
    test_memory_jar(deck, all);
    test_mana_drain(deck, all);
    test_extra_turns(deck, all);
}
