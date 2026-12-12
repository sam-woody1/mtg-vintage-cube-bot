// Engine tests for Stage 3 part 5: "deals combat damage to a player" triggers, discard and
// graveyard-exile activation costs, and amounts read from objects (a target's power, the mana
// value of cards put into hand from the library). Fixture cards 116-120.
#include "combat.h"
#include "continuous_effects.h"
#include "damage.h"
#include "effects.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

namespace {
int field(Battle& b, int player, const card& c) { return b.players[player].battlefield[put_on_battlefield(b, player, c)].id; }
int index_of(const Battle& b, int player, int id) {
    const auto& objects = b.players[player].battlefield;
    for (std::size_t i = 0; i < objects.size(); ++i)
        if (objects[i].id == id) return static_cast<int>(i);
    return -1;
}
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

// Player 0 attacks with `attackers`; player 1 blocks as given. Ends after combat, with any
// triggers resolved.
void fight(Battle& b, const std::vector<int>& attackers, const std::vector<block>& blocks = {}) {
    advance_to(b, turn_step::declare_attackers);
    std::vector<int> indexes;
    for (int id : attackers) indexes.push_back(index_of(b, b.active_player, id));
    CHECK(declare_attackers(b, indexes));
    resolve_pending(b);
    pass_pair(b);
    CHECK(declare_blockers(b, blocks));
    advance_to(b, turn_step::end_combat);
    resolve_pending(b);
}

void test_combat_damage_triggers(const std::vector<card>& deck, const std::vector<card>& all) {
    const card hound = find_card(all, "Raiding Hound");
    const card chronicler = find_card(all, "War Chronicler");
    const card bear = find_card(all, "Grizzly Bear");
    {   // Unblocked: it deals combat damage to the player and draws.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int attacker = field(b, 0, hound);
        find_permanent(b, attacker)->summoning_sick = false;
        const auto hand = b.players[0].hand.size();
        fight(b, {attacker});
        CHECK(b.players[1].life == 18 && b.players[0].hand.size() == hand + 1);
    }
    {   // Blocked: no damage to a player, no trigger.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int attacker = field(b, 0, hound);
        find_permanent(b, attacker)->summoning_sick = false;
        const int blocker = field(b, 1, bear);
        const auto hand = b.players[0].hand.size();
        fight(b, {attacker}, {{index_of(b, 1, blocker), attacker}});
        CHECK(b.players[1].life == 20 && b.players[0].hand.size() == hand);
    }
    {   // Prevented damage isn't dealt.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int attacker = field(b, 0, hound);
        find_permanent(b, attacker)->summoning_sick = false;
        CHECK(prevent_combat_damage_this_turn(b, "test"));
        const auto hand = b.players[0].hand.size();
        fight(b, {attacker});
        CHECK(b.players[1].life == 20 && b.players[0].hand.size() == hand);
    }
    {   // Noncombat damage from it doesn't count.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int source = field(b, 0, hound);
        const auto hand = b.players[0].hand.size();
        engine_detail::deal_damage(b, {{{1}, 2, source, "Raiding Hound", false, false}});
        engine_detail::grant_priority(b, 0);
        resolve_pending(b);
        CHECK(b.players[1].life == 18 && b.players[0].hand.size() == hand);
    }
    {   // "Another creature you control ... to an opponent": once per other creature, not itself.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int watcher = field(b, 0, chronicler);
        const int one = field(b, 0, hound);
        const int two = field(b, 0, bear);
        for (int id : {watcher, one, two}) find_permanent(b, id)->summoning_sick = false;
        fight(b, {watcher, one, two});
        CHECK(b.players[1].life == 15 && b.players[0].life == 22);
        // An opponent's creature dealing damage to you doesn't count.
        set_hand(b, 0, {});
        advance_to(b, turn_step::end);
        advance_to(b, turn_step::main1);
        CHECK(b.active_player == 1);
        const int theirs = field(b, 1, bear);
        find_permanent(b, theirs)->summoning_sick = false;
        for (int id : {watcher, one, two}) find_permanent(b, id)->tapped = true;   // no blockers
        fight(b, {theirs});
        CHECK(b.players[0].life == 20);
    }
}

void test_card_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    const card scholar = find_card(all, "Pyre Scholar");
    const card bear = find_card(all, "Grizzly Bear");
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int source = field(b, 0, scholar);
    const auto hand = set_hand(b, 0, {bear, bear});
    const int other_hand = set_hand(b, 1, {bear}).front();
    const auto activate = [&](int index, std::vector<int> discards, std::vector<int> exiles, const mana_pool& pool = {}) {
        activation_payment payment;
        payment.choice.discard_ids = std::move(discards);
        payment.choice.exile_ids = std::move(exiles);
        b.players[0].mana = pool;
        return apply_game_action(b, {0, activate_action{source, index, {}, payment}});
    };
    // Discard a card: exactly one card from your own hand.
    CHECK(!activate(1, {}, {}));
    CHECK(!activate(1, {hand[0], hand[1]}, {}));
    CHECK(!activate(1, {other_hand}, {}));
    CHECK(!activate(1, {source}, {}));
    CHECK(!activate(1, {hand[0]}, {hand[1]}));   // the ability has no exile cost
    CHECK(activate(1, {hand[0]}, {}));
    CHECK(b.players[0].hand.size() == 1 && b.players[0].graveyard.size() == 1);
    resolve_pending(b);
    CHECK(find_permanent(b, source)->counter_count("+1/+1") == 1);
    // Exile two cards from your graveyard: two different cards of your own.
    const int mine = add_to_graveyard(b, 0, bear);
    const int first = b.players[0].graveyard.front().id;
    const int theirs = add_to_graveyard(b, 1, bear);
    const auto one = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(!activate(2, {}, {mine}, one));
    CHECK(!activate(2, {}, {mine, mine}, one));
    CHECK(!activate(2, {}, {mine, theirs}, one));
    CHECK(!activate(2, {}, {mine, first}));   // and {1}
    const auto cards = b.players[0].hand.size();
    const auto exiled = b.exile.size();
    CHECK(activate(2, {}, {mine, first}, one));
    CHECK(b.players[0].graveyard.empty() && b.exile.size() == exiled + 2 && b.players[1].graveyard.size() == 1);
    resolve_pending(b);
    CHECK(b.players[0].hand.size() == cards + 1);
    // Discarding as a cost is a discard: "whenever you discard" sees it.
    const card watcher = find_card(all, "Ivora, Insatiable Heir");
    const int ivora = field(b, 0, watcher);
    CHECK(activate(1, {b.players[0].hand.front().id}, {}));
    resolve_pending(b);
    CHECK(find_permanent(b, ivora)->counter_count("+1/+1") == 1);
}

void test_object_amounts(const std::vector<card>& deck, const std::vector<card>& all) {
    const card bear = find_card(all, "Grizzly Bear");
    const card light = find_card(all, "Reckoning Light");
    const auto cast_light = [&](Battle& b, int target_id) {
        const int index = put_in_hand(b, 0, light);
        b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {at(target_id)}, {}}});
    };
    {   // Its controller gains life equal to its power, counters included.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int theirs = field(b, 1, bear);
        find_permanent(b, theirs)->counters["+1/+1"] = 1;
        CHECK(cast_light(b, theirs));
        resolve_pending(b);
        CHECK(!find_permanent(b, theirs) && b.players[1].life == 23 && b.players[0].life == 20);
        const int mine = field(b, 0, bear);
        CHECK(cast_light(b, mine));
        resolve_pending(b);
        CHECK(b.players[0].life == 22 && b.players[1].life == 23);
    }
    {   // If the target has gone, nothing happens.
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int theirs = field(b, 1, bear);
        CHECK(cast_light(b, theirs));
        engine_detail::move_card(b, theirs, {zone::graveyard});
        resolve_pending(b);
        CHECK(b.players[1].life == 20 && b.players[0].life == 20);
    }
    // At the beginning of your upkeep: the top two cards into your hand, and life lost equal to
    // their total mana value.
    const card oracle = find_card(all, "Oracle of Debts");
    for (const bool empty : {false, true}) {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        field(b, 0, oracle);
        set_hand(b, 0, {});
        advance_to(b, turn_step::end);
        advance_to(b, turn_step::main1);
        CHECK(b.active_player == 1 && b.players[0].life == 20);   // only your upkeep
        set_hand(b, 1, {});
        advance_to(b, turn_step::end);
        if (empty) b.players[0].library.clear();
        put_on_library_top(b, 0, find_card(all, "Lightning Bolt"));   // mana value 1
        put_on_library_top(b, 0, bear);                                  // mana value 2
        if (empty) b.players[0].library.clear();
        const auto library = b.players[0].library.size();
        advance_to(b, turn_step::upkeep);
        resolve_pending(b);
        const auto& hand = b.players[0].hand;
        const auto held = [&](const char* name) {
            return std::any_of(hand.begin(), hand.end(), [name](const card_instance& each) {
                return each.source->card_name == name;
            });
        };
        if (empty) {
            CHECK(b.players[0].life == 20 && hand.empty());
        } else {
            CHECK(b.active_player == 0 && hand.size() == 2 && held("Lightning Bolt") && held("Grizzly Bear") &&
                  b.players[0].library.size() == library - 2 && b.players[0].life == 17);
        }
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 120 AND position = 1", "top_to_hand for an opponent"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 120 AND position = 1", "top_to_hand of no cards"},
        {"UPDATE card_effects SET action = 'draw' WHERE card_id = 120 AND position = 2", "a draw of 'its mana value'"},
        {"UPDATE card_effects SET action = 'draw', amount = 1 WHERE card_id = 120 AND position = 1",
         "'its mana value' with no top_to_hand"},
        {"UPDATE card_effects SET amount_from = 'moved_mana_value', amount = 0 WHERE card_id = 5",
         "'its mana value' on a spell with no top_to_hand"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 119 AND position = 2", "an amount and amount_from"},
        {"UPDATE card_effects SET action = 'lose_life' WHERE card_id = 119 AND position = 2", "target_power on life loss"},
        {"UPDATE card_effects SET amount_from = 'target_power', amount = 0 WHERE card_id = 5",
         "target_power with no creature target"},
        {"UPDATE card_effects SET target = 'permanent' WHERE card_id = 119 AND position = 1",
         "target_power on a permanent target"},
        {"INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (5, 1, 'deals_combat_damage', 'self');"
         "UPDATE card_effects SET event = 'triggered' WHERE card_id = 5", "a combat damage trigger on an instant"},
        {"UPDATE card_activated_abilities SET discard_cost = -1 WHERE card_id = 118 AND ability_index = 1",
         "a negative discard cost"},
        {"UPDATE card_activated_abilities SET exile_graveyard_cost = -2 WHERE card_id = 118 AND ability_index = 2",
         "a negative exile cost"},
        {"UPDATE card_activated_abilities SET discard_cost = 1 WHERE card_id = 1175", "a cycling ability with a discard cost"},
        {"UPDATE card_activated_abilities SET exile_graveyard_cost = 1 WHERE card_id = 1175",
         "a cycling ability with an exile cost"},
    };
    expect_rejected_rows(cases, "stage 3 combat rows");
}
}

void run_stage3_combat_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Combat damage triggers, discard and exile costs, amounts from objects\n";
    test_combat_damage_triggers(deck, all);
    test_card_costs(deck, all);
    test_object_amounts(deck, all);
    test_rejected_rows();
}
