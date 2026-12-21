// Engine tests for Stage 7 part 6 (lane X): one-off pieces for single cube cards, with original
// fixture cards 660-679 (cards.sql).
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "mana_abilities.h"
#include "library_look.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    permanent* find(int id) { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
    // Passes priority until `who` has a trigger to put on the stack.
    bool until_trigger(int who) {
        for (int i = 0; i < 6; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return trigger_choice_player(b) == who;
    }
    std::size_t hand(int player) const { return b.players[player].hand.size(); }
};

void test_damage_cant_be_prevented(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    CHECK(f.cast("Watchlight Screen", pool_of(0, 0, 0, 0, 1, 0), {at(bear)}));   // a three-point shield
    CHECK(f.cast("Bare Spark", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}));
    CHECK(f.object(bear) == nullptr);   // the shield prevented nothing
    // Only this turn.
    const int other = f.field(1, "Grizzly Bear");
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::main1);
    engine_detail::grant_priority(f.b, 1);
    CHECK(f.start(1, "Watchlight Screen", pool_of(0, 0, 0, 0, 1, 0), {at(other)}) > 0);
    resolve_pending(f.b);
    engine_detail::deal_damage(f.b, {damage_hit{damage_recipient{1, other}, 2, 0, "test"}});
    CHECK(f.object(other) != nullptr && f.object(other)->damage_marked == 0);
}

void test_destroy_chosen_random(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int other = f.field(1, "Grizzly Bear");
        const int land = f.field(1, "Forest");
        const int mine = f.field(0, "Grizzly Bear");
        CHECK(f.cast("Grudge Totem", pool_of(0, 0, 1, 0, 0, 3)));
        const auto view = permanent_choice_for(f.b, 0);
        CHECK(view && view->purpose == permanent_choice_purpose::opponent_permanent && view->count == 1 &&
              view->min == 1 && view->options.size() == 2);   // the opponent's nonland permanents only
        CHECK(!choose_permanents(f.b, 0, view->request_id, {land}));
        CHECK(!choose_permanents(f.b, 0, view->request_id, {mine}));
        CHECK(choose_permanents(f.b, 0, view->request_id, {other}));
        resolve_pending(f.b);
        CHECK(f.object(other) == nullptr && f.object(bear) && f.object(land) && f.object(mine));
    }
    {
        fixture f(deck, all);   // one choice: no question
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast("Grudge Totem", pool_of(0, 0, 1, 0, 0, 3)));
        CHECK(!permanent_choice_for(f.b, 0) && f.object(bear) == nullptr);
    }
    {
        fixture f(deck, all);   // nothing to choose
        f.field(1, "Forest");
        CHECK(f.cast("Grudge Totem", pool_of(0, 0, 1, 0, 0, 3)));
        CHECK(f.first(0, "Grudge Totem") != 0 && f.b.priority.stack.empty());
    }
}

void test_rejected_rows() {
    static const bad_row rows[] = {
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 660 AND position = 1",
         "damage_cant_be_prevented with a target"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 660 AND position = 1",
         "a may on damage_cant_be_prevented"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 661", "choosing your own permanent"},
        {"UPDATE card_effects SET choice_filter = NULL WHERE card_id = 661", "choosing with no filter"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 661", "an amount on the random destroy"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 661", "a may on the random destroy"},
    };
    expect_rejected_rows(rows, "lane X one-off rows");
}
}

void run_one_off_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_damage_cant_be_prevented(deck, all);
    test_destroy_chosen_random(deck, all);
    test_rejected_rows();
}
