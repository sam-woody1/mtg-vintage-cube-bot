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

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int player, int source, int index, std::vector<target> targets = {},
                  std::vector<int> crew = {}) {
        engine_detail::grant_priority(b, player);
        activation_payment payment;
        payment.choice.tap_ids = std::move(crew);
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), payment}});
    }
    bool equip(int player, int equipment, int creature) {
        b.players[player].mana = pool_of(0, 0, 0, 0, 0, 2);
        if (!activate(player, equipment, 1, {at(creature)})) return false;
        resolve_pending(b);
        return true;
    }
    int attached(int id) const {
        const auto* object = find_permanent(b, id);
        return object ? object->attached_to : -1;
    }
    int power(int id) const { return current_power(b, *find_permanent(b, id)); }
    int toughness(int id) const { return current_toughness(b, *find_permanent(b, id)); }
};

void test_equip(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    advance_to(f.b, turn_step::main1);
    const int gauntlet = f.field(0, "Ironbark Gauntlet");
    const int bear = f.field(0, "Grizzly Bear");
    const int other = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    CHECK(f.attached(gauntlet) == 0);
    CHECK(!f.activate(0, gauntlet, 1, {at(theirs)}));
    CHECK(!f.activate(0, gauntlet, 1, {at(gauntlet)}));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(!f.activate(0, gauntlet, 1, {at(bear)}));
    CHECK(f.equip(0, gauntlet, bear));
    CHECK(f.attached(gauntlet) == bear);
    CHECK(f.power(bear) == 4 && f.toughness(bear) == 3);
    CHECK(current_has_keyword(f.b, *find_permanent(f.b, bear), keyword::first_strike));
    CHECK(f.power(other) == 2 && !current_has_keyword(f.b, *find_permanent(f.b, other), keyword::first_strike));
    CHECK(f.equip(0, gauntlet, other));
    CHECK(f.attached(gauntlet) == other && f.power(bear) == 2 && f.power(other) == 4);
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(theirs)}) > 0);
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(!f.activate(0, gauntlet, 1, {at(bear)}));
    resolve_pending(f.b);
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::main1);
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(!f.activate(0, gauntlet, 1, {at(bear)}));
}

void test_equipped_creature_dies(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    advance_to(f.b, turn_step::main1);
    const int gauntlet = f.field(0, "Ironbark Gauntlet");
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(f.equip(0, gauntlet, bear));
    const int life = f.b.players[0].life;
    engine_detail::grant_priority(f.b, 1);
    CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, bear) && find_permanent(f.b, gauntlet));
    CHECK(f.attached(gauntlet) == 0);
    CHECK(f.b.players[0].life == life + 2);
    const int another = f.field(0, "Grizzly Bear");
    engine_detail::grant_priority(f.b, 1);
    CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(another)}) > 0);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, another) && f.b.players[0].life == life + 2);
    const int third = f.field(0, "Grizzly Bear");
    CHECK(f.equip(0, gauntlet, third));
    engine_detail::move_card(f.b, third, {zone::exile});
    resolve_pending(f.b);
    check_state_based_actions(f.b);
    CHECK(f.attached(gauntlet) == 0 && f.b.players[0].life == life + 2);
}

void test_detachment_and_lethal_damage(const std::vector<card>& deck, const std::vector<card>& all) {
    for (int damage : {2, 3}) {
        fixture f(deck, all);
        const int gauntlet = f.field(0, "Ironbark Gauntlet");
        const int bear = f.field(0, "Grizzly Bear");
        CHECK(f.equip(0, gauntlet, bear));
        const int life = f.b.players[0].life;
        find_permanent(f.b, bear)->damage_marked = damage;
        continuous_effect shield;
        shield.target_id = bear;
        shield.change.operation = continuous_operation::grant_protection;
        shield.change.shield.colorless = true;
        CHECK(add_continuous_effect(f.b, shield));
        const bool lethal_while_equipped = damage >= f.toughness(bear);
        engine_detail::grant_priority(f.b, 0);
        CHECK(!find_permanent(f.b, bear) && f.attached(gauntlet) == 0);
        const auto* last = last_known_of(f.b, bear);
        CHECK(last && last->power == (lethal_while_equipped ? 4 : 2));
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == life + (lethal_while_equipped ? 2 : 0));
    }
}

void test_unattach_rules(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    advance_to(f.b, turn_step::main1);
    const int gauntlet = f.field(0, "Ironbark Gauntlet");
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(f.equip(0, gauntlet, bear));
    continuous_effect not_creature;
    not_creature.target_id = bear;
    not_creature.change.operation = continuous_operation::remove_type;
    not_creature.change.type = card_type::creature;
    CHECK(add_continuous_effect(f.b, not_creature));
    check_state_based_actions(f.b);
    CHECK(f.attached(gauntlet) == 0);
    f.b.continuous_effects.clear();
    CHECK(f.equip(0, gauntlet, bear) && f.attached(gauntlet) == bear);
    continuous_effect animated;
    animated.target_id = gauntlet;
    animated.change.operation = continuous_operation::add_type;
    animated.change.type = card_type::creature;
    continuous_effect sized;
    sized.target_id = gauntlet;
    sized.change.operation = continuous_operation::set_stats;
    sized.change.stats = {2, 2};
    CHECK(add_continuous_effect(f.b, animated) && add_continuous_effect(f.b, sized));
    check_state_based_actions(f.b);
    CHECK(find_permanent(f.b, gauntlet) && f.attached(gauntlet) == 0);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    CHECK(add_continuous_effect(f.b, animated) && add_continuous_effect(f.b, sized));
    CHECK(f.equip(0, gauntlet, bear) && f.attached(gauntlet) == 0);
}

void test_crew(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    advance_to(f.b, turn_step::main1);
    const int cart = f.field(0, "Rattlecart");
    const int hand = f.field(0, "Deckhand");
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    find_permanent(f.b, hand)->summoning_sick = true;
    CHECK(!current_has_type(f.b, *find_permanent(f.b, cart), card_type::creature));
    CHECK(!f.activate(0, cart, 1, {}, {}));
    CHECK(!f.activate(0, cart, 1, {}, {theirs}));
    CHECK(!f.activate(0, cart, 1, {}, {cart}));
    CHECK(!f.activate(0, cart, 1, {}, {hand, hand}));
    find_permanent(f.b, bear)->tapped = true;
    CHECK(!f.activate(0, cart, 1, {}, {bear, hand}));
    find_permanent(f.b, bear)->tapped = false;
    CHECK(!f.activate(0, cart, 1, {}, {bear}));
    CHECK(f.activate(0, cart, 1, {}, {hand}));
    CHECK(find_permanent(f.b, hand)->tapped && !find_permanent(f.b, bear)->tapped);
    resolve_pending(f.b);
    const auto* vehicle = find_permanent(f.b, cart);
    CHECK(current_has_type(f.b, *vehicle, card_type::creature) &&
          current_has_type(f.b, *vehicle, card_type::artifact));
    CHECK(f.power(cart) == 3 && f.toughness(cart) == 3);
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, cart)}));
    f.next_upkeep_of(1);
    CHECK(!current_has_type(f.b, *find_permanent(f.b, cart), card_type::creature));
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    const int gauntlet = f.field(0, "Ironbark Gauntlet");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(!f.activate(0, gauntlet, 1, {at(bear)}, {hand}));
    CHECK(f.activate(0, cart, 1, {}, {bear, f.field(0, "Grizzly Bear")}));
}

void test_blocks_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int cart = f.field(1, "Rattlecart");
    const int crew = f.field(1, "Deckhand");
    const int attacker = f.field(0, "Grizzly Bear");
    advance_to(f.b, turn_step::main1);
    CHECK(f.activate(1, cart, 1, {}, {crew}));
    resolve_pending(f.b);
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, attacker)}));
    advance_to(f.b, turn_step::declare_blockers);
    const int life = f.b.players[1].life;
    CHECK(declare_blockers(f.b, {{f.index_of(1, cart), attacker}}));
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == life + 1);
}

void test_no_source_counters(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    advance_to(f.b, turn_step::main1);
    f.b.players[0].hand.clear();
    f.b.players[0].graveyard.clear();
    CHECK(f.cast("Charge Battery", pool_of(0, 0, 0, 0, 0, 1)));
    const int battery = f.first(0, "Charge Battery");
    CHECK(f.counters(battery, "charge") == 2);
    const int life = f.b.players[0].life;
    CHECK(f.activate(0, battery, 1));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == 1 && f.b.players[0].life == life);
    find_permanent(f.b, battery)->tapped = false;
    CHECK(f.activate(0, battery, 1));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == 2 && f.b.players[0].life == life + 3);
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_subtypes SET subtype = 'Aura' WHERE card_id = 170", "attach on a non-Equipment"},
        {"UPDATE card_effects SET target = 'permanent' WHERE card_id = 170 AND position = 1", "attach to a permanent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 170 AND position = 1", "attach with an amount"},
        {"UPDATE card_static_abilities SET affects = 'attached' WHERE card_id = 172", "crew_bonus on 'attached'"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 172", "crew_bonus 0"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 172",
         "crew_bonus on others"},
        {"INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, "
         "continuous_power, continuous_toughness) VALUES (116, 1, 'adjust_stats', 'attached', 'adjust_stats', 1, 1)",
         "attached static on a creature"},
        {"UPDATE card_static_abilities SET filter = 'creature' WHERE card_id = 170 AND position = 1",
         "attached and a filter"},
        {"UPDATE card_triggers SET subject = 'attached' WHERE card_id = 116", "attached trigger on a creature"},
        {"UPDATE card_triggers SET event = 'step_begins', step = 'upkeep', to_zone = NULL, subject = 'attached' "
         "WHERE card_id = 170",
         "attached trigger about a step"},
        {"UPDATE card_subtypes SET subtype = 'Construct' WHERE card_id = 171", "crew and stats on a non-Vehicle"},
        {"UPDATE card_activated_abilities SET mana_cost = '{1}' WHERE card_id = 171", "crew with a mana cost"},
        {"UPDATE card_activated_abilities SET sorcery_speed = 1 WHERE card_id = 171", "crew at sorcery speed"},
        {"UPDATE cards SET power = NULL WHERE id = 171", "a Vehicle without power"},
        {"UPDATE cards SET power = 1, toughness = 1 WHERE id = 170", "stats on an Equipment"},
        {"UPDATE card_effects SET counter_kind = NULL WHERE card_id = 173 AND position = 2",
         "no_source_counters without a kind"},
        {"UPDATE card_effects SET condition = NULL WHERE card_id = 173 AND position = 2",
         "counter_kind without a counter action or condition"},
        {"UPDATE card_effects SET condition = 'no_source_counters', counter_kind = 'charge' "
         "WHERE card_id = 119 AND position = 1",
         "no_source_counters on a spell"},
    };
    expect_rejected_rows(cases, "equipment rows");
}
}

void run_equipment_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Equipment and Vehicles\n";
    test_equip(deck, all);
    test_equipped_creature_dies(deck, all);
    test_detachment_and_lethal_damage(deck, all);
    test_unattach_rules(deck, all);
    test_crew(deck, all);
    test_blocks_trigger(deck, all);
    test_no_source_counters(deck, all);
    test_rejected_rows();
}
