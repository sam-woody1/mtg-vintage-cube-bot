// Engine tests for Stage 4 part 3: mass effects and turns. Returning every permanent, shuffling
// hands and graveyards into libraries, a spell exiling itself, extra turns, a delayed trigger
// with a fixed amount at your next main phase, and hands exiled face down then returned.
// Fixture cards 138-142.
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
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
};

void test_return_all(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int mine = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Sol Ring");
    const int land = f.field(1, "Mountain");
    const auto hands = std::make_pair(f.b.players[0].hand.size(), f.b.players[1].hand.size());
    CHECK(f.cast("Tidal Reversal", pool_of(0, 1, 0, 0, 0, 3)));
    CHECK(!find_permanent(f.b, mine) && !find_permanent(f.b, theirs) && find_permanent(f.b, land));
    CHECK(f.b.players[0].hand.size() == hands.first + 1 && f.b.players[1].hand.size() == hands.second + 1);
    CHECK(f.count(f.b.players[1].hand, "Sol Ring") == 1);
}

void test_wheel(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    add_to_graveyard(f.b, 1, f.get("Mountain"));
    add_to_graveyard(f.b, 1, f.get("Mountain"));
    f.field(0, "Sol Ring");   // the battlefield stays
    const int before[2] = {f.cards_of(0), f.cards_of(1)};
    const int shuffles[2] = {f.b.players[0].times_shuffled, f.b.players[1].times_shuffled};
    CHECK(f.cast("Second Wind", pool_of(0, 1, 0, 0, 0, 2)));
    CHECK(f.b.players[0].times_shuffled == shuffles[0] + 1 && f.b.players[1].times_shuffled == shuffles[1] + 1);
    for (int p = 0; p < 2; ++p) {
        CHECK(f.b.players[p].hand.size() == 7 && f.b.players[p].graveyard.empty());
        CHECK(f.cards_of(p) == before[p]);
    }
    CHECK(f.count(f.b.exile, "Second Wind") == 1 && f.b.players[0].battlefield.size() == 1);
    CHECK(f.count(f.b.players[0].library, "Second Wind") == 0);
}

void test_extra_turns(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // You take the next turn too.
        fixture f(deck, all);
        CHECK(f.cast("Stolen Hour", pool_of(0, 1, 0, 0, 0, 1), {target{0, -1}}));
        const int turn = f.b.turn_number;
        f.b.players[0].hand.clear();
        advance_to(f.b, turn_step::upkeep);
        CHECK(f.b.active_player == 0 && f.b.turn_number == turn + 1);
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        CHECK(f.b.active_player == 1);
    }
    {   // One for each player: the last one created comes first; then the usual order resumes.
        fixture f(deck, all);
        CHECK(f.cast("Stolen Hour", pool_of(0, 1, 0, 0, 0, 1), {target{1, -1}}));
        CHECK(f.cast("Stolen Hour", pool_of(0, 1, 0, 0, 0, 1), {target{0, -1}}));
        std::vector<int> order;
        for (int i = 0; i < 4; ++i) {
            f.b.players[0].hand.clear();
            f.b.players[1].hand.clear();
            advance_to(f.b, turn_step::cleanup);
            advance_to(f.b, turn_step::upkeep);
            order.push_back(f.b.active_player);
        }
        CHECK((order == std::vector<int>{0, 1, 1, 0}));
    }
}

void test_next_main(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Cast in your first main phase: the mana comes in the second one.
        fixture f(deck, all);
        const int target_spell = f.start(0, "Pack Caller", pool_of(1, 0, 0, 0, 0, 2));   // mana value 3
        CHECK(target_spell && f.start(0, "Siphon Denial", pool_of(0, 2, 0, 0, 0, 0), {spell(target_spell)}));
        resolve_pending(f.b);
        CHECK(f.count(f.b.players[0].graveyard, "Pack Caller") == 1 && f.b.players[0].mana.colorless == 0);
        CHECK(f.b.delayed_triggers.size() == 1);
        advance_to(f.b, turn_step::main2);
        resolve_pending(f.b);
        CHECK(f.b.players[0].mana.colorless == 3 && f.b.delayed_triggers.empty());
    }
    {   // Cast in the opponent's turn: not their main phase, yours.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::main1);
        CHECK(f.b.active_player == 1);
        const int theirs = f.start(1, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
        const int index = put_in_hand(f.b, 0, f.get("Siphon Denial"));
        f.b.players[0].mana = pool_of(0, 2, 0, 0, 0, 0);
        CHECK(theirs && pass_priority(f.b, 1));
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {spell(theirs)}, {}}}));
        resolve_pending(f.b);
        advance_to(f.b, turn_step::main2);
        resolve_pending(f.b);
        CHECK(f.b.players[1].mana.colorless == 0 && f.b.players[0].mana.colorless == 0 &&
              f.b.delayed_triggers.size() == 1);
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
        CHECK(f.b.active_player == 0 && f.b.players[0].mana.colorless == 2);
    }
}

void test_hands_exiled(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto mine = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Mountain")});
    set_hand(f.b, 1, {f.get("Divination")});
    const int vault = f.field(0, "Vault of Memories");
    CHECK(apply_game_action(f.b, {0, activate_action{vault, 1, {}, {}}}));
    resolve_pending(f.b);
    CHECK(f.b.exile.size() == 3 && std::all_of(f.b.exile.begin(), f.b.exile.end(), [](const auto& each) {
              return each.face_down;
          }));
    CHECK(f.b.players[0].hand.size() == 7 && f.b.players[1].hand.size() == 7);
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    CHECK(f.b.exile.empty() && f.b.players[0].hand.size() == 2 && f.b.players[1].hand.size() == 1);
    CHECK(f.count(f.b.players[0].hand, "Grizzly Bear") == 1 && f.count(f.b.players[1].hand, "Divination") == 1);
    CHECK(f.b.players[0].graveyard.size() == 8 && f.b.players[1].graveyard.size() == 7);   // and the Vault
    CHECK(std::none_of(f.b.players[0].hand.begin(), f.b.players[0].hand.end(), [](const auto& each) { return each.face_down; }));
    (void)mine;
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET event = 'activated' WHERE card_id = 139 AND position = 1", "exile_self on a permanent"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 139 AND position = 2",
         "shuffling a creature's hand"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 140", "an extra turn with an amount"},
        {"UPDATE card_effects SET target = 'each_player' WHERE card_id = 140", "extra turns for everyone"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 140", "an extra turn for a creature"},
        {"UPDATE card_effects SET amount_from = NULL WHERE card_id = 141 AND action = 'schedule'",
         "amount_x with nothing fixing it"},
        {"UPDATE card_effects SET mana = '{C}|{U}' WHERE card_id = 141 AND event = 'delayed'",
         "X mana of a choice"},
        {"UPDATE card_effects SET delay_step = 'next_combat' WHERE card_id = 141 AND action = 'schedule'",
         "an unknown delay step"},
        {"UPDATE card_effects SET action = 'exile_hand' WHERE card_id = 139 AND position = 3", "exile_hand with an amount"},
        {"UPDATE card_effects SET action = 'gain_life', amount = 1, target_filter = NULL WHERE card_id = 138",
         "gaining life for each permanent"},
    };
    expect_rejected_rows(cases, "stage 4 part 3 rows");
}
}

void run_stage4_part3_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Mass effects, wheels, extra turns, delayed amounts, face-down exile\n";
    test_return_all(deck, all);
    test_wheel(deck, all);
    test_extra_turns(deck, all);
    test_next_main(deck, all);
    test_hands_exiled(deck, all);
    test_rejected_rows();
}
