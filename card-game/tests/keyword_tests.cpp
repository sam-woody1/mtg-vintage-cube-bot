// Engine tests for Stage 3's first keyword batch: reach, defender, menace, lifelink,
// indestructible, hexproof, shroud and flash. Creatures are built in code; fixture card 102
// checks that every new keyword loads from the database.
#include "continuous_effects.h"
#include "effects.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

namespace {
card creature(int power, int toughness, std::vector<keyword> keywords = {}, const char* name = "Keyword fixture") {
    card result;
    result.card_name = name;
    result.types = {card_type::creature};
    result.power = power;
    result.toughness = toughness;
    result.keywords = keywords;
    return result;
}

int field(Battle& b, int player, const card& c) {
    return b.players[player].battlefield[put_on_battlefield(b, player, c)].id;
}

int index_of(const Battle& b, int player, int id) {
    const auto& field = b.players[player].battlefield;
    for (std::size_t i = 0; i < field.size(); ++i)
        if (field[i].id == id) return static_cast<int>(i);
    return -1;
}

// Player 0 attacks with these permanents and moves to declare blockers.
bool attack(Battle& b, const std::vector<int>& ids) {
    advance_to(b, turn_step::declare_attackers);
    std::vector<int> indexes;
    for (int id : ids) indexes.push_back(index_of(b, 0, id));
    return declare_attackers(b, indexes) && pass_pair(b) && b.step == turn_step::declare_blockers;
}

// Blocks, then deals combat damage.
void block_and_fight(Battle& b, const std::vector<block>& blocks) {
    CHECK(declare_blockers(b, blocks));
    advance_to(b, turn_step::end_combat);
}

void test_reach_and_defender(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    const int bird = field(b, 0, creature(1, 1, {keyword::flying}));
    const int wall = field(b, 0, creature(0, 4, {keyword::defender}));
    const int archer = field(b, 1, creature(1, 3, {keyword::reach}));
    const int bear = field(b, 1, creature(2, 2));
    advance_to(b, turn_step::declare_attackers);
    CHECK(!declare_attackers(b, {index_of(b, 0, wall)}));   // defender can't attack
    CHECK(attack(b, {bird}));
    CHECK(!declare_blockers(b, {{index_of(b, 1, bear), bird}}));    // no flying or reach
    block_and_fight(b, {{index_of(b, 1, archer), bird}});            // reach blocks flying
    CHECK(!find_permanent(b, bird) && b.players[1].life == 20);
    // A defender still blocks.
    Battle c = started_battle(deck);
    const int attacker = field(c, 0, creature(2, 2));
    const int other_wall = field(c, 1, creature(0, 4, {keyword::defender}));
    CHECK(attack(c, {attacker}));
    block_and_fight(c, {{index_of(c, 1, other_wall), attacker}});
    CHECK(find_permanent(c, other_wall) && find_permanent(c, other_wall)->damage_marked == 2);
}

void test_menace(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    const int prowler = field(b, 0, creature(3, 3, {keyword::menace}));
    const int first = field(b, 1, creature(2, 2));
    const int second = field(b, 1, creature(2, 2));
    CHECK(attack(b, {prowler}));
    CHECK(!declare_blockers(b, {{index_of(b, 1, first), prowler}}));   // one blocker isn't enough
    CHECK(declare_blockers(b, {{index_of(b, 1, first), prowler}, {index_of(b, 1, second), prowler}}));
    // Unblocked is fine too.
    Battle c = started_battle(deck);
    const int other = field(c, 0, creature(3, 3, {keyword::menace}));
    field(c, 1, creature(2, 2));
    CHECK(attack(c, {other}));
    block_and_fight(c, {});
    CHECK(c.players[1].life == 17);
}

void test_lifelink(const std::vector<card>& deck, const std::vector<card>& all) {
    // Combat damage to a player and to a blocker.
    Battle b = started_battle(deck);
    const int healer = field(b, 0, creature(3, 3, {keyword::lifelink}));
    CHECK(attack(b, {healer}));
    block_and_fight(b, {});
    CHECK(b.players[0].life == 23 && b.players[1].life == 17);
    Battle c = started_battle(deck);
    const int attacker = field(c, 0, creature(2, 2));
    const int blocker = field(c, 1, creature(1, 4, {keyword::lifelink}));
    CHECK(attack(c, {attacker}));
    block_and_fight(c, {{index_of(c, 1, blocker), attacker}});
    CHECK(c.players[1].life == 21 && c.players[0].life == 20);
    // Prevented damage isn't dealt, so no life is gained for it.
    Battle d = started_battle(deck);
    const int shielded = field(d, 0, creature(3, 3, {keyword::lifelink}));
    CHECK(add_damage_shield(d, {1}, 2, "Shield"));
    CHECK(attack(d, {shielded}));
    block_and_fight(d, {});
    CHECK(d.players[1].life == 19 && d.players[0].life == 21);

    // An ability's damage: from its source on the battlefield, or as it last existed there.
    Battle e = started_battle(deck);
    card ember = find_card(all, "Funeral Ember");
    ember.keywords.push_back(keyword::lifelink);
    card hound = find_card(all, "Ashen Hound");
    hound.keywords.push_back(keyword::lifelink);
    field(e, 0, ember);
    const int dying = field(e, 0, hound);
    advance_to(e, turn_step::main1);
    engine_detail::move_battlefield_to_graveyard(e, {dying});
    engine_detail::grant_priority(e, 0);   // the dies triggers wait for priority
    resolve_pending(e);
    // The Hound (gone) and the Ember (still here) each dealt 1 to the opponent.
    CHECK(e.players[1].life == 18 && e.players[0].life == 22);
    // A spell without lifelink gains nothing.
    Battle f = started_battle(deck);
    advance_to(f, turn_step::main1);
    field(f, 0, creature(1, 1, {keyword::lifelink}));
    const int bolt = put_in_hand(f, 0, find_card(all, "Lightning Bolt"));
    f.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    CHECK(cast_and_resolve(f, 0, bolt, {target{1, -1}}));
    CHECK(f.players[1].life == 17 && f.players[0].life == 20);
}

void test_indestructible(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    const int golem = field(b, 0, creature(3, 3, {keyword::indestructible}));
    const int adder = field(b, 1, creature(1, 1, {keyword::deathtouch}));
    const int brute = field(b, 1, creature(5, 5));
    CHECK(attack(b, {golem}));
    block_and_fight(b, {{index_of(b, 1, adder), golem}, {index_of(b, 1, brute), golem}});
    const permanent* survivor = find_permanent(b, golem);
    CHECK(survivor && survivor->damage_marked == 6);   // lethal and deathtouch damage, still here
    // "Destroy" does nothing to it; toughness 0 still puts it into the graveyard.
    Battle c = started_battle(deck);
    advance_to(c, turn_step::main1);
    const int sturdy = field(c, 1, creature(3, 3, {keyword::indestructible}));
    const int grasp = put_in_hand(c, 0, find_card(all, "Infernal Grasp"));
    c.players[0].mana = pool_of(0, 0, 1, 0, 0, 1);
    target at;
    at.permanent_id = sturdy;
    CHECK(apply_game_action(c, {0, play_action{c.players[0].hand[grasp].id, {at}, {}}}));
    resolve_pending(c);
    CHECK(find_permanent(c, sturdy) && c.players[1].graveyard.empty());
    const int flimsy = field(c, 1, creature(2, 0, {keyword::indestructible}));
    engine_detail::grant_priority(c, 0);   // state-based actions are checked
    CHECK(!find_permanent(c, flimsy));
}

void test_hexproof_and_shroud(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int veiled = field(b, 1, creature(2, 2, {keyword::hexproof}));
    const int misty = field(b, 1, creature(2, 2, {keyword::shroud}));
    const int mine = field(b, 0, creature(2, 2, {keyword::hexproof}));
    const int own_shroud = field(b, 0, creature(2, 2, {keyword::shroud}));
    const auto bolt_at = [&](int player, int id) {
        const int index = put_in_hand(b, player, find_card(all, "Lightning Bolt"));
        b.players[player].mana = pool_of(0, 0, 0, 1, 0, 0);
        target at;
        at.permanent_id = id;
        const bool cast = apply_game_action(b, {player, play_action{b.players[player].hand[index].id, {at}, {}}});
        b.players[player].mana = {};
        return cast;
    };
    CHECK(!bolt_at(0, veiled));      // an opponent's hexproof creature
    CHECK(!bolt_at(0, misty));       // shroud
    CHECK(!bolt_at(0, own_shroud));  // shroud, even your own
    CHECK(bolt_at(0, mine));         // your own hexproof creature
    resolve_pending(b);
    CHECK(!find_permanent(b, mine));
}

// Blocks, then passes into combat damage: the first (or only) combat damage step.
void block_and_strike(Battle& b, const std::vector<block>& blocks) {
    CHECK(declare_blockers(b, blocks));
    CHECK(pass_pair(b) && b.step == turn_step::combat_damage);
}

void test_first_strike(const std::vector<card>& deck) {
    // A first striker kills its blocker before the blocker deals damage.
    Battle b = started_battle(deck);
    const int knight = field(b, 0, creature(2, 2, {keyword::first_strike}));
    const int bear = field(b, 1, creature(2, 2));
    CHECK(attack(b, {knight}));
    block_and_strike(b, {{index_of(b, 1, bear), knight}});
    CHECK(!find_permanent(b, bear) && find_permanent(b, knight)->damage_marked == 0);
    CHECK(pass_pair(b) && b.step == turn_step::combat_damage);   // the regular step follows
    CHECK(find_permanent(b, knight)->damage_marked == 0);
    CHECK(pass_pair(b) && b.step == turn_step::end_combat);
    CHECK(b.players[1].life == 20);
    // A first-strike blocker: the attacker dies without dealing damage.
    Battle c = started_battle(deck);
    const int bear2 = field(c, 0, creature(2, 2, {keyword::lifelink}));
    const int guard = field(c, 1, creature(2, 2, {keyword::first_strike}));
    CHECK(attack(c, {bear2}));
    block_and_strike(c, {{index_of(c, 1, guard), bear2}});
    CHECK(!find_permanent(c, bear2));
    advance_to(c, turn_step::end_combat);
    CHECK(find_permanent(c, guard) && find_permanent(c, guard)->damage_marked == 0 && c.players[0].life == 20);
    // Creatures without first strike deal damage in the second step, once; first strikers only in the first.
    Battle d = started_battle(deck);
    const int quick = field(d, 0, creature(3, 3, {keyword::first_strike}));
    const int plain = field(d, 0, creature(2, 2));
    CHECK(attack(d, {quick, plain}));
    block_and_strike(d, {});
    CHECK(d.players[1].life == 17);
    CHECK(pass_pair(d) && d.step == turn_step::combat_damage && d.players[1].life == 15);
    advance_to(d, turn_step::end_combat);
    CHECK(d.players[1].life == 15);
    // Without first or double strike there is only one combat damage step.
    Battle e = started_battle(deck);
    const int one = field(e, 0, creature(2, 2));
    CHECK(attack(e, {one}));
    block_and_strike(e, {});
    CHECK(e.players[1].life == 18 && pass_pair(e) && e.step == turn_step::end_combat);
    // The next combat starts over: a first striker on a later turn gets its own first step.
    // `later` has first strike only this turn, so it doesn't strike first next time.
    Battle f = started_battle(deck);
    const int later = field(f, 0, creature(1, 1));
    continuous_effect sharpen;
    sharpen.target_id = later;
    sharpen.change.operation = continuous_operation::grant_keyword;
    sharpen.change.ability = keyword::first_strike;
    CHECK(add_continuous_effect(f, sharpen));
    CHECK(attack(f, {later}));
    block_and_strike(f, {});
    advance_to(f, turn_step::end_combat);
    const int normal = field(f, 1, creature(2, 2));
    const int sharp = field(f, 1, creature(1, 1, {keyword::first_strike}));
    advance_to(f, turn_step::cleanup);
    advance_to(f, turn_step::declare_attackers);   // player 1's turn
    find_permanent(f, normal)->summoning_sick = find_permanent(f, sharp)->summoning_sick = false;
    CHECK(f.active_player == 1 && declare_attackers(f, {index_of(f, 1, normal), index_of(f, 1, sharp)}) && pass_pair(f));
    CHECK(declare_blockers(f, {}) && pass_pair(f) && f.step == turn_step::combat_damage && f.players[0].life == 19);
    CHECK(pass_pair(f) && f.step == turn_step::combat_damage && f.players[0].life == 17);
    CHECK(pass_pair(f) && f.step == turn_step::end_combat);
    set_hand(f, 1, {});   // no discard to hand size
    advance_to(f, turn_step::cleanup);
    advance_to(f, turn_step::declare_attackers);   // player 0 again: `later` lost first strike
    find_permanent(f, sharp)->tapped = false;
    CHECK(f.active_player == 0 && declare_attackers(f, {index_of(f, 0, later)}) && pass_pair(f));
    CHECK(declare_blockers(f, {{index_of(f, 1, sharp), later}}) && pass_pair(f));
    CHECK(!find_permanent(f, later) && find_permanent(f, sharp) && find_permanent(f, sharp)->damage_marked == 0);
}

void test_double_strike(const std::vector<card>& deck) {
    // Unblocked, with lifelink: damage and life twice.
    Battle b = started_battle(deck);
    const int twin = field(b, 0, creature(2, 2, {keyword::double_strike, keyword::lifelink}));
    CHECK(attack(b, {twin}));
    block_and_strike(b, {});
    CHECK(b.players[1].life == 18 && b.players[0].life == 22);
    CHECK(pass_pair(b) && b.step == turn_step::combat_damage);
    CHECK(b.players[1].life == 16 && b.players[0].life == 24);
    CHECK(pass_pair(b) && b.step == turn_step::end_combat);
    // With trample: once the blocker is dead, all its damage goes to the player.
    Battle c = started_battle(deck);
    const int brute = field(c, 0, creature(3, 3, {keyword::double_strike, keyword::trample}));
    const int bear = field(c, 1, creature(2, 2));
    CHECK(attack(c, {brute}));
    CHECK(declare_blockers(c, {{index_of(c, 1, bear), brute}}) && pass_pair(c));
    CHECK(assign_combat_damage(c, 0, {{brute, {{bear, 2}}, 1}}));
    CHECK(!find_permanent(c, bear) && c.players[1].life == 19);
    CHECK(pass_pair(c) && c.step == turn_step::combat_damage && c.players[1].life == 16);
    CHECK(find_permanent(c, brute)->damage_marked == 0);
    // Without trample, a blocked creature whose blocker died deals no damage.
    Battle d = started_battle(deck);
    const int duelist = field(d, 0, creature(3, 3, {keyword::double_strike}));
    const int wall = field(d, 1, creature(1, 2));
    CHECK(attack(d, {duelist}));
    block_and_strike(d, {{index_of(d, 1, wall), duelist}});
    advance_to(d, turn_step::end_combat);
    CHECK(!find_permanent(d, wall) && d.players[1].life == 20 && find_permanent(d, duelist)->damage_marked == 0);
    // Double strike against a first-strike blocker: both strike first, then only the double striker.
    Battle e = started_battle(deck);
    const int pair = field(e, 0, creature(2, 4, {keyword::double_strike}));
    const int fencer = field(e, 1, creature(1, 3, {keyword::first_strike}));
    CHECK(attack(e, {pair}));
    block_and_strike(e, {{index_of(e, 1, fencer), pair}});
    CHECK(find_permanent(e, fencer)->damage_marked == 2 && find_permanent(e, pair)->damage_marked == 1);
    CHECK(pass_pair(e));
    CHECK(!find_permanent(e, fencer) && find_permanent(e, pair)->damage_marked == 1);
}

// Player 0 casts Lightning Bolt at a permanent; player 1's ward trigger goes on the stack.
bool bolt_permanent(Battle& b, const std::vector<card>& all, int id) {
    advance_to(b, turn_step::main1);
    const int index = put_in_hand(b, 0, find_card(all, "Lightning Bolt"));
    b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    target at;
    at.permanent_id = id;
    return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {at}, {}}});
}

void test_ward(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool pay : {false, true}) {
        Battle b = started_battle(deck);
        const int sentry = field(b, 1, find_card(all, "Warded Sentry"));
        CHECK(bolt_permanent(b, all, sentry));
        CHECK(b.priority.stack.size() == 2 && b.priority.stack.back().source->card_name == "Warded Sentry");
        CHECK(pass_pair(b));
        const auto request = mana_payment_for(b, 0);
        CHECK(request && request->cost.generic_cost == 2 && request->spell_name == "Lightning Bolt");
        if (!request) continue;
        if (pay) b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        CHECK(choose_mana_payment(b, 0, request->request_id, pay));
        resolve_pending(b);
        CHECK(b.priority.stack.empty());
        CHECK((find_permanent(b, sentry) == nullptr) == pay);   // paid: Lightning Bolt resolves
        CHECK(b.players[0].graveyard.size() == 1 && b.players[0].graveyard[0].source->card_name == "Lightning Bolt");
    }
    // Its controller's own spells don't trigger it.
    Battle c = started_battle(deck);
    const int mine = field(c, 0, find_card(all, "Warded Sentry"));
    CHECK(bolt_permanent(c, all, mine) && c.priority.stack.size() == 1);
    // Abilities: a countered ability leaves the stack and does nothing; its costs stay paid.
    Battle d = started_battle(deck);
    advance_to(d, turn_step::main1);
    const int sentry = field(d, 1, find_card(all, "Warded Sentry"));
    const int bomb = field(d, 0, find_card(all, "Pyrite Spellbomb"));
    d.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    target at;
    at.permanent_id = sentry;
    CHECK(apply_game_action(d, {0, activate_action{bomb, 1, {at}}}));
    CHECK(d.priority.stack.size() == 2 && pass_pair(d));
    const auto request = mana_payment_for(d, 0);
    CHECK(request && choose_mana_payment(d, 0, request->request_id, false));
    CHECK(d.priority.stack.empty());
    resolve_pending(d);
    CHECK(find_permanent(d, sentry) && find_permanent(d, sentry)->damage_marked == 0 &&
          d.players[0].graveyard.size() == 1);

    // Ward—Pay 3 life.
    // Decline, pay, too little life to pay, and exactly enough (paying it all is allowed).
    for (const int answer : {0, 1, 2, 3}) {
        Battle e = started_battle(deck);
        const int adept = field(e, 1, find_card(all, "Bloodward Adept"));
        if (answer == 2) e.players[0].life = 2;
        if (answer == 3) e.players[0].life = 3;
        CHECK(bolt_permanent(e, all, adept) && pass_pair(e));
        if (answer != 2) {
            const auto ask = optional_choice_for(e, 0);
            CHECK(ask && !optional_choice_for(e, 1) && ask->source_name == "Bloodward Adept");
            if (!ask) continue;
            CHECK(!choose_optional(e, 1, ask->request_id, true));
            CHECK(choose_optional(e, 0, ask->request_id, answer != 0));
        } else {
            CHECK(!optional_choice_for(e, 0));
        }
        resolve_pending(e);
        if (answer == 3) {   // paying the last 3 life loses the game
            CHECK(e.players[0].life == 0 && e.step == turn_step::game_over);
            continue;
        }
        CHECK(e.players[0].life == (answer == 0 ? 20 : answer == 1 ? 17 : 2));
        CHECK((find_permanent(e, adept) == nullptr) == (answer == 1));
    }
}

void test_ward_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET unless_pays_life = 2 WHERE card_id = 103", "mana and life both"},
        {"UPDATE card_effects SET action = 'destroy' WHERE card_id = 104", "life payment off a counter"},
        {"UPDATE card_triggers SET event = 'enters', player = 'any' WHERE card_id = 103",
         "targeting_object outside a becomes_target trigger"},
        {"UPDATE card_effects SET action = 'counter', amount = 0, target = 'targeting_object' WHERE card_id = 5",
         "targeting_object on a spell"},
        {"UPDATE card_effects SET action = 'damage', amount = 1 WHERE card_id = 103",
         "targeting_object for anything but counter"},
    };
    expect_rejected_rows(cases, "ward rows");
}

// Player `who` casts a card from hand with this pool, then everything resolves.
bool cast_resolved(Battle& b, int who, const card& spell, const mana_pool& pool, std::vector<target> targets = {}) {
    const int index = put_in_hand(b, who, spell);
    b.players[who].mana = pool;
    if (priority_player(b) != who && !pass_priority(b, 1 - who)) return false;
    if (!apply_game_action(b, {who, play_action{b.players[who].hand[index].id, std::move(targets), {}}})) return false;
    resolve_pending(b);
    return true;
}

bool stats_are(Battle& b, int id, int power, int toughness) {
    const permanent* object = find_permanent(b, id);
    return object && current_power(b, *object) == power && current_toughness(b, *object) == toughness;
}

void test_prowess(const std::vector<card>& deck, const std::vector<card>& all) {
    const card bolt = find_card(all, "Lightning Bolt");
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int adept = field(b, 0, find_card(all, "Ember Adept"));
    CHECK(cast_resolved(b, 0, bolt, pool_of(0, 0, 0, 1, 0, 0), {target{1, -1}}));
    CHECK(stats_are(b, adept, 2, 3) && b.players[0].life == 20);
    // Its own trigger (the second spell) still works next to prowess.
    CHECK(cast_resolved(b, 0, bolt, pool_of(0, 0, 0, 1, 0, 0), {target{1, -1}}));
    CHECK(stats_are(b, adept, 3, 4) && b.players[0].life == 21);
    // A creature spell doesn't trigger it.
    CHECK(cast_resolved(b, 0, find_card(all, "Grizzly Bear"), pool_of(0, 0, 0, 0, 1, 1)));
    CHECK(stats_are(b, adept, 3, 4));
    // Until end of turn.
    advance_to(b, turn_step::cleanup);
    advance_to(b, turn_step::upkeep);
    CHECK(stats_are(b, adept, 1, 2));
    // The opponent's noncreature spells don't trigger it.
    advance_to(b, turn_step::main1);
    CHECK(b.active_player == 1 && cast_resolved(b, 1, bolt, pool_of(0, 0, 0, 1, 0, 0), {target{0, -1}}));
    CHECK(stats_are(b, adept, 1, 2));
    // Gone before the trigger resolves: nothing happens, even if it comes back.
    Battle c = started_battle(deck);
    advance_to(c, turn_step::main1);
    const int leaving = field(c, 0, find_card(all, "Ember Adept"));
    const int index = put_in_hand(c, 0, bolt);
    c.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    CHECK(apply_game_action(c, {0, play_action{c.players[0].hand[index].id, {target{1, -1}}, {}}}));
    CHECK(c.priority.stack.size() == 2);
    const auto back = engine_detail::move_card(c, leaving, {zone::exile});
    CHECK(back.has_value());
    if (back) engine_detail::move_card(c, *back, {zone::battlefield, 0});
    resolve_pending(c);
    CHECK(c.players[0].battlefield.size() == 1 &&
          current_power(c, c.players[0].battlefield[0]) == 1 && c.players[1].life == 17);
}

void test_self_target(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int brute = field(b, 0, find_card(all, "Swelling Brute"));
    const int other = field(b, 0, creature(2, 2));
    for (int i = 0; i < 2; ++i) {
        b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(apply_game_action(b, {0, activate_action{brute, 1, {}}}));
        resolve_pending(b);
    }
    CHECK(stats_are(b, brute, 4, 4) && stats_are(b, other, 2, 2));
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'self' WHERE card_id = 27 AND position = 1", "self on an instant"},
        {"UPDATE card_effects SET action = 'gain_life' WHERE card_id = 106", "self with another action"},
        {"UPDATE card_types SET type = 'Artifact' WHERE card_id = 106", "adjust_stats on a noncreature self"},
    };
    expect_rejected_rows(cases, "self rows");
}

void protect(Battle& b, int id, protection shield) {
    continuous_effect effect;
    effect.target_id = id;
    effect.change.operation = continuous_operation::grant_protection;
    effect.change.shield = shield;
    CHECK(add_continuous_effect(b, effect));
}

protection from_colors(color_mask colors) {
    protection shield;
    shield.colors = colors;
    return shield;
}

// Player `who` activates Pyrite Spellbomb (colorless) at a permanent.
bool spellbomb_at(Battle& b, const std::vector<card>& all, int who, int id) {
    const int bomb = field(b, who, find_card(all, "Pyrite Spellbomb"));
    b.players[who].mana = pool_of(0, 0, 0, 1, 0, 0);
    target at;
    at.permanent_id = id;
    const bool ok = apply_game_action(b, {who, activate_action{bomb, 1, {at}}});
    b.players[who].mana = {};
    return ok;
}

void test_protection(const std::vector<card>& deck, const std::vector<card>& all) {
    const color_mask red = color_bit(card_color::red);
    // Targeting: red spells and abilities of red sources can't; colorless ones can.
    Battle b = started_battle(deck);
    const int guarded = field(b, 1, creature(2, 4));
    protect(b, guarded, from_colors(red));
    CHECK(!bolt_permanent(b, all, guarded));
    b.players[0].mana = {};
    CHECK(spellbomb_at(b, all, 0, guarded));
    resolve_pending(b);
    CHECK(find_permanent(b, guarded)->damage_marked == 2);   // colorless damage isn't prevented
    // A red permanent's triggered ability can't target it either.
    Battle t = started_battle(deck);
    advance_to(t, turn_step::main1);
    const int warded = field(t, 1, creature(2, 4));
    protect(t, warded, from_colors(red));
    const int other = field(t, 1, creature(1, 1));
    const int kavu_card = put_in_hand(t, 0, find_card(all, "Flametongue Kavu"));
    t.players[0].mana = pool_of(0, 0, 0, 1, 0, 3);
    CHECK(apply_game_action(t, {0, play_action{t.players[0].hand[kavu_card].id, {}, {}}}) && pass_pair(t));
    target at;
    at.permanent_id = warded;
    target fine;
    fine.permanent_id = other;
    CHECK(trigger_choice_player(t) == 0 && !apply_game_action(t, {0, trigger_action{0, {at}}}) &&
          apply_game_action(t, {0, trigger_action{0, {fine}}}));

    // Damage from a red source is prevented, unless it can't be prevented.
    Battle c = started_battle(deck);
    advance_to(c, turn_step::main1);
    const int shielded = field(c, 1, creature(2, 5));
    const int kavu = field(c, 0, find_card(all, "Flametongue Kavu"));
    protect(c, shielded, from_colors(red));
    engine_detail::apply_effect(c, 0, effect(effect_event::cast, effect_action::damage, 3, target_kind::each_creature),
                                {}, kavu, "Red source");
    CHECK(find_permanent(c, shielded)->damage_marked == 0);
    engine_detail::apply_effect(c, 0, effect(effect_event::cast, effect_action::damage_unpreventable, 3,
                                             target_kind::each_creature), {}, kavu, "Red source");
    CHECK(find_permanent(c, shielded)->damage_marked == 3);

    // Combat: a red attacker's damage to a pro-red blocker is prevented; the blocker still deals its own.
    Battle d = started_battle(deck);
    card brute = creature(4, 2);
    brute.cost.r_cost = 1;
    const int striker = field(d, 0, brute);
    const int wall = field(d, 1, creature(2, 4));
    protect(d, wall, from_colors(red));
    CHECK(attack(d, {striker}));
    block_and_fight(d, {{index_of(d, 1, wall), striker}});
    CHECK(find_permanent(d, wall)->damage_marked == 0 && !find_permanent(d, striker));

    // Blocking: a pro-red attacker can't be blocked by red creatures; others can block it.
    Battle e = started_battle(deck);
    const int runner = field(e, 0, creature(2, 2));
    protect(e, runner, from_colors(red));
    const int red_blocker = field(e, 1, find_card(all, "Flametongue Kavu"));
    const int green_blocker = field(e, 1, find_card(all, "Grizzly Bear"));
    resolve_pending(e);
    CHECK(attack(e, {runner}));
    CHECK(!declare_blockers(e, {{index_of(e, 1, red_blocker), runner}}));
    CHECK(declare_blockers(e, {{index_of(e, 1, green_blocker), runner}}));

    // From everything, from colorless, from a player.
    Battle f = started_battle(deck);
    const int all_sides = field(f, 1, creature(2, 2));
    protection everything;
    everything.everything = true;
    protect(f, all_sides, everything);
    CHECK(!spellbomb_at(f, all, 0, all_sides));
    CHECK(!bolt_permanent(f, all, all_sides));
    Battle g = started_battle(deck);
    const int grey = field(g, 1, creature(2, 2));
    protection colorless;
    colorless.colorless = true;
    protect(g, grey, colorless);
    CHECK(!spellbomb_at(g, all, 0, grey));
    CHECK(bolt_permanent(g, all, grey));
    Battle h = started_battle(deck);
    advance_to(h, turn_step::main1);
    const int aloof = field(h, 1, creature(2, 2));
    protection player;
    player.player = 0;
    protect(h, aloof, player);
    CHECK(!spellbomb_at(h, all, 0, aloof));
    CHECK(!bolt_permanent(h, all, aloof));
    h.players[0].mana = {};
    CHECK(pass_priority(h, 0) && spellbomb_at(h, all, 1, aloof));   // its controller's own source

    // An ability's source is the permanent as it is now: Goblin Bombardment (red) turned blue can
    // target a pro-red creature and damage it.
    Battle m = started_battle(deck);
    advance_to(m, turn_step::main1);
    const int pro_red = field(m, 1, creature(2, 4));
    protect(m, pro_red, from_colors(red));
    const int bombardment = field(m, 0, find_card(all, "Goblin Bombardment"));
    const int fodder = field(m, 0, creature(1, 1));
    activation_payment payment;
    payment.choice.sacrifice_ids = {fodder};
    target at_pro;
    at_pro.permanent_id = pro_red;
    CHECK(!apply_game_action(m, {0, activate_action{bombardment, 1, {at_pro}, payment}}));
    continuous_effect blue;
    blue.target_id = bombardment;
    blue.change.operation = continuous_operation::set_colors;
    blue.change.colors = color_bit(card_color::blue);
    CHECK(add_continuous_effect(m, blue));
    CHECK(apply_game_action(m, {0, activate_action{bombardment, 1, {at_pro}, payment}}));
    resolve_pending(m);
    CHECK(find_permanent(m, pro_red)->damage_marked == 1);

    // Losing all abilities removes protection.
    Battle k = started_battle(deck);
    const int bare = field(k, 1, creature(2, 2));
    protect(k, bare, from_colors(red));
    continuous_effect strip;
    strip.target_id = bare;
    strip.change.operation = continuous_operation::remove_abilities;
    CHECK(add_continuous_effect(k, strip) && bolt_permanent(k, all, bare));
}

void test_flash(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);   // player 0's turn
    card quick = creature(2, 1, {keyword::flash}, "Quick fixture");
    card slow = creature(2, 1, {}, "Slow fixture");
    const int quick_index = put_in_hand(b, 1, quick);
    put_in_hand(b, 1, slow);
    CHECK(pass_priority(b, 0) && priority_player(b) == 1);
    CHECK(!play_card(b, 1, quick_index + 1, {}));   // not on another player's turn
    CHECK(play_card(b, 1, quick_index, {}));
    resolve_pending(b);
    CHECK(b.players[1].battlefield.size() == 1 && b.players[1].battlefield[0].source->card_name == "Quick fixture");
    // The fixture card loads every new keyword.
    const card sentinel = find_card(all, "Many-Gifted Sentinel");
    CHECK(sentinel.keywords.size() == 7 && sentinel.has_keyword(keyword::flash) && sentinel.has_keyword(keyword::reach) &&
          sentinel.has_keyword(keyword::defender) && sentinel.has_keyword(keyword::menace) &&
          sentinel.has_keyword(keyword::lifelink) && sentinel.has_keyword(keyword::indestructible) &&
          sentinel.has_keyword(keyword::hexproof));
}
}

void run_keyword_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Keywords: reach, defender, menace, lifelink, indestructible, hexproof, shroud, flash, first strike, double strike, ward, prowess, protection\n";
    test_reach_and_defender(deck);
    test_menace(deck);
    test_lifelink(deck, all);
    test_indestructible(deck, all);
    test_hexproof_and_shroud(deck, all);
    test_flash(deck, all);
    test_first_strike(deck);
    test_double_strike(deck);
    test_ward(deck, all);
    test_ward_rejected_rows();
    test_prowess(deck, all);
    test_self_target(deck, all);
    test_protection(deck, all);
}
