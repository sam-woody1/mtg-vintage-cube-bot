// Engine tests for Stage 7 part 6 (lane X): one-off pieces for single cube cards, with original
// fixture cards 660-679 (cards.sql).
#include "abilities.h"
#include "casting_permissions.h"
#include "combat.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "mana_abilities.h"
#include "library_look.h"
#include "mana_payment.h"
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

void test_event_counters(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.field(0, "Counter Keeper");
    const int bear = f.field(0, "Grizzly Bear");
    const int plain = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    f.find(bear)->counters["+1/+1"] = 2;
    f.find(theirs)->counters["+1/+1"] = 1;
    CHECK(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(plain)}));
    CHECK(f.count(0, "Squire") == 0);   // no +1/+1 counter on it
    CHECK(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(theirs)}));
    CHECK(f.count(0, "Squire") == 0);   // not a creature you control
    CHECK(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}));   // a 4/4: dies to two
    CHECK(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}));
    resolve_pending(f.b);
    CHECK(f.object(bear) == nullptr && f.count(0, "Squire") == 2);   // one per counter it had
}

void test_cost_reduction_to_zero(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int tinker = f.field(0, "Slim Tinker");
    const int mutagen = engine_detail::create_tokens(f.b, 0, card_ref{f.get("Mutagen")}, 1).front();
    const int bear = f.field(0, "Grizzly Bear");
    const auto& ability = f.object(mutagen)->source->activated_abilities.front();
    CHECK(activation_mana_cost(f.b, 0, ability, f.object(mutagen), nullptr).mana_value() == 0);   // {1} to {0}
    CHECK(f.activate(0, mutagen, 1, {at(bear)}));
    resolve_pending(f.b);
    CHECK(f.counters(bear, "+1/+1") == 1 && f.object(mutagen) == nullptr);
    // Only artifact tokens: Slim Tinker's own creature isn't one.
    CHECK(ability_cost_reduction(f.b, 0, f.object(tinker), true) == 0);
}

void test_toughness_over_power(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.field(0, "Grizzly Bear");   // 2/2: not counted
    const std::size_t before = f.hand(0);
    CHECK(f.cast("Lanky Sage", pool_of(0, 1, 0, 0, 0, 2)));
    CHECK(f.hand(0) == before + 1);   // itself, a 0/3
    const int sage = f.first(0, "Lanky Sage");
    f.find(sage)->summoning_sick = false;
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    CHECK(f.activate(0, sage, 2, {}, pool_of(0, 1, 0, 0, 0, 0)));
    resolve_pending(f.b);
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, sage)}));
    pass_pair(f.b);
    CHECK(declare_blockers(f.b, {}));
    advance_to(f.b, turn_step::end_combat);
    CHECK(f.b.players[1].life == 17);   // its toughness, 3
    CHECK(f.b.damage_by_toughness.size() == 1);
    f.next_upkeep_of(1);
    CHECK(f.b.damage_by_toughness.empty());   // this turn only
}

target player_target(int player) {
    target t;
    t.player_index = player;
    return t;
}

target spell_target(int id) {
    target t;
    t.stack_id = id;
    return t;
}

void test_spell_becomes_target(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        f.field(0, "Spell Watcher");
        const std::size_t before = f.hand(0);
        const int bear = f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
        CHECK(bear > 0);
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Wayward Gust", pool_of(0, 1, 0, 0, 0, 0), {spell_target(bear)}) > 0);
        resolve_pending(f.b);
        CHECK(f.hand(0) == before + 2);   // an opponent's spell targeted it: drew one; the Bear came back
    }
    {   // Your own spell, or a noncreature spell: nothing.
        fixture f(deck, all);
        f.field(0, "Spell Watcher");
        const int bear = f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
        CHECK(f.start(0, "Wayward Gust", pool_of(0, 1, 0, 0, 0, 0), {spell_target(bear)}) > 0);
        CHECK(trigger_choice_player(f.b) < 0 && f.b.priority.pending.empty());
        resolve_pending(f.b);
        const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)});
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Wayward Gust", pool_of(0, 1, 0, 0, 0, 0), {spell_target(bolt)}) > 0);
        CHECK(trigger_choice_player(f.b) < 0 && f.b.priority.pending.empty());
    }
}

void test_counter_spell_or_ability(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // An activated ability.
        fixture f(deck, all);
        const int lens = f.field(1, "Spinning Lens");
        const std::size_t before = f.hand(1);
        CHECK(f.activate(1, lens, 1, {}));
        const int ability = f.b.priority.stack.back().id;
        engine_detail::grant_priority(f.b, 0);
        CHECK(f.start(0, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {spell_target(ability)}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.priority.stack.empty() && f.object(lens) != nullptr);   // countered: the Lens stays
        CHECK(f.hand(1) == before + 1);   // its controller drew one (from Stack Snap)
    }
    {   // A spell.
        fixture f(deck, all);
        engine_detail::grant_priority(f.b, 1);
        const int bolt = f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(0)});
        CHECK(bolt > 0);
        const std::size_t before = f.hand(1);
        engine_detail::grant_priority(f.b, 0);
        CHECK(f.start(0, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {spell_target(bolt)}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == 20 && f.b.players[1].graveyard.size() == 1 && f.hand(1) == before + 1);
    }
    {   // Not a permanent or a player; nothing on the stack: no legal target.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(!f.start(0, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {at(bear)}));
        CHECK(!f.start(0, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {player_target(1)}));
    }
}

void test_then_not_creature(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int lamb = f.field(0, "Lasting Lamb");
    CHECK(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(lamb)}));
    resolve_pending(f.b);
    const int back = f.first(0, "Lasting Lamb");
    CHECK(back != 0 && back != lamb);   // returned: a new object
    CHECK(!current_has_type(f.b, *f.object(back), card_type::creature) &&
          current_has_type(f.b, *f.object(back), card_type::enchantment));
    // Not a creature now: destroyed again, it stays in the graveyard ("if it was a creature").
    CHECK(f.cast("Vindicate", pool_of(1, 0, 1, 0, 0, 1), {at(back)}));
    resolve_pending(f.b);
    CHECK(f.first(0, "Lasting Lamb") == 0 && f.b.players[0].graveyard.size() >= 1);
}

void test_spells_cant_be_countered(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        f.field(0, "Hushed Hall");
        const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)});
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {spell_target(bolt)}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 17);   // not countered
        // "Unless its controller pays": nothing is asked.
        const int again = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)});
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Toll Ward", pool_of(0, 1, 0, 0, 0, 1), {spell_target(again)}) > 0);
        pass_pair(f.b);
        CHECK(!mana_payment_for(f.b, 0));
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 14);
    }
    {   // Only its controller's spells; abilities can still be countered.
        fixture f(deck, all);
        f.field(1, "Hushed Hall");
        const int lens = f.field(0, "Spinning Lens");
        CHECK(f.activate(0, lens, 1, {}));
        const int ability = f.b.priority.stack.back().id;
        const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)});
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {spell_target(bolt)}) > 0);
        pass_pair(f.b);
        CHECK(f.b.players[1].life == 20 && f.b.priority.stack.size() == 1);   // the Bolt is countered
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {spell_target(ability)}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.priority.stack.empty() && f.object(lens) != nullptr);
    }
}

void test_attacks_player_this_combat(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int brute = f.field(0, "Grave Brute");
    const int bear = f.field(0, "Grizzly Bear");
    const int walker = f.field(1, "Ashen Tactician");
    f.find(walker)->counters["loyalty"] = 5;
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    add_to_graveyard(f.b, 1, f.get("Spinning Lens"));   // the opponent's graveyard doesn't count
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(f.power(brute) == 3 && f.toughness(brute) == 3);   // creature and instant: +2/+2
    CHECK(f.b.must_attack_player.size() == 1);
    CHECK(!declare_attackers(f.b, {}));
    CHECK(!declare_attackers(f.b, {f.index_of(0, bear)}));
    CHECK(!declare_attackers(f.b, {f.index_of(0, brute)}, {walker}));   // the player, not a planeswalker
    CHECK(declare_attackers(f.b, {f.index_of(0, brute), f.index_of(0, bear)}, {0, walker}));
    pass_pair(f.b);
    CHECK(declare_blockers(f.b, {}));
    advance_to(f.b, turn_step::main2);
    CHECK(f.b.must_attack_player.empty());   // this combat only
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    CHECK(f.power(brute) == 1);   // until end of turn
}

void test_gained_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int lantern = f.field(0, "Dormant Lantern");
    advance_to(f.b, turn_step::cleanup);
    CHECK(f.b.players[0].life == 20);   // not gained yet
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    CHECK(f.activate(0, lantern, 1, {}, pool_of(0, 0, 0, 0, 0, 3)));
    resolve_pending(f.b);
    advance_to(f.b, turn_step::cleanup);
    CHECK(f.b.players[0].life == 21);
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::cleanup);
    CHECK(f.b.players[0].life == 21);   // "your" end step only
    // A new object doesn't have it.
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    engine_detail::move_card(f.b, lantern, {zone::hand});
    CHECK(f.first(0, "Dormant Lantern") == 0);
    f.field(0, "Dormant Lantern");
    advance_to(f.b, turn_step::cleanup);
    CHECK(f.b.players[0].life == 21);
}

void test_grant_sacrifice_mana(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int lens = f.field(0, "Spinning Lens");
    const int theirs = f.field(1, "Spinning Lens");
    CHECK(f.cast("Ash Offering", pool_of(0, 0, 0, 1, 0, 0)));
    const int later = f.field(0, "Spinning Lens");   // after it resolved: not affected (rule 611.2c)
    CHECK(mana_abilities_of(f.b, *f.object(lens)).size() == 1 && mana_abilities_of(f.b, *f.object(later)).empty() &&
          mana_abilities_of(f.b, *f.object(theirs)).empty());
    const int index = mana_abilities_of(f.b, *f.object(lens)).front().index;
    CHECK(apply_game_action(f.b, {0, mana_action{lens, index}}));
    CHECK(f.object(lens) == nullptr && f.b.players[0].mana.red == 1);   // sacrificed for {R}
    // Until end of turn.
    const int other = f.field(0, "Spinning Lens");
    CHECK(f.cast("Ash Offering", pool_of(0, 0, 0, 1, 0, 0)));
    CHECK(!mana_abilities_of(f.b, *f.object(other)).empty());
    f.next_upkeep_of(1);
    CHECK(mana_abilities_of(f.b, *f.object(other)).empty() && f.b.granted_mana_abilities.empty());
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
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 662", "event_counters with an amount"},
        {"UPDATE card_effects SET counter_kind = NULL WHERE card_id = 662", "event_counters with no counter_kind"},
        {"UPDATE card_effects SET action = 'draw', token_card_id = NULL WHERE card_id = 662",
         "event_counters on a draw"},
        {"UPDATE card_triggers SET event = 'enters', filter = NULL WHERE card_id = 662",
         "event_counters on an enters trigger"},
        {"UPDATE card_triggers SET filter = 'creature +1/+1_counter +1/+1_counter' WHERE card_id = 662",
         "a repeated +1/+1_counter term"},
        {"UPDATE card_static_abilities SET effect = 'cost_increase' WHERE card_id = 663",
         "no_minimum on another static"},
        {"UPDATE card_effects SET count_filter = 'creature toughness>power toughness>power' WHERE card_id = 664 "
         "AND event = 'triggered'",
         "a repeated toughness>power term"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 664 AND event = 'activated'",
         "assigns_damage_by_toughness with an amount"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 664 AND event = 'activated'",
         "assigns_damage_by_toughness on a player"},
        {"UPDATE card_triggers SET subject = 'self' WHERE card_id = 665", "spell_becomes_target about itself"},
        {"UPDATE card_effects SET target_filter = 'creature' WHERE card_id = 666 AND position = 1",
         "spell_or_ability with a target_filter"},
        {"UPDATE card_effects SET unless_pays = '{1}' WHERE card_id = 666 AND position = 1",
         "spell_or_ability unless its controller pays"},
        {"UPDATE card_effects SET target = 'spell_or_ability' WHERE card_id = 666 AND position = 2",
         "spell_or_ability on a draw"},
        {"UPDATE card_effects SET mode = 2 WHERE card_id = 1384 AND position = 2",
         "a modal target_controller after another mode's target"},
        {"UPDATE card_ability_modes SET choose_min = 0 WHERE card_id = 464", "choose up to one on an activated ability"},
        {"DELETE FROM card_types WHERE card_id = 667 AND type = 'Enchantment'", "then_not_creature: not an enchantment"},
        {"UPDATE card_effects SET then_not_creature = 1 WHERE card_id = 661", "then_not_creature on another action"},
        {"UPDATE card_static_abilities SET player = 'opponent' WHERE card_id = 668", "opponents' spells can't be countered"},
        {"UPDATE card_static_abilities SET player = NULL WHERE card_id = 668", "spells_cant_be_countered with no player"},
        {"UPDATE card_static_abilities SET condition = 'your_turn' WHERE card_id = 668",
         "spells_cant_be_countered with a condition"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 669 AND position = 1",
         "attacks_player_this_combat on a target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 669 AND position = 1", "attacks_player_this_combat amount"},
        {"DELETE FROM card_effects WHERE card_id = 670 AND event = 'activated'", "a gained trigger never gained"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 670 AND event = 'activated'", "gain_ability naming nothing"},
        {"UPDATE card_effects SET count_filter = NULL WHERE card_id = 671", "grant_sacrifice_mana to nothing"},
        {"UPDATE card_effects SET mana = NULL WHERE card_id = 671", "grant_sacrifice_mana with no mana"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 671", "grant_sacrifice_mana to an opponent"},
        {"UPDATE card_effects SET count_filter = 'artifact opponent_controls' WHERE card_id = 671",
         "grant_sacrifice_mana naming a controller"},
        {"UPDATE card_effects SET continuous_operation = 'grant_keyword', continuous_argument = 'flying', "
         "continuous_power = NULL, continuous_toughness = NULL WHERE card_id = 669 AND position = 2",
         "graveyard_card_types on a keyword"},
    };
    expect_rejected_rows(rows, "lane X one-off rows");
}
}

void run_one_off_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_damage_cant_be_prevented(deck, all);
    test_destroy_chosen_random(deck, all);
    test_event_counters(deck, all);
    test_cost_reduction_to_zero(deck, all);
    test_toughness_over_power(deck, all);
    test_spell_becomes_target(deck, all);
    test_counter_spell_or_ability(deck, all);
    test_then_not_creature(deck, all);
    test_spells_cant_be_countered(deck, all);
    test_attacks_player_this_combat(deck, all);
    test_gained_trigger(deck, all);
    test_grant_sacrifice_mana(deck, all);
    test_rejected_rows();
}
