// Engine tests for Stage 4 part 5: fading (remove a counter or sacrifice) and "this turn"
// triggers granted to a player by an ability. Fixture cards 145-146.
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

namespace {
struct fixture : game_fixture {
    using game_fixture::game_fixture;
    void attack(const std::vector<int>& attackers) {
        advance_to(b, turn_step::declare_attackers);
        std::vector<int> indexes;
        for (int id : attackers) indexes.push_back(index_of(b.active_player, id));
        CHECK(declare_attackers(b, indexes));
        resolve_pending(b);
    }
};

void test_fading(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get("Waning Idol"));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
    resolve_pending(f.b);
    const int idol = f.b.players[0].battlefield.back().id;
    const int collector = f.field(0, "Scrap Collector");
    const int theirs = f.field(1, "Waning Idol");
    find_permanent(f.b, theirs)->counters["fade"] = 2;
    CHECK(f.counters(idol, "fade") == 2);
    f.next_upkeep_of(1);
    CHECK(f.counters(idol, "fade") == 2 && f.counters(theirs, "fade") == 1);   // only its controller's upkeep
    f.next_upkeep_of(0);
    CHECK(f.counters(idol, "fade") == 1);
    f.next_upkeep_of(0);
    CHECK(f.counters(idol, "fade") == 0 && find_permanent(f.b, idol));
    f.next_upkeep_of(0);
    CHECK(!find_permanent(f.b, idol) && f.b.players[0].graveyard.size() >= 1);
    CHECK(f.counters(collector, "+1/+1") == 1);   // sacrificed, not just put into the graveyard
}

void test_granted(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Twice: two abilities; they last after the banner leaves, and end with the turn.
        fixture f(deck, all);
        const int banner = f.field(0, "Rallying Banner");
        const int bear = f.field(0, "Grizzly Bear");
        const int other = f.field(0, "Grizzly Bear");
        for (int i = 0; i < 2; ++i) {
            f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
            CHECK(apply_game_action(f.b, {0, activate_action{banner, 1, {}, {}}}));
            resolve_pending(f.b);
        }
        engine_detail::move_card(f.b, banner, {zone::graveyard});
        const int life = f.b.players[0].life;
        f.attack({bear, other});
        CHECK(f.b.players[0].life == life + 4);
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        f.attack({bear});
        CHECK(f.b.players[0].life == life + 4);   // ended at cleanup
    }
    {   // The opponent's creatures attacking don't count; nor does anything before it's granted.
        fixture f(deck, all);
        const int banner = f.field(0, "Rallying Banner");
        f.field(1, "Grizzly Bear");
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        engine_detail::grant_priority(f.b, 0);
        CHECK(apply_game_action(f.b, {0, activate_action{banner, 1, {}, {}}}));
        resolve_pending(f.b);
        const int life = f.b.players[0].life;
        f.attack({f.b.players[1].battlefield.front().id});
        CHECK(f.b.players[0].life == life);
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_triggers SET subject = 'self' WHERE card_id = 146", "a granted trigger about itself"},
        {"DELETE FROM card_effects WHERE card_id = 146 AND action = 'grant_trigger'", "granted but never given"},
        {"UPDATE card_effects SET action = 'draw', target = 'you' WHERE card_id = 146 AND action = 'grant_trigger'",
         "granted, but the ability draws instead"},
        {"UPDATE card_triggers SET granted = 0 WHERE card_id = 146", "granting an ability it has anyway"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 146 AND action = 'grant_trigger'", "granting nothing"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 146 AND action = 'grant_trigger'",
         "granting to a target"},
        {"UPDATE card_effects SET counter_kind = NULL WHERE card_id = 145", "fading without a counter"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 145", "fading two at a time"},
        {"UPDATE card_effects SET event = 'activated' WHERE card_id = 145", "fading as an activated ability"},
        {"UPDATE card_effects SET action = 'remove_counter_or_sacrifice', amount = 1, target = 'none', "
         "counter_kind = 'fade' WHERE card_id = 140",
         "fading on a spell"},
    };
    expect_rejected_rows(cases, "stage 4 part 5 rows");
}
}

void run_stage4_part5_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Fading and granted this-turn triggers\n";
    test_fading(deck, all);
    test_granted(deck, all);
    test_rejected_rows();
}
