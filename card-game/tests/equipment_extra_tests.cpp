// Engine tests for Stage 7 part 6 (lane R): Equipment and attachments, with original fixture cards
// 540-559 (cards.sql). Counted stat bonuses, reconfigure, gained abilities, "deals combat damage to
// a creature" and an exact mana cost in a filter.
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "test_support.h"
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
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    int attached(int id) const { return object(id) ? object(id)->attached_to : -1; }
    bool creature(int id) const { return object(id) && current_has_type(b, *object(id), card_type::creature); }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
};

void test_counted_bonus(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Equipment: a bonus for each matching permanent or counter\n";
    fixture f(deck, all);
    const int plate = f.field(0, "Tallying Plate");
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(f.activate(0, plate, 1, {at(bear)}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.attached(plate) == bear && f.power(bear) == 3 && f.toughness(bear) == 2);   // one creature
    const int other = f.field(0, "Grizzly Bear");
    CHECK(f.power(bear) == 4 && f.power(other) == 2);   // two creatures; only the equipped one gets it
    f.field(1, "Grizzly Bear");
    CHECK(f.power(bear) == 4);   // an opponent's creature isn't "you control"
    // "You" is the Equipment's controller: equipping an opponent's creature isn't possible, so give
    // the opponent control of the Plate and see the count follow its controller.
    engine_detail::change_control(f.b, plate, 1);
    CHECK(f.attached(plate) == bear && f.power(bear) == 3);   // the opponent controls one creature
    // A timed "+1/+1 for each artifact you control" (Iron Man Armor's) counts for the affected object's
    // controller, and a 0/0 artifact that becomes a creature counts itself.
    const int totem = f.field(0, "Waking Totem");
    continuous_effect animate;
    animate.target_id = totem;
    animate.change.operation = continuous_operation::add_type;
    animate.change.type = card_type::creature;
    CHECK(add_continuous_effect(f.b, animate));
    continuous_effect zero;
    zero.target_id = totem;
    zero.change.operation = continuous_operation::set_stats;
    zero.change.stats = {0, 0};
    CHECK(add_continuous_effect(f.b, zero));
    continuous_effect count;
    count.target_id = totem;
    count.change.operation = continuous_operation::adjust_stats_per_count;
    count.change.stats = {1, 1};
    target_alternative artifacts;
    artifacts.types = {card_type::artifact};
    artifacts.controller = filter_controller::you;
    target_filter yours;
    yours.alternatives = {artifacts};
    count.change.per_count = std::make_shared<const target_filter>(yours);
    CHECK(add_continuous_effect(f.b, count));
    CHECK(f.power(totem) == 1 && f.toughness(totem) == 1);   // the Totem (the Plate is the opponent's)
    f.field(0, "Sol Ring");
    CHECK(f.power(totem) == 2);
}

void test_reconfigure(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Equipment: reconfigure\n";
    fixture f(deck, all);
    const int hook = f.field(0, "Grafting Hook");
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(f.creature(hook) && current_has_subtype(f.b, *f.object(hook), "Insect"));
    CHECK(!f.activate(0, hook, 2, {}, pool_of(0, 0, 0, 0, 0, 1)));   // unattach: only while attached
    CHECK(!f.activate(0, hook, 1, {at(hook)}, pool_of(0, 0, 0, 0, 0, 1)));   // not to itself
    CHECK(f.activate(0, hook, 1, {at(bear)}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    // Attached: not a creature, no creature types, still an Equipment artifact; state-based actions
    // leave it attached.
    CHECK(f.attached(hook) == bear && !f.creature(hook) && !current_has_subtype(f.b, *f.object(hook), "Insect") &&
          current_has_subtype(f.b, *f.object(hook), "Equipment") &&
          current_has_type(f.b, *f.object(hook), card_type::artifact));
    CHECK(f.power(bear) == 3 && f.toughness(bear) == 3);
    CHECK(f.activate(0, hook, 2, {}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(f.attached(hook) == 0 && f.creature(hook) && f.power(hook) == 1 && f.power(bear) == 2);
    // An opponent's creature isn't a legal choice; and the creature leaving unattaches it.
    CHECK(!f.activate(0, hook, 1, {at(f.field(1, "Grizzly Bear"))}, pool_of(0, 0, 0, 0, 0, 1)));
    CHECK(f.activate(0, hook, 1, {at(bear)}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    engine_detail::grant_priority(f.b, 1);
    CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0);   // 3 damage to a 3/3
    resolve_pending(f.b);
    CHECK(!f.object(bear));
    CHECK(f.attached(hook) == 0 && f.creature(hook));
}

void test_gained_ability(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Equipment: abilities a permanent gains from its own instruction\n";
    fixture f(deck, all);
    const int totem = f.field(0, "Waking Totem");
    CHECK(mana_abilities_of(f.b, *f.object(totem)).empty());
    CHECK(f.activate(0, totem, 1, {}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    const auto abilities = mana_abilities_of(f.b, *f.object(totem));
    CHECK(abilities.size() == 1 && abilities[0].options.size() == 1 &&
          abilities[0].options[0] == parse_mana_cost("{G}"));
    // Gaining it again adds nothing; a new object starts without it.
    CHECK(f.activate(0, totem, 1, {}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(mana_abilities_of(f.b, *f.object(totem)).size() == 1 && f.object(totem)->gained_abilities.size() == 1);
    const auto moved = engine_detail::move_card(f.b, totem, {zone::battlefield, 0});
    CHECK(!moved || (f.object(*moved) && mana_abilities_of(f.b, *f.object(*moved)).empty()));
    // Another Totem's gain is its own.
    const int first = f.field(0, "Waking Totem");
    const int second = f.field(0, "Waking Totem");
    CHECK(f.activate(0, first, 1, {}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    CHECK(mana_abilities_of(f.b, *f.object(first)).size() == 1 && mana_abilities_of(f.b, *f.object(second)).empty());
}

void test_damage_to_creature(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Equipment: whenever this creature deals combat damage to a creature\n";
    {   // Blocked by a creature that survives the damage: it is destroyed.
        fixture f(deck, all);
        const int boar = f.field(0, "Tuskbreaker");
        const int big = f.field(1, "Atraxa, Grand Unifier");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {f.index_of(0, boar)}, {}));
        advance_to(f.b, turn_step::declare_blockers);
        CHECK(declare_blockers(f.b, {{f.index_of(1, big), boar}}));
        advance_to(f.b, turn_step::main2);
        CHECK(!f.object(big) && !f.object(boar));   // Atraxa (7 power) kills it too
        CHECK(std::any_of(f.b.players[1].graveyard.begin(), f.b.players[1].graveyard.end(),
                          [](const card_instance& each) { return each.source->card_name == "Atraxa, Grand Unifier"; }));
    }
    {   // Unblocked: combat damage to a player doesn't trigger it.
        fixture f(deck, all);
        const int boar = f.field(0, "Tuskbreaker");
        const int bear = f.field(1, "Grizzly Bear");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {f.index_of(0, boar)}, {}));
        advance_to(f.b, turn_step::main2);
        CHECK(f.b.players[1].life == 17 && f.object(bear));
    }
    {   // It is the dealer that matters: damage a creature deals to it doesn't trigger it.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int boar = f.field(1, "Tuskbreaker");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {f.index_of(0, bear)}, {}));
        advance_to(f.b, turn_step::declare_blockers);
        CHECK(declare_blockers(f.b, {{f.index_of(1, boar), bear}}));
        advance_to(f.b, turn_step::main2);
        CHECK(!f.object(bear) && f.object(boar));   // the Boar's trigger: destroyed (already dead)
    }
}

void test_exact_cost(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Equipment: an exact mana cost in a filter\n";
    fixture f(deck, all);
    for (const char* each : {"Black Lotus", "Walking Ballista", "Sol Ring", "Portable Hole", "Grizzly Bear"})
        put_on_library_top(f.b, 0, f.get(each));
    CHECK(f.start(0, "Trinket Call", pool_of(0, 1, 0, 0, 0, 0)) > 0);
    resolve_pending(f.b);
    const auto view = library_search_for(f.b, 0);
    const auto offered = [&](const char* name) {
        return view && std::any_of(view->options.begin(), view->options.end(),
                                   [&](const library_search_option& each) { return each.name == name; });
    };
    CHECK(offered("Sol Ring") && !offered("Black Lotus") && !offered("Walking Ballista") &&
          !offered("Portable Hole") && !offered("Grizzly Bear"));
}

void test_rejected_rows() {
    std::cout << "Equipment: rows the loader refuses\n";
    const bad_row rows[] = {
        {"UPDATE card_static_abilities SET object_filter = NULL WHERE card_id = 540",
         "a counted bonus that counts nothing"},
        {"UPDATE card_static_abilities SET counter_kind = '+1/+1' WHERE card_id = 540",
         "a counted bonus with both a filter and a counter kind"},
        {"UPDATE card_static_abilities SET counter_kind = '+1/+1' WHERE card_id = 541",
         "a counter kind on a plain stat bonus"},
        {"UPDATE card_static_abilities SET object_filter = 'another creature you_control' WHERE card_id = 540",
         "'another' in a counted bonus"},
        {"UPDATE card_effects SET count_filter = NULL WHERE card_id = 1365 AND position = 4",
         "an apply_continuous count with no count_filter"},
        {"DELETE FROM card_keywords WHERE card_id = 541", "unattach without reconfigure"},
        {"DELETE FROM card_subtypes WHERE card_id = 541 AND subtype = 'Equipment'",
         "reconfigure on a non-Equipment"},
        {"UPDATE card_effects SET target = 'self' WHERE card_id = 541 AND action = 'unattach'",
         "unattach with a target"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 542", "gain_ability naming no gained ability"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 542", "gain_ability not on 'self'"},
        {"UPDATE card_mana_abilities SET gained = 2 WHERE card_id = 542", "a gained ability nothing gives"},
        {"UPDATE card_activated_abilities SET gained = 1 WHERE card_id = 1070 AND ability_index = 1",
         "a gained ability without its gain_ability"},
        {"UPDATE card_activated_abilities SET condition = 'attached', condition_argument = 'x' "
         "WHERE card_id = 541 AND ability_index = 2",
         "the attached condition with an argument"},
        {"UPDATE card_triggers SET subject = 'any' WHERE card_id = 543",
         "deals_combat_damage_to_creature about any creature"},
        {"UPDATE card_effects SET action = 'damage', amount = 1 WHERE card_id = 543",
         "event_object for the creature dealt damage with damage"},
        {"UPDATE card_effects SET search_filter = 'artifact cost={X}' WHERE card_id = 544", "an exact cost with X"},
        {"UPDATE card_effects SET search_filter = 'artifact cost=' WHERE card_id = 544", "an empty exact cost"},
        {"UPDATE card_effects SET search_filter = 'artifact cost={1} cost={0}' WHERE card_id = 544",
         "two exact costs in one alternative"},
        {"UPDATE card_triggers SET from_graveyard = 0 WHERE card_id = 1353 AND ability_index = 2",
         "return_self_attach outside a graveyard trigger"},
        {"UPDATE card_triggers SET from_graveyard = 1 WHERE card_id = 1373 AND ability_index = 2",
         "from_graveyard on a self enters trigger"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 1353 AND action = 'return_self_attach'",
         "return_self_attach with a target"},
        {"UPDATE card_triggers SET min_source_x = 1 WHERE card_id = 1373 AND ability_index = 3",
         "min_source_x on a trigger that isn't its own enters trigger"},
        {"UPDATE card_triggers SET min_source_x = 0 WHERE card_id = 1068", "mv<=x on a target without kicker X"},
        {"UPDATE card_cost_options SET mana_cost = '{X}{X}' WHERE card_id = 1068", "kicker {X}{X}"},
        {"UPDATE card_cost_options SET kind = 'buyback' WHERE card_id = 1068", "buyback {X}"},
        {"UPDATE card_effects SET target = 'none' WHERE card_id = 1068 AND action = 'attach_to_source'",
         "attach_to_source 'none' with nothing put"},
        {"UPDATE card_effects SET action = 'draw', amount = 1 WHERE card_id = 4070 AND position = 1",
         "attach_to_source 'none' after something other than put_from_hand"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 1068 AND action = 'attach_to_source'",
         "an optional attach_to_source"},
        {"UPDATE card_triggers SET nth_noncreature = 1, nth_this_turn = 0 WHERE card_id = 1368 AND ability_index = 1",
         "nth_noncreature without nth_this_turn"},
        {"UPDATE card_triggers SET nth_noncreature = 1, event = 'draws', filter = NULL WHERE card_id = 1368 "
         "AND ability_index = 2",
         "nth_noncreature on a draw trigger"},
    };
    expect_rejected_rows(rows, "lane R rows");
}
}

void run_equipment_extra_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_counted_bonus(deck, all);
    test_reconfigure(deck, all);
    test_gained_ability(deck, all);
    test_damage_to_creature(deck, all);
    test_exact_cost(deck, all);
    test_rejected_rows();
}
