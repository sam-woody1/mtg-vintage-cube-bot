// Behaviour tests for the Stage 7 part 6 (lane W) cube cards: replacement effects, cards exiled with
// a permanent, and the library and graveyard.
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7z_cards_with_tests = {
    "Hullbreacher", "Quantum Riddler", "Leader, Super-Genius", "Wolverine, Fierce Fighter"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    std::size_t hand(int player) const { return b.players[player].hand.size(); }
    void hurt(int id, int amount) {
        engine_detail::deal_damage(b, {damage_hit{damage_recipient{object(id)->controller, id}, amount, 0, "test"}});
        engine_detail::grant_priority(b, b.active_player);
    }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
    // Casts `name` for player 0 with this cost choice and lets it resolve.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}}))
            return false;
        return true;
    }
    // Passes priority until `who` has a trigger to put on the stack.
    bool until_trigger(int who) {
        for (int i = 0; i < 6; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return trigger_choice_player(b) == who;
    }
    std::optional<hand_choice_view> until_hand_choice(int player) {
        for (int i = 0; i < 6; ++i) {
            if (auto view = hand_choice_for(b, player)) return view;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return std::nullopt;
    }
};

void test_hullbreacher(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Hullbreacher";
    fixture f(deck, all);
    f.next_upkeep_of(1);
    engine_detail::grant_priority(f.b, 0);
    report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 2)) > 0, name, "flash: cast on the opponent's turn");
    resolve_pending(f.b);
    const int breacher = f.first(0, name);
    report(breacher != 0, name, "it resolves");
    // The opponent's first draw in their draw step is theirs.
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(f.hand(1) == 1 && f.count(0, "Treasure") == 0, name, "the first draw of their draw step is drawn");
    engine_detail::draw_cards(f.b, 1, 2);
    report(f.hand(1) == 1 && f.count(0, "Treasure") == 2, name, "another draw is a Treasure for you instead");
    engine_detail::draw_cards(f.b, 0, 1);
    report(f.count(0, "Treasure") == 2, name, "your own draws are draws");
}

void test_quantum_riddler(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Quantum Riddler";
    {
        fixture f(deck, all);
        set_hand(f.b, 0, {});
        report(f.cast(name, pool_of(0, 2, 0, 0, 0, 3)), name, "cast for {3}{U}{U}");
        const int riddler = f.first(0, name);
        report(riddler && current_has_keyword(f.b, *f.object(riddler), keyword::flying), name, "flying");
        report(f.hand(0) == 2, name, "with one or fewer cards in hand, its draw is two cards");
        engine_detail::draw_cards(f.b, 0, 1);
        report(f.hand(0) == 3, name, "two cards in hand: one card");
        set_hand(f.b, 0, {f.get("Forest")});
        advance_to(f.b, turn_step::cleanup);
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
        report(f.hand(0) == 2, name, "the draw step's draw is two cards too");
    }
    {
        fixture f(deck, all);
        set_hand(f.b, 0, {f.get("Forest"), f.get("Forest")});
        cost_choice warp;
        warp.option = 1;
        report(f.cast_with(name, pool_of(0, 1, 0, 0, 0, 1), warp), name, "warp {1}{U}");
        resolve_pending(f.b);
        report(f.first(0, name) != 0 && f.hand(0) == 3, name, "two cards in hand: its draw is one card");
    }
}

void test_leader(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Leader, Super-Genius";
    fixture f(deck, all);
    advance_to(f.b, turn_step::upkeep);
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    const int leader = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    set_hand(f.b, 0, {});
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    for (int i = 0; i < 4 && f.b.step != turn_step::begin_combat; ++i) pass_pair(f.b);
    report(f.until_trigger(0), name, "at the beginning of combat on your turn");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "target creature you control");
    const auto discard = f.until_hand_choice(0);
    report(discard && discard->count == 1 && discard->cards.size() == 2, name,
           "it connives, and you draw a card first: two cards, one discarded");
    if (!discard) return;
    int bolt = 0;
    for (const auto& each : discard->cards)
        if (each.name == "Lightning Bolt") bolt = each.object_id;
    CHECK(choose_hand_cards(f.b, 0, discard->request_id, {bolt}));
    resolve_pending(f.b);
    report(f.counters(bear, "+1/+1") == 1 && f.counters(leader, "+1/+1") == 0 && f.hand(0) == 1, name,
           "a nonland card discarded: a +1/+1 counter on that creature");
}

void test_wolverine(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Wolverine, Fierce Fighter";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    report(f.start(0, name, pool_of(0, 0, 0, 1, 1, 2)) > 0, name, "cast for {2}{R}{G}");
    report(f.until_trigger(0), name, "the enters trigger");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "up to one other target creature");
    resolve_pending(f.b);
    const int wolverine = f.first(0, name);
    report(wolverine && !f.object(bear) && f.object(wolverine)->damage_marked == 2, name, "he fights the Bear");
    report(current_has_keyword(f.b, *f.object(wolverine), keyword::haste), name, "haste");
    f.hurt(wolverine, 1);
    report(f.object(wolverine) && f.object(wolverine)->damage_marked == 1, name,
           "new damage is dealt, and the damage already dealt to him is healed");
    f.hurt(wolverine, 3);
    resolve_pending(f.b);
    report(f.object(wolverine) && f.object(wolverine)->damage_marked == 3, name, "3 and then 1 don't add up");
    // With no other creature, the trigger may target nothing.
    fixture g(deck, all);
    report(g.start(0, name, pool_of(0, 0, 0, 1, 1, 2)) > 0, name, "cast again");
    if (g.until_trigger(0)) CHECK(apply_game_action(g.b, {0, trigger_action{0, {target{}}}}));
    resolve_pending(g.b);
    report(g.first(0, name) != 0 && g.object(g.first(0, name))->damage_marked == 0, name, "no fight");
}
}

void run_cube_stage7z_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_hullbreacher(deck, all);
    test_quantum_riddler(deck, all);
    test_leader(deck, all);
    test_wolverine(deck, all);
}
