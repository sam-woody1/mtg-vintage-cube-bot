// Engine tests for Stage 7 part 6 (lane T): creatures with counters, triggers and small statics,
// with original fixture cards 580-599 (cards.sql). "If it was kicked" triggers and offspring-style
// token copies, backup's "if that's another creature", and devoid.
#include "continuous_effects.h"
#include "abilities.h"
#include "casting_permissions.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "optional_choice.h"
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
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    bool has(int id, keyword ability) const { return object(id) && current_has_keyword(b, *object(id), ability); }
    // Casts a card from player 0's hand with this cost choice; true if the cast was accepted.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}});
    }
    // Passes priority until a trigger of player 0's waits for its targets, or everything is done.
    bool until_trigger() {
        for (int i = 0; i < 20; ++i) {
            if (trigger_choice_player(b) == 0) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) return false;
        }
        return false;
    }
};

void test_kicked_triggers(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: \"if it was kicked\" cast and enters triggers, a 1/1 token copy\n";
    {   // Kicked: 2 life as it is cast, and a 1/1 copy as it enters.
        fixture f(deck, all);
        f.b.players[0].life = 20;
        cost_choice kicked;
        kicked.kicked = true;
        CHECK(f.cast_with("Brood Kicker", pool_of(0, 0, 0, 0, 1, 3), kicked));
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == 22);
        CHECK(f.count(0, "Brood Kicker") == 2);
        int original = 0, token = 0;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Brood Kicker") (each.source->token ? token : original) = each.id;
        CHECK(original && token && f.object(original)->kicked && !f.object(token)->kicked);
        CHECK(f.power(original) == 3 && f.toughness(original) == 3);
        CHECK(f.power(token) == 1 && f.toughness(token) == 1);
    }
    {   // Not kicked: neither trigger.
        fixture f(deck, all);
        f.b.players[0].life = 20;
        CHECK(f.cast_with("Brood Kicker", pool_of(0, 0, 0, 0, 1, 1), {}));
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == 20 && f.count(0, "Brood Kicker") == 1);
        CHECK(!f.object(f.first(0, "Brood Kicker"))->kicked);
    }
    {   // Put onto the battlefield without being cast: not kicked.
        fixture f(deck, all);
        const int card = add_to_graveyard(f.b, 0, f.get("Brood Kicker"));
        CHECK(engine_detail::request_card_move(f.b, card, {zone::battlefield}));
        resolve_pending(f.b);
        CHECK(f.count(0, "Brood Kicker") == 1);
    }
}

void test_backup(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: backup's \"if that's another creature\"\n";
    {   // Another creature: the counter and flying until end of turn.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        CHECK(f.start(0, "Backup Squire", pool_of(1, 0, 0, 0, 0, 1)) > 0);
        CHECK(f.until_trigger());
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        resolve_pending(f.b);
        CHECK(f.counters(bear, "+1/+1") == 1 && f.power(bear) == 3 && f.has(bear, keyword::flying));
        advance_to(f.b, turn_step::cleanup);
        CHECK(!f.has(bear, keyword::flying) && f.counters(bear, "+1/+1") == 1);
    }
    {   // Itself: only the counter.
        fixture f(deck, all);
        CHECK(f.start(0, "Backup Squire", pool_of(1, 0, 0, 0, 0, 1)) > 0);
        CHECK(f.until_trigger());
        const int squire = f.first(0, "Backup Squire");
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(squire)}}}));
        resolve_pending(f.b);
        CHECK(f.counters(squire, "+1/+1") == 1 && !f.has(squire, keyword::flying));
    }
}

void test_devoid(const std::vector<card>& all) {
    std::cout << "Lane T: devoid\n";
    const card sprite = find_card(all, "Void Sprite");
    CHECK(sprite.has_keyword(keyword::devoid) && printed_colors(sprite) == 0 && sprite.cost.u_cost == 1);
}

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

void test_energy(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: energy counters\n";
    {   // Getting energy; "you may pay {E}{E}" asked only with enough.
        fixture f(deck, all);
        CHECK(f.cast("Charge Cell", pool_of(0, 0, 0, 0, 0, 1)));
        CHECK(f.b.players[0].energy == 2 && f.b.players[1].energy == 0);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.start(0, "Energy Tap", pool_of(0, 1, 0, 0, 0, 0)) > 0);
        CHECK(pass_pair(f.b));
        const auto choice = optional_choice_for(f.b, 0);
        CHECK(choice && choice->action == "pay {E}{E}");
        CHECK(answer_optionals(f.b, {true}) == 1);
        resolve_pending(f.b);
        CHECK(f.b.players[0].energy == 0 && f.b.players[0].hand.size() == hand + 1);
        // No energy: not asked, no card.
        CHECK(f.start(0, "Energy Tap", pool_of(0, 1, 0, 0, 0, 0)) > 0);
        CHECK(pass_pair(f.b));
        CHECK(!optional_choice_for(f.b, 0) && f.b.players[0].hand.size() == hand + 1);
    }
    {   // Declined: no card, the energy stays.
        fixture f(deck, all);
        f.b.players[0].energy = 3;
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.start(0, "Energy Tap", pool_of(0, 1, 0, 0, 0, 0)) > 0);
        CHECK(pass_pair(f.b));
        CHECK(answer_optionals(f.b, {false}) == 1);
        resolve_pending(f.b);
        CHECK(f.b.players[0].energy == 3 && f.b.players[0].hand.size() == hand);
    }
    {   // Any amount: one question for each {E}; that much damage.
        fixture f(deck, all);
        f.b.players[0].energy = 2;
        f.b.players[1].life = 20;
        target opponent;
        opponent.player_index = 1;
        CHECK(f.start(0, "Arc Release", pool_of(0, 0, 0, 1, 0, 0), {opponent}) > 0);
        CHECK(pass_pair(f.b));
        CHECK(answer_optionals(f.b, {true, true}) == 2);
        const auto third = optional_choice_for(f.b, 0);
        CHECK(third && third->action == "pay {E} (2 paid so far)");
        CHECK(answer_optionals(f.b, {false}) == 1);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 18 && f.b.players[0].energy == 1);
    }
    {   // All of it: no question once none is left; paying none deals no damage.
        fixture f(deck, all);
        f.b.players[1].life = 20;
        target opponent;
        opponent.player_index = 1;
        CHECK(f.start(0, "Arc Release", pool_of(0, 0, 0, 1, 0, 0), {opponent}) > 0);
        CHECK(pass_pair(f.b));
        CHECK(answer_optionals(f.b, {true, true}) == 1);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 19 && f.b.players[0].energy == 0);
        CHECK(f.start(0, "Arc Release", pool_of(0, 0, 0, 1, 0, 0), {opponent}) > 0);
        CHECK(pass_pair(f.b));
        CHECK(answer_optionals(f.b, {false}) == 1);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 19 && f.b.players[0].energy == 1);
    }
}

void test_boast_monstrosity(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: boast and monstrosity\n";
    {
        fixture f(deck, all);
        const int brute = f.field(0, "Boasting Brute");
        const int bear = f.field(0, "Grizzly Bear");    // mana value 2
        const int other = f.field(0, "Grizzly Bear");
        f.b.players[1].life = 20;
        target opponent;
        opponent.player_index = 1;
        activation_payment payment;
        payment.choice.sacrifice_ids = {bear};
        engine_detail::grant_priority(f.b, 0);
        CHECK(!apply_game_action(f.b, {0, activate_action{brute, 1, {opponent}, payment}}));   // hasn't attacked
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {f.index_of(0, brute)}, {}));
        resolve_pending(f.b);
        engine_detail::grant_priority(f.b, 0);
        activation_payment itself;
        itself.choice.sacrifice_ids = {brute};
        CHECK(!apply_game_action(f.b, {0, activate_action{brute, 1, {opponent}, itself}}));   // another creature
        CHECK(apply_game_action(f.b, {0, activate_action{brute, 1, {opponent}, payment}}));
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 17 && !find_permanent(f.b, bear));
        payment.choice.sacrifice_ids = {other};
        engine_detail::grant_priority(f.b, 0);
        CHECK(!apply_game_action(f.b, {0, activate_action{brute, 1, {opponent}, payment}}));   // once each turn
        // The next turn it hasn't attacked.
        f.next_upkeep_of(0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(!apply_game_action(f.b, {0, activate_action{brute, 1, {opponent}, payment}}));
    }
    {
        fixture f(deck, all);
        const int wurm = f.field(0, "Swollen Wurm");
        f.b.players[0].life = 20;
        engine_detail::grant_priority(f.b, 0);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(apply_game_action(f.b, {0, activate_action{wurm, 1, {}, {}}}));
        resolve_pending(f.b);
        const permanent* object = find_permanent(f.b, wurm);
        CHECK(object && object->monstrous && object->counter_count("+1/+1") == 2 && f.b.players[0].life == 23);
        // Already monstrous: nothing more.
        engine_detail::grant_priority(f.b, 0);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(apply_game_action(f.b, {0, activate_action{wurm, 1, {}, {}}}));
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, wurm)->counter_count("+1/+1") == 2 && f.b.players[0].life == 23);
    }
}

void test_discard_batch_and_end_step(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: \"discard one or more cards\" and \"until your next end step\"\n";
    {
        fixture f(deck, all);
        f.field(0, "Discard Muse");
        f.b.players[0].life = 20;
        CHECK(f.start(0, "Faithless Looting", pool_of(0, 0, 0, 1, 0, 0)) > 0);
        CHECK(pass_pair(f.b));
        if (const auto choice = hand_choice_for(f.b, 0)) CHECK(choose_hand_cards(f.b, 0, choice->request_id,
                                                                                default_hand_choice(*choice)));
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == 21);   // two cards, one trigger
    }
    const auto exiled_playable = [](const fixture& f) {
        for (const auto& each : f.b.exile)
            if (each.identity.owner == 0 && !temporary_cast_options(f.b, 0, each.id).empty()) return true;
        return false;
    };
    {   // Cast in your main phase: until this turn's end step, so not next turn.
        fixture f(deck, all);
        CHECK(f.cast("Delayed Spark", pool_of(0, 0, 0, 1, 0, 0)));
        CHECK(exiled_playable(f));
        advance_to(f.b, turn_step::end);
        CHECK(exiled_playable(f));
        f.next_upkeep_of(1);
        CHECK(!exiled_playable(f));
    }
    {   // Cast in the opponent's turn: until your next turn's end step.
        fixture f(deck, all);
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        // A sorcery can't be cast now: grant the permission as a resolving instant would.
        const int top = put_on_library_top(f.b, 0, f.get("Forest"));
        CHECK(engine_detail::request_card_move(f.b, top, {zone::exile}));
        play_permission_terms terms;
        terms.lands = true;
        terms.until_end_step_of = 0;
        const int moved = f.b.exile.back().id;
        CHECK(grant_temporary_cast_permission(f.b, 0, moved, std::nullopt, false, false, terms));
        f.next_upkeep_of(0);
        CHECK(exiled_playable(f));
        f.next_upkeep_of(1);
        CHECK(!exiled_playable(f));
    }
}

void test_ability_cost_reduction(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: activated abilities cost less\n";
    fixture f(deck, all);
    f.field(0, "Tinker's Patron");
    const int wurm = f.field(0, "Swollen Wurm");    // {1}: Monstrosity 2
    const int deathclaw = f.field(0, "Alpha Deathclaw");   // {5}{B}{G}: Monstrosity 4
    const int theirs = f.field(1, "Swollen Wurm");
    const auto cost_of = [&](int id, int index) {
        const permanent* object = find_permanent(f.b, id);
        const auto& abilities = object->source->activated_abilities;
        const auto ability = std::find_if(abilities.begin(), abilities.end(), [&](const auto& a) { return a.index == index; });
        return activation_mana_cost(f.b, object->controller, *ability, object);
    };
    CHECK(cost_of(wurm, 1).mana_value() == 1);        // not below one mana
    CHECK(cost_of(deathclaw, 3).generic_cost == 3 && cost_of(deathclaw, 3).mana_value() == 5);
    CHECK(cost_of(theirs, 1).mana_value() == 1);
    engine_detail::grant_priority(f.b, 0);
    f.b.players[0].mana = pool_of(0, 0, 1, 0, 1, 3);
    CHECK(apply_game_action(f.b, {0, activate_action{deathclaw, 3, {}, {}}}));
    CHECK(f.b.players[0].mana.total() == 0);
    // The opponent's permanents aren't helped.
    fixture g(deck, all);
    g.field(1, "Tinker's Patron");
    const int mine = g.field(0, "Alpha Deathclaw");
    const permanent* object = find_permanent(g.b, mine);
    const auto& abilities = object->source->activated_abilities;
    CHECK(activation_mana_cost(g.b, 0, abilities.back(), object).mana_value() == 7);
}

void test_dealt_damage(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: \"whenever this is dealt damage\" and \"can't gain life\"\n";
    fixture f(deck, all);
    const int sponge = f.field(0, "Pain Sponge");
    f.field(0, "Spiteful Imp");
    f.b.players[1].life = 20;
    target t;
    t.permanent_id = sponge;
    CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {t}) > 0);
    CHECK(pass_pair(f.b));
    // Both trigger: the sponge's damage and the imp's "can't gain life".
    target opponent;
    opponent.player_index = 1;
    for (int i = 0; i < 2 && trigger_choice_player(f.b) == 0; ++i)
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {opponent}}}));
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 17 && find_permanent(f.b, sponge)->damage_marked == 3);
    CHECK(f.b.players[1].cant_gain_life);
    engine_detail::player_gains_life(f.b, 1, 5);
    CHECK(f.b.players[1].life == 17);
    engine_detail::player_gains_life(f.b, 0, 5);
    CHECK(!f.b.players[0].cant_gain_life);
    // Combat damage from two blockers at once: one trigger, all of it.
    fixture g(deck, all);
    const int attacker = g.field(1, "Pain Sponge");
    const int first_bear = g.field(0, "Grizzly Bear");
    const int second_bear = g.field(0, "Grizzly Bear");
    g.b.players[0].life = 20;
    g.next_upkeep_of(1);
    advance_to(g.b, turn_step::declare_attackers);
    CHECK(declare_attackers(g.b, {g.index_of(1, attacker)}, {}));
    resolve_pending(g.b);
    advance_to(g.b, turn_step::declare_blockers);
    CHECK(declare_blockers(g.b, {{g.index_of(0, first_bear), attacker}, {g.index_of(0, second_bear), attacker}}));
    resolve_pending(g.b);
    for (int i = 0; i < 10 && g.b.step != turn_step::combat_damage; ++i)
        if (!pass_pair(g.b)) break;
    assign_default_damage(g.b);
    int triggers = 0;
    for (int i = 0; i < 10; ++i) {
        if (trigger_choice_player(g.b) == 1) {
            ++triggers;
            target me;
            me.player_index = 0;
            CHECK(apply_game_action(g.b, {1, trigger_action{0, {me}}}));
        } else if (trigger_choice_player(g.b) >= 0) {
            CHECK(choose_trigger(g.b, trigger_choice_player(g.b), 0));
        } else if (g.b.priority.stack.empty() || !pass_pair(g.b)) {
            break;
        }
    }
    CHECK(triggers == 1 && g.b.players[0].life == 16);
}

void test_saddle(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: saddle\n";
    fixture f(deck, all);
    const int mule = f.field(0, "Trail Mule");
    const int bear = f.field(0, "Grizzly Bear");
    const int pilot = f.field(0, "Pilot");   // 1/1 that crews as though 3: saddle doesn't count that
    f.b.players[0].life = 20;
    const auto saddle = [&](std::vector<int> tapped) {
        activation_payment payment;
        payment.choice.tap_ids = std::move(tapped);
        engine_detail::grant_priority(f.b, 0);
        return apply_game_action(f.b, {0, activate_action{mule, 2, {}, payment}});
    };
    CHECK(!saddle({mule}));    // not itself
    CHECK(!saddle({pilot}));   // power 1 is short of 2
    advance_to(f.b, turn_step::begin_combat);
    CHECK(!saddle({bear}));    // only as a sorcery
    fixture g(deck, all);
    const int other_mule = g.field(0, "Trail Mule");
    const int other_bear = g.field(0, "Grizzly Bear");
    g.b.players[0].life = 20;
    activation_payment payment;
    payment.choice.tap_ids = {other_bear};
    engine_detail::grant_priority(g.b, 0);
    CHECK(apply_game_action(g.b, {0, activate_action{other_mule, 2, {}, payment}}));
    resolve_pending(g.b);
    CHECK(find_permanent(g.b, other_bear)->tapped && !find_permanent(g.b, other_mule)->tapped);
    advance_to(g.b, turn_step::declare_attackers);
    CHECK(declare_attackers(g.b, {g.index_of(0, other_mule)}, {}));
    resolve_pending(g.b);
    CHECK(g.b.players[0].life == 22);
    // Next turn it is no longer saddled.
    g.next_upkeep_of(0);
    advance_to(g.b, turn_step::declare_attackers);
    CHECK(declare_attackers(g.b, {g.index_of(0, other_mule)}, {}));
    resolve_pending(g.b);
    CHECK(g.b.players[0].life == 22);
    (void)bear;
}

void test_embalm_and_control_matching(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: control_matching and embalm copies\n";
    fixture f(deck, all);
    const int herald = f.field(0, "Embalmed Herald");
    engine_detail::grant_priority(f.b, 0);
    find_permanent(f.b, herald)->summoning_sick = false;
    CHECK(!apply_game_action(f.b, {0, mana_action{herald, 1}}));   // no artifact creature
    f.field(0, "Thopter");
    CHECK(apply_game_action(f.b, {0, mana_action{herald, 1}}));
    CHECK(f.b.players[0].mana.white == 2);
    // Embalm from the graveyard: a white Zombie copy with no mana cost; the card is exiled.
    fixture g(deck, all);
    const int card_id = add_to_graveyard(g.b, 0, g.get("Embalmed Herald"));
    engine_detail::grant_priority(g.b, 0);
    g.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
    CHECK(apply_game_action(g.b, {0, activate_action{card_id, 2, {}, {}}}));
    CHECK(g.b.players[0].graveyard.empty());
    resolve_pending(g.b);
    const int token = g.first(0, "Embalmed Herald");
    const permanent* copy = find_permanent(g.b, token);
    CHECK(copy && copy->source->token && copy->source->cost.mana_value() == 0 &&
          printed_colors(*copy->source) == color_bit(card_color::white) && copy->source->has_subtype("Zombie") &&
          copy->source->has_subtype("Human") && current_power(g.b, *copy) == 2);
    // Only as a sorcery.
    fixture h(deck, all);
    const int other = add_to_graveyard(h.b, 0, h.get("Embalmed Herald"));
    advance_to(h.b, turn_step::begin_combat);
    engine_detail::grant_priority(h.b, 0);
    h.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
    CHECK(!apply_game_action(h.b, {0, activate_action{other, 2, {}, {}}}));
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_triggers SET event = 'step_begins', subject = 'any', step = 'upkeep' WHERE card_id = 580 AND "
         "ability_index = 2",
         "if_kicked on an upkeep trigger"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 580 AND ability_index = 2",
         "if_kicked about another permanent"},
        {"UPDATE card_effects SET copy_toughness = NULL WHERE card_id = 580 AND ability_index = 2",
         "copy_power without copy_toughness"},
        {"UPDATE card_effects SET copy_power = 1, copy_toughness = 1 WHERE card_id = 581 AND position = 1",
         "copy_power on put_counters"},
        {"UPDATE card_effects SET copy_power = -1 WHERE card_id = 580 AND ability_index = 2", "a negative copy_power"},
        {"UPDATE card_effects SET target = 'self' WHERE card_id = 581 AND position = 2",
         "another_target without a chosen target"},
        {"INSERT INTO card_keywords VALUES (581, 'devoidd')", "an unknown keyword"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 583", "get_energy of nothing"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 583", "get_energy for an opponent"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 585 AND position = 1", "an optional pay_energy"},
        {"UPDATE card_effects SET amount = -1 WHERE card_id = 585 AND position = 1", "pay_energy of a negative amount"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 584 AND position = 2",
         "energy_paid after a fixed pay_energy"},
        {"UPDATE card_effects SET action = 'draw', target = 'you' WHERE card_id = 584 AND position = 3",
         "energy_paid on a draw"},
        {"DELETE FROM card_effects WHERE card_id = 585 AND position = 1", "if_you_did with no payment"},
        {"UPDATE card_activated_abilities SET sacrifice = 'none', sacrifice_filter = NULL WHERE card_id = 586",
         "plus_sacrificed with no sacrifice"},
        {"UPDATE card_effects SET action = 'gain_life', target = 'you' WHERE card_id = 586",
         "plus_sacrificed on gain_life"},
        {"UPDATE card_activated_abilities SET condition_argument = 'Goblin' WHERE card_id = 586",
         "attacked_this_turn with an argument"},
        {"UPDATE card_activated_abilities SET once_each_turn = 1, from_hand = 1, sacrifice = 'none', "
         "sacrifice_filter = NULL, condition = NULL WHERE card_id = 586",
         "once_each_turn from hand"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 587 AND event = 'activated'",
         "monstrosity of a target"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 587 AND event = 'activated'", "monstrosity 0"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 587", "becomes_monstrous of another"},
        {"UPDATE card_triggers SET event = 'draws' WHERE card_id = 588", "once_per_batch on draws"},
        {"UPDATE card_effects SET then_play = NULL WHERE card_id = 589", "your_next_end_step without then_play"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 590", "ability_cost_reduction of nothing"},
        {"UPDATE card_static_abilities SET object_filter = NULL WHERE card_id = 590",
         "ability_cost_reduction without object_filter"},
        {"UPDATE card_static_abilities SET object_filter = 'creature you_control' WHERE card_id = 590",
         "ability_cost_reduction with a controller term"},
        {"UPDATE card_static_abilities SET affects = 'self' WHERE card_id = 590", "ability_cost_reduction on itself"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 592", "no_life_gain for you"},
        {"UPDATE card_activated_abilities SET crew = 0 WHERE card_id = 593", "saddle without its power"},
        {"UPDATE card_mana_abilities SET condition_argument = NULL WHERE card_id = 594", "control_matching unnamed"},
        {"UPDATE card_mana_abilities SET condition_argument = 'creature you_control' WHERE card_id = 594",
         "control_matching with a controller term"},
        {"UPDATE card_effects SET copy_no_mana_cost = NULL WHERE card_id = 594", "copy_colors with a mana cost"},
        {"UPDATE card_effects SET action = 'put_counters', counter_kind = '+1/+1', amount = 1 WHERE card_id = 594",
         "copy columns on put_counters"},
        {"DELETE FROM card_subtypes WHERE card_id = 593", "saddle on a creature that is not a Mount"},
        {"UPDATE card_activated_abilities SET sorcery_speed = 1 WHERE card_id = 593", "saddle with sorcery_speed"},
        {"UPDATE card_activated_abilities SET saddle = 0 WHERE card_id = 593", "become_saddled on a crew ability"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 593 AND event = 'activated'",
         "become_saddled on a target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 592", "no_life_gain with an amount"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 591", "event_amount damage with an amount"},
        {"UPDATE card_effects SET action = 'draw', target = 'you' WHERE card_id = 591",
         "event_amount draw after dealt_damage"},
    };
    expect_rejected_rows(rows, "lane T rows");
}
}

void run_creature_trigger_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_kicked_triggers(deck, all);
    test_backup(deck, all);
    test_devoid(all);
    test_energy(deck, all);
    test_boast_monstrosity(deck, all);
    test_discard_batch_and_end_step(deck, all);
    test_ability_cost_reduction(deck, all);
    test_dealt_damage(deck, all);
    test_saddle(deck, all);
    test_embalm_and_control_matching(deck, all);
    test_rejected_rows();
}
