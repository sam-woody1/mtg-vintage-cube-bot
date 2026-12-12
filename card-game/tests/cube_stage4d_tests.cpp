// Behaviour tests for the Stage 4 part 4 cube cards: sacrifice triggers.
#include "game_actions.h"
#include "library_search.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage4d_cards_with_tests = {"Tireless Tracker", "Baloth Prime"};

namespace {
struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool play_land(const std::string& name) {
        const int index = put_in_hand(b, 0, get(name));
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {}, {}}})) return false;
        resolve_pending(b);
        return true;
    }
};

void test_tracker(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tireless Tracker";
    fixture f(deck, all);
    const int tracker = f.field(0, name);
    CHECK(f.play_land("Forest"));
    report(f.count(0, "Clue") == 1, name, "landfall: investigate");
    // An opponent's land entering (through a real zone move, so the event is raised).
    const int their_forest = f.b.players[1].hand[put_in_hand(f.b, 1, f.get("Forest"))].id;
    engine_detail::move_card(f.b, their_forest, {zone::battlefield});
    CHECK(f.first(1, "Forest") != 0);
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, "Clue") == 1, name, "not for an opponent's land");
    const int clue = f.first(0, "Clue");
    const int before = static_cast<int>(f.b.players[0].hand.size());
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(apply_game_action(f.b, {0, activate_action{clue, 1, {}, {}}}));
    resolve_pending(f.b);
    report(static_cast<int>(f.b.players[0].hand.size()) == before + 1 && f.counters(tracker, "+1/+1") == 1, name,
           "sacrificing a Clue: a +1/+1 counter");
    // Another artifact sacrificed: no counter (Treasure for mana).
    f.field(0, "Treasure");
    const int treasure = f.first(0, "Treasure");
    CHECK(apply_game_action(f.b, {0, mana_action{treasure, 1, 0}}));
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, "Treasure") == 0 && f.counters(tracker, "+1/+1") == 1, name, "only Clues");
    // An opponent sacrificing a Clue: no counter.
    const int their_clue = f.field(1, "Clue");
    engine_detail::grant_priority(f.b, 1);
    f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(apply_game_action(f.b, {1, activate_action{their_clue, 1, {}, {}}}));
    resolve_pending(f.b);
    report(f.count(1, "Clue") == 0 && f.counters(tracker, "+1/+1") == 1, name, "only Clues you sacrifice");
}

void test_baloth(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Baloth Prime";
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get(name));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 3);
    CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
    resolve_pending(f.b);
    const int baloth = f.first(0, name);
    const permanent* entered = find_permanent(f.b, baloth);
    report(entered && entered->tapped && f.counters(baloth, "stun") == 6, name, "enters tapped with six stun counters");
    const int forest = f.field(0, "Forest");
    activation_payment payment;
    payment.choice.sacrifice_ids = {forest};
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 4);
    const int life = f.b.players[0].life;
    CHECK(apply_game_action(f.b, {0, activate_action{baloth, 2, {}, payment}}));
    resolve_pending(f.b);
    report(f.b.players[0].life == life + 2, name, "{4}, sacrifice a land: gain 2 life");
    const int beast = f.first(0, "Beast");
    report(beast && find_permanent(f.b, beast)->tapped, name, "sacrificing a land: a tapped 4/4 Beast");
    report(find_permanent(f.b, baloth)->tapped && f.counters(baloth, "stun") == 5, name,
           "untapping it removes a stun counter instead");
    // The cost needs a land; and sacrificing something else makes no Beast.
    const int clue = f.field(0, "Clue");
    activation_payment wrong;
    wrong.choice.sacrifice_ids = {clue};
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 4);
    report(!apply_game_action(f.b, {0, activate_action{baloth, 2, {}, wrong}}), name, "sacrifice a land, not a Clue");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(apply_game_action(f.b, {0, activate_action{clue, 1, {}, {}}}));
    resolve_pending(f.b);
    report(f.count(0, "Clue") == 0 && f.count(0, "Beast") == 1 && f.counters(baloth, "stun") == 5, name,
           "only a land sacrifice makes a Beast");
    // Another way to sacrifice a land counts too; an opponent's sacrifice doesn't.
    const int ford = f.field(0, "Prismatic Vista");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(apply_game_action(f.b, {0, activate_action{ford, 1, {}, {}}}));
    resolve_pending(f.b);
    if (const auto view = library_search_for(f.b, 0)) choose_library_card(f.b, 0, view->request_id, std::nullopt);
    resolve_pending(f.b);
    report(f.count(0, "Beast") == 2 && f.counters(baloth, "stun") == 4, name, "any land you sacrifice");
    const int theirs = f.field(1, "Prismatic Vista");
    engine_detail::grant_priority(f.b, 1);
    f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(apply_game_action(f.b, {1, activate_action{theirs, 1, {}, {}}}));
    resolve_pending(f.b);
    if (const auto view = library_search_for(f.b, 1)) choose_library_card(f.b, 1, view->request_id, std::nullopt);
    resolve_pending(f.b);
    report(f.count(0, "Beast") == 2, name, "not an opponent's");
}
}

void run_cube_stage4d_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 4 part 4\n";
    test_tracker(deck, all);
    test_baloth(deck, all);
}
