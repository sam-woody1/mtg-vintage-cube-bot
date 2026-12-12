// Engine tests for Stage 4 part 4: sacrifice triggers. Every way of sacrificing raises one
// sacrificed event (an activated ability's cost, a spell's additional cost, a mana ability's cost
// and an instruction that sacrifices), and nothing else does. Fixture cards 143-144.
#include "game_actions.h"
#include "permanent_choice.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

namespace {
struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int counters(int id) const {
        const permanent* object = find_permanent(b, id);
        return object ? object->counter_count("+1/+1") : -1;
    }
    bool offer(int player, int stone, int sacrificed) {
        activation_payment payment;
        payment.choice.sacrifice_ids = {sacrificed};
        b.players[player].mana = pool_of(0, 0, 0, 0, 0, 1);
        engine_detail::grant_priority(b, player);
        if (!apply_game_action(b, {player, activate_action{stone, 1, {}, payment}})) return false;
        resolve_pending(b);
        return true;
    }
};

void test_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int collector = f.field(0, "Scrap Collector");
    const int theirs = f.field(1, "Scrap Collector");
    const int stone = f.field(0, "Offering Stone");
    CHECK(f.offer(0, stone, f.field(0, "Sol Ring")));
    CHECK(f.counters(collector) == 1 && f.counters(theirs) == 0);   // you sacrifice, not the opponent
    CHECK(f.offer(0, stone, f.field(0, "Grizzly Bear")));
    CHECK(f.counters(collector) == 1);                               // not an artifact
    // An artifact that is put into the graveyard another way isn't sacrificed.
    const int ring = f.field(0, "Sol Ring");
    engine_detail::move_card(f.b, ring, {zone::graveyard});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    CHECK(f.counters(collector) == 1);
    // The opponent sacrificing an artifact.
    const int their_stone = f.field(1, "Offering Stone");
    CHECK(f.offer(1, their_stone, f.field(1, "Sol Ring")));
    CHECK(f.counters(collector) == 1 && f.counters(theirs) == 1);
    // Sacrificing the stone to itself: the artifact is sacrificed.
    CHECK(f.offer(0, stone, stone));
    CHECK(f.counters(collector) == 2);
    // A mana ability's sacrifice (Treasure) is a sacrifice too.
    const int treasure = f.field(0, "Treasure");
    CHECK(apply_game_action(f.b, {0, mana_action{treasure, 1, 0}}));
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, treasure) && f.counters(collector) == 3);
}

void test_other_ways(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // A spell's additional cost: a land and an artifact, together.
        fixture f(deck, all);
        const int collector = f.field(0, "Scrap Collector");
        const int land = f.field(0, "Mountain");
        const int ring = f.field(0, "Sol Ring");
        const int index = put_in_hand(f.b, 0, f.get("Twin Offering"));
        f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
        cost_choice choice;
        choice.sacrifice_ids = {land, ring};
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, choice}}));
        resolve_pending(f.b);
        CHECK(f.counters(collector) == 1);
    }
    {   // An instruction: each opponent sacrifices a creature; theirs is an artifact creature.
        fixture f(deck, all);
        const int collector = f.field(1, "Scrap Collector");
        const int golem = f.field(1, "Charged Golem");
        find_permanent(f.b, golem)->counters["+1/+1"] = 2;   // as if cast with X = 2
        const int index = put_in_hand(f.b, 0, f.get("Grim Decree"));
        f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 1);
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
        resolve_pending(f.b);
        if (const auto view = permanent_choice_for(f.b, 1)) {
            CHECK(choose_permanents(f.b, 1, view->request_id, {golem}));
            resolve_pending(f.b);
        }
        CHECK(!find_permanent(f.b, golem) && f.counters(collector) == 1);
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_triggers SET step = 'upkeep' WHERE card_id = 143", "a step on a sacrifice"},
        {"UPDATE card_triggers SET from_zone = 'battlefield' WHERE card_id = 143", "zones on a sacrifice"},
        {"UPDATE card_triggers SET nth_this_turn = 2 WHERE card_id = 143", "the second sacrifice"},
        {"UPDATE card_effects SET action = 'untap_source', amount = 0, target = 'none' WHERE card_id = 140",
         "a spell untapping its source"},
    };
    expect_rejected_rows(cases, "stage 4 part 4 rows");
}
}

void run_stage4_part4_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Sacrifice triggers\n";
    test_costs(deck, all);
    test_other_ways(deck, all);
    test_rejected_rows();
}
