// Stage 7 part 4 (lane J): mana rocks and artifact abilities, with the fixture cards 380-393.
// Coin flips, "you may pay", an intervening "if this is tapped", "when you play another land",
// protection from everything for a player, amounts counted from the source's counters, counters
// turned into mana, a choice between a targeted and an untargeted mode, mana that can't pay for
// nonartifact spells, "equipped creature deals combat damage" and "equipped creature gets",
// mana equal to the source's power, exhaust, imprint, "discard a land card instead" and {X} in
// activation costs.
#include "abilities.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "mana_abilities.h"
#include "mana_payment.h"
#include "test_support.h"
#include "zone_replacements.h"
#include "zones.h"

#include <algorithm>
#include <set>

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
    // A permanent as a positional target (choose_trigger takes positions).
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
    // Puts a card in `player`'s hand; returns its object ID.
    int give(int player, const std::string& name) {
        return b.players[player].hand[put_in_hand(b, player, get(name))].id;
    }
    // On to `player`'s declare attackers step.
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

void test_coin_flip(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "flip_coin";
    int wins = 0, losses = 0, other = 0;
    std::vector<int> changes;
    for (unsigned seed = 1; seed <= 16; ++seed) {
        fixture f(deck, all);
        f.field(0, "Gambler's Idol");
        f.b.rng.seed(seed);
        f.next_upkeep_of(1);
        report(f.life(0) == 20 && f.life(1) == 20 && f.b.priority.stack.empty(), name,
               "nothing at the opponent's upkeep");
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        const int change = f.life(0) - 20;
        changes.push_back(change);
        if (change == 1) ++wins;
        else if (change == -2) ++losses;
        else ++other;
        report(f.life(1) == 20, name, "the opponent is untouched");
    }
    report(other == 0, name, "each flip is won (gain 1) or lost (2 damage), never both or neither");
    report(wins >= 3 && losses >= 3, name, "both results come up");
    // The same seed flips the same way.
    std::vector<int> again;
    for (unsigned seed = 1; seed <= 16; ++seed) {
        fixture f(deck, all);
        f.field(0, "Gambler's Idol");
        f.b.rng.seed(seed);
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        again.push_back(f.life(0) - 20);
    }
    report(again == changes, name, "a seed fixes the flips");
    {
        fixture f(deck, all);
        const int idol = f.field(0, "Gambler's Idol");
        report(f.mana(0, idol, 0) && f.b.players[0].mana.colorless == 2 && f.tapped(idol), name, "{T}: Add {C}{C}");
    }
}

void test_pay_mana_and_tapped_if(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "pay_mana";
    {
        fixture f(deck, all);
        const int dynamo = f.field(0, "Sleeping Dynamo");
        report(f.mana(0, dynamo, 0) && f.tapped(dynamo), name, "tapped for mana");
        f.next_upkeep_of(1);
        report(mana_payment_player(f.b) == -1 && f.b.priority.stack.empty(), name, "nothing at the opponent's upkeep");
        advance_to(f.b, turn_step::draw);
        resolve_pending(f.b);
        report(f.life(0) == 20 && f.life(1) == 20, name, "nor at the opponent's draw step");
        f.next_upkeep_of(0);
        report(f.tapped(dynamo), name, "it doesn't untap during the untap step");
        report(mana_payment_player(f.b) == 0, name, "the controller is asked to pay");
        const auto view = mana_payment_for(f.b, 0);
        report(view && view->cost.generic_cost == 2 && view->cost.mana_value() == 2 && view->spell_name.empty() &&
               view->source_name == "Sleeping Dynamo", name, "the request names the cost and the source");
        report(!mana_payment_for(f.b, 1), name, "only the controller sees it");
        report(!f.pay(0, true) && mana_payment_player(f.b) == 0, name, "no mana, no payment");
        {
            const auto actions = legal_game_actions(f.b);
            bool decline = false, paying = false;
            for (const auto& action : actions)
                if (const auto* payment = std::get_if<payment_action>(&action.payload))
                    (payment->pay ? paying : decline) = true;
            report(decline && !paying, name, "only declining is listed without mana");
        }
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 1, 0);
        {
            bool paying = false;
            for (const auto& action : legal_game_actions(f.b))
                if (const auto* payment = std::get_if<payment_action>(&action.payload)) paying = paying || payment->pay;
            report(paying, name, "paying is listed with mana");
        }
        report(f.pay(0, true), name, "paid");
        report(!f.tapped(dynamo) && f.b.players[0].mana.total() == 0, name, "it untaps and the mana is spent");
        report(f.b.priority.stack.empty(), name, "the ability has resolved");
        advance_to(f.b, turn_step::draw);
        resolve_pending(f.b);
        report(f.life(0) == 20, name, "untapped at the draw step: no trigger");
    }
    {
        fixture f(deck, all);
        const int dynamo = f.field(0, "Sleeping Dynamo");
        f.mana(0, dynamo, 0);
        f.next_upkeep_of(0);
        f.b.players[0].mana = pool_of(0, 0, 0, 2, 0, 0);
        report(f.pay(0, false), name, "declined");
        report(f.tapped(dynamo) && f.b.players[0].mana.total() == 2, name, "it stays tapped and nothing is spent");
        advance_to(f.b, turn_step::draw);
        report(f.life(0) == 20, name, "the draw step trigger waits on the stack");
        resolve_pending(f.b);
        report(f.life(0) == 19 && f.life(1) == 20, name, "tapped at the draw step: 1 damage to its controller");
    }
    {   // The intervening "if" is checked again as it resolves (rule 603.4).
        fixture f(deck, all);
        const int dynamo = f.field(0, "Sleeping Dynamo");
        f.mana(0, dynamo, 0);
        f.next_upkeep_of(0);
        f.pay(0, false);
        advance_to(f.b, turn_step::draw);
        report(f.b.priority.stack.size() + f.b.priority.pending.size() == 1, name, "it triggered while tapped");
        find_permanent(f.b, dynamo)->tapped = false;
        resolve_pending(f.b);
        report(f.life(0) == 20, name, "untapped before it resolves: no damage");
    }
    {   // Untapped as the draw step begins: it doesn't trigger at all.
        fixture f(deck, all);
        f.field(0, "Sleeping Dynamo");
        f.next_upkeep_of(0);
        f.pay(0, false);
        advance_to(f.b, turn_step::draw);
        report(f.b.priority.stack.empty() && f.b.priority.pending.empty(), name, "untapped: no draw step trigger");
    }
}

void test_another_land(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "plays_land another";
    {
        fixture f(deck, all);
        const int outpost = f.field(0, "Crumbling Outpost");
        report(f.mana(0, outpost, 0) && f.b.players[0].mana.colorless == 2, name, "{T}: Add {C}{C}");
        report(f.start(0, "Forest", {}) != 0, name, "another land is played");
        resolve_pending(f.b);
        report(!find_permanent(f.b, outpost) && f.in_zone(f.b.players[0].graveyard, "Crumbling Outpost"), name,
               "it is sacrificed");
        report(f.count(0, "Forest") >= 1, name, "the other land stays");
    }
    {
        fixture f(deck, all);
        report(f.start(0, "Crumbling Outpost", {}) != 0, name, "it is played itself");
        resolve_pending(f.b);
        report(f.count(0, "Crumbling Outpost") == 1 && f.b.priority.stack.empty(), name, "its own play isn't another land");
    }
    {
        fixture f(deck, all);
        const int old = f.field(0, "Crumbling Outpost");
        report(f.start(0, "Crumbling Outpost", {}) != 0, name, "a second one is played");
        resolve_pending(f.b);
        report(!find_permanent(f.b, old) && f.count(0, "Crumbling Outpost") == 1, name, "only the old one goes");
    }
    {
        fixture f(deck, all);
        const int outpost = f.field(1, "Crumbling Outpost");
        report(f.start(0, "Forest", {}) != 0, name, "the opponent plays a land");
        resolve_pending(f.b);
        report(find_permanent(f.b, outpost) != nullptr, name, "an opponent's land play doesn't count");
    }
    {   // A land whose entering waits for a replacement choice is still another land.
        fixture f(deck, all);
        const int outpost = f.field(0, "Crumbling Outpost");
        const auto shock = std::find_if(all.begin(), all.end(), [](const card& each) {
            return each.has_type(card_type::land) && !each.is_face &&
                   std::any_of(each.zone_replacements.begin(), each.zone_replacements.end(), [](const auto& rule) {
                       return rule.kind == zone_replacement_kind::pay_life_or_enter_tapped;
                   });
        });
        report(shock != all.end(), name, "there is a pay-life land to test with");
        if (shock != all.end()) {
            report(f.start(0, shock->card_name, {}) != 0 && zone_choice_player(f.b) == 0, name,
                   "the land waits for its choice");
            report(f.zone_pick(0, 0), name, "it enters tapped");
            resolve_pending(f.b);
            report(!find_permanent(f.b, outpost), name, "and the Outpost is sacrificed");
        }
    }
}

void test_player_protection(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "player_protection";
    fixture f(deck, all);
    report(f.cast("Warding Band", pool_of(0, 0, 0, 0, 0, 2)), name, "cast");
    const int band = f.first(0, "Warding Band");
    report(band > 0 && f.b.players[0].protection_from_everything && !f.b.players[1].protection_from_everything, name,
           "its controller has protection from everything");
    // No spell or ability can target that player, their own included.
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{0, -1}}) == 0, name,
           "their own spell can't target them");
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{1, -1}}) != 0, name,
           "the other player can be targeted");
    resolve_pending(f.b);
    report(f.life(1) == 17, name, "and takes the damage");
    // Damage that doesn't target is prevented; a gain of life isn't.
    report(f.cast("Ember Tide", pool_of(0, 0, 0, 1, 0, 0)), name, "damage to each player");
    report(f.life(0) == 23 && f.life(1) == 19, name, "prevented for the protected player only");
    // The opponent's turn: it still holds.
    const int bear = f.field(1, "Grizzly Bear");
    const int mine = f.field(0, "Grizzly Bear");
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::main1);
    report(f.b.players[0].protection_from_everything, name, "it lasts through the opponent's turn");
    report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{0, -1}}) == 0, name,
           "an opponent's spell can't target them");
    report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {f.permanent_target(mine)}) != 0, name,
           "but it can target their permanents");
    resolve_pending(f.b);
    report(!find_permanent(f.b, mine), name, "and damage them");
    f.to_attack(1);
    report(f.attack(1, {bear}), name, "the opponent attacks");
    const int before = f.life(0);
    advance_to(f.b, turn_step::main2);
    report(f.life(0) == before, name, "combat damage to the player is prevented");
    report(f.start(1, "Taxing Whisper", pool_of(0, 0, 1, 0, 0, 0)) != 0, name, "an untargeted loss of life");
    resolve_pending(f.b);
    report(f.life(0) == before - 1, name, "isn't prevented");
    f.next_upkeep_of(0);
    report(!f.b.players[0].protection_from_everything, name, "it ends as their next turn begins");
    resolve_pending(f.b);
    // A spell that targeted them before they were protected does nothing.
    report(pass_priority(f.b, 0) && f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{0, -1}}) != 0, name,
           "they can be targeted again");
    const int now = f.life(0);
    f.b.players[0].protection_from_everything = true;
    resolve_pending(f.b);
    report(f.life(0) == now && f.b.priority.stack.empty(), name,
           "a spell whose only target gained protection doesn't resolve");
    f.b.players[0].protection_from_everything = false;
    report(pass_priority(f.b, 0) && f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{0, -1}}) != 0, name,
           "without it the spell is cast");
    resolve_pending(f.b);
    report(f.life(0) == now - 3, name, "and deals its damage");
}

void test_protection_scope(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "player_protection scope";
    fixture f(deck, all);
    f.b.players[0].protection_from_everything = true;
    // Only the player is protected: their permanents can be targeted and damaged.
    const int bear = f.field(0, "Grizzly Bear");
    report(pass_priority(f.b, 0) &&
           f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {f.permanent_target(bear)}) != 0, name,
           "their permanents can still be targeted");
    resolve_pending(f.b);
    report(!find_permanent(f.b, bear), name, "and damaged");
    // Damage that can't be prevented is dealt.
    damage_hit hit{{0, 0}, 2, 0, "test"};
    hit.preventable = false;
    engine_detail::deal_damage(f.b, {hit});
    report(f.life(0) == 18, name, "unpreventable damage is dealt");
    engine_detail::deal_damage(f.b, {damage_hit{{0, 0}, 2, 0, "test"}});
    report(f.life(0) == 18, name, "preventable damage isn't");
}

void test_source_counters(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "amount_from source_counters";
    {
        fixture f(deck, all);
        const int band = f.field(0, "Warding Band");
        int cards = f.hand(0);
        report(f.activate(0, band, 3) && f.tapped(band), name, "activated");
        resolve_pending(f.b);
        report(f.counters(band, "dread") == 1 && f.hand(0) == cards + 1, name, "one counter, one card");
        find_permanent(f.b, band)->tapped = false;
        cards = f.hand(0);
        report(f.activate(0, band, 3), name, "activated again");
        resolve_pending(f.b);
        report(f.counters(band, "dread") == 2 && f.hand(0) == cards + 2, name, "two counters, two cards");
        f.next_upkeep_of(1);
        report(f.life(0) == 20 && f.life(1) == 20, name, "nothing at the opponent's upkeep");
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        report(f.life(0) == 18 && f.life(1) == 20, name, "1 life lost for each counter at its controller's upkeep");
    }
    {   // No counters: no life is lost.
        fixture f(deck, all);
        f.field(0, "Warding Band");
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        report(f.life(0) == 20, name, "no counters, no loss");
    }
    {   // The source left in response: its counters as it last existed are counted (rule 608.2h).
        fixture f(deck, all);
        const int band = f.field(0, "Warding Band");
        find_permanent(f.b, band)->counters["dread"] = 3;
        const int cards = f.hand(0);
        report(f.activate(0, band, 3), name, "activated with three counters");
        engine_detail::move_card(f.b, band, {zone::graveyard});
        resolve_pending(f.b);
        report(f.hand(0) == cards + 3, name, "three cards for the counters it had as it left");
    }
    {   // The upkeep trigger too.
        fixture f(deck, all);
        const int band = f.field(0, "Warding Band");
        find_permanent(f.b, band)->counters["dread"] = 2;
        find_permanent(f.b, band)->counters["charge"] = 5;
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        report(f.b.active_player == 0 && f.b.priority.stack.size() + f.b.priority.pending.size() == 1, name,
               "the upkeep trigger is waiting");
        engine_detail::move_card(f.b, band, {zone::graveyard});
        resolve_pending(f.b);
        report(f.life(0) == 18, name, "only the named kind of counter is counted, as it last existed");
    }
}

void test_counters_for_mana(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "remove_counters_for_mana";
    {
        fixture f(deck, all);
        const int battery = f.field(0, "Prism Battery");
        report(f.activate(0, battery, 1) && f.tapped(battery), name, "{T}: put a charge counter");
        resolve_pending(f.b);
        report(f.counters(battery, "charge") == 1, name, "one counter");
        find_permanent(f.b, battery)->counters["charge"] = 3;
        find_permanent(f.b, battery)->counters["dread"] = 1;
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
        report(f.counters(battery, "charge") == 3 && event_choice_player(f.b) == -1, name,
               "nothing in the opponent's main phase");
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
        report(event_choice_player(f.b) == 0, name, "its controller picks the first mana");
        const auto view = event_choice_for(f.b, 0);
        report(view && view->kind == event_choice_kind::mana && view->options.size() == 5, name, "five colors to pick from");
        report(f.counters(battery, "charge") == 0 && f.counters(battery, "dread") == 1, name,
               "every charge counter is removed, and only those");
        report(legal_game_actions(f.b).size() == 5, name, "each color is a legal action");
        report(f.pick_mana(0, 0) && event_choice_player(f.b) == 0, name, "white, then the next pick");
        report(f.pick_mana(0, 3) && event_choice_player(f.b) == 0, name, "red, then the last pick");
        report(!f.pick_mana(0, 5), name, "a sixth option doesn't exist");
        report(f.pick_mana(0, 3) && event_choice_player(f.b) == -1, name, "red again, and the choices are over");
        const auto& pool = f.b.players[0].mana;
        report(pool.white == 1 && pool.red == 2 && pool.total() == 3, name, "one mana for each counter removed");
        report(f.b.priority.stack.empty() && f.b.step == turn_step::main1, name, "the ability has resolved in the main phase");
    }
    {   // No counters: nothing to pick.
        fixture f(deck, all);
        f.field(0, "Prism Battery");
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        resolve_pending(f.b);
        report(event_choice_player(f.b) == -1 && f.b.players[0].mana.total() == 0 && f.b.priority.stack.empty(), name,
               "no counters, no mana");
    }
    {   // One kind of mana: no choice.
        fixture f(deck, all);
        const int cell = f.field(0, "Spark Cell");
        find_permanent(f.b, cell)->counters["charge"] = 2;
        f.next_upkeep_of(0);
        resolve_pending(f.b);
        report(event_choice_player(f.b) == -1 && f.b.players[0].mana.red == 2 && f.b.players[0].mana.total() == 2 &&
               f.counters(cell, "charge") == 0, name, "{R} for each counter, without a choice");
    }
    {   // The source left: nothing is removed, so nothing is added.
        fixture f(deck, all);
        const int cell = f.field(0, "Spark Cell");
        find_permanent(f.b, cell)->counters["charge"] = 2;
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        engine_detail::move_card(f.b, cell, {zone::graveyard});
        resolve_pending(f.b);
        report(f.b.players[0].mana.total() == 0, name, "a source that left adds nothing");
    }
}

void test_modes_and_restricted_mana(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "no_target_chosen";
    {
        fixture f(deck, all);
        const int cards = f.hand(0);
        report(f.start(0, "Twinned Relic", pool_of(0, 0, 0, 0, 0, 3)) != 0, name, "cast");
        report(pass_pair(f.b) && trigger_choice_player(f.b) == 0, name, "its controller chooses the mode");
        report(choose_trigger(f.b, 0, 0, {target{}}), name, "no target: the draw mode");
        resolve_pending(f.b);
        report(f.hand(0) == cards + 2, name, "two cards");
    }
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int charger = f.field(1, "Tusked Charger");
        const int cards = f.hand(0);
        f.start(0, "Twinned Relic", pool_of(0, 0, 0, 0, 0, 3));
        pass_pair(f.b);
        {
            std::set<int> picks;
            bool none = false;
            for (const auto& action : legal_game_actions(f.b))
                if (const auto* trigger = std::get_if<trigger_action>(&action.payload)) {
                    if (trigger->targets.size() == 1 && trigger->targets[0].permanent_id > 0)
                        picks.insert(trigger->targets[0].permanent_id);
                    else none = true;
                }
            report(none && picks.count(bear) && picks.count(charger), name, "both modes are legal actions");
        }
        report(choose_trigger(f.b, 0, 0, {f.at(charger)}), name, "a target: the -3/-3 mode");
        report(pass_pair(f.b), name, "it resolves");
        report(f.power(charger) == 2 && f.hand(0) == cards, name, "-3/-3 and no cards");
        report(find_permanent(f.b, bear) != nullptr, name, "the other creature is untouched");
    }
    {   // The chosen target is gone: the ability does nothing (it isn't the draw mode).
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int cards = f.hand(0);
        f.start(0, "Twinned Relic", pool_of(0, 0, 0, 0, 0, 3));
        pass_pair(f.b);
        report(choose_trigger(f.b, 0, 0, {f.at(bear)}), name, "the creature is targeted");
        engine_detail::move_card(f.b, bear, {zone::graveyard});
        resolve_pending(f.b);
        report(f.hand(0) == cards && f.b.priority.stack.empty(), name, "an illegal target doesn't turn into a draw");
    }
    name = "not_nonartifact_spells";
    {
        fixture f(deck, all);
        const int relic = f.field(0, "Twinned Relic");
        report(f.mana(0, relic, 1) && f.b.players[0].mana.total() == 0 && f.restricted(0) == 2, name,
               "the mana is kept apart");
        report(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 0)) == 0, name, "it can't pay for a nonartifact spell");
        report(f.restricted(0) == 2 && f.b.players[0].mana.green == 1, name, "and nothing is spent on the attempt");
        f.b.players[0].hand.clear();
        report(f.start(0, "Sol Ring", {}) != 0 && f.restricted(0) == 1, name, "it pays for an artifact spell");
        resolve_pending(f.b);
        // Costs that aren't spells: an activated ability.
        const int brute = f.field(0, "Swelling Brute");
        f.b.players[0].mana = {};
        report(f.restricted(0) == 1 && f.activate(0, brute, 1) && f.restricted(0) == 0, name,
               "it pays for an activated ability");
        resolve_pending(f.b);
        report(f.power(brute) == 3, name, "which resolves");
        report(!f.activate(0, brute, 1), name, "and is gone once spent");
    }
    {   // Restricted mana is spent before ordinary mana of the same kind.
        fixture f(deck, all);
        const int relic = f.field(0, "Twinned Relic");
        const int brute = f.field(0, "Swelling Brute");
        f.mana(0, relic, 1);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        report(f.activate(0, brute, 1) && f.restricted(0) == 1 && f.b.players[0].mana.colorless == 1, name,
               "the restricted mana goes first");
        resolve_pending(f.b);
    }
    {   // "Counter unless you pay" and "you may pay" aren't spells either.
        fixture f(deck, all);
        const int relic = f.field(0, "Twinned Relic");
        f.mana(0, relic, 1);
        const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {target{1, -1}});
        report(bolt > 0 && f.restricted(0) == 2, name, "a spell is cast with other mana");
        target spell;
        spell.stack_id = bolt;
        report(pass_priority(f.b, 0) && f.start(1, "Toll Ward", pool_of(0, 2, 0, 0, 0, 0), {spell}) != 0, name,
               "a counter unless {2} is paid");
        report(pass_pair(f.b) && mana_payment_player(f.b) == 0, name, "the spell's controller may pay");
        report(f.pay(0, true) && f.restricted(0) == 0, name, "with the restricted mana");
        resolve_pending(f.b);
        report(f.life(1) == 17, name, "and the spell resolves");
    }
    {
        fixture f(deck, all);
        const int relic = f.field(0, "Twinned Relic");
        const int dynamo = f.field(0, "Sleeping Dynamo");
        f.mana(0, dynamo, 0);
        f.next_upkeep_of(0);
        report(mana_payment_player(f.b) == 0 && f.mana(0, relic, 1) && f.restricted(0) == 2, name,
               "a mana ability during the payment");
        report(f.pay(0, true) && f.restricted(0) == 0 && !f.tapped(dynamo), name, "pays the {2} of 'you may pay'");
    }
    {   // A mana ability's own mana cost.
        fixture f(deck, all);
        const int relic = f.field(0, "Twinned Relic");
        const int scout = f.field(0, "Trailblazer");
        f.mana(0, relic, 1);
        report(!f.mana(0, scout, 1, 4), name, "colorless mana doesn't pay {G}");
        f.b.players[0].restricted_mana = {{pool_of(0, 0, 0, 0, 1, 0), mana_restriction::not_nonartifact_spells}};
        report(f.mana(0, scout, 1, 4) && f.restricted(0) == 0 && f.b.players[0].mana.green == 3, name,
               "restricted {G} pays a mana ability's cost");
    }
    {   // The older restrictions still pay only for their spells.
        fixture f(deck, all);
        const int brute = f.field(0, "Swelling Brute");
        f.b.players[0].restricted_mana = {{pool_of(0, 0, 0, 0, 0, 1), mana_restriction::artifact_spells}};
        report(!f.activate(0, brute, 1) && f.restricted(0) == 1, name, "artifact-spell mana doesn't pay for abilities");
        f.b.players[0].restricted_mana = {{pool_of(0, 0, 0, 0, 0, 1), mana_restriction::legendary_spells_uncounterable}};
        report(!f.activate(0, brute, 1) && f.restricted(0) == 1, name, "nor does legendary-spell mana");
    }
    {   // The pools empty together.
        fixture f(deck, all);
        const int relic = f.field(0, "Twinned Relic");
        f.mana(0, relic, 1);
        advance_to(f.b, turn_step::begin_combat);
        report(f.restricted(0) == 0, name, "restricted mana empties with the pool");
    }
}

void test_equipment(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "deals_any_combat_damage";
    {
        fixture f(deck, all);
        const int charm = f.field(0, "Duelist's Charm");
        const int bear = f.field(0, "Grizzly Bear");
        const int other = f.field(0, "Tusked Charger");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        report(f.activate(0, charm, 3, {f.permanent_target(bear)}), name, "equipped");
        resolve_pending(f.b);
        report(find_permanent(f.b, charm)->attached_to == bear, name, "attached");
        report(!f.activate(0, charm, 2), name, "no counter to remove yet");
        f.to_attack(0);
        report(f.attack(0, {bear, other}), name, "both attack");
        advance_to(f.b, turn_step::main2);
        report(f.life(1) == 20 - 2 - 5, name, "combat damage to the player");
        report(f.counters(charm, "charge") == 1, name, "one counter for the equipped creature's damage only");
        // The pump: the equipped creature, found as it resolves.
        report(f.activate(0, charm, 2) && f.counters(charm, "charge") == 0, name, "a counter is removed as the cost");
        resolve_pending(f.b);
        report(f.power(bear) == 3 && f.power(other) == 5, name, "the equipped creature gets +1/+1");
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        report(f.power(bear) == 2, name, "until end of turn");
    }
    {   // Damage to a blocker counts, and several creatures damaged at once count once.
        fixture f(deck, all);
        const int charm = f.field(0, "Duelist's Charm");
        const int charger = f.field(0, "Tusked Charger");
        find_permanent(f.b, charm)->attached_to = charger;
        const int first = f.field(1, "Grizzly Bear");
        const int second = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        report(f.attack(0, {charger}), name, "the equipped creature attacks");
        advance_to(f.b, turn_step::declare_blockers);
        report(f.blocks({{first, charger}, {second, charger}}), name, "two blockers");
        advance_to(f.b, turn_step::main2);
        report(!find_permanent(f.b, first) && !find_permanent(f.b, second), name, "both blockers took damage");
        report(f.counters(charm, "charge") == 1, name, "one trigger for the damage to both and the player");
    }
    {   // The equipped creature blocking; an unequipped creature's damage doesn't count.
        fixture f(deck, all);
        const int charm = f.field(1, "Duelist's Charm");
        const int blocker = f.field(1, "Tusked Charger");
        find_permanent(f.b, charm)->attached_to = blocker;
        const int bear = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        f.attack(0, {bear});
        advance_to(f.b, turn_step::declare_blockers);
        report(f.blocks({{blocker, bear}}), name, "the equipped creature blocks");
        advance_to(f.b, turn_step::main2);
        report(f.counters(charm, "charge") == 1, name, "its damage as a blocker counts");
    }
    {
        fixture f(deck, all);
        const int charm = f.field(0, "Duelist's Charm");
        const int bear = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        f.attack(0, {bear});
        advance_to(f.b, turn_step::main2);
        report(f.counters(charm, "charge") == 0, name, "unattached: no trigger");
    }
    {   // Damage that isn't combat damage.
        fixture f(deck, all);
        const int charm = f.field(0, "Duelist's Charm");
        const int brute = f.field(0, "Grizzly Bear");
        find_permanent(f.b, charm)->attached_to = brute;
        const int blocker = f.field(1, "Tusked Charger");
        f.to_attack(0);
        f.attack(0, {brute});
        advance_to(f.b, turn_step::declare_blockers);
        f.blocks({{blocker, brute}});
        // All of its combat damage is prevented: it deals none.
        prevent_combat_damage_this_turn(f.b, "test");
        advance_to(f.b, turn_step::main2);
        report(f.counters(charm, "charge") == 0, name, "prevented damage isn't dealt");
    }
    name = "target attached";
    {   // Moved to another creature in response: the creature it is on as it resolves.
        fixture f(deck, all);
        const int charm = f.field(0, "Duelist's Charm");
        const int bear = f.field(0, "Grizzly Bear");
        const int other = f.field(0, "Tusked Charger");
        find_permanent(f.b, charm)->attached_to = bear;
        find_permanent(f.b, charm)->counters["charge"] = 3;
        report(f.activate(0, charm, 2), name, "activated");
        find_permanent(f.b, charm)->attached_to = other;
        resolve_pending(f.b);
        report(f.power(bear) == 2 && f.power(other) == 6, name, "the creature it is attached to as it resolves");
        // Unattached: nothing happens.
        find_permanent(f.b, charm)->attached_to = 0;
        report(f.activate(0, charm, 2), name, "activated while unattached");
        resolve_pending(f.b);
        report(f.power(bear) == 2 && f.power(other) == 6 && f.counters(charm, "charge") == 1, name,
               "no equipped creature, no effect");
        // The Equipment left in response: the creature it was attached to (rule 608.2h).
        find_permanent(f.b, charm)->attached_to = bear;
        report(f.activate(0, charm, 2), name, "activated once more");
        engine_detail::move_card(f.b, charm, {zone::graveyard});
        resolve_pending(f.b);
        report(f.power(bear) == 3, name, "the creature it was attached to as it left");
    }
}

void test_power_mana(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "variable source_power";
    fixture f(deck, all);
    const int adept = f.field(0, "Cinder Savant");
    {
        const auto abilities = mana_abilities_of(f.b, *find_permanent(f.b, adept));
        report(abilities.size() == 1 && abilities[0].options.size() == 3, name, "power 2: three ways to split it");
        std::set<int> options;
        for (const auto& action : legal_game_actions(f.b))
            if (const auto* mana = std::get_if<mana_action>(&action.payload))
                if (mana->object_id == adept) options.insert(mana->option);
        report(options == std::set<int>{0, 1, 2}, name, "each split is a legal action");
    }
    report(!f.mana(0, adept, 1, 3), name, "no fourth split");
    report(f.mana(0, adept, 1, 1), name, "activated for one of each");
    report(f.b.players[0].mana.blue == 1 && f.b.players[0].mana.red == 1 && f.b.players[0].mana.total() == 2, name,
           "{U}{R}");
    report(!f.tapped(adept), name, "it doesn't tap");
    report(!f.mana(0, adept, 1, 0), name, "only once each turn");
    {
        bool listed = false;
        for (const auto& action : legal_game_actions(f.b))
            if (const auto* mana = std::get_if<mana_action>(&action.payload)) listed = listed || mana->object_id == adept;
        report(!listed, name, "a used ability isn't listed");
    }
    f.next_upkeep_of(1);
    resolve_pending(f.b);
    report(!f.mana(1, adept, 1, 0) && !f.mana(0, adept, 1, 0), name, "only during its controller's turn");
    f.next_upkeep_of(0);
    find_permanent(f.b, adept)->counters["+1/+1"] = 2;
    report(mana_abilities_of(f.b, *find_permanent(f.b, adept))[0].options.size() == 5, name, "power 4: five splits");
    report(f.mana(0, adept, 1, 0), name, "the next turn it works again");
    report(f.b.players[0].mana.blue == 4 && f.b.players[0].mana.total() == 4, name, "option 0 is all of the first color");
    f.next_upkeep_of(0);
    report(f.mana(0, adept, 1, 4) && f.b.players[0].mana.red == 4 && f.b.players[0].mana.total() == 4, name,
           "the last option is all of the second");
    f.next_upkeep_of(0);
    find_permanent(f.b, adept)->counters.clear();
    find_permanent(f.b, adept)->counters["-1/-1"] = 2;
    report(mana_abilities_of(f.b, *find_permanent(f.b, adept))[0].options.empty() && !f.mana(0, adept, 1, 0), name,
           "power 0: nothing to add");
    // Two of them count their own uses.
    fixture g(deck, all);
    const int one = g.field(0, "Cinder Savant");
    const int two = g.field(0, "Cinder Savant");
    report(g.mana(0, one, 1, 0) && g.mana(0, two, 1, 2) && !g.mana(0, two, 1, 2), name, "each permanent has its own limit");
    report(g.b.players[0].mana.blue == 2 && g.b.players[0].mana.red == 2, name, "and its own split");
}

void test_exhaust(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "exhaust";
    fixture f(deck, all);
    const int scout = f.field(0, "Trailblazer");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
    report(f.mana(0, scout, 1, 3) && f.tapped(scout), name, "the mana ability once");
    report(f.b.players[0].mana.red == 3 && f.b.players[0].mana.green == 1, name, "{G} paid, three red added");
    find_permanent(f.b, scout)->tapped = false;
    report(!f.mana(0, scout, 1, 3) && f.b.players[0].mana.total() == 4, name, "not a second time");
    {
        bool listed = false;
        for (const auto& action : legal_game_actions(f.b))
            if (const auto* mana = std::get_if<mana_action>(&action.payload)) listed = listed || mana->object_id == scout;
        report(!listed, name, "an exhausted mana ability isn't listed");
    }
    const int cards = f.hand(0);
    report(f.activate(0, scout, 2), name, "the other exhaust ability is separate");
    resolve_pending(f.b);
    report(f.hand(0) == cards + 1, name, "a card");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
    report(!f.activate(0, scout, 2) && f.b.players[0].mana.total() == 2, name, "and only once");
    f.next_upkeep_of(0);
    resolve_pending(f.b);
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
    report(!f.mana(0, scout, 1, 0) && !f.activate(0, scout, 2), name, "a later turn doesn't reset it");
    // Another permanent, and the same card as a new object, start fresh.
    const int other = f.field(0, "Trailblazer");
    report(f.activate(0, other, 2), name, "another Trailblazer has its own");
    resolve_pending(f.b);
    report(f.mana(0, other, 1, 0), name, "and its own mana ability");
    const auto back = engine_detail::move_card(f.b, scout, {zone::hand});
    report(back.has_value(), name, "the first returns to hand");
    const auto again = engine_detail::move_card(f.b, *back, {zone::battlefield, 0});
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
    report(again && f.activate(0, *again, 2), name, "as a new object it can be activated again");
    resolve_pending(f.b);
}

void test_imprint(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "imprint";
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        const int bolt = f.give(0, "Lightning Bolt");
        const int ring = f.give(0, "Sol Ring");
        const int forest = f.give(0, "Forest");
        report(f.start(0, "Echo Lodestone", {}) != 0, name, "cast");
        resolve_pending(f.b);
        const auto view = hand_choice_for(f.b, 0);
        report(view && view->min == 0 && view->count == 1, name, "its controller may exile one card");
        if (view) {
            bool right = true;
            for (const auto& each : view->cards)
                right = right && each.eligible == (each.object_id == bolt);
            report(right && view->cards.size() == 3, name, "only a nonartifact, nonland card");
        }
        report(!f.pick_hand(0, {ring}) && !f.pick_hand(0, {forest}), name, "an artifact or land card is refused");
        report(f.pick_hand(0, {bolt}), name, "the red card is exiled");
        const int stone = f.first(0, "Echo Lodestone");
        report(f.in_zone(f.b.exile, "Lightning Bolt") && f.hand(0) == 2, name, "it is in exile");
        const auto abilities = mana_abilities_of(f.b, *find_permanent(f.b, stone));
        report(abilities.size() == 1 && abilities[0].options.size() == 1 && abilities[0].options[0].r_cost == 1, name,
               "one option: the exiled card's color");
        report(!f.mana(0, stone, 1, 1), name, "no other color");
        report(f.mana(0, stone, 1, 0) && f.b.players[0].mana.red == 1 && f.b.players[0].mana.total() == 1, name,
               "{T}: Add {R}");
        // The card leaves exile: nothing to read.
        find_permanent(f.b, stone)->tapped = false;
        f.b.exile.clear();
        report(!f.mana(0, stone, 1, 0), name, "no exiled card, no mana");
    }
    {   // Declining, and a second Lodestone doesn't read the first one's card.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.give(0, "Lightning Bolt");
        f.start(0, "Echo Lodestone", {});
        resolve_pending(f.b);
        report(f.pick_hand(0, {}), name, "nothing is exiled");
        const int stone = f.first(0, "Echo Lodestone");
        report(f.hand(0) == 1 && f.b.exile.empty(), name, "the card stays in hand");
        report(mana_abilities_of(f.b, *find_permanent(f.b, stone))[0].options.empty() && !f.mana(0, stone, 1, 0), name,
               "without an imprinted card it adds nothing");
        bool listed = false;
        for (const auto& action : legal_game_actions(f.b))
            if (const auto* mana = std::get_if<mana_action>(&action.payload)) listed = listed || mana->object_id == stone;
        report(!listed, name, "and no mana action is listed");
        f.start(0, "Echo Lodestone", {});
        resolve_pending(f.b);
        const int bolt = f.b.players[0].hand.front().id;
        report(f.pick_hand(0, {bolt}), name, "the second one imprints");
        int second = 0;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Echo Lodestone" && each.id != stone) second = each.id;
        report(second > 0 && f.mana(0, second, 1, 0) && !f.mana(0, stone, 1, 0), name,
               "each reads only the card exiled with it");
    }
    {   // A multicolored card gives each of its colors; a colorless one none; an empty hand asks nothing.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        const int savant = f.give(0, "Cinder Savant");
        f.start(0, "Echo Lodestone", {});
        resolve_pending(f.b);
        report(f.pick_hand(0, {savant}), name, "a blue-red card");
        const int stone = f.first(0, "Echo Lodestone");
        const auto options = mana_abilities_of(f.b, *find_permanent(f.b, stone))[0].options;
        report(options.size() == 2 && options[0].u_cost == 1 && options[1].r_cost == 1, name, "blue or red");
        report(f.mana(0, stone, 1, 1) && f.b.players[0].mana.red == 1, name, "the second option is red");
        report(f.start(0, "Echo Lodestone", {}) != 0, name, "another with an empty hand");
        resolve_pending(f.b);
        report(hand_choice_player(f.b) == -1 && f.b.priority.stack.empty() && f.count(0, "Echo Lodestone") == 2, name,
               "no card to exile, no question");
    }
}

void test_discard_land(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "discard_land_or_graveyard";
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        const int forest = f.give(0, "Forest");
        f.give(0, "Lightning Bolt");
        const int mountain = f.give(0, "Mountain");
        report(f.start(0, "Flint Opal", {}) != 0, name, "cast");
        report(pass_pair(f.b) && zone_choice_player(f.b) == 0, name, "its controller chooses as it would enter");
        const auto view = zone_choice_for(f.b, 0);
        report(view && view->kind == zone_choice_kind::discard_land && view->options.size() == 2 &&
               view->options[0].source_id == forest && view->options[1].source_id == mountain &&
               view->options[1].source_name == "Mountain" && view->moving_card_name == "Flint Opal", name,
               "the land cards in hand are the options");
        report(legal_game_actions(f.b).size() == 3, name, "declining and each land are legal actions");
        report(!f.zone_pick(0, 3), name, "there is no third land");
        report(f.zone_pick(0, 2), name, "the second land is discarded");
        const int opal = f.first(0, "Flint Opal");
        report(opal > 0 && !f.tapped(opal), name, "it enters");
        report(f.in_zone(f.b.players[0].graveyard, "Mountain") && !f.in_zone(f.b.players[0].graveyard, "Forest") &&
               f.hand(0) == 2, name, "that land card is in the graveyard");
        report(f.mana(0, opal, 1, 2) && f.b.players[0].mana.black == 1, name, "{T}: Add one mana of any color");
    }
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.give(0, "Forest");
        f.start(0, "Flint Opal", {});
        pass_pair(f.b);
        report(f.zone_pick(0, 0), name, "declined");
        report(f.count(0, "Flint Opal") == 0 && f.in_zone(f.b.players[0].graveyard, "Flint Opal") && f.hand(0) == 1, name,
               "it goes to its owner's graveyard and the land stays in hand");
    }
    {   // No land card: no choice.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.give(0, "Lightning Bolt");
        f.start(0, "Flint Opal", {});
        resolve_pending(f.b);
        report(zone_choice_player(f.b) == -1 && f.count(0, "Flint Opal") == 0 &&
               f.in_zone(f.b.players[0].graveyard, "Flint Opal"), name, "without a land card it goes to the graveyard");
    }
    {   // The discard is a discard: a discard trigger sees it.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.give(0, "Forest");
        const auto before = f.b.players[0].graveyard.size();
        f.start(0, "Flint Opal", {});
        pass_pair(f.b);
        f.zone_pick(0, 1);
        report(f.b.players[0].graveyard.size() == before + 1 && f.count(0, "Flint Opal") == 1 && f.hand(0) == 0, name,
               "one land, discarded");
    }
    {   // Two entering together can't share one land card.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        const int a = f.give(0, "Flint Opal");
        const int c = f.give(0, "Flint Opal");
        f.give(0, "Forest");
        engine_detail::move_cards_simultaneously(f.b, {{a, {zone::battlefield, 0}}, {c, {zone::battlefield, 0}}});
        report(zone_choice_player(f.b) == 0 && f.zone_pick(0, 1), name, "the first takes the land");
        report(zone_choice_player(f.b) == -1, name, "the second has no land left to ask about");
        report(f.count(0, "Flint Opal") == 1 && f.in_zone(f.b.players[0].graveyard, "Flint Opal") &&
               f.in_zone(f.b.players[0].graveyard, "Forest"), name, "one enters, one goes to the graveyard");
    }
}

void test_x_activation(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "targets_x";
    {
        fixture f(deck, all);
        const int lantern = f.field(0, "Tide Lantern");
        const int a = f.field(0, "Forest");
        const int c = f.field(0, "Mountain");
        const int d = f.field(1, "Forest");
        const int bear = f.field(0, "Grizzly Bear");
        for (int id : {a, c, d, bear}) find_permanent(f.b, id)->tapped = true;
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        report(!f.activate(0, lantern, 1, {f.permanent_target(a)}, 2), name, "X targets are needed");
        report(!f.activate(0, lantern, 1, {f.permanent_target(a), f.permanent_target(a)}, 2), name,
               "all of them different");
        report(!f.activate(0, lantern, 1, {f.permanent_target(a), f.permanent_target(bear)}, 2), name, "all of them lands");
        report(!f.activate(0, lantern, 1, {f.permanent_target(a), f.permanent_target(c), f.permanent_target(d)}, 3), name,
               "X must be paid");
        report(!f.activate(0, lantern, 1, {}, -1), name, "X can't be negative");
        report(f.b.players[0].mana.total() == 2 && !f.tapped(lantern), name, "a refused activation costs nothing");
        {
            std::set<int> xs;
            bool right = true;
            for (const auto& action : legal_game_actions(f.b))
                if (const auto* activation = std::get_if<activate_action>(&action.payload))
                    if (activation->object_id == lantern) {
                        xs.insert(activation->payment.choice.x);
                        right = right && static_cast<int>(activation->targets.size()) == activation->payment.choice.x;
                    }
            report(right && xs == std::set<int>{0, 1, 2}, name, "legal actions list each X with X targets");
        }
        report(f.activate(0, lantern, 1, {f.permanent_target(a), f.permanent_target(d)}, 2), name, "activated for X = 2");
        report(f.b.players[0].mana.total() == 0 && f.tapped(lantern) && f.b.priority.stack.back().x == 2 &&
               f.b.priority.stack.back().targets.size() == 2, name, "{X} is paid and it has two targets");
        resolve_pending(f.b);
        report(!f.tapped(a) && !f.tapped(d) && f.tapped(c) && f.tapped(bear), name, "the two target lands untap");
    }
    {   // X = 0 has no targets; an illegal target is left alone.
        fixture f(deck, all);
        const int lantern = f.field(0, "Tide Lantern");
        const int a = f.field(0, "Forest");
        const int c = f.field(0, "Mountain");
        find_permanent(f.b, a)->tapped = find_permanent(f.b, c)->tapped = true;
        report(f.activate(0, lantern, 1, {}, 0), name, "X = 0");
        resolve_pending(f.b);
        report(f.tapped(a) && f.tapped(c) && f.b.priority.stack.empty(), name, "nothing untaps");
        find_permanent(f.b, lantern)->tapped = false;
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
        report(f.activate(0, lantern, 1, {f.permanent_target(a), f.permanent_target(c)}, 2), name, "X = 2");
        engine_detail::move_card(f.b, a, {zone::graveyard});
        resolve_pending(f.b);
        report(!f.tapped(c), name, "the remaining legal target still untaps");
        find_permanent(f.b, lantern)->tapped = false;
        find_permanent(f.b, c)->tapped = true;
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 0);
        report(f.activate(0, lantern, 1, {f.permanent_target(c)}, 1), name, "X = 1");
        engine_detail::move_card(f.b, c, {zone::graveyard});
        resolve_pending(f.b);
        report(f.b.priority.stack.empty(), name, "with every target gone it doesn't resolve");
    }
    name = "amount_x in an activation";
    {
        fixture f(deck, all);
        const int cog = f.field(0, "Brass Cog");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
        report(!f.activate(0, cog, 1, {}, 4), name, "X is limited by the mana");
        report(f.activate(0, cog, 1, {}, 3) && f.b.players[0].mana.total() == 0, name, "X = 3 is paid");
        resolve_pending(f.b);
        report(f.life(0) == 23, name, "you gain X life");
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        // flip_coin and its conditions
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 380 AND position = 1", "flip_coin with an amount"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 380 AND position = 1", "an opponent's flip"},
        {"UPDATE card_effects SET condition = 'threshold' WHERE card_id = 380 AND position = 1", "a conditional flip"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 380 AND position = 1", "an optional flip"},
        {"UPDATE card_effects SET position = 4 WHERE card_id = 380 AND position = 1", "lost_flip before the flip"},
        {"UPDATE card_effects SET condition = 'won_flip' WHERE card_id = 381 AND position = 2", "won_flip without a flip"},
        {"UPDATE card_effects SET condition = 'lost_flip' WHERE card_id = 382", "lost_flip without a flip"},
        // pay_mana
        {"UPDATE card_effects SET mana = NULL WHERE card_id = 381 AND action = 'pay_mana'", "pay_mana without mana"},
        {"UPDATE card_effects SET mana = '{0}' WHERE card_id = 381 AND action = 'pay_mana'", "paying nothing"},
        {"UPDATE card_effects SET mana = '{X}' WHERE card_id = 381 AND action = 'pay_mana'", "paying {X}"},
        {"UPDATE card_effects SET mana = '{U/B}' WHERE card_id = 381 AND action = 'pay_mana'", "a hybrid payment"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 381 AND action = 'pay_mana'", "pay_mana with an amount"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 381 AND action = 'pay_mana'", "an opponent pays"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 381 AND action = 'pay_mana'", "pay_mana marked optional"},
        {"UPDATE card_effects SET condition = 'threshold' WHERE card_id = 381 AND action = 'pay_mana'",
         "a conditional payment"},
        {"UPDATE card_effects SET action = 'gain_life', amount = 1, mana = NULL WHERE card_id = 381 AND action = 'pay_mana'",
         "if_you_did without a 'may'"},
        {"UPDATE card_effects SET mana = '{2}' WHERE card_id = 382", "mana on another action"},
        // the intervening "if this is tapped"
        {"UPDATE card_effects SET condition = NULL, condition_filter = NULL WHERE card_id = 381 AND ability_index = 2",
         "an intervening if that isn't checked again"},
        {"UPDATE card_triggers SET if_source_matches = 'bogus' WHERE card_id = 381 AND ability_index = 2",
         "an unknown source filter"},
        // plays_land subjects
        {"UPDATE card_triggers SET subject = 'self' WHERE card_id = 382", "plays_land about itself"},
        {"UPDATE card_triggers SET subject = 'attached' WHERE card_id = 382", "plays_land about the equipped creature"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 380", "step_begins about another object"},
        // player_protection
        {"UPDATE card_effects SET until_your_next_turn = NULL WHERE card_id = 383 AND action = 'player_protection'",
         "protection without a duration"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 383 AND action = 'player_protection'",
         "protection for an opponent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 383 AND action = 'player_protection'",
         "protection with an amount"},
        {"UPDATE card_effects SET until_your_next_turn = 1 WHERE card_id = 382", "a duration on a sacrifice"},
        // amount_from 'source_counters'
        {"UPDATE card_effects SET counter_kind = NULL WHERE card_id = 383 AND action = 'lose_life'",
         "source_counters without a kind"},
        {"UPDATE card_effects SET counter_kind = 'any' WHERE card_id = 383 AND action = 'lose_life'",
         "source_counters of any kind"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 383 AND action = 'lose_life'",
         "source_counters with an amount"},
        {"UPDATE card_effects SET action = 'damage' WHERE card_id = 383 AND action = 'lose_life'",
         "source_counters for damage"},
        {"UPDATE card_effects SET amount_from = NULL WHERE card_id = 383 AND action = 'lose_life'",
         "a counter kind on a plain lose_life"},
        {"UPDATE card_effects SET amount_from = 'source_counters', counter_kind = 'charge', amount = 0 WHERE card_id = 6",
         "source_counters on a sorcery"},
        // remove_counters_for_mana
        {"UPDATE card_effects SET counter_kind = NULL WHERE card_id = 384 AND action = 'remove_counters_for_mana'",
         "counters for mana without a kind"},
        {"UPDATE card_effects SET counter_kind = 'any' WHERE card_id = 384 AND action = 'remove_counters_for_mana'",
         "counters of any kind for mana"},
        {"UPDATE card_effects SET mana = NULL WHERE card_id = 384 AND action = 'remove_counters_for_mana'",
         "counters for no mana"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 384 AND action = 'remove_counters_for_mana'",
         "counters for mana from a player"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 384 AND action = 'remove_counters_for_mana'",
         "counters for mana with an amount"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 384 AND action = 'remove_counters_for_mana'",
         "optional counters for mana"},
        // no_target_chosen
        {"UPDATE card_effects SET target_optional = NULL WHERE card_id = 385 AND position = 1",
         "no_target_chosen beside a required target"},
        {"UPDATE card_effects SET condition = 'no_target_chosen' WHERE card_id = 385 AND position = 1",
         "no_target_chosen on the targeted row"},
        {"UPDATE card_effects SET condition = 'no_target_chosen' WHERE card_id = 382", "no_target_chosen without targets"},
        // spend restrictions and variable mana
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_mana_abilities SET spend_restriction = 'bogus' WHERE card_id = 385", "an unknown restriction", true},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_mana_abilities SET variable = 'bogus' WHERE card_id = 387", "an unknown variable", true},
        {"UPDATE card_mana_abilities SET produces = '{U}|{R}|{G}' WHERE card_id = 387", "source_power with three options"},
        {"UPDATE card_mana_abilities SET produces = '{U}{U}|{R}' WHERE card_id = 387", "source_power with a double option"},
        {"UPDATE card_mana_abilities SET multiplier = 'creatures_you_control' WHERE card_id = 387",
         "source_power with a multiplier"},
        {"UPDATE card_mana_abilities SET exile_from_hand = 1, tap_source = 0 WHERE card_id = 389",
         "imprinted_colors from hand"},
        {"UPDATE card_mana_abilities SET produces = '{W}|{C}' WHERE card_id = 389", "imprinted_colors with colorless"},
        {"UPDATE card_mana_abilities SET produces = '{W}{W}|{U}' WHERE card_id = 389", "imprinted_colors with two mana"},
        {"UPDATE card_mana_abilities SET variable = 'imprinted_colors' WHERE card_id = 390", "imprinted_colors with no imprint"},
        {"UPDATE card_effects SET link = NULL WHERE card_id = 389", "imprint without a link"},
        {"UPDATE card_mana_abilities SET variable = NULL WHERE card_id = 389", "a link nobody reads"},
        {"UPDATE card_effects SET optional = NULL WHERE card_id = 389", "exile_chosen from your own hand, not optional"},
        // exhaust and once_per_turn
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_mana_abilities SET exhaust = 2 WHERE card_id = 388", "exhaust 2", true},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_mana_abilities SET once_per_turn = 2 WHERE card_id = 387", "once_per_turn 2", true},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_activated_abilities SET exhaust = 2 WHERE card_id = 388", "an activated exhaust 2", true},
        {"UPDATE card_activated_abilities SET exhaust = 1 WHERE card_id = 171", "exhaust with crew"},
        // the combat damage event and 'attached'
        {"UPDATE card_triggers SET subject = 'any', player = 'you' WHERE card_id = 386",
         "a player on a combat damage trigger"},
        {"UPDATE card_effects SET target = 'attached' WHERE card_id = 383 AND action = 'put_counters'",
         "'attached' on a card that isn't Equipment"},
        {"UPDATE card_effects SET action = 'destroy', continuous_operation = NULL, continuous_power = NULL, "
         "continuous_toughness = NULL WHERE card_id = 386 AND target = 'attached'", "destroy the equipped creature"},
        // discard_land_or_graveyard
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_zone_replacements SET life = 1 WHERE card_id = 390", "a life payment on the discard", true},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_zone_replacements SET kind = 'bogus' WHERE card_id = 390", "an unknown replacement", true},
        {"INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (382, 1, 'discard_land_or_graveyard', 0)",
         "a land that needs a land discarded"},
        {"INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (109, 1, 'discard_land_or_graveyard', 0)",
         "a token that needs a land discarded"},
        // {X} activation costs and targets_x
        {"UPDATE card_activated_abilities SET mana_cost = '{1}' WHERE card_id = 391", "targets_x without {X}"},
        {"UPDATE card_activated_abilities SET mana_cost = '{1}' WHERE card_id = 392", "amount_x without {X}"},
        {"UPDATE card_effects SET action = 'destroy' WHERE card_id = 391", "destroy X targets"},
        {"UPDATE card_effects SET target = 'you', target_filter = NULL, action = 'draw' WHERE card_id = 391",
         "targets_x without a target"},
        {"UPDATE card_effects SET target_optional = 1 WHERE card_id = 391", "targets_x with up-to targets"},
        {"UPDATE card_effects SET target_group = 1 WHERE card_id = 391", "targets_x with a target group"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 391", "an optional targets_x"},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_effects SET targets_x = 2 WHERE card_id = 391", "targets_x 2", true},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, targets_x) "
         "VALUES (391, 2, 'activated', 'tap', 0, 'permanent', 1, 'creature', 1)", "two targets_x rows"},
        {"UPDATE card_effects SET targets_x = 1 WHERE card_id = 206 AND action = 'untap'", "targets_x on a spell"},
    };
    expect_rejected_rows(cases, "mana rocks and artifact abilities");
}
}

void run_artifact_mana_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Mana rocks and artifact abilities\n";
    test_coin_flip(deck, all);
    test_pay_mana_and_tapped_if(deck, all);
    test_another_land(deck, all);
    test_player_protection(deck, all);
    test_protection_scope(deck, all);
    test_source_counters(deck, all);
    test_counters_for_mana(deck, all);
    test_modes_and_restricted_mana(deck, all);
    test_equipment(deck, all);
    test_power_mana(deck, all);
    test_exhaust(deck, all);
    test_imprint(deck, all);
    test_discard_land(deck, all);
    test_x_activation(deck, all);
    test_rejected_rows();
}
