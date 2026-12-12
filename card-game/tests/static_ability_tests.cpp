// Engine tests for static abilities (docs/static-abilities-design.md): characteristic statics in
// the layer system, cost increases, extra land plays, "attacks each combat if able", delirium,
// and a trigger for every land after the first. Fixture cards 147-153.
#include "continuous_effects.h"
#include "static_abilities.h"
#include "test_support.h"

namespace {
struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -99; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -99; }
    bool play_land(int player, const std::string& name) {
        const int index = put_in_hand(b, player, get(name));
        return apply_game_action(b, {player, play_action{b.players[player].hand[index].id, {}, {}}});
    }
};

void test_anthem(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    CHECK(f.power(bear) == 2);
    const int captain = f.field(0, "Banner Captain");
    CHECK(f.power(bear) == 3 && f.toughness(bear) == 3);     // another creature you control
    CHECK(f.power(captain) == 2);                            // not itself
    CHECK(f.power(theirs) == 2);                             // not an opponent's
    const int later = f.field(0, "Grizzly Bear");
    CHECK(f.power(later) == 3);                              // one that arrives later too
    // Two anthems add up; a timed effect stacks on top in the same layer.
    f.field(0, "Banner Captain");
    CHECK(f.power(bear) == 4 && f.power(captain) == 3);
    continuous_effect pump;
    pump.target_id = bear;
    pump.change.operation = continuous_operation::adjust_stats;
    pump.change.stats = {1, 0};
    CHECK(add_continuous_effect(f.b, pump));
    CHECK(f.power(bear) == 5 && f.toughness(bear) == 4);
    // A timed "loses all abilities" turns the captain's anthem off.
    continuous_effect silence;
    silence.target_id = captain;
    silence.change.operation = continuous_operation::remove_abilities;
    CHECK(add_continuous_effect(f.b, silence));
    CHECK(f.power(bear) == 4 && f.power(later) == 3);
    // Leaving the battlefield ends it.
    engine_detail::move_card(f.b, captain, {zone::graveyard});
    expire_continuous_effects(f.b);
    CHECK(f.power(later) == 3);
}

void test_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Each player's noncreature spells cost {1} more; creature spells don't.
        fixture f(deck, all);
        f.field(1, "Tax Warden");
        CHECK(!f.start(0, "Branched Memorandum", pool_of(0, 0, 0, 0, 1, 1)));
        CHECK(f.start(0, "Branched Memorandum", pool_of(0, 0, 0, 0, 1, 2)));
        resolve_pending(f.b);
        CHECK(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)));
        resolve_pending(f.b);
        f.field(0, "Tax Warden");   // two of them: {2} more
        CHECK(!f.start(0, "Branched Memorandum", pool_of(0, 0, 0, 0, 1, 2)));
        CHECK(f.start(0, "Branched Memorandum", pool_of(0, 0, 0, 0, 1, 3)));
    }
    {   // Only its controller's opponents pay more.
        fixture f(deck, all);
        f.field(0, "Arcane Tollkeeper");
        CHECK(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)));
        resolve_pending(f.b);
        f.field(1, "Arcane Tollkeeper");
        CHECK(!f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)));
        CHECK(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 2)));
    }
    {   // The spell's mana value doesn't change (rule 202.3): only what is paid.
        fixture f(deck, all);
        f.field(1, "Tax Warden");
        const card decree = f.get("Branched Memorandum");
        CHECK(adjusted_spell_cost(f.b, 0, decree, decree.cost).mana_value() == 3 && decree.cost.mana_value() == 2);
    }
}

void test_land_plays(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.b.players[0].hand.clear();
    CHECK(f.play_land(0, "Forest"));
    CHECK(!f.play_land(0, "Forest"));
    f.field(1, "Grove Steward");   // an opponent's doesn't help you
    CHECK(!f.play_land(0, "Forest"));
    f.field(0, "Grove Steward");
    const int life = f.b.players[0].life;
    f.field(0, "Rampant Ground");
    CHECK(land_plays_allowed(f.b, 0) == 2 && land_plays_allowed(f.b, 1) == 2);
    CHECK(f.play_land(0, "Forest"));
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == life + 1);   // the second land this turn
    CHECK(!f.play_land(0, "Forest"));
    // Next turn: the first land gains nothing, the second does.
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    CHECK(f.play_land(0, "Forest"));
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == life + 1);
    CHECK(f.play_land(0, "Forest"));
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == life + 2);
}

void test_must_attack(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int brute = f.field(0, "Raging Brute");
        const int bear = f.field(0, "Grizzly Bear");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(must_attack(f.b, *find_permanent(f.b, brute)) && !must_attack(f.b, *find_permanent(f.b, bear)));
        CHECK(!declare_attackers(f.b, {}));
        CHECK(!declare_attackers(f.b, {f.index_of(0, bear)}));
        CHECK(declare_attackers(f.b, {f.index_of(0, brute)}));
    }
    {   // A creature that can't attack doesn't have to: summoning sick, or tapped.
        fixture f(deck, all);
        const int brute = f.field(0, "Raging Brute");
        find_permanent(f.b, brute)->summoning_sick = true;
        const int other = f.field(0, "Raging Brute");
        find_permanent(f.b, other)->tapped = true;
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {}));
    }
}

void test_delirium(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int prowler = f.field(0, "Grave Prowler");
    f.b.players[0].graveyard.clear();
    CHECK(f.power(prowler) == 1 && !current_has_keyword(f.b, *find_permanent(f.b, prowler), keyword::flying));
    for (const char* name : {"Grizzly Bear", "Forest", "Grim Decree"}) add_to_graveyard(f.b, 0, f.get(name));
    CHECK(!has_delirium(f.b, 0) && f.power(prowler) == 1);   // three types
    add_to_graveyard(f.b, 1, f.get("Double Decree"));       // an instant, but in the opponent's graveyard
    CHECK(!has_delirium(f.b, 0));
    add_to_graveyard(f.b, 0, f.get("Double Decree"));
    CHECK(has_delirium(f.b, 0) && f.power(prowler) == 3 && f.toughness(prowler) == 3 &&
          current_has_keyword(f.b, *find_permanent(f.b, prowler), keyword::flying));
    f.b.players[0].graveyard.pop_back();
    CHECK(f.power(prowler) == 1);   // it switches off again with no event
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_static_abilities SET affects = 'self' WHERE card_id = 147", "self and a filter"},
        {"UPDATE card_static_abilities SET filter = NULL WHERE card_id = 147", "an anthem for nothing"},
        {"UPDATE card_static_abilities SET continuous_operation = 'set_stats' WHERE card_id = 147",
         "an order-dependent operation"},
        {"UPDATE card_static_abilities SET continuous_power = NULL WHERE card_id = 147", "no power"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 148", "costing nothing more"},
        {"UPDATE card_static_abilities SET player = NULL WHERE card_id = 148", "no one's spells"},
        {"UPDATE card_static_abilities SET spell_filter = 'tapped' WHERE card_id = 148",
         "a tapped spell"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 149", "no extra land"},
        {"UPDATE card_static_abilities SET amount = -2 WHERE card_id = 149", "a negative land count"},
        {"UPDATE card_static_abilities SET filter = 'land' WHERE card_id = 149", "land plays for permanents"},
        {"UPDATE card_static_abilities SET amount = 1 WHERE card_id = 150", "an amount on attacking"},
        {"UPDATE card_static_abilities SET filter = 'creature tapped', affects = NULL WHERE card_id = 150",
         "a tapped term"},
        {"UPDATE card_static_abilities SET spell_filter = 'creature' WHERE card_id = 150",
         "a spell filter on attacking"},
        {"UPDATE card_static_abilities SET effect = 'doesnt_untap', affects = NULL, filter = 'land' WHERE card_id = 150",
         "other permanents not untapping"},
        {"INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (139, 1, 'extra_land_plays', 1)",
         "a static on a sorcery"},
        {"INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (149, 2, 'attacks_each_combat', 'self')",
         "an enchantment attacking"},
        {"UPDATE card_effects SET amount_from = 'count', count_filter = 'creature' WHERE card_id = 125",
         "a counted keyword grant"},
        {"UPDATE card_triggers SET min_nth_this_turn = 1 WHERE card_id = 153", "min 1 is every land"},
        {"UPDATE card_triggers SET nth_this_turn = 2 WHERE card_id = 153", "nth and min together"},
        {"UPDATE card_triggers SET min_nth_this_turn = 2 WHERE card_id = 143", "min on a sacrifice"},
    };
    expect_rejected_rows(cases, "static ability rows");
}
}

void run_static_ability_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Static abilities\n";
    test_anthem(deck, all);
    test_costs(deck, all);
    test_land_plays(deck, all);
    test_must_attack(deck, all);
    test_delirium(deck, all);
    test_rejected_rows();
}
