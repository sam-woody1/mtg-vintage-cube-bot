#include "continuous_effects.h"
#include "mana_abilities.h"
#include "test_support.h"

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
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    const permanent& object(int id) const {
        const permanent* found = find_permanent(b, id);
        if (!found) throw std::runtime_error("no permanent with ID " + std::to_string(id));
        return *found;
    }
    bool subtype(int id, const char* name) const {
        return find_permanent(b, id) && current_has_subtype(b, object(id), name);
    }
    std::vector<std::string> subtypes(int id) const { return current_characteristics(b, object(id)).subtypes; }
    int power(int id) const { return current_power(b, object(id)); }
    int toughness(int id) const { return current_toughness(b, object(id)); }
    bool creature(int id) const { return current_has_type(b, object(id), card_type::creature); }
    std::string intrinsic(int id) const {
        std::string symbols;
        for (const auto& ability : mana_abilities_of(b, object(id)))
            if (ability.index == 0)
                for (const auto& option : ability.options)
                    symbols += option.w_cost ? "W" : option.u_cost ? "U" : option.b_cost ? "B" : option.r_cost ? "R"
                             : option.g_cost ? "G" : "C";
        const std::string order = "WUBRGC";
        std::sort(symbols.begin(), symbols.end(), [&](char x, char y) { return order.find(x) < order.find(y); });
        return symbols;
    }
};

void test_static_land_type(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int mountain = f.field(0, "Mountain");
    const int forest = f.field(1, "Forest");
    const int well = f.field(0, "Mire Well");
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(f.intrinsic(mountain) == "R");
    CHECK(!f.subtype(mountain, "Swamp"));
    CHECK(!activate_mana_ability(f.b, 0, well, 1, 0));
    CHECK(f.start(0, "Bog Hex", pool_of(0, 0, 1, 0, 0, 0), {at(mountain)}) == 0);
    const int shrine = f.field(0, "Mirefield Shrine");
    CHECK(f.subtype(mountain, "Swamp") && f.subtype(mountain, "Mountain"));
    CHECK(f.intrinsic(mountain) == "BR");
    CHECK(f.subtype(forest, "Swamp") && f.intrinsic(forest) == "BG");
    CHECK(f.subtype(shrine, "Swamp") && f.intrinsic(shrine) == "B");
    const int hollow = f.field(1, "Sablemere Hollow");
    CHECK(f.subtypes(hollow) == std::vector<std::string>{"Swamp"} && f.intrinsic(hollow) == "B");
    CHECK(!f.subtype(bear, "Swamp"));
    CHECK(activate_mana_ability(f.b, 0, mountain, 0, 0) && f.b.players[0].mana.black == 1);
    CHECK(activate_mana_ability(f.b, 0, well, 1, 0) && f.b.players[0].mana.black == 2);
    f.b.players[0].mana = {};
    CHECK(f.start(0, "Bog Hex", pool_of(0, 0, 1, 0, 0, 0), {at(forest)}) > 0);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, forest));
    engine_detail::move_card(f.b, shrine, {zone::graveyard});
    CHECK(!f.subtype(mountain, "Swamp") && f.intrinsic(mountain) == "R");
    find_permanent(f.b, well)->tapped = false;
    CHECK(!activate_mana_ability(f.b, 0, well, 1, 0));
}

void test_subtype_dependency(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int idol = f.field(0, "Fenward Idol");
    const int mountain = f.field(0, "Mountain");
    CHECK(!f.subtype(mountain, "Forest"));
    f.field(1, "Mirefield Shrine");
    CHECK(f.subtype(mountain, "Swamp") && f.subtype(mountain, "Forest") && f.intrinsic(mountain) == "BRG");
    CHECK(!f.subtype(idol, "Forest"));
    engine_detail::move_card(f.b, idol, {zone::exile});
    CHECK(f.subtype(mountain, "Swamp") && !f.subtype(mountain, "Forest"));
}

void test_creature_land(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bastion = f.field(0, "Drifting Bastion");
    const int blocker = f.field(1, "Grizzly Bear");
    CHECK(!f.creature(bastion) && f.subtypes(bastion).empty());
    CHECK(!f.activate(0, bastion, 1));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(f.activate(0, bastion, 1));
    resolve_pending(f.b);
    CHECK(f.creature(bastion) && current_has_type(f.b, f.object(bastion), card_type::land));
    CHECK(f.subtype(bastion, "Elemental") && f.power(bastion) == 2 && f.toughness(bastion) == 2);
    CHECK(current_characteristics(f.b, f.object(bastion)).colors == color_bit(card_color::blue));
    CHECK(f.intrinsic(bastion) == "C");
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(apply_game_action(f.b, {0, attack_action{{bastion}}}));
    advance_to(f.b, turn_step::declare_blockers);
    CHECK(!declare_blockers(f.b, {{f.index_of(1, blocker), bastion}}));
    CHECK(declare_blockers(f.b, {}));
    f.next_upkeep_of(1);
    CHECK(!f.creature(bastion) && !f.subtype(bastion, "Elemental") && f.power(bastion) == 0);
    CHECK(f.b.continuous_effects.empty());
}

void test_creature_land_summoning_sickness(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bastion = f.field(0, "Drifting Bastion");
    find_permanent(f.b, bastion)->summoning_sick = true;
    CHECK(activate_mana_ability(f.b, 0, bastion, 0, 0));
    find_permanent(f.b, bastion)->tapped = false;
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(f.activate(0, bastion, 1));
    resolve_pending(f.b);
    CHECK(!activate_mana_ability(f.b, 0, bastion, 0, 0));
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(!apply_game_action(f.b, {0, attack_action{{bastion}}}));
}

void test_lasting_levels(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int squire = f.field(0, "Ascendant Squire");
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 2);
        CHECK(f.activate(0, squire, 2));
        resolve_pending(f.b);
        CHECK(f.power(squire) == 1 && f.subtypes(squire) == std::vector<std::string>{"Kithkin"});
        CHECK(f.b.continuous_effects.empty());
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(f.activate(0, squire, 1));
        resolve_pending(f.b);
        CHECK(f.power(squire) == 2 && f.toughness(squire) == 2);
        CHECK((f.subtypes(squire) == std::vector<std::string>{"Kithkin", "Knight"}));
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        CHECK(f.power(squire) == 2 && f.subtype(squire, "Knight"));
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 2);
        CHECK(f.activate(0, squire, 2));
        resolve_pending(f.b);
        CHECK(f.power(squire) == 4 && f.toughness(squire) == 4);
        CHECK((f.subtypes(squire) == std::vector<std::string>{"Kithkin", "Knight", "Paragon"}));
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(squire)}) == 0);
        f.b.players[1].mana = {};
        engine_detail::grant_priority(f.b, 0);
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(squire)}) > 0);
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, squire) && f.object(squire).damage_marked == 3);
        find_permanent(f.b, squire)->damage_marked = 0;
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(f.activate(0, squire, 1));
        resolve_pending(f.b);
        CHECK(f.power(squire) == 2 && !f.subtype(squire, "Paragon") && f.subtype(squire, "Knight"));
        engine_detail::move_card(f.b, squire, {zone::hand});
        const int again = f.field(0, "Ascendant Squire");
        CHECK(f.power(again) == 1 && !f.subtype(again, "Knight"));
        f.next_upkeep_of(1);
        CHECK(f.b.continuous_effects.empty());
    }
    {
        fixture f(deck, all);
        const int squire = f.field(0, "Ascendant Squire");
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(f.activate(0, squire, 1));
        resolve_pending(f.b);
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 2);
        CHECK(f.activate(0, squire, 2));
        engine_detail::move_card(f.b, squire, {zone::graveyard});
        const auto before = f.b.continuous_effects.size();
        resolve_pending(f.b);
        CHECK(f.b.continuous_effects.size() == before);
    }
}

void test_while_source(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int courier = f.field(1, "Thornwick Courier");
    CHECK(current_has_keyword(f.b, f.object(courier), keyword::flying));
    CHECK(f.cast("Binding Warden", pool_of(0, 1, 0, 0, 0, 1)));
    const int warden = f.first(0, "Binding Warden");
    engine_detail::grant_priority(f.b, 0);
    CHECK(trigger_choice_player(f.b) == 0);
    CHECK(!apply_game_action(f.b, {0, trigger_action{0, {at(warden)}}}));
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(courier)}}}));
    resolve_pending(f.b);
    CHECK(!current_has_keyword(f.b, f.object(courier), keyword::flying));
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    CHECK(!current_has_keyword(f.b, f.object(courier), keyword::flying));
    engine_detail::move_card(f.b, warden, {zone::exile});
    CHECK(current_has_keyword(f.b, f.object(courier), keyword::flying));
    CHECK(f.b.continuous_effects.size() == 1);
    f.next_upkeep_of(1);
    CHECK(f.b.continuous_effects.empty());
    CHECK(current_has_keyword(f.b, f.object(courier), keyword::flying));
}

void test_then_subtype(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int dead = add_to_graveyard(f.b, 1, f.get("Binding Warden"));
    target card;
    card.graveyard_id = dead;
    CHECK(f.cast("Grave Summons", pool_of(0, 0, 1, 0, 0, 2), {card}));
    const int warden = f.first(0, "Binding Warden");
    CHECK(warden > 0 && f.object(warden).controller == 0);
    CHECK((f.subtypes(warden) == std::vector<std::string>{"Human", "Wizard", "Zombie"}));
    f.next_upkeep_of(1);
    CHECK(f.subtype(warden, "Zombie"));
    engine_detail::move_card(f.b, warden, {zone::hand});
    const int fresh = f.field(0, "Binding Warden");
    CHECK(!f.subtype(fresh, "Zombie"));
}

target on_stack(int id) {
    target t;
    t.stack_id = id;
    return t;
}

void test_counter_ability(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int bastion = f.field(0, "Drifting Bastion");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        CHECK(f.activate(0, bastion, 1));
        const int ability = f.b.priority.stack.back().id;
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Quell the Rite", pool_of(0, 1, 0, 0, 0, 0), {on_stack(ability + 1000)}) == 0);
        f.b.players[1].hand.clear();
        CHECK(f.start(1, "Quell the Rite", pool_of(0, 1, 0, 0, 0, 0), {on_stack(ability)}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.priority.stack.empty() && !f.creature(bastion));
        CHECK(f.b.players[0].mana.total() == 0);
    }
    {
        fixture f(deck, all);
        const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)});
        CHECK(bolt > 0);
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Quell the Rite", pool_of(0, 1, 0, 0, 0, 0), {on_stack(bolt)}) == 0);
    }
    {
        fixture f(deck, all);
        const int courier = f.field(1, "Thornwick Courier");
        CHECK(f.cast("Binding Warden", pool_of(0, 1, 0, 0, 0, 1)));
        engine_detail::grant_priority(f.b, 0);
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(courier)}}}));
        const int trigger = f.b.priority.stack.back().id;
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Quell the Rite", pool_of(0, 1, 0, 0, 0, 0), {on_stack(trigger)}) > 0);
        resolve_pending(f.b);
        CHECK(current_has_keyword(f.b, f.object(courier), keyword::flying) && f.b.continuous_effects.empty());
    }
}

void test_countered_source(const std::vector<card>& deck, const std::vector<card>& all) {
    const auto answer = [](fixture& f, std::vector<target> targets) {
        const int ability = f.b.priority.stack.back().id;
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Hushing Adept", pool_of(0, 1, 0, 0, 0, 1)) > 0);
        CHECK(pass_pair(f.b));
        CHECK(trigger_choice_player(f.b) == 1);
        if (targets.empty()) targets.push_back(on_stack(ability));
        CHECK(apply_game_action(f.b, {1, trigger_action{0, targets}}));
        resolve_pending(f.b);
        return f.first(1, "Hushing Adept");
    };
    {
        fixture f(deck, all);
        const int squire = f.field(0, "Ascendant Squire");
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(f.activate(0, squire, 1));
        const int adept = answer(f, {});
        CHECK(f.b.priority.stack.empty() && f.power(squire) == 1);
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(!f.activate(0, squire, 1));
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(!f.activate(0, squire, 1));
        engine_detail::move_card(f.b, adept, {zone::graveyard});
        CHECK(f.activate(0, squire, 1));
        resolve_pending(f.b);
        CHECK(f.power(squire) == 2);
    }
    {
        fixture f(deck, all);
        const int bastion = f.field(0, "Drifting Bastion");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        CHECK(f.activate(0, bastion, 1));
        answer(f, {});
        CHECK(f.b.priority.stack.empty() && !f.creature(bastion));
        CHECK(f.b.continuous_effects.empty());
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        CHECK(f.activate(0, bastion, 1));
    }
    {
        fixture f(deck, all);
        const int squire = f.field(0, "Ascendant Squire");
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(f.activate(0, squire, 1));
        answer(f, {target{}});
        CHECK(f.b.priority.stack.empty() && f.power(squire) == 2 && f.b.continuous_effects.size() == 2);
    }
    {
        fixture f(deck, all);
        const int squire = f.field(0, "Ascendant Squire");
        const int bear = f.field(0, "Grizzly Bear");
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
        CHECK(f.activate(0, squire, 1));
        engine_detail::move_card(f.b, squire, {zone::graveyard});
        answer(f, {});
        CHECK(f.b.continuous_effects.empty() && find_permanent(f.b, bear));
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_static_abilities SET continuous_operation = 'set_subtypes' WHERE card_id = 280",
         "add_subtype static with another operation"},
        {"UPDATE card_static_abilities SET continuous_argument = NULL WHERE card_id = 280", "add_subtype without subtypes"},
        {"UPDATE card_static_abilities SET continuous_argument = 'swamp' WHERE card_id = 280", "a lowercase subtype"},
        {"UPDATE card_static_abilities SET continuous_argument = 'Swamp  Forest' WHERE card_id = 280",
         "an empty subtype between spaces"},
        {"UPDATE card_static_abilities SET continuous_argument = 'Swamp ' WHERE card_id = 280", "a trailing space"},
        {"UPDATE card_static_abilities SET continuous_argument = 'Swamp Swamp' WHERE card_id = 280",
         "a subtype named twice"},
        {"UPDATE card_effects SET continuous_argument = NULL WHERE card_id = 282 AND position = 1",
         "set_subtypes without subtypes"},
        {"UPDATE card_effects SET duration = 'indefinite' WHERE card_id = 285", "duration on destroy"},
        {"UPDATE card_effects SET until_your_next_turn = 1 WHERE card_id = 282 AND position = 2",
         "two durations"},
        {"UPDATE card_effects SET condition_filter = NULL WHERE card_id = 282 AND position = 3",
         "source_matches without a filter"},
        {"UPDATE card_effects SET condition = 'source_matches', condition_filter = 'Swamp' WHERE card_id = 285",
         "source_matches on a spell"},
        {"UPDATE card_effects SET duration = 'while_source' WHERE card_id = 27 AND position = 1",
         "while_source on a spell"},
        {"UPDATE card_effects SET then_subtype = 'Zombie' WHERE card_id = 285", "then_subtype on destroy"},
        {"UPDATE card_effects SET then_subtype = 'zombie' WHERE card_id = 284", "a lowercase then_subtype"},
        {"UPDATE card_effects SET continuous_argument = 'opponent' WHERE card_id = 282 AND position = 5",
         "protection from an unknown quality"},
        {"UPDATE card_effects SET target = 'spell' WHERE card_id = 288 AND position = 1",
         "countered_source after countering a spell"},
        {"UPDATE card_effects SET position = 3 WHERE card_id = 288 AND position = 1", "countered_source before the counter"},
        {"UPDATE card_effects SET action = 'destroy', continuous_operation = NULL, duration = NULL "
         "WHERE card_id = 288 AND position = 2",
         "countered_source with another action"},
        {"UPDATE card_effects SET action = 'return_to_hand' WHERE card_id = 289", "target 'ability' without counter"},
        {"UPDATE card_effects SET target_filter = 'creature' WHERE card_id = 289", "a filter on an ability target"},
        {"UPDATE card_effects SET action = 'damage', amount = 1 WHERE card_id = 289", "damage to an ability"},
        {"UPDATE card_effects SET action = 'damage', amount = 1, continuous_operation = NULL, duration = NULL "
         "WHERE card_id = 288 AND position = 2",
         "damage to countered_source"},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_effects SET duration = 'forever' WHERE card_id = 282 "
         "AND position = 1",
         "an unknown duration", true},
    };
    expect_rejected_rows(cases, "subtype and duration rows");
}
}

void run_subtype_effect_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Subtypes and lasting continuous effects\n";
    test_static_land_type(deck, all);
    test_subtype_dependency(deck, all);
    test_creature_land(deck, all);
    test_creature_land_summoning_sickness(deck, all);
    test_lasting_levels(deck, all);
    test_while_source(deck, all);
    test_then_subtype(deck, all);
    test_counter_ability(deck, all);
    test_countered_source(deck, all);
    test_rejected_rows();
}
