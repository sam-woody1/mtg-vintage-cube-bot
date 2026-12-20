// Behaviour tests for the Stage 7 part 4 (lane J) cube cards: mana rocks and artifact abilities.
// Manifold Key, City of Traitors, Mana Crypt, Mana Vault, The One Ring, Coalition Relic, The
// Mightstone and Weakstone, Umezawa's Jitte, Vivi Ornitier, Loot, the Pathfinder, Chrome Mox, Mox
// Diamond and Candelabra of Tawnos.
#include "abilities.h"
#include "continuous_effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "mana_abilities.h"
#include "mana_payment.h"
#include "test_support.h"
#include "zone_replacements.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7m_cards_with_tests = {
    "Manifold Key", "City of Traitors", "Mana Crypt", "Mana Vault", "The One Ring", "Coalition Relic",
    "The Mightstone and Weakstone", "Umezawa's Jitte", "Vivi Ornitier", "Loot, the Pathfinder", "Chrome Mox",
    "Mox Diamond", "Candelabra of Tawnos"};

namespace {
struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int life(int player) const { return b.players[player].life; }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    bool tapped(int id) const { return find_permanent(b, id) && find_permanent(b, id)->tapped; }
    int hand(int player) const { return static_cast<int>(b.players[player].hand.size()); }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    static target permanent_target(int id) {
        target chosen;
        chosen.permanent_id = id;
        return chosen;
    }
    target at(int id) const {
        for (int player = 0; player < 2; ++player) {
            const int index = index_of(player, id);
            if (index >= 0) return target{player, index};
        }
        return {};
    }
    bool mana(int player, int id, int ability, int option = 0) {
        return apply_game_action(b, {player, mana_action{id, ability, option, std::nullopt, {}}});
    }
    bool activate(int player, int id, int ability, std::vector<target> targets = {}, int x = 0) {
        activation_payment payment;
        payment.choice.x = x;
        return apply_game_action(b, {player, activate_action{id, ability, std::move(targets), payment}});
    }
    bool pay(int player, bool yes) {
        const auto view = mana_payment_for(b, player);
        return view && apply_game_action(b, {player, payment_action{view->request_id, yes}});
    }
    bool pick_mana(int player, int selection) {
        const auto view = event_choice_for(b, player);
        return view && view->kind == event_choice_kind::mana &&
               apply_game_action(b, {player, game_event_action{view->id, selection, {}}});
    }
    bool pick_hand(int player, const std::vector<int>& ids) {
        const auto view = hand_choice_for(b, player);
        return view && apply_game_action(b, {player, hand_choice_action{view->request_id, ids}});
    }
    bool zone_pick(int player, int selection) {
        const auto view = zone_choice_for(b, player);
        return view && apply_game_action(b, {player, replacement_action{view->id, selection}});
    }
    int restricted(int player) const {
        int total = 0;
        for (const auto& extra : b.players[player].restricted_mana) total += extra.mana.total();
        return total;
    }
    int give(int player, const std::string& name) {
        return b.players[player].hand[put_in_hand(b, player, get(name))].id;
    }
    void to_attack(int player) {
        if (b.active_player != player || b.step > turn_step::declare_attackers) next_upkeep_of(player);
        advance_to(b, turn_step::declare_attackers);
    }
    bool attack(int player, const std::vector<int>& ids) {
        std::vector<int> indexes;
        for (int id : ids) indexes.push_back(index_of(player, id));
        return declare_attackers(b, indexes);
    }
    bool blocks(const std::vector<std::pair<int, int>>& pairs) {
        std::vector<block> chosen;
        for (const auto& [blocker, attacker] : pairs) chosen.push_back({index_of(1 - b.active_player, blocker), attacker});
        return declare_blockers(b, chosen);
    }
};

void test_manifold_key(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Manifold Key";
    fixture f(deck, all);
    const int key = f.field(0, name);
    const int ring = f.field(0, "Sol Ring");
    const int theirs = f.field(1, "Sol Ring");
    const int bear = f.field(0, "Grizzly Bear");
    for (int id : {ring, theirs, bear}) find_permanent(f.b, id)->tapped = true;
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(!f.activate(0, key, 1, {f.permanent_target(key)}), name, "it can't untap itself");
    report(!f.activate(0, key, 1, {f.permanent_target(bear)}), name, "nor a permanent that isn't an artifact");
    report(f.activate(0, key, 1, {f.permanent_target(ring)}) && f.tapped(key) && f.b.players[0].mana.total() == 0, name,
           "{1}, {T}");
    resolve_pending(f.b);
    report(!f.tapped(ring) && f.tapped(theirs), name, "the target artifact untaps");
    find_permanent(f.b, key)->tapped = false;
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(f.activate(0, key, 1, {f.permanent_target(theirs)}), name, "an opponent's artifact can be the target");
    resolve_pending(f.b);
    report(!f.tapped(theirs), name, "and untaps");
    // {3}, {T}: Target creature can't be blocked this turn.
    find_permanent(f.b, key)->tapped = false;
    find_permanent(f.b, bear)->tapped = false;
    const int blocker = f.field(1, "Grizzly Bear");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    report(!f.activate(0, key, 2, {f.permanent_target(bear)}), name, "the second ability costs {3}");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
    report(f.activate(0, key, 2, {f.permanent_target(bear)}) && f.tapped(key), name, "{3}, {T}");
    resolve_pending(f.b);
    f.to_attack(0);
    report(f.attack(0, {bear}), name, "the creature attacks");
    advance_to(f.b, turn_step::declare_blockers);
    report(!f.blocks({{blocker, bear}}), name, "it can't be blocked this turn");
    report(f.blocks({}), name, "no blocks");
    advance_to(f.b, turn_step::main2);
    report(f.life(1) == 18, name, "it connects");
    f.to_attack(0);
    f.attack(0, {bear});
    advance_to(f.b, turn_step::declare_blockers);
    report(f.blocks({{blocker, bear}}), name, "the next turn it can be blocked again");
}

void test_city_of_traitors(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "City of Traitors";
    fixture f(deck, all);
    report(f.start(0, name, {}) != 0, name, "played");
    resolve_pending(f.b);
    const int city = f.first(0, name);
    report(city > 0 && f.b.priority.stack.empty(), name, "its own play doesn't sacrifice it");
    report(f.mana(0, city, 0) && f.b.players[0].mana.colorless == 2 && f.b.players[0].mana.total() == 2, name,
           "{T}: Add {C}{C}");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(f.start(0, "Forest", {}) != 0, name, "another land is played");
    resolve_pending(f.b);
    report(!find_permanent(f.b, city) && f.in_zone(f.b.players[0].graveyard, name), name, "the City is sacrificed");
    report(f.count(0, "Forest") == 1, name, "the new land stays");
    // An opponent's land doesn't matter.
    fixture g(deck, all);
    const int theirs = g.field(1, name);
    g.start(0, "Forest", {});
    resolve_pending(g.b);
    report(find_permanent(g.b, theirs) != nullptr, name, "an opponent's land play leaves it alone");
}

void test_mana_crypt(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Mana Crypt";
    int wins = 0, losses = 0, other = 0;
    for (unsigned seed = 1; seed <= 16; ++seed) {
        fixture f(deck, all);
        const int crypt = f.field(0, name);
        if (seed == 1)
            report(f.mana(0, crypt, 0) && f.b.players[0].mana.colorless == 2 && f.b.players[0].mana.total() == 2, name,
                   "{T}: Add {C}{C}");
        f.b.rng.seed(seed);
        f.next_upkeep_of(1);
        if (f.life(0) != 20 || !f.b.priority.stack.empty()) ++other;   // not at the opponent's upkeep
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        const int change = f.life(0) - 20;
        if (change == 0) ++wins;
        else if (change == -3) ++losses;
        else ++other;
        if (f.life(1) != 20) ++other;
    }
    report(other == 0, name, "each upkeep flip does nothing or deals 3 damage to its controller");
    report(wins >= 3 && losses >= 3, name, "the flip goes both ways");
}

void test_mana_vault(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Mana Vault";
    {
        fixture f(deck, all);
        const int vault = f.field(0, name);
        report(f.mana(0, vault, 0) && f.b.players[0].mana.colorless == 3 && f.b.players[0].mana.total() == 3, name,
               "{T}: Add {C}{C}{C}");
        f.next_upkeep_of(0);
        report(f.tapped(vault), name, "it doesn't untap during the untap step");
        const auto view = mana_payment_for(f.b, 0);
        report(view && view->cost.mana_value() == 4 && view->cost.generic_cost == 4, name, "you may pay {4}");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 3, 0);
        report(!f.pay(0, true), name, "three mana isn't enough");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 4, 0);
        report(f.pay(0, true) && !f.tapped(vault) && f.b.players[0].mana.total() == 0, name, "paid: it untaps");
        advance_to(f.b, turn_step::draw);
        resolve_pending(f.b);
        report(f.life(0) == 20, name, "untapped at the draw step: no damage");
    }
    {
        fixture f(deck, all);
        const int vault = f.field(0, name);
        f.mana(0, vault, 0);
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::draw);
        resolve_pending(f.b);
        report(f.life(0) == 20 && f.life(1) == 20 && mana_payment_player(f.b) == -1, name,
               "nothing during the opponent's turn");
        f.next_upkeep_of(0);
        report(f.pay(0, false) && f.tapped(vault), name, "declined: it stays tapped");
        advance_to(f.b, turn_step::draw);
        resolve_pending(f.b);
        report(f.life(0) == 19 && f.life(1) == 20, name, "tapped at the draw step: 1 damage to its controller");
        f.next_upkeep_of(0);
        f.pay(0, false);
        advance_to(f.b, turn_step::draw);
        resolve_pending(f.b);
        report(f.life(0) == 18, name, "and again each turn it stays tapped");
    }
}

void test_the_one_ring(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "The One Ring";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 0, 0, 0, 0, 4)), name, "cast");
        const int ring = f.first(0, name);
        report(ring > 0 && f.b.players[0].protection_from_everything, name, "cast: protection from everything");
        report(current_has_keyword(f.b, *find_permanent(f.b, ring), keyword::indestructible), name, "indestructible");
        const int bear = f.field(1, "Grizzly Bear");
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{0, -1}}) == 0, name,
               "its controller can't be targeted");
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{1, -1}}) != 0, name,
               "the opponent can target themselves");
        resolve_pending(f.b);
        f.to_attack(1);
        f.attack(1, {bear});
        advance_to(f.b, turn_step::main2);
        report(f.life(0) == 20, name, "combat damage to them is prevented");
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        report(!f.b.players[0].protection_from_everything && f.life(0) == 20, name,
               "it ends at their next turn; no burden counters, no life lost");
        advance_to(f.b, turn_step::main1);
        int cards = f.hand(0);
        report(f.activate(0, ring, 3) && f.tapped(ring), name, "{T}");
        resolve_pending(f.b);
        report(f.counters(ring, "burden") == 1 && f.hand(0) == cards + 1, name, "a burden counter, then one card");
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        report(f.life(0) == 19, name, "upkeep: 1 life for the one counter");
        advance_to(f.b, turn_step::main1);
        cards = f.hand(0);
        report(!f.tapped(ring) && f.activate(0, ring, 3), name, "it untaps and is used again");
        resolve_pending(f.b);
        report(f.counters(ring, "burden") == 2 && f.hand(0) == cards + 2, name, "two counters, two cards");
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        report(f.life(0) == 17 && f.life(1) == 17, name, "upkeep: 2 life for two counters, its controller only");
    }
    {   // Not cast: no protection.
        fixture f(deck, all);
        const int card_id = f.give(0, name);
        engine_detail::move_card(f.b, card_id, {zone::battlefield, 0});
        resolve_pending(f.b);
        report(f.count(0, name) == 1 && !f.b.players[0].protection_from_everything && f.b.priority.stack.empty(), name,
               "put onto the battlefield without being cast: no protection");
    }
}

void test_coalition_relic(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Coalition Relic";
    fixture f(deck, all);
    const int relic = f.field(0, name);
    report(f.mana(0, relic, 1, 1) && f.b.players[0].mana.blue == 1 && f.b.players[0].mana.total() == 1, name,
           "{T}: Add one mana of any color");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(event_choice_player(f.b) == -1 && f.b.players[0].mana.total() == 0, name, "no counters: no mana");
    report(f.activate(0, relic, 2) && f.tapped(relic), name, "{T}: Put a charge counter on it");
    resolve_pending(f.b);
    report(f.counters(relic, "charge") == 1, name, "one charge counter");
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(f.counters(relic, "charge") == 1, name, "it stays through the opponent's main phase");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(event_choice_player(f.b) == 0 && f.counters(relic, "charge") == 0, name,
           "at its controller's first main phase the counter comes off");
    report(f.pick_mana(0, 4) && f.b.players[0].mana.green == 1 && f.b.players[0].mana.total() == 1, name,
           "one mana of the chosen color");
    report(f.mana(0, relic, 1, 0) && f.b.players[0].mana.total() == 2, name, "and it can still tap for mana");
    advance_to(f.b, turn_step::main2);
    resolve_pending(f.b);
    report(event_choice_player(f.b) == -1 && f.b.priority.stack.empty(), name, "nothing at the second main phase");
    // Two counters (charged on two turns' worth): two picks.
    find_permanent(f.b, relic)->counters["charge"] = 2;
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    resolve_pending(f.b);
    report(f.pick_mana(0, 0) && f.pick_mana(0, 2) && event_choice_player(f.b) == -1, name, "one pick for each counter");
    report(f.b.players[0].mana.white == 1 && f.b.players[0].mana.black == 1, name, "each of its own color");
}

void test_mightstone(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "The Mightstone and Weakstone";
    {
        fixture f(deck, all);
        const int cards = f.hand(0);
        report(f.start(0, name, pool_of(0, 0, 0, 0, 0, 5)) != 0, name, "cast");
        report(pass_pair(f.b) && choose_trigger(f.b, 0, 0, {target{}}), name, "the draw mode");
        resolve_pending(f.b);
        report(f.hand(0) == cards + 2, name, "draw two cards");
        const int stone = f.first(0, name);
        report(f.mana(0, stone, 2) && f.restricted(0) == 2 && f.b.players[0].mana.total() == 0, name, "{T}: Add {C}{C}");
        f.b.players[0].hand.clear();
        report(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 0)) == 0, name,
               "the mana can't be spent on a nonartifact spell");
        f.b.players[0].hand.clear();
        report(f.start(0, "Mana Vault", {}) != 0 && f.restricted(0) == 1, name, "an artifact spell is fine");
        resolve_pending(f.b);
        const int key = f.field(0, "Manifold Key");
        const int vault = f.first(0, "Mana Vault");
        find_permanent(f.b, vault)->tapped = true;
        f.b.players[0].mana = {};
        report(f.activate(0, key, 1, {f.permanent_target(vault)}) && f.restricted(0) == 0, name,
               "and so is an ability's cost");
        resolve_pending(f.b);
        report(!f.tapped(vault), name, "which resolves");
    }
    {
        fixture f(deck, all);
        const int charger = f.field(1, "Tusked Charger");
        const int cards = f.hand(0);
        f.start(0, name, pool_of(0, 0, 0, 0, 0, 5));
        pass_pair(f.b);
        report(choose_trigger(f.b, 0, 0, {f.at(charger)}), name, "the -5/-5 mode");
        resolve_pending(f.b);
        report(!find_permanent(f.b, charger) && f.hand(0) == cards, name, "a 5/4 dies and no cards are drawn");
    }
}

void test_jitte(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Umezawa's Jitte";
    fixture f(deck, all);
    const int jitte = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    const int enemy = f.field(1, "Grizzly Bear");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    report(f.activate(0, jitte, 5, {f.permanent_target(bear)}) && f.b.players[0].mana.total() == 0, name, "equip {2}");
    resolve_pending(f.b);
    report(find_permanent(f.b, jitte)->attached_to == bear, name, "attached");
    report(!f.activate(0, jitte, 4), name, "no counters yet");
    f.to_attack(0);
    f.attack(0, {bear});
    advance_to(f.b, turn_step::main2);
    report(f.life(1) == 18 && f.counters(jitte, "charge") == 2, name, "combat damage: two charge counters");
    report(f.activate(0, jitte, 4) && f.counters(jitte, "charge") == 1, name, "remove a counter");
    resolve_pending(f.b);
    report(f.life(0) == 22, name, "you gain 2 life");
    report(f.activate(0, jitte, 3, {f.permanent_target(enemy)}), name, "remove another");
    resolve_pending(f.b);
    report(f.power(enemy) == 1 && f.counters(jitte, "charge") == 0, name, "target creature gets -1/-1");
    report(!f.activate(0, jitte, 2), name, "no counters left");
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::upkeep);
    report(f.power(enemy) == 2, name, "until end of turn");
    // Blocked: damage to the blocker counts, and the pump mode.
    f.to_attack(0);
    f.attack(0, {bear});
    advance_to(f.b, turn_step::declare_blockers);
    const int wall = f.field(1, "Tusked Charger");
    find_permanent(f.b, jitte)->counters["charge"] = 1;
    report(f.blocks({{wall, bear}}), name, "blocked by a 5/4");
    report(f.activate(0, jitte, 2) && f.counters(jitte, "charge") == 0, name, "a counter for the pump");
    resolve_pending(f.b);
    report(f.power(bear) == 4, name, "equipped creature gets +2/+2");
    advance_to(f.b, turn_step::main2);
    report(f.counters(jitte, "charge") == 2, name, "damage to a creature counts too");
    report(!find_permanent(f.b, bear) && find_permanent(f.b, jitte) && find_permanent(f.b, jitte)->attached_to == 0, name,
           "the creature died and the Jitte stays, unattached");
}

void test_vivi(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Vivi Ornitier";
    fixture f(deck, all);
    const int vivi = f.field(0, name);
    report(f.power(vivi) == 0 && !f.mana(0, vivi, 1, 0), name, "power 0: no mana");
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)), name, "a creature spell");
    report(f.counters(vivi, "+1/+1") == 0 && f.life(1) == 20, name, "doesn't trigger it");
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{1, -1}}) != 0, name, "a noncreature spell");
    report(f.b.priority.stack.size() + f.b.priority.pending.size() == 2, name, "triggers on casting");
    resolve_pending(f.b);
    report(f.counters(vivi, "+1/+1") == 1 && f.life(1) == 20 - 3 - 1, name,
           "a +1/+1 counter and 1 damage to each opponent");
    report(f.life(0) == 20, name, "not to its controller");
    report(f.mana(0, vivi, 1, 1) && f.b.players[0].mana.red == 1 && f.b.players[0].mana.total() == 1 && !f.tapped(vivi),
           name, "{0}: X mana, X its power");
    report(!f.mana(0, vivi, 1, 0), name, "only once each turn");
    report(f.start(0, "Sol Ring", pool_of(0, 0, 0, 0, 0, 1)) != 0, name, "an artifact spell is noncreature");
    resolve_pending(f.b);
    report(f.counters(vivi, "+1/+1") == 2 && f.life(1) == 15, name, "another counter and another damage");
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::main1);
    report(!f.mana(0, vivi, 1, 0), name, "not during the opponent's turn");
    report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{0, -1}}) != 0, name, "an opponent's spell");
    resolve_pending(f.b);
    report(f.counters(vivi, "+1/+1") == 2 && f.life(1) == 15, name, "doesn't trigger it");
    f.next_upkeep_of(0);
    report(f.mana(0, vivi, 1, 0) && f.b.players[0].mana.blue == 2 && f.b.players[0].mana.total() == 2, name,
           "the next turn: {U}{U}");
}

void test_loot(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Loot, the Pathfinder";
    fixture f(deck, all);
    const int loot = f.field(0, name);
    const permanent& object = *find_permanent(f.b, loot);
    report(current_has_keyword(f.b, object, keyword::double_strike) && current_has_keyword(f.b, object, keyword::vigilance) &&
           current_has_keyword(f.b, object, keyword::haste), name, "double strike, vigilance, haste");
    report(!f.mana(0, loot, 1, 0), name, "the mana ability costs {G}");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 0);
    report(f.mana(0, loot, 1, 1) && f.tapped(loot) && f.b.players[0].mana.blue == 3 && f.b.players[0].mana.total() == 3,
           name, "{G}, {T}: three mana of one color");
    find_permanent(f.b, loot)->tapped = false;
    f.b.players[0].mana = pool_of(0, 1, 0, 1, 1, 0);
    report(!f.mana(0, loot, 1, 1), name, "exhausted: not again");
    const int cards = f.hand(0);
    report(f.activate(0, loot, 2) && f.tapped(loot) && f.b.players[0].mana.blue == 0, name, "{U}, {T}");
    resolve_pending(f.b);
    report(f.hand(0) == cards + 3, name, "draw three cards");
    find_permanent(f.b, loot)->tapped = false;
    f.b.players[0].mana = pool_of(0, 1, 0, 1, 1, 0);
    report(!f.activate(0, loot, 2), name, "exhausted: not again");
    report(f.activate(0, loot, 3, {target{1, -1}}) && f.b.players[0].mana.red == 0, name, "{R}, {T}");
    resolve_pending(f.b);
    report(f.life(1) == 17, name, "3 damage to any target");
    find_permanent(f.b, loot)->tapped = false;
    f.b.players[0].mana = pool_of(0, 1, 0, 1, 1, 0);
    report(!f.activate(0, loot, 3, {target{1, -1}}) && !f.activate(0, loot, 2) && !f.mana(0, loot, 1, 0), name,
           "each exhaust ability only once");
    f.next_upkeep_of(0);
    f.b.players[0].mana = pool_of(0, 1, 0, 1, 1, 0);
    report(!f.activate(0, loot, 3, {target{1, -1}}) && !f.mana(0, loot, 1, 0), name, "a new turn doesn't refresh them");
}

void test_chrome_mox(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Chrome Mox";
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        const int bolt = f.give(0, "Lightning Bolt");
        const int ring = f.give(0, "Sol Ring");
        const int forest = f.give(0, "Forest");
        report(f.start(0, name, {}) != 0, name, "cast for {0}");
        resolve_pending(f.b);
        report(hand_choice_player(f.b) == 0, name, "imprint asks its controller");
        report(!f.pick_hand(0, {ring}) && !f.pick_hand(0, {forest}), name, "not an artifact or a land card");
        report(f.pick_hand(0, {bolt}) && f.in_zone(f.b.exile, "Lightning Bolt"), name, "a red card is exiled");
        const int mox = f.first(0, name);
        report(!f.mana(0, mox, 1, 1), name, "only its color");
        report(f.mana(0, mox, 1, 0) && f.b.players[0].mana.red == 1 && f.b.players[0].mana.total() == 1, name,
               "{T}: Add {R}");
    }
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.give(0, "Lightning Bolt");
        f.start(0, name, {});
        resolve_pending(f.b);
        report(f.pick_hand(0, {}), name, "imprinting nothing");
        const int mox = f.first(0, name);
        report(mox > 0 && f.hand(0) == 1 && !f.mana(0, mox, 1, 0), name, "then it makes no mana");
    }
}

void test_mox_diamond(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Mox Diamond";
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.give(0, "Lightning Bolt");
        f.give(0, "Forest");
        report(f.start(0, name, {}) != 0, name, "cast for {0}");
        report(pass_pair(f.b) && zone_choice_player(f.b) == 0, name, "as it would enter, its controller chooses");
        report(f.zone_pick(0, 1), name, "a land card is discarded");
        const int mox = f.first(0, name);
        report(mox > 0 && f.in_zone(f.b.players[0].graveyard, "Forest") && f.hand(0) == 1, name, "and it enters");
        report(f.mana(0, mox, 1, 3) && f.b.players[0].mana.red == 1 && f.b.players[0].mana.total() == 1, name,
               "{T}: Add one mana of any color");
    }
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.give(0, "Forest");
        f.start(0, name, {});
        pass_pair(f.b);
        report(f.zone_pick(0, 0), name, "declined");
        report(f.count(0, name) == 0 && f.in_zone(f.b.players[0].graveyard, name) && f.hand(0) == 1, name,
               "it goes to its owner's graveyard");
    }
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.start(0, name, {});
        resolve_pending(f.b);
        report(f.count(0, name) == 0 && f.in_zone(f.b.players[0].graveyard, name), name,
               "with no land card it goes to the graveyard");
    }
}

void test_candelabra(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Candelabra of Tawnos";
    fixture f(deck, all);
    const int candelabra = f.field(0, name);
    const int a = f.field(0, "Forest");
    const int c = f.field(0, "Mountain");
    const int city = f.field(0, "City of Traitors");
    const int ring = f.field(0, "Sol Ring");
    for (int id : {a, c, city, ring}) find_permanent(f.b, id)->tapped = true;
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    report(!f.activate(0, candelabra, 1, {f.permanent_target(a), f.permanent_target(ring)}, 2), name,
           "only lands can be targets");
    report(!f.activate(0, candelabra, 1, {f.permanent_target(a)}, 2), name, "X = 2 needs two targets");
    report(f.activate(0, candelabra, 1, {f.permanent_target(city), f.permanent_target(a)}, 2) && f.tapped(candelabra) &&
           f.b.players[0].mana.total() == 0, name, "{X}, {T} with X = 2");
    resolve_pending(f.b);
    report(!f.tapped(city) && !f.tapped(a) && f.tapped(c) && f.tapped(ring), name, "the two target lands untap");
    report(f.mana(0, city, 0) && f.b.players[0].mana.colorless == 2, name, "and can be tapped for mana again");
}
}

void run_cube_stage7m_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 7 part 4 (lane J)\n";
    test_manifold_key(deck, all);
    test_city_of_traitors(deck, all);
    test_mana_crypt(deck, all);
    test_mana_vault(deck, all);
    test_the_one_ring(deck, all);
    test_coalition_relic(deck, all);
    test_mightstone(deck, all);
    test_jitte(deck, all);
    test_vivi(deck, all);
    test_loot(deck, all);
    test_chrome_mox(deck, all);
    test_mox_diamond(deck, all);
    test_candelabra(deck, all);
}
