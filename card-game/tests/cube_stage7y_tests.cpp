// Behaviour tests for the Stage 7 part 6 (lane V) cube cards: choices as permanents enter, double-faced
// cards and the rest of the lane.
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "damage.h"
#include "game_actions.h"
#include "library_look.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "protection.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7y_cards_with_tests = {
    "True-Name Nemesis", "Phyrexian Revoker", "Anointed Peacekeeper", "Multiversal Passage",
    "Jennifer Walters // The Sensational She-Hulk", "Vastlands Scavenger // Bind to Life", "Cankerbloom",
    "Reckless Stormseeker // Storm-Charged Slasher", "Outland Liberator // Frenzied Trapbreaker",
    "Shelldock Isle"};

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
    // Passes priority until player 0 has a choice of this kind to make as something enters.
    std::optional<zone_replacement_choice> until_zone_choice(zone_choice_kind kind) {
        for (int i = 0; i < 6; ++i) {
            if (auto choice = zone_choice_for(b, 0); choice && choice->kind == kind) return choice;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return std::nullopt;
    }
    // Answers player 0's entry choice with the option named `pick`.
    bool choose_entry(const std::string& pick) {
        const auto choice = until_zone_choice(zone_choice_kind::entry_choice);
        if (!choice) return false;
        for (std::size_t i = 0; i < choice->options.size(); ++i)
            if (choice->options[i].source_name == pick)
                return choose_zone_replacement(b, 0, choice->id, static_cast<int>(i));
        return false;
    }
    // Casts `name` for player 0, choosing `pick` as it enters; its object ID.
    int enter_choosing(const std::string& name, const mana_pool& pool, const std::string& pick) {
        if (!start(0, name, pool) || !choose_entry(pick)) return 0;
        resolve_pending(b);
        return first(0, name);
    }
    // Player 1 gets priority (player 0 passes with an empty stack in their main phase).
    void opponent_priority() { engine_detail::grant_priority(b, 1); }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
    bool prepared_cast(int source, const mana_pool& pool, std::vector<target> targets = {}) {
        b.players[0].mana = pool;
        return apply_game_action(b, {0, prepared_cast_action{source, std::move(targets)}});
    }
    // Deals `amount` noncombat damage to a permanent from an outside source.
    void hurt(int id, int amount) {
        engine_detail::deal_damage(b,{damage_hit{damage_recipient{object(id)->controller, id}, amount, 0, "test"}});
        engine_detail::grant_priority(b, b.active_player);   // its triggers wait to be put on the stack
    }
    // Passes priority until `who` has a trigger to put on the stack.
    bool until_trigger(int who) {
        for (int i = 0; i < 6; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return trigger_choice_player(b) == who;
    }
};

void test_true_name_nemesis(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "True-Name Nemesis";
    fixture f(deck, all);
    const int nemesis = f.enter_choosing(name, pool_of(0, 2, 0, 0, 0, 1), "Player 1");
    report(nemesis && f.object(nemesis)->chosen_player == 1, name, "chooses the opponent as it enters");
    // Protection from the chosen player: their spells can't target it.
    f.opponent_priority();
    const int index = put_in_hand(f.b, 1, f.get("Lightning Bolt"));
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(!play_card(f.b, 1, index, {at(nemesis)}), name, "the opponent's Lightning Bolt can't target it");
    const int bear = f.field(1, "Grizzly Bear");
    report(has_protection_from(f.b, *f.object(nemesis), permanent_qualities(f.b, *f.object(bear))), name,
           "protection from the opponent's creatures");
    const int mine = f.field(0, "Grizzly Bear");
    report(!has_protection_from(f.b, *f.object(nemesis), permanent_qualities(f.b, *f.object(mine))), name,
           "not from its controller's");
}

void test_phyrexian_revoker(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Phyrexian Revoker";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    f.field(1, "Forest");
    report(f.start(0, name, pool_of(0, 0, 0, 0, 0, 2)) != 0, name, "cast");
    const auto choice = f.until_zone_choice(zone_choice_kind::entry_choice);
    const auto listed = [&](const std::string& card) {
        return choice && std::any_of(choice->options.begin(), choice->options.end(),
                                     [&](const auto& option) { return option.source_name == card; });
    };
    report(listed("Sol Ring") && !listed("Forest"), name, "a nonland card name");
    report(f.choose_entry("Sol Ring"), name, "names Sol Ring");
    resolve_pending(f.b);
    f.opponent_priority();
    report(!tap_for_mana(f.b, 1, f.index_of(1, ring)), name, "Sol Ring's mana ability can't be activated");
    report(activation_forbidden(f.b, "Sol Ring") && !activation_forbidden(f.b, "Grizzly Bear"), name,
           "only sources with the chosen name");
}

void test_anointed_peacekeeper(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Anointed Peacekeeper";
    fixture f(deck, all);
    set_hand(f.b, 1, {f.get("Lightning Bolt")});
    const int keeper = f.enter_choosing(name, pool_of(1, 0, 0, 0, 0, 2), "Lightning Bolt");
    report(keeper && f.object(keeper)->chosen_name == "Lightning Bolt", name, "names a card from the opponent's hand");
    report(f.b.players[1].hand_seen_by_opponent.size() == 1, name, "has seen the opponent's hand");
    const auto& bolt = f.b.players[1].hand.front().source.get();
    report(adjusted_spell_cost(f.b, 1, bolt, bolt.cost).mana_value() == 3, name,
           "the opponent's spells with the chosen name cost {2} more");
    report(adjusted_spell_cost(f.b, 0, bolt, bolt.cost).mana_value() == 1, name, "not its controller's");
    f.opponent_priority();
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(!play_card(f.b, 1, 0, {target{}}), name, "{R} no longer pays for Lightning Bolt");
    report(ability_cost_increase(f.b, "Lightning Bolt") == 2 && ability_cost_increase(f.b, "Sol Ring") == 0, name,
           "activated abilities of sources with the chosen name cost {2} more");
    report(current_has_keyword(f.b, *f.object(keeper), keyword::vigilance), name, "vigilance");
}

void test_multiversal_passage(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Multiversal Passage";
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get(name));
    report(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}), name, "played");
    const auto pay = zone_choice_for(f.b, 0);
    report(pay && pay->kind == zone_choice_kind::pay_life && pay->life_cost == 2 &&
               choose_zone_replacement(f.b, 0, pay->id, 1),
           name, "pays 2 life");
    report(f.choose_entry("Swamp"), name, "chooses Swamp");
    const int land = f.first(0, name);
    report(land && !f.object(land)->tapped && f.b.players[0].life == 18, name, "enters untapped for 2 life");
    report(current_has_subtype(f.b, *f.object(land), "Swamp"), name, "it is a Swamp");
    report(tap_for_mana(f.b, 0, f.index_of(0, land)) && f.b.players[0].mana.black == 1, name, "taps for {B}");
    fixture g(deck, all);
    const int other = put_in_hand(g.b, 0, g.get(name));
    apply_game_action(g.b, {0, play_action{g.b.players[0].hand[other].id, {}, {}}});
    const auto decline = zone_choice_for(g.b, 0);
    if (decline) choose_zone_replacement(g.b, 0, decline->id, 0);
    report(g.choose_entry("Forest") && g.object(g.first(0, name))->tapped && g.b.players[0].life == 20, name,
           "without paying it enters tapped");
}

void test_jennifer_walters(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Jennifer Walters // The Sensational She-Hulk";
    fixture f(deck, all);
    const int jen = f.field(0, "Jennifer Walters");
    const int bear = f.field(0, "Grizzly Bear");
    // Opponents can't cast spells during your turn.
    f.opponent_priority();
    const int bolt = f.b.players[1].hand[put_in_hand(f.b, 1, f.get("Lightning Bolt"))].id;
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(!apply_game_action(f.b, {1, play_action{bolt, {at(bear)}}}), name, "the opponent can't cast on your turn");
    f.b.players[1].hand.clear();
    report(!f.activate(0, jen, 1, {}, pool_of(2, 0, 0, 0, 1, 2)), name, "transforming costs {3}{G}{W}{W}");
    report(f.activate(0, jen, 1, {}, pool_of(2, 0, 0, 0, 1, 3)), name, "{3}{G}{W}{W}: transform");
    resolve_pending(f.b);
    const permanent* hulk = f.object(jen);
    report(hulk && hulk->source->card_name == "The Sensational She-Hulk" && f.power(jen) == 6 &&
               current_has_keyword(f.b, *hulk, keyword::reach) && current_has_keyword(f.b, *hulk, keyword::trample),
           name, "The Sensational She-Hulk: a 6/6 with reach and trample");
    // A creature you control is dealt damage: She-Hulk may deal that much to any target.
    f.hurt(bear, 1);
    report(f.until_trigger(0), name, "a creature you control is dealt damage");
    target opponent;
    opponent.player_index = 1;
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {opponent}}}));
    for (int i = 0; i < 4 && !optional_choice_for(f.b, 0); ++i) pass_pair(f.b);
    const auto may = optional_choice_for(f.b, 0);
    report(may && apply_game_action(f.b, {0, optional_action{may->request_id, true}}), name, "you may");
    resolve_pending(f.b);
    report(f.b.players[1].life == 19, name, "that much damage to any target");
    f.hurt(jen, 2);
    resolve_pending(f.b);
    report(trigger_choice_player(f.b) < 0 && f.b.players[1].life == 19, name, "only once each turn");
    f.next_upkeep_of(1);
    f.hurt(jen, 2);
    report(f.until_trigger(0), name, "again in a later turn");
}

void test_vastlands_scavenger(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Vastlands Scavenger // Bind to Life";
    fixture f(deck, all);
    report(f.cast("Vastlands Scavenger", pool_of(0, 0, 0, 0, 2, 1)), name, "cast for {1}{G}{G}");
    const int scavenger = f.first(0, "Vastlands Scavenger");
    report(scavenger && f.object(scavenger)->prepared &&
               current_has_keyword(f.b, *f.object(scavenger), keyword::deathtouch),
           name, "deathtouch; enters prepared");
    f.b.players[0].library.clear();
    for (int i = 0; i < 5; ++i) put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 0, f.get("Sol Ring"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    report(!f.prepared_cast(scavenger, pool_of(0, 0, 0, 0, 1, 3)), name, "Bind to Life costs {4}{G}");
    report(f.prepared_cast(scavenger, pool_of(0, 0, 0, 0, 1, 4)) && !f.object(scavenger)->prepared, name,
           "Bind to Life: cast from the prepared creature");
    for (int i = 0; i < 4 && !library_look_for(f.b, 0); ++i) pass_pair(f.b);
    const auto look = library_look_for(f.b, 0);
    report(look && look->cards.size() == 7 && look->spec.take_to_battlefield &&
               std::count_if(look->cards.begin(), look->cards.end(), [](const auto& each) { return each.can_take; }) == 1,
           name, "mill seven: only the creature card can be put onto the battlefield");
    library_look_choice choice;
    if (look)
        for (const auto& each : look->cards) (each.can_take ? choice.hand : choice.graveyard).push_back(each.object_id);
    report(look && choose_library_look(f.b, 0, look->request_id, choice), name, "chooses Grizzly Bear");
    resolve_pending(f.b);
    report(f.first(0, "Grizzly Bear") != 0 && f.b.players[0].library.size() == 1 &&
               f.b.players[0].graveyard.size() >= 6,
           name, "Grizzly Bear onto the battlefield; the rest milled");
}

void test_cankerbloom(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Cankerbloom";
    fixture f(deck, all);
    const int bloom = f.field(0, name);
    const int ring = f.field(1, "Sol Ring");
    report(!f.activate(0, bloom, 2, {at(ring)}, pool_of(0, 0, 0, 0, 0, 1)), name, "the enchantment mode can't hit an artifact");
    report(f.activate(0, bloom, 1, {at(ring)}, pool_of(0, 0, 0, 0, 0, 1)) && !f.object(bloom), name,
           "{1}, sacrifice: destroy target artifact");
    resolve_pending(f.b);
    report(!f.object(ring), name, "Sol Ring destroyed");
    fixture g(deck, all);
    const int other = g.field(0, name);
    const int bear = g.field(0, "Grizzly Bear");
    find_permanent(g.b, bear)->counters["+1/+1"] = 1;
    g.b.players[1].poison = 1;
    report(g.activate(0, other, 3, {}, pool_of(0, 0, 0, 0, 0, 1)), name, "{1}, sacrifice: proliferate");
    for (int i = 0; i < 4 && !optional_choice_for(g.b, 0); ++i) pass_pair(g.b);
    const auto poisoned = optional_choice_for(g.b, 0);
    report(poisoned && choose_optional(g.b, 0, poisoned->request_id, true), name, "chooses the opponent");
    const auto choice = permanent_choice_for(g.b, 0);
    report(choice && choose_permanents(g.b, 0, choice->request_id, {bear}), name, "chooses the creature");
    resolve_pending(g.b);
    report(g.object(bear)->counter_count("+1/+1") == 2 && g.b.players[1].poison == 2, name,
           "another +1/+1 counter, and another poison counter for the opponent");
}

// Night falls as player 1's turn begins (player 0 casts nothing), then player 0's turn comes round.
void night_then_my_turn(fixture& f) {
    check_state_based_actions(f.b);
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
}

void test_reckless_stormseeker(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Reckless Stormseeker // Storm-Charged Slasher";
    fixture f(deck, all);
    const int wolf = f.field(0, "Reckless Stormseeker");
    const int bear = f.field(0, "Grizzly Bear");
    find_permanent(f.b, bear)->summoning_sick = true;
    check_state_based_actions(f.b);
    report(f.b.time_of_day == Battle::day_night::day, name, "daybound: it becomes day");
    advance_to(f.b, turn_step::begin_combat);
    report(f.until_trigger(0) && apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name,
           "beginning of combat: target creature you control");
    resolve_pending(f.b);
    report(f.power(bear) == 3 && current_has_keyword(f.b, *f.object(bear), keyword::haste), name,
           "+1/+0 and haste until end of turn");
    // No spells this turn: night, and it transforms.
    f.next_upkeep_of(1);
    report(f.b.time_of_day == Battle::day_night::night && f.object(wolf)->transformed && f.power(wolf) == 3,
           name, "night: Storm-Charged Slasher, a 3/4");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::begin_combat);
    report(f.until_trigger(0) && apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "nightbound trigger");
    resolve_pending(f.b);
    report(f.power(bear) == 4 && current_has_keyword(f.b, *f.object(bear), keyword::trample), name,
           "+2/+0, trample and haste");
}

void test_outland_liberator(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Outland Liberator // Frenzied Trapbreaker";
    fixture f(deck, all);
    const int wolf = f.field(0, "Outland Liberator");
    const int ring = f.field(1, "Sol Ring");
    report(f.activate(0, wolf, 1, {at(ring)}, pool_of(0, 0, 0, 0, 0, 1)) && !f.object(wolf), name,
           "{1}, sacrifice: destroy target artifact or enchantment");
    resolve_pending(f.b);
    report(!f.object(ring), name, "Sol Ring destroyed");
    fixture g(deck, all);
    const int other = g.field(0, "Outland Liberator");
    const int theirs = g.field(1, "Sol Ring");
    const int mine = g.field(0, "Sol Ring");
    night_then_my_turn(g);
    report(g.object(other)->transformed && g.power(other) == 3, name, "night: Frenzied Trapbreaker, a 3/3");
    advance_to(g.b, turn_step::declare_attackers);
    report(apply_game_action(g.b, {0, attack_action{{other}}}), name, "attacks");
    report(g.until_trigger(0) && !apply_game_action(g.b, {0, trigger_action{0, {at(mine)}}}), name,
           "not your own artifact");
    report(apply_game_action(g.b, {0, trigger_action{0, {at(theirs)}}}), name, "the defending player's Sol Ring");
    resolve_pending(g.b);
    report(!g.object(theirs) && g.object(mine), name, "destroyed");
}

void test_shelldock_isle(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Shelldock Isle";
    fixture f(deck, all);
    f.b.players[0].library.clear();
    for (int i = 0; i < 20; ++i) put_on_library_top(f.b, 0, f.get("Forest"));
    for (const char* each : {"Forest", "Grizzly Bear", "Lightning Bolt", "Forest"})
        put_on_library_top(f.b, 0, f.get(each));
    const int index = put_in_hand(f.b, 0, f.get(name));
    report(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}), name, "played");
    const int isle = f.b.players[0].battlefield.back().id;
    report(f.object(isle)->tapped, name, "enters tapped");
    for (int i = 0; i < 4 && !library_look_for(f.b, 0); ++i) pass_pair(f.b);
    const auto look = library_look_for(f.b, 0);
    report(look && look->cards.size() == 4 && look->spec.hideaway, name, "hideaway 4: looks at the top four");
    library_look_choice choice;
    if (look)
        for (const auto& each : look->cards)
            (each.name == "Grizzly Bear" ? choice.hand : choice.bottom).push_back(each.object_id);
    report(look && choose_library_look(f.b, 0, look->request_id, choice), name, "exiles Grizzly Bear face down");
    resolve_pending(f.b);
    report(f.b.players[0].library.size() == 23 && f.b.exile.size() == 1 && f.b.exile.back().face_down, name,
           "the rest on the bottom");
    find_permanent(f.b, isle)->tapped = false;
    report(activate_mana_ability(f.b, 0, isle, 1) && f.b.players[0].mana.blue == 1, name, "{T}: add {U}");
    // Twenty-three cards in your library and more in theirs: the ability does nothing.
    find_permanent(f.b, isle)->tapped = false;
    report(f.activate(0, isle, 2, {}, pool_of(0, 1, 0, 0, 0, 0)), name, "{U}, {T}: activated");
    resolve_pending(f.b);
    report(!optional_choice_for(f.b, 0) && f.first(0, "Grizzly Bear") == 0, name, "no library of twenty or fewer");
    // The opponent's library is down to twenty.
    f.b.players[1].library.resize(20);
    find_permanent(f.b, isle)->tapped = false;
    report(f.activate(0, isle, 2, {}, pool_of(0, 1, 0, 0, 0, 0)), name, "activated again");
    for (int i = 0; i < 4 && !optional_choice_for(f.b, 0); ++i) pass_pair(f.b);
    const auto may = optional_choice_for(f.b, 0);
    const auto options = may ? temporary_cast_options(f.b, 0, may->cast_object_id) : std::vector<temporary_cast_permission>{};
    report(!options.empty() && apply_game_action(f.b, {0, permitted_cast_action{may->cast_object_id, options.front().id,
                                                                                {}, std::nullopt, {}}}),
           name, "plays Grizzly Bear without paying its mana cost");
    resolve_pending(f.b);
    report(f.first(0, "Grizzly Bear") != 0, name, "Grizzly Bear on the battlefield");
}
}

void run_cube_stage7y_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_true_name_nemesis(deck, all);
    test_phyrexian_revoker(deck, all);
    test_anointed_peacekeeper(deck, all);
    test_multiversal_passage(deck, all);
    test_jennifer_walters(deck, all);
    test_vastlands_scavenger(deck, all);
    test_cankerbloom(deck, all);
    test_reckless_stormseeker(deck, all);
    test_outland_liberator(deck, all);
    test_shelldock_isle(deck, all);
}
