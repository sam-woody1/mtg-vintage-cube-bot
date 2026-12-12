// Behaviour tests for the Stage 3 part 5 cube cards: combat damage triggers, discard and
// graveyard-exile costs, and amounts read from objects.
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage3e_cards_with_tests = {
    "Swords to Plowshares", "Dark Confidant", "Ivora, Insatiable Heir", "Psychic Frog"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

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
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    bool cast(const std::string& name, const mana_pool& pool, std::vector<target> targets = {}, int player = 0) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        return apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), {}}});
    }
    int count(int player, const std::string& name) const {
        return static_cast<int>(std::count_if(b.players[player].battlefield.begin(), b.players[player].battlefield.end(),
            [&](const permanent& each) { return each.source->card_name == name; }));
    }
    int first(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int counters(int id) { return find_permanent(b, id) ? find_permanent(b, id)->counter_count("+1/+1") : -1; }
    bool activate(int id, int index, const mana_pool& pool, std::vector<int> discards = {}, std::vector<int> exiles = {}) {
        activation_payment payment;
        payment.choice.discard_ids = std::move(discards);
        payment.choice.exile_ids = std::move(exiles);
        b.players[0].mana = pool;
        return apply_game_action(b, {0, activate_action{id, index, {}, payment}});
    }
    int index_of(int player, int id) const {
        const auto& objects = b.players[player].battlefield;
        for (std::size_t i = 0; i < objects.size(); ++i)
            if (objects[i].id == id) return static_cast<int>(i);
        return -1;
    }
    // Player 0 attacks with `attacker`, unblocked or blocked by `blocker`; ends after combat.
    void attack(int attacker, int blocker = 0) {
        find_permanent(b, attacker)->summoning_sick = false;
        advance_to(b, turn_step::declare_attackers);
        CHECK(declare_attackers(b, {index_of(0, attacker)}));
        resolve_pending(b);
        pass_pair(b);
        std::vector<block> blocks;
        if (blocker) blocks.push_back({index_of(1, blocker), attacker});
        CHECK(declare_blockers(b, blocks));
        advance_to(b, turn_step::end_combat);
        resolve_pending(b);
    }
    // On to player 0's next upkeep, both hands emptied so cleanup never waits.
    void next_upkeep() {
        set_hand(b, 0, {});
        advance_to(b, turn_step::end);
        advance_to(b, turn_step::main1);
        set_hand(b, 1, {});
        advance_to(b, turn_step::end);
        advance_to(b, turn_step::upkeep);
    }
};

void test_swords_to_plowshares(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Swords to Plowshares";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    find_permanent(f.b, bear)->counters["+1/+1"] = 2;
    report(!f.cast(name, pool_of(0, 0, 0, 0, 0, 1), {at(bear)}), name, "costs {W}");
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {at(bear)}), name, "target creature");
    resolve_pending(f.b);
    report(!find_permanent(f.b, bear) && f.b.exile.size() == 1 && f.b.exile.back().source->card_name == "Grizzly Bear",
           name, "exiles it");
    report(f.b.players[1].life == 24 && f.b.players[0].life == 20, name, "its controller gains life equal to its power");
    // Your own creature: you gain the life. An instant: during the opponent's turn too.
    const int mine = f.field(0, "Grizzly Bear");
    set_hand(f.b, 0, {});
    advance_to(f.b, turn_step::end);
    advance_to(f.b, turn_step::main1);
    pass_priority(f.b, 1);
    report(f.b.active_player == 1 && f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {at(mine)}), name, "an instant");
    resolve_pending(f.b);
    report(!find_permanent(f.b, mine) && f.b.players[0].life == 22 && f.b.players[1].life == 24, name,
           "your own creature: you gain the life");
    // A player isn't a creature.
    report(!f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {{1, -1}}), name, "creatures only");
}

void test_dark_confidant(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Dark Confidant";
    for (const std::string& top : {std::string("Grizzly Bear"), std::string("Forest")}) {
        fixture f(deck, all);
        f.field(0, name);
        f.next_upkeep();
        put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
        // The trigger is already waiting: put the known card on top before it resolves.
        put_on_library_top(f.b, 0, f.get(top));
        const auto library = f.b.players[0].library.size();
        report(f.b.active_player == 0 && f.b.priority.pending.size() + f.b.priority.stack.size() == 1, name,
               "at the beginning of your upkeep");
        resolve_pending(f.b);
        const auto& hand = f.b.players[0].hand;
        const bool held = hand.size() == 1 && hand.front().source->card_name == top;
        report(held && f.b.players[0].library.size() == library - 1, name, "the top card goes into your hand");
        const int value = top == "Forest" ? 0 : 2;
        report(f.b.players[0].life == 20 - value && f.b.players[1].life == 20, name,
               "you lose life equal to its mana value");
    }
    // Only your upkeep.
    fixture f(deck, all);
    f.field(0, name);
    set_hand(f.b, 0, {});
    advance_to(f.b, turn_step::end);
    advance_to(f.b, turn_step::main1);
    report(f.b.active_player == 1 && f.b.players[0].hand.empty() && f.b.players[0].life == 20, name,
           "not on an opponent's upkeep");
    const permanent* object = find_permanent(f.b, f.first(0, name));
    report(object && current_power(f.b, *object) == 2 && current_toughness(f.b, *object) == 1, name, "a 2/1");
}

void test_ivora(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ivora, Insatiable Heir";
    fixture f(deck, all);
    report(!f.cast(name, pool_of(0, 0, 0, 0, 0, 2)), name, "costs {1}{R}");
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 1)), name, "cast");
    resolve_pending(f.b);
    const int ivora = f.first(0, name);
    const int blood = f.first(0, "Blood");
    const permanent* token = find_permanent(f.b, blood);
    report(ivora && f.count(0, "Blood") == 1 && token && token->source->token &&
           current_has_type(f.b, *token, card_type::artifact), name, "enters: a Blood token");
    // Blood: {1}, {T}, Discard a card, Sacrifice this artifact: Draw a card.
    const auto hand = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Lightning Bolt")});
    report(!f.activate(blood, 1, pool_of(0, 0, 0, 0, 0, 1)), name, "Blood needs a discard");
    report(!f.activate(blood, 1, {}, {hand[0]}), name, "Blood costs {1}");
    report(f.activate(blood, 1, pool_of(0, 0, 0, 0, 0, 1), {hand[0]}) && f.count(0, "Blood") == 0 &&
           f.b.players[0].hand.size() == 1, name, "discard a card, sacrifice the Blood");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == 2 && f.counters(ivora) == 1, name,
           "Blood draws a card; discarding puts a +1/+1 counter on Ivora");
    // An opponent's discard doesn't count.
    const int theirs = set_hand(f.b, 1, {f.get("Grizzly Bear")}).front();
    engine_detail::move_cards_simultaneously(f.b, {{theirs, {zone::graveyard}, true}});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.counters(ivora) == 1, name, "only your discards");
    // Combat damage to a player: another Blood. Trample carries damage past a blocker.
    const int wall = f.field(1, "Grizzly Bear");
    find_permanent(f.b, ivora)->counters["+1/+1"] = 3;   // a 4/4
    f.attack(ivora, wall);
    report(f.b.players[1].life == 18 && f.count(0, "Blood") == 1, name,
           "trample: combat damage to the player makes a Blood");
    const permanent* object = find_permanent(f.b, ivora);
    report(object && current_has_keyword(f.b, *object, keyword::trample), name, "trample");
    // Another creature of yours dealing the damage doesn't count.
    fixture g(deck, all);
    g.field(0, name);
    const int bear = g.field(0, "Grizzly Bear");
    g.attack(bear);
    report(g.b.players[1].life == 18 && g.count(0, "Blood") == 0, name, "only Ivora's own combat damage");
}

void test_psychic_frog(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Psychic Frog";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 1, 1, 0, 0, 0)), name, "costs {U}{B}");
    resolve_pending(f.b);
    const int frog = f.first(0, name);
    const permanent* object = find_permanent(f.b, frog);
    report(object && current_power(f.b, *object) == 1 && current_toughness(f.b, *object) == 2, name, "a 1/2");
    // Discard a card: Put a +1/+1 counter on this creature.
    const auto hand = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Lightning Bolt"), f.get("Sol Ring")});
    report(!f.activate(frog, 1, {}), name, "needs a discard");
    report(f.activate(frog, 1, {}, {hand[0]}), name, "discard a card");
    resolve_pending(f.b);
    report(f.counters(frog) == 1 && f.b.players[0].graveyard.size() == 1, name, "a +1/+1 counter");
    // Exile three cards from your graveyard: flying until end of turn.
    add_to_graveyard(f.b, 0, f.get("Forest"));
    const int third = add_to_graveyard(f.b, 0, f.get("Forest"));
    const auto& graveyard = f.b.players[0].graveyard;
    report(!f.activate(frog, 2, {}, {}, {graveyard[0].id, graveyard[1].id}), name, "needs three cards");
    report(f.activate(frog, 2, {}, {}, {graveyard[0].id, graveyard[1].id, third}) &&
           f.b.players[0].graveyard.empty(), name, "exile three cards from your graveyard");
    resolve_pending(f.b);
    report(current_has_keyword(f.b, *find_permanent(f.b, frog), keyword::flying), name, "gains flying");
    // Combat damage to a player: draw a card. Blocked: no card.
    const auto before = f.b.players[0].hand.size();
    f.attack(frog);
    report(f.b.players[1].life == 18 && f.b.players[0].hand.size() == before + 1, name,
           "combat damage to a player: draw a card");
    advance_to(f.b, turn_step::cleanup);
    report(!current_has_keyword(f.b, *find_permanent(f.b, frog), keyword::flying), name, "until end of turn");
    fixture g(deck, all);
    const int other = g.field(0, name);
    const int bear = g.field(1, "Grizzly Bear");
    const auto cards = g.b.players[0].hand.size();
    g.attack(other, bear);
    report(g.b.players[0].hand.size() == cards && g.b.players[1].life == 20, name, "blocked: no card");
    // Another creature of yours dealing the damage doesn't count.
    fixture h(deck, all);
    h.field(0, name);
    const int attacker = h.field(0, "Grizzly Bear");
    const auto held = h.b.players[0].hand.size();
    h.attack(attacker);
    report(h.b.players[1].life == 18 && h.b.players[0].hand.size() == held, name, "only this creature");
}
}

void run_cube_stage3e_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 3 combat damage triggers, discard and exile costs, amounts from objects\n";
    test_swords_to_plowshares(deck, all);
    test_dark_confidant(deck, all);
    test_ivora(deck, all);
    test_psychic_frog(deck, all);
}
