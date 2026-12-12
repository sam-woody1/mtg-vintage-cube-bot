// Behaviour tests for the Stage 4 part 5 cube cards: Stage 3 stragglers.
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage4e_cards_with_tests = {"Parallax Wave", "Flitterwing Nuisance"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int cast(const std::string& name, const mana_pool& pool) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {}, {}}})) return 0;
        resolve_pending(b);
        for (const auto& each : b.players[0].battlefield)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    bool on_battlefield(int player, const std::string& name) const {
        const auto& field = b.players[player].battlefield;
        return std::any_of(field.begin(), field.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
};

void test_parallax_wave(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Parallax Wave";
    {
        fixture f(deck, all);
        const int wave = f.cast(name, pool_of(2, 0, 0, 0, 0, 3));
        report(f.counters(wave, "fade") == 5, name, "fading 5: enters with five fade counters");
        f.field(1, "Grizzly Bear");
        const int bear = f.b.players[1].battlefield.back().id;
        f.field(0, "Eternal Witness");
        const int witness = f.b.players[0].battlefield.back().id;
        CHECK(apply_game_action(f.b, {0, activate_action{wave, 1, {at(bear)}, {}}}));
        resolve_pending(f.b);
        CHECK(apply_game_action(f.b, {0, activate_action{wave, 1, {at(witness)}, {}}}));
        resolve_pending(f.b);
        report(!f.on_battlefield(1, "Grizzly Bear") && !f.on_battlefield(0, "Eternal Witness") &&
                   f.counters(wave, "fade") == 3,
               name, "remove a fade counter: exile target creature");
        const int ring = f.field(1, "Sol Ring");
        report(!apply_game_action(f.b, {0, activate_action{wave, 1, {at(ring)}, {}}}) && f.counters(wave, "fade") == 3,
               name, "only a creature");
        f.next_upkeep_of(0);
        report(f.counters(wave, "fade") == 2, name, "your upkeep: remove a fade counter");
        engine_detail::move_card(f.b, wave, {zone::graveyard});
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        report(f.on_battlefield(1, "Grizzly Bear") && f.on_battlefield(0, "Eternal Witness"), name,
               "leaving: each card returns under its owner's control");
    }
    {   // With no fade counters left it is sacrificed at your upkeep, and returns what it exiled.
        fixture f(deck, all);
        const int wave = f.cast(name, pool_of(2, 0, 0, 0, 0, 3));
        f.field(1, "Grizzly Bear");
        const int bear = f.b.players[1].battlefield.back().id;
        CHECK(apply_game_action(f.b, {0, activate_action{wave, 1, {at(bear)}, {}}}));
        resolve_pending(f.b);
        find_permanent(f.b, wave)->counters.erase("fade");
        report(!apply_game_action(f.b, {0, activate_action{wave, 1, {}, {}}}), name, "no counter, no activation");
        f.next_upkeep_of(0);
        report(!find_permanent(f.b, wave) && f.on_battlefield(1, "Grizzly Bear"), name,
               "fading: sacrificed when it can't remove one");
    }
}

void test_flitterwing(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Flitterwing Nuisance";
    fixture f(deck, all);
    const int nuisance = f.cast(name, pool_of(0, 1, 0, 0, 0, 1));
    report(f.counters(nuisance, "-1/-1") == 1, name, "enters with a -1/-1 counter");
    find_permanent(f.b, nuisance)->summoning_sick = false;
    const int bear = f.field(0, "Grizzly Bear");
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    CHECK(apply_game_action(f.b, {0, activate_action{nuisance, 1, {}, {}}}));
    resolve_pending(f.b);
    report(f.counters(nuisance, "-1/-1") == 0, name, "{2}{U}, remove a counter");
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    report(!apply_game_action(f.b, {0, activate_action{nuisance, 1, {}, {}}}), name, "needs a counter to remove");
    const auto hand = f.b.players[0].hand.size();
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, nuisance), f.index_of(0, bear)}));
    resolve_pending(f.b);
    pass_pair(f.b);
    CHECK(declare_blockers(f.b, {}));
    advance_to(f.b, turn_step::end_combat);
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 2, name, "this turn: each creature's combat damage draws a card");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::declare_attackers);
    const auto later = f.b.players[0].hand.size();
    CHECK(declare_attackers(f.b, {f.index_of(0, bear)}));
    resolve_pending(f.b);
    pass_pair(f.b);
    CHECK(declare_blockers(f.b, {}));
    advance_to(f.b, turn_step::end_combat);
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == later, name, "only that turn");
    // On an opponent's turn their creature's damage to you draws nothing: "a creature you control".
    fixture g(deck, all);
    const int other = g.cast(name, pool_of(0, 1, 0, 0, 0, 1));
    find_permanent(g.b, other)->counters["-1/-1"] = 1;
    const int theirs = g.field(1, "Grizzly Bear");
    g.next_upkeep_of(1);
    advance_to(g.b, turn_step::main1);
    engine_detail::grant_priority(g.b, 0);
    g.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    CHECK(apply_game_action(g.b, {0, activate_action{other, 1, {}, {}}}));
    resolve_pending(g.b);
    const auto before = g.b.players[0].hand.size();
    const int life = g.b.players[0].life;
    advance_to(g.b, turn_step::declare_attackers);
    CHECK(declare_attackers(g.b, {g.index_of(1, theirs)}));
    resolve_pending(g.b);
    pass_pair(g.b);
    CHECK(declare_blockers(g.b, {}));
    advance_to(g.b, turn_step::end_combat);
    resolve_pending(g.b);
    report(g.b.players[0].life == life - 2 && g.b.players[0].hand.size() == before, name,
           "not an opponent's creature");
}
}

void run_cube_stage4e_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 4 part 5\n";
    test_parallax_wave(deck, all);
    test_flitterwing(deck, all);
}
