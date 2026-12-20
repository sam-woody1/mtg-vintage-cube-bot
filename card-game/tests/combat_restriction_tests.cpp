// Engine tests for combat restrictions and attack triggers: player_attacks ("whenever you
// attack"), attackers_unblocked, min_blockers, cant_be_blocked_by, combat_damage_unpreventable,
// power_equals_count, shadow, amount_from 'event_amount', sacrificing "another", "if you do" after
// an optional discard or sacrifice, and the "this turn" actions cant_block and cant_be_blocked.
// Fixture cards 300-314.
#include "continuous_effects.h"
#include "game_actions.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "test_support.h"
#include "zones.h"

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
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    void to_attack(int who) {
        if (b.active_player != who || b.step > turn_step::declare_attackers) next_upkeep_of(who);
        advance_to(b, turn_step::declare_attackers);
    }
    bool attack(int who, const std::vector<int>& ids, const std::vector<int>& planeswalkers = {}) {
        std::vector<int> indexes;
        for (int id : ids) indexes.push_back(index_of(who, id));
        return declare_attackers(b, indexes, planeswalkers);
    }
    // To declare blockers, with any attack triggers resolved first.
    void to_blocks() {
        resolve_pending(b);
        pass_pair(b);
    }
    bool blocks(const std::vector<std::pair<int, int>>& pairs) {
        std::vector<block> chosen;
        for (const auto& [blocker, attacker] : pairs) chosen.push_back({index_of(1 - b.active_player, blocker), attacker});
        return declare_blockers(b, chosen);
    }
    // Whether `blocker` alone may block `attacker` right now (the check leaves the game unchanged).
    bool can_block_it(int blocker, int attacker) const {
        Battle copy = b;
        std::vector<block> chosen{{index_of(1 - b.active_player, blocker), attacker}};
        return declare_blockers(copy, chosen);
    }
    bool answer(int who, bool yes) {
        const auto view = optional_choice_for(b, who);
        return view && choose_optional(b, who, view->request_id, yes);
    }
    std::size_t waiting() const { return b.priority.pending.size() + b.priority.stack.size(); }
    target spot(int id) const {
        for (int who = 0; who < 2; ++who)
            if (const int index = index_of(who, id); index >= 0) return target{who, index};
        return {};
    }
    void pump(int id, int power, int toughness) {
        continuous_effect effect;
        effect.target_id = id;
        effect.change.operation = continuous_operation::adjust_stats;
        effect.change.stats = {power, toughness};
        CHECK(add_continuous_effect(b, effect));
    }
};

void test_player_attacks(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "player_attacks";
    {   // Once per combat, however many attack, and whether or not the source attacks.
        fixture f(deck, all);
        f.field(0, "Warband Herald");
        const int bear = f.field(0, "Grizzly Bear");
        const int bear2 = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        f.b.players[0].hand.clear();
        put_in_hand(f.b, 0, f.get("Forest"));
        CHECK(f.attack(0, {bear, bear2}));
        report(f.waiting() == 1, name, "one trigger for the attack");
        resolve_pending(f.b);
        report(f.answer(0, true), name, "you may discard");
        resolve_pending(f.b);
        report(f.b.players[0].hand.empty() && f.b.players[0].life == 22, name, "discarded, so 2 life");
    }
    {   // Declining, or nothing to discard: no life.
        fixture f(deck, all);
        f.field(0, "Warband Herald");
        const int bear = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        f.b.players[0].hand.clear();
        CHECK(f.attack(0, {bear}));
        resolve_pending(f.b);
        report(f.answer(0, true), name, "yes, with an empty hand");
        resolve_pending(f.b);
        report(f.b.players[0].life == 20, name, "\"if you do\": nothing discarded, no life");
    }
    {
        fixture f(deck, all);
        f.field(0, "Warband Herald");
        const int bear = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        put_in_hand(f.b, 0, f.get("Forest"));
        const auto cards = f.b.players[0].hand.size();
        CHECK(f.attack(0, {bear}));
        resolve_pending(f.b);
        report(f.answer(0, false), name, "declined");
        resolve_pending(f.b);
        report(f.b.players[0].life == 20 && f.b.players[0].hand.size() == cards, name, "declining does nothing");
    }
    {   // No attackers: no trigger. The opponent attacking: "whenever an opponent attacks".
        fixture f(deck, all);
        f.field(0, "Warband Herald");
        f.field(0, "Watchtower Sentry");
        const int theirs = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {}));
        report(f.waiting() == 0, name, "declaring no attackers isn't attacking");
        f.to_attack(1);
        const auto cards = f.b.players[0].hand.size();
        CHECK(f.attack(1, {theirs}));
        report(f.waiting() == 1, name, "only the opponent-attacks trigger");
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == cards + 1 && !optional_choice_for(f.b, 0), name,
               "player 'opponent': draw a card when they attack");
    }
    {   // "You may sacrifice another creature": never the source; nothing else, no card.
        fixture f(deck, all);
        const int recruiter = f.field(0, "Grim Recruiter");
        const int bear = f.field(0, "Grizzly Bear");
        f.field(0, "Ruin Ledger");
        f.to_attack(0);
        const auto cards = f.b.players[0].hand.size();
        CHECK(f.attack(0, {recruiter}));
        resolve_pending(f.b);
        CHECK(f.answer(0, true));
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && find_permanent(f.b, recruiter) &&
                   f.b.players[0].hand.size() == cards + 1,
               name, "the only other creature is sacrificed, and you draw");
    }
    {
        fixture f(deck, all);
        const int recruiter = f.field(0, "Grim Recruiter");
        f.to_attack(0);
        const auto cards = f.b.players[0].hand.size();
        CHECK(f.attack(0, {recruiter}));
        resolve_pending(f.b);
        CHECK(f.answer(0, true));
        resolve_pending(f.b);
        report(find_permanent(f.b, recruiter) && f.b.players[0].hand.size() == cards, name,
               "\"another\": it isn't sacrificed, and there is no card");
    }
}

void test_attackers_unblocked(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "attackers_unblocked";
    {   // Once for the unblocked attackers together.
        fixture f(deck, all);
        f.field(0, "Toll Bridge");
        const int wall = f.field(0, "Tusked Charger");
        const int a = f.field(1, "Grizzly Bear");
        const int b2 = f.field(1, "Grizzly Bear");
        const int c = f.field(1, "Grizzly Bear");
        f.to_attack(1);
        CHECK(f.attack(1, {a, b2, c}));
        f.to_blocks();
        CHECK(f.blocks({{wall, a}}));
        report(f.waiting() == 1, name, "one trigger for two unblocked attackers");
        resolve_pending(f.b);
        report(f.b.players[0].life == 22, name, "you gain 2 life");
    }
    {   // All blocked; attacking a planeswalker; your own attack: nothing.
        fixture f(deck, all);
        f.field(0, "Toll Bridge");
        const int wall = f.field(0, "Tusked Charger");
        const int walker = f.field(0, "The Wandering Emperor");
        find_permanent(f.b, walker)->counters["loyalty"] = 10;
        const int a = f.field(1, "Grizzly Bear");
        f.field(1, "Hearth Warden");   // stays home: not an unblocked attacker
        f.to_attack(1);
        CHECK(f.attack(1, {a}));
        f.to_blocks();
        CHECK(f.blocks({{wall, a}}));
        report(f.waiting() == 0, name, "every attacker blocked");
        const int c = f.field(1, "Grizzly Bear");
        const int d = f.field(1, "Grizzly Bear");
        f.to_attack(1);
        CHECK(f.attack(1, {c, d}, {walker, 0}));
        f.to_blocks();
        CHECK(f.blocks({{wall, d}}));
        report(f.waiting() == 0, name, "unblocked, but attacking a planeswalker");
        const int mine = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {mine}));
        f.to_blocks();
        CHECK(f.blocks({}));
        report(f.waiting() == 0, name, "player 'opponent': not your own attack");
    }
}

void test_blocking_restrictions(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Menace and min_blockers 3: the larger number counts.
        const std::string name = "min_blockers";
        fixture f(deck, all);
        const int titan = f.field(0, "Ridgeback Titan");
        const int bear = f.field(0, "Grizzly Bear");
        const int a = f.field(1, "Grizzly Bear");
        const int b2 = f.field(1, "Grizzly Bear");
        const int c = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {titan, bear}));
        f.to_blocks();
        report(f.can_block_it(a, bear), name, "only the creature with the ability");
        report(!f.blocks({{a, titan}, {b2, titan}}), name, "two aren't enough");
        report(f.blocks({{a, titan}, {b2, titan}, {c, titan}}), name, "three are");
    }
    {   // cant_be_blocked_by 'green'.
        const std::string name = "cant_be_blocked_by";
        fixture f(deck, all);
        const int stalker = f.field(0, "Greenshun Stalker");
        const int bear = f.field(0, "Grizzly Bear");
        const int green = f.field(1, "Grizzly Bear");
        const int white = f.field(1, "Hearth Warden");
        f.to_attack(0);
        CHECK(f.attack(0, {stalker, bear}));
        f.to_blocks();
        report(!f.can_block_it(green, stalker), name, "a green creature can't block it");
        report(f.can_block_it(white, stalker), name, "a white one can");
        report(f.can_block_it(green, bear), name, "only the creature with the ability");
    }
    {   // Shadow blocks and is blocked only by shadow.
        const std::string name = "shadow";
        fixture f(deck, all);
        const int walker = f.field(0, "Veilwalker");
        const int bear = f.field(0, "Grizzly Bear");
        const int lurker = f.field(1, "Veil Lurker");
        const int theirs = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {walker, bear}));
        f.to_blocks();
        report(!f.can_block_it(theirs, walker), name, "no shadow: can't block it");
        report(f.can_block_it(lurker, walker), name, "shadow blocks shadow");
        report(!f.can_block_it(lurker, bear), name, "shadow can't block a creature without it");
        report(f.can_block_it(theirs, bear), name, "creatures without shadow block as usual");
    }
}

void test_unpreventable(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "combat_damage_unpreventable";
    fixture f(deck, all);
    const int stalker = f.field(0, "Greenshun Stalker");
    const int mine = f.field(0, "Dawn Herald");
    const int theirs = f.field(1, "Dawn Herald");
    CHECK(f.cast("Cease the March", pool_of(0, 0, 0, 0, 1, 1)));
    f.to_attack(0);
    CHECK(f.attack(0, {stalker, mine}));
    f.to_blocks();
    CHECK(f.blocks({{theirs, mine}}));
    advance_to(f.b, turn_step::end_combat);
    report(f.b.players[1].life == 17, name, "the source's damage isn't prevented");
    report(!find_permanent(f.b, theirs), name, "nor that of another creature you control");
    report(find_permanent(f.b, mine) && find_permanent(f.b, mine)->damage_marked == 0, name,
           "the opponent's creatures' damage still is");
}

void test_power_equals_count(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "power_equals_count";
    fixture f(deck, all);
    const int marshal = f.field(0, "Scrap Marshal");
    report(f.power(marshal) == 0 && current_toughness(f.b, *find_permanent(f.b, marshal)) == 3, name,
           "no artifacts: 0/3");
    f.field(0, "Ruin Ledger");
    f.field(0, "Toll Bridge");
    f.field(1, "Ruin Ledger");
    report(f.power(marshal) == 2, name, "the artifacts you control");
    const int forest = f.field(0, "Forest");
    continuous_effect animate;
    animate.target_id = forest;
    animate.change.operation = continuous_operation::add_type;
    animate.change.type = card_type::artifact;
    CHECK(add_continuous_effect(f.b, animate));
    report(f.power(marshal) == 3, name, "counted after type-changing effects");
    f.pump(marshal, 2, 0);
    report(f.power(marshal) == 5, name, "other power changes apply after it");
}

void test_event_amount(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "event_amount";
    fixture f(deck, all);
    const int duelist = f.field(0, "Spiteful Duelist");
    const int target_one = f.field(1, "Tusked Charger");
    const int own = f.field(0, "Hearth Warden");
    f.to_attack(0);
    CHECK(f.attack(0, {duelist}));
    f.to_blocks();
    CHECK(f.blocks({}));
    for (int i = 0; i < 10 && f.b.step != turn_step::end_combat && f.waiting() == 0; ++i) advance_one(f.b);
    report(f.b.players[1].life == 17 && f.b.priority.pending.size() == 1, name, "3 combat damage triggers it");
    f.pump(duelist, 5, 0);
    report(!choose_trigger(f.b, 0, 0, {f.spot(own)}), name, "a creature that player controls");
    report(choose_trigger(f.b, 0, 0, {f.spot(target_one)}), name, "targets their creature");
    resolve_pending(f.b);
    report(find_permanent(f.b, target_one) && find_permanent(f.b, target_one)->damage_marked == 3, name,
           "that much damage: 3, not its power now");
}

void test_this_turn_restrictions(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "cant_block / cant_be_blocked";
    {   // Target creature can't block this turn; until cleanup.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int a = f.field(1, "Grizzly Bear");
        const int b2 = f.field(1, "Grizzly Bear");
        report(f.cast("Hobbling Snare", pool_of(0, 0, 0, 1, 0, 0), {at(a)}), name, "cast at one creature");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        f.to_blocks();
        report(!f.can_block_it(a, bear) && f.can_block_it(b2, bear), name, "that creature can't block");
        CHECK(f.blocks({}));
        const int mine = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {mine}));
        f.to_blocks();
        report(f.can_block_it(a, mine), name, "it ends at cleanup: the creature can block again");
    }
    {   // Creatures target player controls can't block, even ones that arrive later.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int a = f.field(1, "Grizzly Bear");
        report(f.cast("Rout Horn", pool_of(0, 0, 0, 1, 0, 1), {player(1)}), name, "cast at a player");
        const int later = f.field(1, "Hearth Warden");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        f.to_blocks();
        report(!f.can_block_it(a, bear) && !f.can_block_it(later, bear), name, "none of their creatures can block");
        CHECK(f.blocks({}));
    }
    {   // Only that player's creatures.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int a = f.field(1, "Grizzly Bear");
        report(f.cast("Rout Horn", pool_of(0, 0, 0, 1, 0, 1), {player(0)}), name, "cast at yourself");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        f.to_blocks();
        report(f.can_block_it(a, bear), name, "the other player's creatures still block");
    }
    {   // "Can't block" doesn't stop the creature being blocked.
        fixture f(deck, all);
        const int wall = f.field(0, "Hearth Warden");
        const int a = f.field(1, "Grizzly Bear");
        f.to_attack(1);
        CHECK(f.attack(1, {a}));
        resolve_pending(f.b);
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, "Hobbling Snare", pool_of(0, 0, 0, 1, 0, 0), {at(a)}) > 0, name, "cast at an attacker");
        resolve_pending(f.b);
        f.to_blocks();
        report(f.can_block_it(wall, a), name, "it can still be blocked");
    }
    {   // "Creatures can't block this turn": each player's.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int a = f.field(1, "Grizzly Bear");
        report(f.cast("Panic Bell", pool_of(0, 0, 0, 1, 0, 2)), name, "creatures can't block");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        f.to_blocks();
        report(!f.can_block_it(a, bear), name, "the opponent's can't");
        CHECK(f.blocks({}));
        report(f.b.combat_restrictions.size() == 2, name, "one restriction for each player");
        const bool both = std::any_of(f.b.combat_restrictions.begin(), f.b.combat_restrictions.end(),
                                      [](const combat_restriction& each) { return each.controller == 0; }) &&
                          std::any_of(f.b.combat_restrictions.begin(), f.b.combat_restrictions.end(),
                                      [](const combat_restriction& each) { return each.controller == 1; });
        report(both, name, "yours too");
    }
    {   // Target creature can't be blocked; "{U}: this creature can't be blocked this turn".
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int other = f.field(0, "Grizzly Bear");
        const int raider = f.field(0, "Phantom Raider");
        const int a = f.field(1, "Grizzly Bear");
        report(f.cast("Slipstream Step", pool_of(0, 1, 0, 0, 0, 0), {at(bear)}), name, "cast at your creature");
        f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
        engine_detail::grant_priority(f.b, 0);
        report(apply_game_action(f.b, {0, activate_action{raider, 1, {}, {}}}), name, "{U}: activate");
        resolve_pending(f.b);
        f.to_attack(0);
        CHECK(f.attack(0, {bear, other, raider}));
        f.to_blocks();
        report(!f.can_block_it(a, bear) && !f.can_block_it(a, raider), name, "they can't be blocked");
        report(f.can_block_it(a, other), name, "another creature can be");
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_triggers SET subject = 'self' WHERE card_id = 300", "player_attacks about an object"},
        {"UPDATE card_triggers SET filter = 'creature' WHERE card_id = 300", "player_attacks with a filter"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 302", "attackers_unblocked about an object"},
        {"UPDATE card_triggers SET filter = 'creature' WHERE card_id = 302", "attackers_unblocked with a filter"},
        {"UPDATE card_static_abilities SET amount = 1 WHERE card_id = 303", "min_blockers below 2"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 303",
         "min_blockers for other creatures"},
        {"UPDATE card_static_abilities SET object_filter = 'green' WHERE card_id = 303", "min_blockers object_filter"},
        {"UPDATE card_static_abilities SET object_filter = NULL WHERE card_id = 304 AND position = 1",
         "cant_be_blocked_by without object_filter"},
        {"UPDATE card_static_abilities SET amount = 2 WHERE card_id = 304 AND position = 1", "cant_be_blocked_by amount"},
        {"UPDATE card_static_abilities SET object_filter = 'green' WHERE card_id = 304 AND position = 2",
         "combat_damage_unpreventable object_filter"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 305",
         "power_equals_count for other creatures"},
        {"UPDATE card_static_abilities SET amount = 1 WHERE card_id = 305", "power_equals_count amount"},
        {"UPDATE card_static_abilities SET object_filter = NULL WHERE card_id = 305",
         "power_equals_count without object_filter"},
        {"UPDATE card_effects SET amount_from = 'event_amount' WHERE card_id = 301", "event_amount on a draw"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 308", "event_amount with an amount"},
        {"UPDATE card_triggers SET event = 'attacks', player = 'any' WHERE card_id = 308",
         "event_amount outside a combat damage trigger"},
        {"UPDATE card_effects SET amount_from = 'event_amount', amount = 0 WHERE card_id = 302",
         "event_amount on gain_life"},
        {"UPDATE card_effects SET action = 'untap_chosen' WHERE card_id = 309 AND position = 1",
         "'another' choice_filter on untap_chosen"},
        {"UPDATE card_effects SET target = 'permanent' WHERE card_id = 310", "cant_block on a permanent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 311", "cant_be_blocked amount"},
        {"UPDATE card_effects SET target = 'each_player' WHERE card_id = 311", "cant_be_blocked for each player"},
        {"UPDATE card_effects SET target = 'each_creature' WHERE card_id = 314", "cant_block each_creature"},
        {"UPDATE card_keywords SET keyword = 'shadows' WHERE card_id = 306", "unknown keyword"},
    };
    expect_rejected_rows(cases, "combat restriction rows");
}
}

void run_combat_restriction_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Combat restrictions and attack triggers\n";
    test_player_attacks(deck, all);
    test_attackers_unblocked(deck, all);
    test_blocking_restrictions(deck, all);
    test_unpreventable(deck, all);
    test_power_equals_count(deck, all);
    test_event_amount(deck, all);
    test_this_turn_restrictions(deck, all);
    test_rejected_rows();
}
