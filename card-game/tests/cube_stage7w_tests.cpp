// Behaviour tests for the Stage 7 part 6 (lane T) cube cards: creatures with counters, triggers and
// small statics.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7w_cards_with_tests = {
    "The Wondrous Wasp", "Headliner Scarlett", "Sowing Mycospawn", "Death-Greeter's Champion",
    "Thundertrap Trainer", "Guide of Souls", "Galvanic Discharge", "Broadside Bombardiers", "Alpha Deathclaw",
    "Inti, Seneschal of the Sun", "Forensic Gadgeteer", "Does Machines", "Screaming Nemesis", "Caustic Bronco",
    "Fanatic of Rhonas"};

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
    int life(int who) const { return b.players[who].life; }
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    bool has(int id, keyword ability) const { return object(id) && current_has_keyword(b, *object(id), ability); }
    void empty_graveyards() { b.players[0].graveyard.clear(); b.players[1].graveyard.clear(); }
    // Casts a card from player 0's hand with this cost choice; true if the cast was accepted.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}});
    }
    // Passes priority until a trigger of `who` waits to be put on the stack, or nothing is left.
    bool until_trigger(int who = 0) {
        for (int i = 0; i < 20; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (trigger_choice_player(b) >= 0) {
                if (!choose_trigger(b, trigger_choice_player(b), 0)) return false;
                continue;
            }
            if (b.priority.stack.empty() || !pass_pair(b)) return false;
        }
        return false;
    }
    bool activate(int who, int source, int index, std::vector<target> targets, const mana_pool& pool,
                  activation_payment payment = {}) {
        engine_detail::grant_priority(b, who);
        b.players[who].mana = pool;
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), std::move(payment)}});
    }
    // Attacks the opponent with these creatures.
    void attack(const std::vector<int>& attackers) {
        advance_to(b, turn_step::declare_attackers);
        std::vector<int> indexes;
        for (int id : attackers) indexes.push_back(index_of(0, id));
        CHECK(declare_attackers(b, indexes, {}));
    }
};

// Answers player 0's optional choices with `answers` in turn; returns how many were asked.
int answer_optionals(Battle& b, const std::vector<bool>& answers) {
    int asked = 0;
    for (bool answer : answers) {
        const auto choice = optional_choice_for(b, 0);
        if (!choice) break;
        CHECK(choose_optional(b, 0, choice->request_id, answer));
        ++asked;
    }
    return asked;
}

void test_guide_of_souls(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Guide of Souls";
    fixture f(deck, all);
    const int guide = f.field(0, name);
    f.b.players[0].life = 20;
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)), name, "another creature enters");
    report(f.life(0) == 21 && f.b.players[0].energy == 1, name, "1 life and {E}");
    f.field(1, "Grizzly Bear");
    resolve_pending(f.b);
    report(f.b.players[0].energy == 1 && f.life(0) == 21, name, "not for an opponent's creature");
    f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    report(f.b.players[0].energy == 3, name, "three energy");
    // Whenever you attack: pay {E}{E}{E}; when you do, the attacking creature gets the counters.
    const int bear = f.first(0, "Grizzly Bear");
    find_permanent(f.b, bear)->summoning_sick = false;
    f.attack({bear});
    resolve_pending(f.b);
    const auto choice = optional_choice_for(f.b, 0);
    report(choice && choice->action == "pay {E}{E}{E}", name, "may pay {E}{E}{E}");
    answer_optionals(f.b, {true});
    report(f.until_trigger(), name, "the reflexive trigger");
    report(!apply_game_action(f.b, {0, trigger_action{0, {at(guide)}}}), name, "not a creature that isn't attacking");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "targets the attacking creature");
    resolve_pending(f.b);
    report(f.b.players[0].energy == 0 && f.power(bear) == 4 && f.toughness(bear) == 4 &&
               f.has(bear, keyword::flying) && current_has_subtype(f.b, *f.object(bear), "Angel"),
           name, "two +1/+1 counters, a flying counter, and an Angel too");
    // Without three energy it isn't asked.
    fixture g(deck, all);
    g.field(0, name);
    const int attacker = g.field(0, "Grizzly Bear");
    g.b.players[0].energy = 2;
    g.attack({attacker});
    resolve_pending(g.b);
    report(!optional_choice_for(g.b, 0) && g.b.players[0].energy == 2, name, "two energy: nothing to pay");
}

void test_galvanic_discharge(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Galvanic Discharge";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int other = f.field(1, "Grizzly Bear");
    report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0, name, "casts for {R} on a creature");
    CHECK(pass_pair(f.b));
    report(answer_optionals(f.b, {true, true, false}) == 3, name, "three energy: pays two");
    resolve_pending(f.b);
    report(!f.object(bear) && f.b.players[0].energy == 1, name, "2 damage kills the bear; one energy left");
    report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(other)}) > 0, name, "again");
    CHECK(pass_pair(f.b));
    report(answer_optionals(f.b, {true, true, true, true, true}) == 4, name, "four energy: pays them all");
    resolve_pending(f.b);
    report(!f.object(other) && f.b.players[0].energy == 0, name, "4 damage");
    report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 0), {player(1)}) == 0, name, "can't target a player");
}

void test_broadside_bombardiers(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Broadside Bombardiers";
    fixture f(deck, all);
    const int bombardiers = f.field(0, name);
    const int ring = f.field(0, "Sol Ring");          // an artifact, mana value 1
    const int bear = f.field(0, "Grizzly Bear");
    const int target_bear = f.field(1, "Grizzly Bear");
    f.b.players[1].life = 20;
    report(f.has(bombardiers, keyword::menace) && f.has(bombardiers, keyword::haste), name, "menace and haste");
    activation_payment ring_payment;
    ring_payment.choice.sacrifice_ids = {ring};
    report(!f.activate(0, bombardiers, 1, {player(1)}, {}, ring_payment), name, "boast: not before it attacked");
    f.attack({bombardiers});
    resolve_pending(f.b);
    report(f.activate(0, bombardiers, 1, {player(1)}, {}, ring_payment), name, "after attacking: sacrifice an artifact");
    resolve_pending(f.b);
    report(f.life(1) == 17 && !f.object(ring), name, "2 plus the artifact's mana value 1: 3 damage");
    activation_payment bear_payment;
    bear_payment.choice.sacrifice_ids = {bear};
    report(!f.activate(0, bombardiers, 1, {at(target_bear)}, {}, bear_payment), name, "only once each turn");
    fixture g(deck, all);
    const int other = g.field(0, name);
    const int fodder = g.field(0, "Grizzly Bear");
    const int victim = g.field(1, "Grizzly Bear");
    g.attack({other});
    resolve_pending(g.b);
    activation_payment self;
    self.choice.sacrifice_ids = {other};
    report(!g.activate(0, other, 1, {at(victim)}, {}, self), name, "can't sacrifice itself");
    activation_payment creature;
    creature.choice.sacrifice_ids = {fodder};
    report(g.activate(0, other, 1, {at(victim)}, {}, creature), name, "sacrifice another creature");
    resolve_pending(g.b);
    report(!g.object(victim), name, "4 damage to a creature");
}

void test_alpha_deathclaw(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Alpha Deathclaw";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    const int bear = f.field(1, "Grizzly Bear");
    report(f.start(0, name, pool_of(0, 0, 1, 0, 1, 4)) > 0, name, "casts for {4}{B}{G}");
    report(f.until_trigger(), name, "enters trigger");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(ring)}}}), name, "targets any permanent");
    resolve_pending(f.b);
    const int deathclaw = f.first(0, name);
    report(!f.object(ring) && f.has(deathclaw, keyword::menace) && f.has(deathclaw, keyword::trample), name,
           "destroys the artifact; menace and trample");
    report(f.activate(0, deathclaw, 3, {}, pool_of(0, 0, 1, 0, 1, 5)), name, "monstrosity 4 for {5}{B}{G}");
    report(f.until_trigger(), name, "becomes monstrous: the trigger");
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
    resolve_pending(f.b);
    report(!f.object(bear) && f.power(deathclaw) == 10 && f.object(deathclaw)->monstrous, name,
           "four +1/+1 counters; destroys the target");
    report(f.activate(0, deathclaw, 3, {}, pool_of(0, 0, 1, 0, 1, 5)), name, "activates again");
    resolve_pending(f.b);
    report(f.power(deathclaw) == 10 && trigger_choice_player(f.b) < 0, name, "already monstrous: nothing happens");
}

void test_inti(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Inti, Seneschal of the Sun";
    fixture f(deck, all);
    const int inti = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    set_hand(f.b, 0, {f.get("Forest"), f.get("Lightning Bolt")});
    put_on_library_top(f.b, 0, f.get("Mountain"));
    f.attack({inti, bear});
    resolve_pending(f.b);
    const auto choice = optional_choice_for(f.b, 0);
    report(choice.has_value(), name, "whenever you attack: may discard a card");
    CHECK(answer_optionals(f.b, {true}) == 1);
    for (int i = 0; i < 4; ++i) {
        if (const auto discard = hand_choice_for(f.b, 0)) {
            CHECK(choose_hand_cards(f.b, 0, discard->request_id, {f.in_zone(f.b.players[0].hand, "Forest")}));
            continue;
        }
        if (trigger_choice_player(f.b) == 0 && f.b.priority.pending.front().source->card_name == name &&
            f.b.priority.pending.front().event == effect_event::reflexive) {
            CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
            continue;
        }
        if (trigger_choice_player(f.b) >= 0) { CHECK(choose_trigger(f.b, trigger_choice_player(f.b), 0)); continue; }
        if (f.b.priority.stack.empty() || !pass_pair(f.b)) break;
    }
    resolve_pending(f.b);
    report(f.counters(bear, "+1/+1") == 1 && f.has(bear, keyword::trample), name,
           "when you do: a +1/+1 counter and trample on an attacking creature");
    const int mountain = f.in_zone(f.b.exile, "Mountain");
    report(mountain != 0 && !temporary_cast_options(f.b, 0, mountain).empty(), name,
           "the discard exiles the top card; it may be played");
    advance_to(f.b, turn_step::main2);
    engine_detail::grant_priority(f.b, 0);
    report(cast_with_permission(f.b, 0, mountain) && f.first(0, "Mountain") != 0, name, "plays the exiled land");
    // Declining: no counter.
    fixture g(deck, all);
    const int other = g.field(0, name);
    set_hand(g.b, 0, {g.get("Forest")});
    g.attack({other});
    resolve_pending(g.b);
    CHECK(answer_optionals(g.b, {false}) == 1);
    resolve_pending(g.b);
    report(g.counters(other, "+1/+1") == 0 && g.b.players[0].hand.size() == 1, name, "declined: nothing");
}

void test_forensic_gadgeteer(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Forensic Gadgeteer";
    fixture f(deck, all);
    f.field(0, name);
    report(f.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1)) && f.count(0, "Clue") == 1, name,
           "casting an artifact spell: investigate");
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) && f.count(0, "Clue") == 1, name,
           "not for a creature spell");
    const int clue = f.first(0, "Clue");
    const auto hand = f.b.players[0].hand.size();
    activation_payment payment;
    report(!f.activate(0, clue, 1, {}, {}, payment), name, "a Clue still costs at least {1}");
    report(f.activate(0, clue, 1, {}, pool_of(0, 0, 0, 0, 0, 1), payment), name, "a Clue's {2} costs {1}");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].mana.total() == 0, name, "draws a card");
}

void test_does_machines(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Does Machines";
    fixture f(deck, all);
    set_hand(f.b, 0, {});
    for (const char* each : {"Forest", "Forest", "Mountain", "Mountain"}) put_on_library_top(f.b, 0, f.get(each));
    const auto library = f.b.players[0].library.size();
    report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 1)) > 0, name, "casts for {1}{U}");
    for (int i = 0; i < 10; ++i) {
        if (const auto discard = hand_choice_for(f.b, 0)) {
            CHECK(choose_hand_cards(f.b, 0, discard->request_id, default_hand_choice(*discard)));
            continue;
        }
        if (trigger_choice_player(f.b) >= 0) { CHECK(choose_trigger(f.b, trigger_choice_player(f.b), 0)); continue; }
        if (f.b.priority.stack.empty() || !pass_pair(f.b)) break;
    }
    report(f.b.players[0].library.size() == library - 4 && f.b.players[0].hand.empty() &&
               f.b.players[0].graveyard.size() == 4,
           name, "enters: mill two, draw two, discard two");
    const int machines = f.first(0, name);
    // Level 2: up to two artifact cards back.
    f.b.players[0].graveyard.clear();
    const int ring_card = add_to_graveyard(f.b, 0, f.get("Sol Ring"));
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    report(f.activate(0, machines, 2, {}, pool_of(0, 1, 0, 0, 0, 1)), name, "level 2 for {1}{U}");
    report(f.until_trigger(), name, "becomes level 2: the trigger");
    target card;
    card.graveyard_id = ring_card;
    report(apply_game_action(f.b, {0, trigger_action{0, {card, target{}}}}), name,
           "targets one artifact card (up to two)");
    resolve_pending(f.b);
    report(f.in_zone(f.b.players[0].hand, "Sol Ring") != 0, name, "returns it to hand");
    // Level 3: at the beginning of combat, three counters; a noncreature artifact becomes a 0/0 Robot.
    const int ring = f.field(0, "Sol Ring");
    report(f.activate(0, machines, 3, {}, pool_of(0, 1, 0, 0, 0, 4)), name, "level 3 for {4}{U}");
    resolve_pending(f.b);
    advance_to(f.b, turn_step::begin_combat);
    report(f.until_trigger(), name, "beginning of combat");
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(ring)}}}));
    resolve_pending(f.b);
    report(f.object(ring) && current_has_type(f.b, *f.object(ring), card_type::creature) &&
               current_has_subtype(f.b, *f.object(ring), "Robot") && f.power(ring) == 3 && f.toughness(ring) == 3,
           name, "a noncreature artifact becomes a 0/0 Robot creature with three counters");
    // Next turn an artifact creature stays as it is, plus counters.
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::begin_combat);
    report(f.until_trigger(), name, "again next turn");
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(ring)}}}));
    resolve_pending(f.b);
    report(f.power(ring) == 6 && f.toughness(ring) == 6, name, "an artifact creature just gets the counters");
}

void test_screaming_nemesis(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Screaming Nemesis";
    fixture f(deck, all);
    const int nemesis = f.field(0, name);
    const int bear = f.field(1, "Grizzly Bear");
    f.b.players[1].life = 20;
    report(f.has(nemesis, keyword::haste), name, "haste");
    // The opponent bolts it: it deals 3 to any other target.
    engine_detail::grant_priority(f.b, 1);
    const int bolt = f.b.players[1].hand[put_in_hand(f.b, 1, f.get("Lightning Bolt"))].id;
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(apply_game_action(f.b, {1, play_action{bolt, {at(nemesis)}}}), name, "the opponent bolts it");
    CHECK(pass_pair(f.b));
    report(f.until_trigger(), name, "dealt damage: the trigger");
    report(!apply_game_action(f.b, {0, trigger_action{0, {at(nemesis)}}}), name, "not itself (any other target)");
    report(apply_game_action(f.b, {0, trigger_action{0, {player(1)}}}), name, "targets the opponent");
    resolve_pending(f.b);
    report(f.life(1) == 17 && f.b.players[1].cant_gain_life, name,
           "3 damage; that player can't gain life for the rest of the game");
    // At a creature: no life-gain ban for anyone.
    fixture g(deck, all);
    const int other = g.field(0, name);
    const int victim = g.field(1, "Grizzly Bear");
    engine_detail::grant_priority(g.b, 1);
    const int shock = g.b.players[1].hand[put_in_hand(g.b, 1, g.get("Lightning Bolt"))].id;
    g.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    CHECK(apply_game_action(g.b, {1, play_action{shock, {at(other)}}}));
    CHECK(pass_pair(g.b));
    report(g.until_trigger(), name, "dealt 3 damage");
    CHECK(apply_game_action(g.b, {0, trigger_action{0, {at(victim)}}}));
    resolve_pending(g.b);
    report(!g.object(victim) && !g.b.players[0].cant_gain_life && !g.b.players[1].cant_gain_life, name,
           "3 damage to a creature; no player is barred from gaining life");
}

void test_caustic_bronco(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Caustic Bronco";
    {   // Not saddled: you lose life equal to the card's mana value.
        fixture f(deck, all);
        const int bronco = f.field(0, name);
        put_on_library_top(f.b, 0, f.get("Grizzly Bear"));   // mana value 2
        f.b.players[0].life = 20;
        f.b.players[1].life = 20;
        f.attack({bronco});
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].hand, "Grizzly Bear") != 0 && f.life(0) == 18 && f.life(1) == 20, name,
               "attacks: the top card to hand; not saddled, you lose 2");
    }
    {   // Saddled (other creatures with power 3): each opponent loses that much instead.
        fixture f(deck, all);
        const int bronco = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        const int other = f.field(0, "Grizzly Bear");
        put_on_library_top(f.b, 0, f.get("Sol Ring"));   // mana value 1
        f.b.players[0].life = 20;
        f.b.players[1].life = 20;
        activation_payment one;
        one.choice.tap_ids = {bear};
        report(!f.activate(0, bronco, 2, {}, {}, one), name, "saddle 3: power 2 isn't enough");
        activation_payment two;
        two.choice.tap_ids = {bear, other};
        report(f.activate(0, bronco, 2, {}, {}, two), name, "saddle 3 with two bears");
        resolve_pending(f.b);
        f.attack({bronco});
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].hand, "Sol Ring") != 0 && f.life(0) == 20 && f.life(1) == 19, name,
               "saddled: each opponent loses 1");
    }
}

void test_fanatic_of_rhonas(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fanatic of Rhonas";
    fixture f(deck, all);
    const int fanatic = f.field(0, name);
    find_permanent(f.b, fanatic)->summoning_sick = false;
    engine_detail::grant_priority(f.b, 0);
    report(!apply_game_action(f.b, {0, mana_action{fanatic, 1}}), name, "ferocious: not without power 4");
    report(apply_game_action(f.b, {0, mana_action{fanatic, 0}}) && f.b.players[0].mana.green == 1, name, "{T}: Add {G}");
    fixture g(deck, all);
    const int other = g.field(0, name);
    find_permanent(g.b, other)->summoning_sick = false;
    g.field(0, "Alpha Deathclaw");   // a 6/6
    engine_detail::grant_priority(g.b, 0);
    report(apply_game_action(g.b, {0, mana_action{other, 1}}) && g.b.players[0].mana.green == 4, name,
           "ferocious: {G}{G}{G}{G} with a 6/6");
    // Eternalize.
    fixture h(deck, all);
    const int dead = add_to_graveyard(h.b, 0, h.get(name));
    report(h.activate(0, dead, 2, {}, pool_of(0, 0, 0, 0, 2, 2)), name, "eternalize {2}{G}{G}");
    resolve_pending(h.b);
    const int token = h.first(0, name);
    const permanent* copy = h.object(token);
    report(copy && copy->source->token && h.power(token) == 4 && h.toughness(token) == 4 &&
               printed_colors(*copy->source) == color_bit(card_color::black) && copy->source->has_subtype("Zombie") &&
               copy->source->has_subtype("Snake") && copy->source->cost.mana_value() == 0 &&
               h.in_zone(h.b.exile, name) != 0,
           name, "a 4/4 black Zombie Snake Druid token copy with no mana cost; the card is exiled");
}

void test_wondrous_wasp(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Wondrous Wasp";
    fixture f(deck, all);
    const int skyhunter = f.field(1, "Baleful Strix");   // flying, deathtouch
    report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 1)) > 0, name, "casts for {1}{U}");
    report(f.until_trigger(), name, "the enters trigger");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(skyhunter)}}}), name, "targets a creature");
    resolve_pending(f.b);
    const int wasp = f.first(0, name);
    report(f.object(skyhunter)->tapped && !f.has(skyhunter, keyword::flying) && !f.has(skyhunter, keyword::deathtouch),
           name, "tapped; it loses all abilities");
    report(f.has(wasp, keyword::flying) && f.has(wasp, keyword::flash), name, "the Wasp has flash and flying");
    advance_to(f.b, turn_step::cleanup);
    report(!f.has(skyhunter, keyword::flying), name, "still without abilities next turn");
    engine_detail::move_battlefield_to_graveyard(f.b, {wasp});
    resolve_pending(f.b);
    report(f.has(skyhunter, keyword::flying), name, "its abilities return once the Wasp leaves");
}

void test_headliner_scarlett(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Headliner Scarlett";
    fixture f(deck, all);
    const int blocker = f.field(1, "Grizzly Bear");
    report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 3)) > 0, name, "casts for {3}{R}");
    report(f.until_trigger(), name, "the enters trigger");
    report(apply_game_action(f.b, {0, trigger_action{0, {player(1)}}}), name, "targets a player");
    resolve_pending(f.b);
    const int scarlett = f.first(0, name);
    report(f.has(scarlett, keyword::haste), name, "haste");
    f.attack({scarlett});
    resolve_pending(f.b);
    advance_to(f.b, turn_step::declare_blockers);
    report(!declare_blockers(f.b, {{f.index_of(1, blocker), scarlett}}) && declare_blockers(f.b, {}), name,
           "the opponent's creatures can't block");
    // Upkeep: exile the top card; it may be played this turn.
    fixture g(deck, all);
    g.field(0, name);
    g.next_upkeep_of(0);
    const auto exiled = std::find_if(g.b.exile.begin(), g.b.exile.end(),
                                     [](const card_instance& each) { return each.identity.owner == 0; });
    report(exiled != g.b.exile.end() && !temporary_cast_options(g.b, 0, exiled->id).empty() &&
               temporary_cast_options(g.b, 0, exiled->id).front().terms.lands,
           name, "upkeep: the top card is exiled and may be played this turn");
}

void test_sowing_mycospawn(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sowing Mycospawn";
    report(printed_colors(find_card(all, name)) == 0, name, "devoid: colorless");
    {   // Kicked: a land from the library, and exile target land.
        fixture f(deck, all);
        const int land = f.field(1, "Forest");
        put_on_library_top(f.b, 0, f.get("Mountain"));
        cost_choice kicked;
        kicked.kicked = true;
        report(f.cast_with(name, pool_of(0, 0, 0, 0, 1, 5), kicked), name, "casts kicked for {3}{G}{1}{C}");
        report(f.until_trigger(), name, "cast triggers");
        // Two triggers wait; the exile one needs its target.
        for (int i = 0; i < 2 && trigger_choice_player(f.b) == 0; ++i) {
            const auto& pending = f.b.priority.pending.front();
            const bool exiles = pending.ability_index == 2;
            CHECK(apply_game_action(f.b, {0, trigger_action{0, exiles ? std::vector<target>{at(land)}
                                                                          : std::vector<target>{}}}));
        }
        for (int i = 0; i < 10 && !library_search_for(f.b, 0); ++i)
            if (!pass_pair(f.b)) break;
        const auto search = library_search_for(f.b, 0);
        report(search && !search->options.empty(), name, "searches for a land card");
        if (search) {
            const auto island = std::find_if(search->options.begin(), search->options.end(),
                                             [](const library_search_option& o) { return o.name == "Mountain"; });
            CHECK(island != search->options.end());
            if (island != search->options.end())
                CHECK(choose_library_card(f.b, 0, search->request_id, island->object_id));
        }
        resolve_pending(f.b);
        report(f.first(0, "Mountain") != 0, name, "the Mountain enters");
        report(f.in_zone(f.b.exile, "Forest") != 0 && !f.object(land), name, "kicked: the target land is exiled");
        report(f.first(0, name) != 0, name, "the creature resolves");
    }
    {   // Not kicked: only the search.
        fixture f(deck, all);
        const int land = f.field(1, "Forest");
        report(f.cast_with(name, pool_of(0, 0, 0, 0, 1, 3), {}), name, "casts for {3}{G}");
        int stacked = 0;
        for (const auto& each : f.b.priority.pending) stacked += each.source->card_name == name;
        for (const auto& each : f.b.priority.stack) stacked += each.kind == stack_entry_kind::trigger;
        report(stacked == 1, name, "unkicked: one cast trigger");
        for (int i = 0; i < 10; ++i) {
            if (const auto search = library_search_for(f.b, 0)) CHECK(choose_library_card(f.b, 0, search->request_id, {}));
            else if (trigger_choice_player(f.b) >= 0) CHECK(choose_trigger(f.b, trigger_choice_player(f.b), 0));
            else if (f.b.priority.stack.empty() || !pass_pair(f.b)) break;
        }
        report(f.object(land) && f.first(0, name) != 0, name, "nothing is exiled");
    }
}

void test_death_greeters_champion(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Death-Greeter's Champion";
    {   // Backup on another creature: a counter and double strike until end of turn.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 2)) > 0, name, "casts for {2}{R}");
        report(f.until_trigger(), name, "backup trigger");
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        resolve_pending(f.b);
        const int champion = f.first(0, name);
        report(f.counters(bear, "+1/+1") == 1 && f.has(bear, keyword::double_strike), name,
               "another creature: +1/+1 counter and double strike");
        report(f.has(champion, keyword::double_strike) && !f.has(champion, keyword::haste), name,
               "double strike; no haste when cast normally");
        advance_to(f.b, turn_step::cleanup);
        report(!f.has(bear, keyword::double_strike), name, "the granted double strike ends");
    }
    {   // Dashed, backup on itself: a 3/2 with haste, back to hand at the end step.
        fixture f(deck, all);
        cost_choice dash;
        dash.option = 1;
        report(f.cast_with(name, pool_of(0, 0, 0, 1, 0, 3), dash), name, "dash for {3}{R}");
        report(f.until_trigger(), name, "backup trigger");
        const int champion = f.first(0, name);
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(champion)}}}));
        resolve_pending(f.b);
        report(f.power(champion) == 3 && f.has(champion, keyword::haste), name, "itself: 3/2 with haste");
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].hand, name) != 0, name, "returns to hand at the end step");
    }
}

void test_thundertrap_trainer(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Thundertrap Trainer";
    fixture f(deck, all);
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 0, f.get("Sol Ring"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    cost_choice offspring;
    offspring.kicked = true;
    report(f.cast_with(name, pool_of(0, 1, 0, 0, 0, 5), offspring), name, "casts with offspring for {1}{U}+{4}");
    report(f.until_trigger() && f.b.priority.pending.size() == 2, name, "two enters triggers");
    resolve_pending(f.b);
    int looks = 0;
    for (int i = 0; i < 2; ++i) {   // the original's look, and the token's (not kicked: no token of its own)
        const auto look = library_look_for(f.b, 0);
        if (!look) break;
        ++looks;
        if (i == 0) {
            report(look->cards.size() == 4 && look->cards[0].can_take && !look->cards[1].can_take &&
                       look->cards[2].can_take && !look->cards[3].can_take,
                   name, "looks at four: only noncreature, nonland cards may be taken");
        }
        CHECK(choose_library_look(f.b, 0, look->request_id, default_library_look(*look)));
        resolve_pending(f.b);
    }
    report(looks == 2, name, "the 1/1 token copy has the enters trigger too");
    int token = 0, original = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == name) (each.source->token ? token : original) = each.id;
    report(original && token && f.power(token) == 1 && f.toughness(token) == 1 && f.power(original) == 1 &&
               f.toughness(original) == 2,
           name, "a 1/1 token copy");
    report(f.count(0, name) == 2, name, "the token, not kicked, makes no further copy");
}
}

void run_cube_stage7w_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_wondrous_wasp(deck, all);
    test_headliner_scarlett(deck, all);
    test_sowing_mycospawn(deck, all);
    test_death_greeters_champion(deck, all);
    test_thundertrap_trainer(deck, all);
    test_guide_of_souls(deck, all);
    test_galvanic_discharge(deck, all);
    test_broadside_bombardiers(deck, all);
    test_alpha_deathclaw(deck, all);
    test_inti(deck, all);
    test_forensic_gadgeteer(deck, all);
    test_does_machines(deck, all);
    test_screaming_nemesis(deck, all);
    test_caustic_bronco(deck, all);
    test_fanatic_of_rhonas(deck, all);
}
