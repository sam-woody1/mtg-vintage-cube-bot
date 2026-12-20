// Engine tests for Stage 7 part 6 (lane U): named keyword mechanics, with original fixture cards
// 600-619 (cards.sql). Multikicker and squad (counted additional costs that are the permanent's X),
// "each of up to X targets", and "choose up to X" modes.
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "optional_choice.h"
#include "permanent_choice.h"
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
target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    // Casts a card from player 0's hand with this cost choice; true if the cast was accepted.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}});
    }
    // Passes priority until a trigger of player 0's waits to be put on the stack, or nothing is left.
    bool until_trigger() {
        for (int i = 0; i < 20; ++i) {
            if (trigger_choice_player(b) == 0) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) return false;
        }
        return false;
    }
};

cost_choice paid_times(int times) {
    cost_choice choice;
    choice.replicate = times;
    return choice;
}

void test_multikicker(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: multikicker, and each of up to X targets\n";
    {   // Kicked twice: two +1/+1 counters, and 1 damage to each of up to two targets.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(!f.cast_with("Volley Captain", pool_of(0, 0, 0, 1, 0, 2), paid_times(2)));   // {1}{R}{1}{1} is 4
        f.b.players[0].hand.clear();
        CHECK(f.cast_with("Volley Captain", pool_of(0, 0, 0, 1, 0, 3), paid_times(2)));
        CHECK(f.b.priority.stack.back().x == 2 && f.b.priority.stack.back().kicked);
        CHECK(f.until_trigger());
        const int captain = f.first(0, "Volley Captain");
        CHECK(f.counters(captain, "+1/+1") == 2 && f.power(captain) == 3);
        CHECK(f.object(captain)->x == 2 && f.object(captain)->kicked);
        // Two target slots: the same object can't be named twice; one may be left unchosen.
        CHECK(!apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        CHECK(!apply_game_action(f.b, {0, trigger_action{0, {at(bear), at(bear)}}}));
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear), player(1)}}}));
        resolve_pending(f.b);
        CHECK(f.object(bear)->damage_marked == 1 && f.b.players[1].life == 19);
    }
    {   // Not kicked: no counters, and no targets.
        fixture f(deck, all);
        CHECK(f.cast_with("Volley Captain", pool_of(0, 0, 0, 1, 0, 1), {}));
        resolve_pending(f.b);
        const int captain = f.first(0, "Volley Captain");
        CHECK(captain && f.counters(captain, "+1/+1") == 0 && !f.object(captain)->kicked);
        CHECK(f.b.players[1].life == 20);
    }
    {   // The legal actions offer each number of payments that can be afforded.
        fixture f(deck, all);
        const int index = put_in_hand(f.b, 0, f.get("Volley Captain"));
        const int id = f.b.players[0].hand[index].id;
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 3);
        int most = -1;
        for (const auto& action : legal_game_actions(f.b, 0))
            if (const auto* play = std::get_if<play_action>(&action.payload); play && play->object_id == id)
                most = std::max(most, play->choice.replicate);
        CHECK(most == 2);
    }
}

void test_squad(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: squad, token copies for each payment\n";
    fixture f(deck, all);
    CHECK(f.cast_with("Squad Recruiter", pool_of(0, 0, 0, 0, 0, 4), paid_times(2)));
    resolve_pending(f.b);
    CHECK(f.count(0, "Squad Recruiter") == 3);
    int tokens = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == "Squad Recruiter" && each.source->token) {
            ++tokens;
            CHECK(each.x == 0);   // a copy isn't cast: no squad of its own
        }
    CHECK(tokens == 2 && f.b.priority.stack.empty());
    fixture g(deck, all);
    CHECK(g.cast_with("Squad Recruiter", pool_of(0, 0, 0, 0, 0, 2), {}));
    resolve_pending(g.b);
    CHECK(g.count(0, "Squad Recruiter") == 1);
    // X belongs to the counted cost, not to a choice of its own.
    fixture h(deck, all);
    cost_choice with_x = paid_times(1);
    with_x.x = 1;
    CHECK(!h.cast_with("Squad Recruiter", pool_of(0, 0, 0, 0, 0, 4), with_x));
}

void test_up_to_x_targets_spell(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: a spell's up to X targets\n";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    const int other = f.field(1, "Sol Ring");
    const int bear = f.field(1, "Grizzly Bear");
    cost_choice x2;
    x2.x = 2;
    CHECK(!f.cast_with("Scrap Sweep", pool_of(0, 0, 0, 1, 0, 2), x2, {at(ring)}));   // two slots
    f.b.players[0].hand.clear();
    CHECK(!f.cast_with("Scrap Sweep", pool_of(0, 0, 0, 1, 0, 2), x2, {at(ring), at(bear)}));   // not an artifact
    f.b.players[0].hand.clear();
    CHECK(f.cast_with("Scrap Sweep", pool_of(0, 0, 0, 1, 0, 2), x2, {at(ring), target{}}));
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, ring) && find_permanent(f.b, other) && find_permanent(f.b, bear));
    // X 2 with both chosen destroys both.
    fixture g(deck, all);
    const int a = g.field(1, "Sol Ring");
    const int c = g.field(1, "Sol Ring");
    CHECK(g.cast_with("Scrap Sweep", pool_of(0, 0, 0, 1, 0, 2), x2, {at(a), at(c)}));
    resolve_pending(g.b);
    CHECK(g.count(1, "Sol Ring") == 0);
}

void test_up_to_x_modes(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: choose up to X modes\n";
    fixture f(deck, all);
    cost_choice x1;
    x1.x = 1;
    f.b.players[0].life = 20;
    CHECK(f.cast_with("Mob Boss", pool_of(0, 0, 1, 0, 0, 1), x1));
    CHECK(f.until_trigger());
    CHECK(!apply_game_action(f.b, {0, trigger_action{0, {player(1)}, {}, {1, 2}}}));   // two modes, X is 1
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {player(1)}, {}, {2}}}));
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 18 && f.b.players[0].life == 20);
    {   // X 2: both; X 0: none.
        fixture g(deck, all);
        cost_choice x2;
        x2.x = 2;
        g.b.players[0].life = 20;
        CHECK(g.cast_with("Mob Boss", pool_of(0, 0, 1, 0, 0, 2), x2));
        CHECK(g.until_trigger());
        bool both = false;
        for (const auto& action : legal_game_actions(g.b, 0))
            if (const auto* chosen = std::get_if<trigger_action>(&action.payload))
                both = both || chosen->modes.size() == 2;
        CHECK(both);
        CHECK(apply_game_action(g.b, {0, trigger_action{0, {player(1)}, {}, {1, 2}}}));
        resolve_pending(g.b);
        CHECK(g.b.players[0].life == 22 && g.b.players[1].life == 18);
    }
    fixture h(deck, all);
    CHECK(h.cast_with("Mob Boss", pool_of(0, 0, 1, 0, 0, 0), {}));
    CHECK(h.until_trigger());
    for (const auto& action : legal_game_actions(h.b, 0))
        if (const auto* chosen = std::get_if<trigger_action>(&action.payload)) CHECK(chosen->modes.empty());
    CHECK(!apply_game_action(h.b, {0, trigger_action{0, {}, {}, {1}}}));
    CHECK(apply_game_action(h.b, {0, trigger_action{0, {}, {}, {}}}));
    resolve_pending(h.b);
    CHECK(h.b.players[1].life == 20);
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 600", "multikicker of nothing"},
        {"UPDATE card_cost_options SET card_id = 602 WHERE card_id = 601", "squad on a sorcery"},
        {"UPDATE card_cost_options SET card_id = 603 WHERE card_id = 601", "squad on a card with {X}"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (600, 2, 'squad', '{1}')",
         "multikicker and squad together"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (600, 2, 'kicker', '{1}')",
         "multikicker and a kicker"},
        {"UPDATE card_cost_options SET kind = 'kicker' WHERE card_id = 601", "amount_x of a trigger without X"},
        {"UPDATE card_effects SET target_optional = NULL WHERE card_id = 600", "X targets that aren't up to"},
        {"UPDATE card_effects SET action = 'tap', amount = 0 WHERE card_id = 602", "up to X targets to tap"},
        {"UPDATE card_ability_modes SET choose_min = 1 WHERE card_id = 603", "up to X from 1"},
        {"UPDATE card_ability_modes SET choose_max = 1 WHERE card_id = 603", "up to X of fewer modes"},
        {"UPDATE card_ability_modes SET max_x = 0 WHERE card_id = 603", "choose_min 0 without max_x"},
        {"UPDATE cards SET mana_cost = '{1}{B}' WHERE id = 603", "up to X without X"},
    };
    expect_rejected_rows(rows, "lane U rows");
}
}

void run_keyword_mechanic_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_multikicker(deck, all);
    test_squad(deck, all);
    test_up_to_x_targets_spell(deck, all);
    test_up_to_x_modes(deck, all);
    test_rejected_rows();
}
