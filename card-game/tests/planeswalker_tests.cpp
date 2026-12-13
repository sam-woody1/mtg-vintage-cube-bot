// Engine tests for planeswalkers: loyalty, loyalty abilities, damage, state-based actions and
// attacking them; the previous_target kind and the delirium and alternative_paid conditions.
// Fixture cards 166-169.
#include "abilities.h"
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "test_support.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target player_target(int player) {
    target t;
    t.player_index = player;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Casts the planeswalker from hand for its mana and lets it resolve; returns its object ID.
    int walker(int player, const std::string& name, const mana_pool& pool) {
        engine_detail::grant_priority(b, player);
        if (!start(player, name, pool)) return 0;
        resolve_pending(b);
        return first(player, name);
    }
    // An opponent's planeswalker, put straight onto the battlefield with its printed loyalty.
    int their_walker(const std::string& name) {
        const int id = field(1, name);
        find_permanent(b, id)->counters["loyalty"] = get(name).loyalty;
        return id;
    }
    bool activate(int player, int source, int index, std::vector<target> targets = {}, int x = 0) {
        engine_detail::grant_priority(b, player);
        activation_payment payment;
        payment.choice.x = x;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), payment}});
    }
    int loyalty(int id) const {
        const auto* object = find_permanent(b, id);
        return object ? object->counter_count("loyalty") : -1;
    }
    int named(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    // Player 0's next turn, at its first main phase.
    void next_turn_of(int player) {
        next_upkeep_of(player);
        advance_to(b, turn_step::main1);
    }
};

const mana_pool tactician_mana = pool_of(0, 0, 0, 1, 0, 2);

void test_loyalty_abilities(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int ashen = f.walker(0, "Ashen Tactician", tactician_mana);
    CHECK(ashen > 0 && f.loyalty(ashen) == 3);   // it enters with its printed loyalty
    const int life = f.b.players[0].life;
    CHECK(f.activate(0, ashen, 1));
    CHECK(f.loyalty(ashen) == 4);   // +1 is paid as it is activated
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == life + 2);
    // Once per turn, whichever ability.
    CHECK(!f.activate(0, ashen, 1));
    CHECK(!f.activate(0, ashen, 3, {at(f.field(1, "Grizzly Bear"))}));
    f.next_turn_of(0);
    const int bear = f.field(1, "Grizzly Bear");
    CHECK(f.activate(0, ashen, 3, {at(bear)}));
    CHECK(f.loyalty(ashen) == 2);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, bear));
    f.next_turn_of(0);
    // -2 with 2 counters is fine; -X can't remove more than it has.
    CHECK(!f.activate(0, ashen, 4, {player_target(1)}, 3));
    CHECK(!f.activate(0, ashen, 4, {player_target(1)}, -1));
    CHECK(f.activate(0, ashen, 4, {player_target(1)}, 2));
    CHECK(f.loyalty(ashen) == -1 && f.count(0, "Ashen Tactician") == 0);   // 0 loyalty: it dies at once
    CHECK(f.named(f.b.players[0].graveyard, "Ashen Tactician") == 1);
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 18);   // the ability still resolves, with X = 2
}

void test_loyalty_timing(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int ashen = f.walker(0, "Ashen Tactician", tactician_mana);
        CHECK(f.start(0, "Quick Ember", pool_of(0, 0, 0, 1, 0, 2), {player_target(1)}) > 0);
        CHECK(!f.activate(0, ashen, 1));   // not with a spell on the stack
        resolve_pending(f.b);
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        CHECK(!f.activate(0, ashen, 1));   // not on an opponent's turn
        CHECK(!f.activate(1, ashen, 1));   // nor by its controller's opponent
    }
    {
        // Dawnwatch Sage: flash, and loyalty abilities at instant speed the turn it entered.
        fixture f(deck, all);
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        const int sage = f.walker(0, "Dawnwatch Sage", pool_of(0, 1, 0, 0, 0, 1));
        CHECK(sage > 0 && f.loyalty(sage) == 2);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.activate(0, sage, 1));
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == hand + 1 && f.loyalty(sage) == 3);
        CHECK(!f.activate(0, sage, 1));   // still once per turn
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        CHECK(!f.activate(0, sage, 1));   // a later turn: sorcery speed again
        f.next_turn_of(0);
        CHECK(f.activate(0, sage, 1));
    }
}

void test_previous_target(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int ashen = f.walker(0, "Ashen Tactician", tactician_mana);
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(f.activate(0, ashen, 2, {at(bear)}));
    CHECK(f.loyalty(ashen) == 3);   // 0 costs nothing
    resolve_pending(f.b);
    const auto* grown = find_permanent(f.b, bear);
    CHECK(grown && grown->counter_count("+1/+1") == 1 && current_has_keyword(f.b, *grown, keyword::first_strike));
    f.next_turn_of(0);
    CHECK(f.activate(0, ashen, 2, {target{}}));   // "up to one": none, and "it" is nothing
    resolve_pending(f.b);
    CHECK(f.b.priority.stack.empty());
}

void test_damage_to_planeswalkers(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int ashen = f.their_walker("Ashen Tactician");
    CHECK(ashen > 0);
    engine_detail::grant_priority(f.b, 0);
    // "Any target" includes a planeswalker; its damage removes loyalty counters.
    CHECK(f.start(0, "Quick Ember", pool_of(0, 0, 0, 1, 0, 2), {at(ashen)}) > 0);
    resolve_pending(f.b);
    CHECK(f.loyalty(ashen) == 1 && f.b.players[1].life == 20);
    CHECK(find_permanent(f.b, ashen)->damage_marked == 0);   // a noncreature planeswalker marks no damage
    // "Target creature or planeswalker": not a player.
    CHECK(!f.start(0, "Frostbite Shard", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}));
    CHECK(f.start(0, "Frostbite Shard", pool_of(0, 0, 0, 1, 0, 0), {at(ashen)}) > 0);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, ashen) && f.named(f.b.players[1].graveyard, "Ashen Tactician") == 1);
    // A creature still takes damage as a creature.
    const int bear = f.field(1, "Grizzly Bear");
    CHECK(f.start(0, "Frostbite Shard", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, bear));
}

void test_delirium_and_alternative(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);   // delirium: 4 damage instead of 2, to the same target
        const int ashen = f.their_walker("Ashen Tactician");
        f.b.players[0].graveyard.clear();
        for (const char* name : {"Grizzly Bear", "Forest", "Quick Ember", "Ruin Ledger"})
            add_to_graveyard(f.b, 0, f.get(name));
        engine_detail::grant_priority(f.b, 0);
        const auto* walker = find_permanent(f.b, ashen);
        CHECK(walker);
        find_permanent(f.b, ashen)->counters["loyalty"] = 4;
        CHECK(f.start(0, "Frostbite Shard", pool_of(0, 0, 0, 1, 0, 0), {at(ashen)}) > 0);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, ashen));
    }
    {
        fixture f(deck, all);   // without delirium: 2
        const int ashen = f.their_walker("Ashen Tactician");
        f.b.players[0].graveyard.clear();
        engine_detail::grant_priority(f.b, 0);
        CHECK(f.start(0, "Frostbite Shard", pool_of(0, 0, 0, 1, 0, 0), {at(ashen)}) > 0);
        resolve_pending(f.b);
        CHECK(f.loyalty(ashen) == 1);
    }
    for (const bool alternative : {false, true}) {
        fixture f(deck, all);
        const int ashen = f.their_walker("Ashen Tactician");
        engine_detail::grant_priority(f.b, 0);
        const auto theirs = f.b.players[1].hand.size();
        const int index = put_in_hand(f.b, 0, f.get("Shadow Bargain"));
        cost_choice choice;
        choice.option = alternative ? 1 : 0;
        f.b.players[0].mana = alternative ? pool_of(0, 0, 1, 0, 0, 1) : pool_of(0, 0, 2, 0, 0, 3);
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {at(ashen)}, choice}}));
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, ashen) && f.named(f.b.exile, "Ashen Tactician") == 1);
        CHECK(f.b.players[1].hand.size() == theirs + (alternative ? 1 : 0));   // only if {1}{B} was paid
    }
}

void test_attacking_planeswalkers(const std::vector<card>& deck, const std::vector<card>& all) {
    const auto setup = [&](fixture& f, int& ashen, int& hound) {
        ashen = f.their_walker("Ashen Tactician");
        hound = f.field(0, "Raiding Hound");
        advance_to(f.b, turn_step::declare_attackers);
    };
    {
        fixture f(deck, all);
        int ashen = 0, hound = 0;
        setup(f, ashen, hound);
        const int bear = f.field(1, "Grizzly Bear");
        const auto index = [&](int id) {
            const auto& field = f.b.players[0].battlefield;
            for (std::size_t i = 0; i < field.size(); ++i)
                if (field[i].id == id) return static_cast<int>(i);
            return -1;
        };
        CHECK(!declare_attackers(f.b, {index(hound)}, {bear}));        // a creature isn't attackable
        CHECK(!declare_attackers(f.b, {index(hound)}, {ashen, 0}));   // one per attacker
        const int mine = f.field(0, "Dawnwatch Sage");
        find_permanent(f.b, mine)->counters["loyalty"] = 2;
        CHECK(mine > 0 && !declare_attackers(f.b, {index(hound)}, {mine}));   // not your own planeswalker
        const auto hand = f.b.players[0].hand.size();
        CHECK(declare_attackers(f.b, {index(hound)}, {ashen}));
        CHECK(find_permanent(f.b, hound)->attacking_planeswalker == ashen);
        resolve_pending(f.b);
        advance_to(f.b, turn_step::end);
        // 2 damage to the planeswalker, none to the player; "deals combat damage to a player" doesn't trigger.
        CHECK(f.loyalty(ashen) == 1 && f.b.players[1].life == 20 && f.b.players[0].hand.size() == hand);
        CHECK(find_permanent(f.b, hound)->attacking_planeswalker == 0);
    }
    {
        // The attacked planeswalker is gone before damage: no damage to anyone.
        fixture f(deck, all);
        int ashen = 0, hound = 0;
        setup(f, ashen, hound);
        CHECK(apply_game_action(f.b, {0, attack_action{{hound}, {ashen}}}));
        engine_detail::move_card(f.b, ashen, {zone::graveyard});
        resolve_pending(f.b);
        advance_to(f.b, turn_step::end);
        CHECK(f.b.players[1].life == 20);
    }
    {
        // An attacker with no planeswalker list attacks the player.
        fixture f(deck, all);
        int ashen = 0, hound = 0;
        setup(f, ashen, hound);
        CHECK(apply_game_action(f.b, {0, attack_action{{hound}}}));
        resolve_pending(f.b);
        advance_to(f.b, turn_step::end);
        CHECK(f.b.players[1].life == 18 && f.loyalty(ashen) == 3);
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE cards SET loyalty = NULL WHERE id = 166", "a planeswalker without loyalty"},
        {"UPDATE cards SET loyalty = 3 WHERE id = 1", "loyalty on a creature"},
        {"UPDATE cards SET loyalty = 0 WHERE id = 166", "zero loyalty"},
        {"UPDATE card_activated_abilities SET mana_cost = '{1}' WHERE card_id = 166 AND ability_index = 1",
         "a loyalty ability with a mana cost"},
        {"UPDATE card_activated_abilities SET tap_source = 1 WHERE card_id = 166 AND ability_index = 1",
         "a loyalty ability that taps"},
        {"UPDATE card_activated_abilities SET sorcery_speed = 1 WHERE card_id = 166 AND ability_index = 1",
         "a loyalty ability with its own timing"},
        {"UPDATE card_activated_abilities SET loyalty_x = 1 WHERE card_id = 166 AND ability_index = 3",
         "-X with a fixed loyalty"},
        {"INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (144, 2, 1); "
         "INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) "
         "VALUES (144, 9, 'activated', 'draw', 1, 'you', 2)",
         "a loyalty ability on an artifact"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 167",
         "instant_speed_loyalty on others"},
        {"INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (152, 9, "
         "'instant_speed_loyalty', 'self')",
         "instant_speed_loyalty without loyalty abilities"},
        {"UPDATE card_effects SET target = 'previous_target' WHERE card_id = 166 AND position = 2",
         "previous_target with nothing before it"},
        {"UPDATE card_effects SET target = 'previous_target' WHERE card_id = 166 AND position = 1",
         "previous_target first in its ability"},
        {"UPDATE card_effects SET action = 'draw', amount = 1, continuous_operation = NULL, "
         "continuous_argument = NULL WHERE card_id = 166 AND position = 3",
         "previous_target with draw"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 166 AND position = 2",
         "previous_target after a player target"},
        {"UPDATE card_effects SET target = 'any' WHERE card_id = 166 AND position = 2",
         "a counter on 'it' after any target"},
        {"UPDATE card_effects SET condition = 'delirium' WHERE card_id = 166 AND position = 1",
         "delirium on an ability"},
        {"UPDATE card_effects SET condition = 'alternative_paid' WHERE card_id = 168 AND position = 1",
         "alternative_paid without an alternative cost"},
        {"UPDATE card_effects SET amount_x = 1, amount = 0 WHERE card_id = 166 AND position = 4",
         "amount_x on a fixed loyalty ability"},
    };
    expect_rejected_rows(cases, "planeswalker rows");
}
}

void run_planeswalker_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Planeswalkers\n";
    test_loyalty_abilities(deck, all);
    test_loyalty_timing(deck, all);
    test_previous_target(deck, all);
    test_damage_to_planeswalkers(deck, all);
    test_delirium_and_alternative(deck, all);
    test_attacking_planeswalkers(deck, all);
    test_rejected_rows();
}
