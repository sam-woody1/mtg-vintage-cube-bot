// Behaviour tests for the Stage 7 part 6 (lane P) cube cards: the remaining planeswalkers.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7s_cards_with_tests = {
    "Oko, Thief of Crowns", "Tezzeret, Cruel Captain", "Ugin, Eye of the Storms",
    "Minsc & Boo, Timeless Heroes", "Nissa, Who Shakes the World"};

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

const mana_pool red = pool_of(0, 0, 0, 1, 0, 0);

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int life(int who) const { return b.players[who].life; }
    int walker(const std::string& name, int loyalty) {
        const int id = field(0, name);
        find_permanent(b, id)->counters["loyalty"] = loyalty;
        return id;
    }
    int loyalty(int id) const { return counters(id, "loyalty"); }
    bool activate(int source, int index, std::vector<target> targets = {}, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, 0);
        b.players[0].mana = pool;
        return apply_game_action(b, {0, activate_action{source, index, std::move(targets), {}}});
    }
    bool place(std::vector<target> targets) {
        return apply_game_action(b, {0, trigger_action{0, std::move(targets), {}, {}}});
    }
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int token(int who, const std::string& name) {
        const auto ids = engine_detail::create_tokens(b, who, card_ref{get(name)}, 1);
        engine_detail::grant_priority(b, 0);   // any trigger is put on the stack
        return ids.empty() ? 0 : ids.front();
    }
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return current_power(b, *object(id)); }
    int toughness(int id) const { return current_toughness(b, *object(id)); }
    permanent_characteristics now(int id) const { return current_characteristics(b, *object(id)); }
    int controller(int id) const { return object(id) ? object(id)->controller : -1; }
};

void test_oko(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Oko, Thief of Crowns";
    {   // +2: a Food token.
        fixture f(deck, all);
        const int oko = f.walker(name, 4);
        report(f.activate(oko, 1), name, "+2");
        resolve_pending(f.b);
        const int food = f.first(0, "Food");
        report(food != 0 && f.object(food)->source->token && f.loyalty(oko) == 6, name, "a Food token");
    }
    {   // +1: an opponent's creature becomes a 3/3 green Elk with no abilities, for good.
        fixture f(deck, all);
        const int oko = f.walker(name, 4);
        const int mother = f.field(1, "Mother of Runes");
        const int land = f.field(1, "Forest");
        report(!f.activate(oko, 2, {at(land)}), name, "not a land");
        report(f.activate(oko, 2, {at(mother)}), name, "+1 at a creature");
        resolve_pending(f.b);
        const auto elk = f.now(mother);
        report(f.power(mother) == 3 && f.toughness(mother) == 3 && elk.colors == color_bit(card_color::green) &&
                   elk.subtypes == std::vector<std::string>{"Elk"} && !elk.printed_abilities && f.loyalty(oko) == 5,
               name, "a green 3/3 Elk that has lost its abilities");
        f.b.players[1].mana = {};
        report(!apply_game_action(f.b, {1, activate_action{mother, 1, {at(mother)}, {}}}), name,
               "its tap ability is gone");
        f.next_upkeep_of(1);
        report(f.power(mother) == 3 && f.now(mother).subtypes == std::vector<std::string>{"Elk"}, name,
               "it stays an Elk");
    }
    {   // +1 on your own Food: just an Elk creature (ruling: it loses any other card types, such as artifact).
        fixture f(deck, all);
        const int oko = f.walker(name, 4);
        const int food = f.token(0, "Food");
        report(f.activate(oko, 2, {at(food)}), name, "+1 at an artifact");
        resolve_pending(f.b);
        const auto elk = f.now(food);
        report(elk.types == std::vector<card_type>{card_type::creature} &&
                   elk.subtypes == std::vector<std::string>{"Elk"} && f.power(food) == 3,
               name, "a 3/3 Elk that is no longer a Food artifact");
        report(!f.activate(food, 1, {}, pool_of(0, 0, 0, 0, 0, 2)), name, "it can't be sacrificed for life any more");
    }
    {   // −5: exchange control.
        fixture f(deck, all);
        const int oko = f.walker(name, 5);
        const int food = f.token(0, "Food");
        const int bear = f.field(1, "Grizzly Bear");
        const int charger = f.field(1, "Tusked Charger");
        report(!f.activate(oko, 3, {at(food), at(charger)}), name, "not a creature with power 4 or more");
        report(!f.activate(oko, 3, {at(bear), at(food)}), name, "yours first, then theirs");
        report(f.activate(oko, 3, {at(food), at(bear)}), name, "−5");
        resolve_pending(f.b);
        report(f.controller(food) == 1 && f.controller(bear) == 0 && f.index_of(0, bear) >= 0 &&
                   f.index_of(1, food) >= 0 && !find_permanent(f.b, oko),
               name, "the Food and the Bear change hands");
        f.next_upkeep_of(1);
        report(f.controller(food) == 1 && f.controller(bear) == 0, name, "for good");
    }
    {   // If one target is gone, nothing is exchanged.
        fixture f(deck, all);
        const int oko = f.walker(name, 6);
        const int food = f.token(0, "Food");
        const int bear = f.field(1, "Grizzly Bear");
        report(f.activate(oko, 3, {at(food), at(bear)}), name, "−5");
        report(f.start(0, "Lightning Bolt", red, {at(bear)}) > 0, name, "the Bear is bolted in response");
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && f.controller(food) == 0 && f.loyalty(oko) == 1, name,
               "the Food stays yours");
    }
}

void test_tezzeret(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Tezzeret, Cruel Captain";
    {   // An artifact you control entering puts a loyalty counter on him.
        fixture f(deck, all);
        const int tezzeret = f.walker(name, 4);
        report(f.cast("Mox Pearl", {}) && f.loyalty(tezzeret) == 5, name, "your artifact enters: +1 loyalty");
        f.token(1, "Food");
        resolve_pending(f.b);
        report(f.loyalty(tezzeret) == 5, name, "an opponent's doesn't count");
        f.token(0, "Servo");
        resolve_pending(f.b);
        report(f.loyalty(tezzeret) == 6, name, "a token counts");
    }
    {   // 0: untap target artifact or creature; an artifact creature gets a +1/+1 counter.
        fixture f(deck, all);
        const int tezzeret = f.walker(name, 4);
        const int bear = f.field(0, "Grizzly Bear");
        const int forest = f.field(0, "Forest");
        find_permanent(f.b, bear)->tapped = true;
        find_permanent(f.b, forest)->tapped = true;
        report(!f.activate(tezzeret, 1, {at(forest)}), name, "not a land");
        report(f.activate(tezzeret, 1, {at(bear)}), name, "0 at a creature");
        resolve_pending(f.b);
        report(!f.object(bear)->tapped && f.counters(bear, "+1/+1") == 0 && f.loyalty(tezzeret) == 4, name,
               "untapped, no counter");
    }
    {
        fixture f(deck, all);
        const int tezzeret = f.walker(name, 4);
        const int servo = f.token(0, "Servo");
        resolve_pending(f.b);   // the loyalty trigger
        find_permanent(f.b, servo)->tapped = true;
        report(f.activate(tezzeret, 1, {at(servo)}), name, "0 at an artifact creature");
        resolve_pending(f.b);
        report(!f.object(servo)->tapped && f.counters(servo, "+1/+1") == 1 && f.power(servo) == 2, name,
               "untapped, with a +1/+1 counter");
    }
    {   // −3: an artifact card with mana value 1 or less.
        fixture f(deck, all);
        const int tezzeret = f.walker(name, 4);
        const int mox = put_on_library_top(f.b, 0, f.get("Mox Pearl"));
        const int charger = put_on_library_top(f.b, 0, f.get("Tusked Charger"));
        report(f.activate(tezzeret, 2) && pass_pair(f.b), name, "−3");
        const auto view = library_search_for(f.b, 0);
        const auto offered = [&](int id) {
            return view && std::any_of(view->options.begin(), view->options.end(),
                                       [id](const auto& each) { return each.object_id == id; });
        };
        report(offered(mox) && !offered(charger), name, "only small artifacts");
        report(view && apply_game_action(f.b, {0, search_action{view->request_id, mox}}), name, "find the Mox");
        report(f.in_zone(f.b.players[0].hand, "Mox Pearl") != 0 && f.loyalty(tezzeret) == 1, name, "into your hand");
    }
    {   // −7: the emblem.
        fixture f(deck, all);
        const int tezzeret = f.walker(name, 7);
        const int mox = f.field(0, "Mox Pearl");
        const int servo = f.token(0, "Servo");
        resolve_pending(f.b);
        report(f.activate(tezzeret, 3), name, "−7");
        resolve_pending(f.b);
        // 7, +1 for the Servo, −7.
        report(f.b.emblems.size() == 1 && f.loyalty(tezzeret) == 1, name, "an emblem");
        advance_to(f.b, turn_step::begin_combat);
        report(trigger_choice_player(f.b) == 0, name, "it triggers at the beginning of combat");
        const int bear = f.field(1, "Grizzly Bear");
        report(!f.place({at(bear)}) && f.place({at(mox)}), name, "target artifact you control");
        resolve_pending(f.b);
        const auto robot = f.now(mox);
        report(f.counters(mox, "+1/+1") == 3 && robot.has_type(card_type::creature) &&
                   robot.has_type(card_type::artifact) && robot.has_subtype("Robot") && f.power(mox) == 3 &&
                   f.toughness(mox) == 3,
               name, "a 0/0 Robot artifact creature with three counters");
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        report(f.power(mox) == 3 && f.now(mox).has_type(card_type::creature), name, "for good");
        advance_to(f.b, turn_step::begin_combat);
        report(trigger_choice_player(f.b) == 0 && f.place({at(servo)}), name, "next turn: the Servo");
        resolve_pending(f.b);
        report(f.power(servo) == 4 && f.toughness(servo) == 4 && !f.now(servo).has_subtype("Robot"), name,
               "a creature only gets the counters");
    }
}

void test_ugin(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Ugin, Eye of the Storms";
    const mana_pool seven = pool_of(0, 0, 0, 0, 0, 7);
    {   // When you cast it: exile up to one target permanent that's one or more colors.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int mox = f.field(1, "Mox Pearl");
        report(f.start(0, name, seven) > 0 && trigger_choice_player(f.b) == 0, name, "its cast trigger");
        report(!f.place({at(mox)}), name, "not a colorless permanent");
        report(f.place({at(bear)}), name, "a colored one");
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && f.in_zone(f.b.exile, "Grizzly Bear") != 0 && f.first(0, name) != 0 &&
                   f.loyalty(f.first(0, name)) == 7,
               name, "the Bear is exiled and Ugin resolves");
    }
    {   // Up to one: no target.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        report(f.start(0, name, seven) > 0, name, "cast");
        report(trigger_choice_player(f.b) == 0 && f.place({target{}}), name, "no target");
        resolve_pending(f.b);
        report(f.first(0, name) != 0 && find_permanent(f.b, bear) && f.b.exile.empty(), name, "nothing is exiled");
    }
    {   // Whenever you cast a colorless spell.
        fixture f(deck, all);
        f.walker(name, 7);
        const int bear = f.field(1, "Grizzly Bear");
        const int other = f.field(1, "Mother of Runes");
        report(f.start(0, "Mox Pearl", {}) > 0 && trigger_choice_player(f.b) == 0 && f.place({at(bear)}), name,
               "a colorless spell triggers it");
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && f.first(0, "Mox Pearl") != 0, name, "the Bear is exiled");
        report(f.start(0, "Lightning Bolt", red, {player(1)}) > 0 && f.b.priority.pending.empty(), name,
               "a red spell doesn't");
        resolve_pending(f.b);
        report(find_permanent(f.b, other) != nullptr, name, "the Mother stays");
    }
    {   // +2 and 0.
        fixture f(deck, all);
        const int ugin = f.walker(name, 7);
        const auto hand = f.b.players[0].hand.size();
        report(f.activate(ugin, 1), name, "+2");
        resolve_pending(f.b);
        report(f.life(0) == 23 && f.b.players[0].hand.size() == hand + 1 && f.loyalty(ugin) == 9, name,
               "3 life and a card");
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        report(f.activate(ugin, 2) && pass_pair(f.b), name, "0");
        report(f.b.players[0].mana.colorless == 3 && f.loyalty(ugin) == 9, name, "{C}{C}{C}");
    }
    {   // −11: any number of colorless nonland cards, exiled, then cast free this turn.
        fixture f(deck, all);
        const int ugin = f.walker(name, 11);
        const int sol = put_on_library_top(f.b, 0, f.get("Sol Ring"));
        const int mox = put_on_library_top(f.b, 0, f.get("Mox Jet"));
        const int bear = put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
        const int forest = put_on_library_top(f.b, 0, f.get("Forest"));
        report(f.activate(ugin, 3) && pass_pair(f.b), name, "−11");
        const auto view = library_search_for(f.b, 0);
        const auto offered = [&](int id) {
            return view && std::any_of(view->options.begin(), view->options.end(),
                                       [id](const auto& each) { return each.object_id == id; });
        };
        report(offered(sol) && offered(mox) && !offered(bear) && !offered(forest), name,
               "colorless nonland cards only");
        report(view && choose_library_card(f.b, 0, view->request_id, sol), name, "pick the Sol Ring");
        report(library_search_for(f.b, 0).has_value(), name, "any number: it asks again");
        report(view && choose_library_card(f.b, 0, view->request_id, mox), name, "and the Mox");
        report(view && library_search_for(f.b, 0) && choose_library_card(f.b, 0, view->request_id, std::nullopt), name,
               "then stop");
        const int sol_exiled = f.in_zone(f.b.exile, "Sol Ring");
        const int mox_exiled = f.in_zone(f.b.exile, "Mox Jet");
        report(sol_exiled != 0 && mox_exiled != 0 && f.b.cast_permissions.size() == 2 && !find_permanent(f.b, ugin),
               name, "both exiled, castable");
        f.b.players[0].mana = {};
        report(apply_game_action(f.b, {0, permitted_cast_action{sol_exiled, 0, {}, std::nullopt, {}}}), name,
               "cast the Sol Ring without paying");
        resolve_pending(f.b);
        report(f.first(0, "Sol Ring") != 0, name, "it resolves");
        f.next_upkeep_of(1);
        report(temporary_cast_options(f.b, 0, mox_exiled).empty(), name, "only until end of turn");
    }
}

void test_minsc(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Minsc & Boo, Timeless Heroes";
    const auto yes = [](fixture& f) {
        const auto ask = optional_choice_for(f.b, 0);
        return ask && choose_optional(f.b, 0, ask->request_id, true);
    };
    {   // Enters: you may create Boo.
        fixture f(deck, all);
        report(f.start(0, name, pool_of(0, 0, 0, 1, 1, 2)) > 0 && pass_pair(f.b), name, "cast");
        resolve_pending(f.b);
        report(yes(f), name, "you may create Boo");
        resolve_pending(f.b);
        const int boo = f.first(0, "Boo");
        const auto now = boo ? f.now(boo) : permanent_characteristics{};
        report(boo != 0 && f.object(boo)->source->token && f.object(boo)->source->has_supertype(card_supertype::legendary) &&
                   now.has_subtype("Hamster") && f.power(boo) == 1 && f.object(boo)->source->has_keyword(keyword::trample) &&
                   f.object(boo)->source->has_keyword(keyword::haste) && f.loyalty(f.first(0, name)) == 3,
               name, "a legendary 1/1 red Hamster with trample and haste");
        // At the beginning of your upkeep: another Boo; the legend rule keeps one.
        f.next_upkeep_of(1);
        f.b.players[0].hand.clear();
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        resolve_pending(f.b);
        report(f.b.active_player == 0 && yes(f), name, "your upkeep: you may create Boo");
        resolve_pending(f.b);
        const auto legend = event_choice_for(f.b, 0);
        report(f.count(0, "Boo") == 2 && legend && legend->kind == event_choice_kind::legend_rule &&
                   choose_game_event(f.b, 0, legend->id, 0) && f.count(0, "Boo") == 1,
               name, "the legend rule: only one Boo stays");
    }
    {   // Declined: no token.
        fixture f(deck, all);
        report(f.start(0, name, pool_of(0, 0, 0, 1, 1, 2)) > 0 && pass_pair(f.b), name, "cast again");
        resolve_pending(f.b);
        const auto ask = optional_choice_for(f.b, 0);
        report(ask && choose_optional(f.b, 0, ask->request_id, false), name, "decline");
        resolve_pending(f.b);
        report(f.first(0, "Boo") == 0, name, "no Boo");
    }
    {   // +1: three +1/+1 counters on up to one target creature with trample or haste.
        fixture f(deck, all);
        const int minsc = f.walker(name, 3);
        const int bear = f.field(0, "Grizzly Bear");
        const int charger = f.field(0, "Tusked Charger");
        report(!f.activate(minsc, 1, {at(bear)}), name, "not a creature without trample or haste");
        report(f.activate(minsc, 1, {at(charger)}), name, "+1 at a trampler");
        resolve_pending(f.b);
        report(f.counters(charger, "+1/+1") == 3 && f.loyalty(minsc) == 4, name, "three counters");
        f.next_upkeep_of(0);
        const auto ask = optional_choice_for(f.b, 0);   // the upkeep trigger: no Boo this time
        report(ask && choose_optional(f.b, 0, ask->request_id, false), name, "upkeep: decline Boo");
        resolve_pending(f.b);
        advance_to(f.b, turn_step::main1);
        report(f.activate(minsc, 1, {target{}}), name, "+1 with no target");
        resolve_pending(f.b);
        report(f.loyalty(minsc) == 5, name, "just the loyalty");
    }
    {   // −2: sacrifice a creature; X damage to any target; a Hamster draws X.
        fixture f(deck, all);
        const int minsc = f.walker(name, 3);
        const int charger = f.field(0, "Tusked Charger");
        const int bear = f.field(0, "Grizzly Bear");
        find_permanent(f.b, charger)->counters["+1/+1"] = 1;   // a 6/5
        const auto hand = f.b.players[0].hand.size();
        report(f.activate(minsc, 2) && pass_pair(f.b), name, "−2");
        const auto choice = permanent_choice_for(f.b, 0);
        report(choice && choose_permanents(f.b, 0, choice->request_id, {charger}), name, "sacrifice the Charger");
        report(trigger_choice_player(f.b) == 0 && f.place({player(1)}), name, "when you do: any target");
        resolve_pending(f.b);
        report(f.life(1) == 14 && f.b.players[0].hand.size() == hand && find_permanent(f.b, bear) &&
                   f.loyalty(minsc) == 1,
               name, "6 damage (its last power); not a Hamster: no cards");
    }
    {
        fixture f(deck, all);
        const int minsc = f.walker(name, 3);
        const int boo = f.token(0, "Boo");
        find_permanent(f.b, boo)->counters["+1/+1"] = 3;   // a 4/4
        const int charger = f.field(1, "Tusked Charger");   // 5/4
        const auto hand = f.b.players[0].hand.size();
        // Boo is the only creature you control: it is sacrificed without a choice.
        report(f.activate(minsc, 2) && pass_pair(f.b) && !find_permanent(f.b, boo), name, "−2 sacrifices Boo");
        report(f.place({at(charger)}), name, "at a creature");
        resolve_pending(f.b);
        report(!find_permanent(f.b, charger) && f.b.players[0].hand.size() == hand + 4, name,
               "4 damage kills the Charger and, a Hamster, 4 cards");
    }
    {   // No creature to sacrifice: no reflexive trigger.
        fixture f(deck, all);
        const int minsc = f.walker(name, 3);
        report(f.activate(minsc, 2), name, "−2 with no creature");
        resolve_pending(f.b);
        report(f.b.priority.pending.empty() && f.b.priority.stack.empty() && f.life(1) == 20, name, "nothing happens");
    }
}
void test_nissa(const std::vector<card>& deck, const std::vector<card>& all) {
    const char* name = "Nissa, Who Shakes the World";
    const auto tap = [](fixture& f, int who, int land) {
        engine_detail::grant_priority(f.b, who);
        f.b.players[who].mana = {};
        return activate_mana_ability(f.b, who, land, 0) ? f.b.players[who].mana : mana_pool{};
    };
    {   // Whenever you tap a Forest for mana, add an additional {G}.
        fixture f(deck, all);
        f.walker(name, 5);
        const int forest = f.field(0, "Forest");
        const int mountain = f.field(0, "Mountain");
        const int theirs = f.field(1, "Forest");
        report(tap(f, 0, forest).green == 2, name, "a Forest taps for {G}{G}");
        report(tap(f, 0, mountain).red == 1 && f.b.players[0].mana.total() == 1, name, "a Mountain doesn't");
        report(tap(f, 1, theirs).total() == 1, name, "nor an opponent's Forest");
    }
    {   // +1: three +1/+1 counters on up to one target noncreature land you control; untap it; it
        // becomes a 0/0 Elemental creature with vigilance and haste that's still a land.
        fixture f(deck, all);
        const int nissa = f.walker(name, 5);
        const int forest = f.field(0, "Forest");
        const int bear = f.field(0, "Grizzly Bear");
        const int theirs = f.field(1, "Forest");
        find_permanent(f.b, forest)->tapped = true;
        report(!f.activate(nissa, 1, {at(bear)}) && !f.activate(nissa, 1, {at(theirs)}), name,
               "not a creature, nor an opponent's land");
        report(f.activate(nissa, 1, {at(forest)}), name, "+1 at a tapped Forest");
        resolve_pending(f.b);
        const auto now = f.now(forest);
        report(!f.object(forest)->tapped && f.counters(forest, "+1/+1") == 3 && f.power(forest) == 3 &&
                   f.toughness(forest) == 3 && now.has_type(card_type::creature) && now.has_type(card_type::land) &&
                   now.has_subtype("Forest") && now.has_subtype("Elemental") && now.has_keyword(keyword::vigilance) &&
                   now.has_keyword(keyword::haste) && f.loyalty(nissa) == 6,
               name, "an untapped 3/3 Elemental Forest creature with vigilance and haste");
        report(tap(f, 0, forest).green == 2, name, "it still taps for {G}{G}");
        f.next_upkeep_of(1);
        report(f.now(forest).has_type(card_type::creature) && f.power(forest) == 3, name, "for good");
    }
    {
        fixture f(deck, all);
        const int nissa = f.walker(name, 5);
        report(f.activate(nissa, 1, {target{}}), name, "+1 with no target");
        resolve_pending(f.b);
        report(f.loyalty(nissa) == 6, name, "just the loyalty");
    }
    {   // −8: the emblem, and any number of Forests onto the battlefield tapped.
        fixture f(deck, all);
        const int nissa = f.walker(name, 8);
        const int mountain = f.field(0, "Mountain");
        const int theirs = f.field(1, "Forest");
        const int first = put_on_library_top(f.b, 0, f.get("Forest"));
        const int second = put_on_library_top(f.b, 0, f.get("Forest"));
        const int bear = put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
        report(f.activate(nissa, 2) && pass_pair(f.b), name, "−8");
        const auto view = library_search_for(f.b, 0);
        const auto offered = [&](int id) {
            return view && std::any_of(view->options.begin(), view->options.end(),
                                       [id](const auto& each) { return each.object_id == id; });
        };
        report(offered(first) && offered(second) && !offered(bear), name, "Forest cards only");
        report(view && choose_library_card(f.b, 0, view->request_id, first) &&
                   choose_library_card(f.b, 0, view->request_id, second) &&
                   choose_library_card(f.b, 0, view->request_id, std::nullopt),
               name, "both Forests");
        int forests = 0;
        bool tapped = true;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Forest") {
                ++forests;
                tapped = tapped && each.tapped;
            }
        report(forests == 2 && tapped && !find_permanent(f.b, nissa), name, "onto the battlefield tapped");
        const auto indestructible = [&](int id) { return current_has_keyword(f.b, *f.object(id), keyword::indestructible); };
        report(indestructible(mountain) && !indestructible(theirs), name, "your lands have indestructible");
        const int later = f.field(0, "Mountain");
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        report(indestructible(later) && indestructible(mountain), name, "for the rest of the game, later lands too");
    }
}
}

void run_cube_stage7s_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "cube stage 7 part 6 (lane P): the remaining planeswalkers\n";
    test_oko(deck, all);
    test_tezzeret(deck, all);
    test_ugin(deck, all);
    test_minsc(deck, all);
    test_nissa(deck, all);
}
