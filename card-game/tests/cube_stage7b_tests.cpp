// Behaviour tests for the Stage 7 part 1 (batch b) cube cards: Teferi, Hero of Dominaria; Torsten,
// Founder of Benalia; Castle Doom.
#include "continuous_effects.h"
#include "draws.h"
#include "game_actions.h"
#include "library_look.h"
#include "mana_abilities.h"
#include "permanent_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7b_cards_with_tests = {
    "Teferi, Hero of Dominaria", "Torsten, Founder of Benalia", "Castle Doom"};

namespace {
constexpr color_mask white = static_cast<color_mask>(card_color::white);

target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int who, int source, int index, std::vector<target> targets = {},
                  std::vector<int> sacrifices = {}) {
        engine_detail::grant_priority(b, who);
        activation_payment payment;
        payment.choice.sacrifice_ids = std::move(sacrifices);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), payment}});
    }
    int loyalty(int id) const { return counters(id, "loyalty"); }
    bool tapped(int id) const { return find_permanent(b, id) && find_permanent(b, id)->tapped; }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool in_hand(int who, const std::string& name) const {
        const auto& hand = b.players[who].hand;
        return std::any_of(hand.begin(), hand.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // Replaces a library with these cards, listed from the bottom up. Returns their IDs in that order.
    std::vector<int> set_library(int who, const std::vector<std::string>& bottom_up) {
        b.players[who].library.clear();
        std::vector<int> ids;
        for (const auto& name : bottom_up) ids.push_back(put_on_library_top(b, who, get(name)));
        return ids;
    }
};

void test_teferi(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Teferi, Hero of Dominaria";
    {   // +1: draw a card; at the beginning of the next end step, untap up to two lands.
        fixture f(deck, all);
        const card printed = f.get(name);
        report(printed.loyalty == 4 && printed.has_type(card_type::planeswalker) &&
               printed.has_supertype(card_supertype::legendary), name, "a legendary planeswalker with loyalty 4");
        report(!f.cast(name, pool_of(1, 1, 0, 0, 0, 2)), name, "not for four mana");
        report(f.cast(name, pool_of(1, 1, 0, 0, 0, 3)), name, "cast for {3}{W}{U}");
        const int teferi = f.first(0, name);
        report(f.loyalty(teferi) == 4, name, "enters with 4 loyalty");
        const int a = f.field(0, "Mountain");
        const int c = f.field(0, "Mountain");
        const int d = f.field(0, "Mountain");
        const int ring = f.field(0, "Sol Ring");
        const int theirs = f.field(1, "Mountain");
        for (int id : {a, c, d, ring, theirs}) find_permanent(f.b, id)->tapped = true;
        const auto hand = f.b.players[0].hand.size();
        report(f.activate(0, teferi, 1), name, "+1");
        resolve_pending(f.b);
        report(f.loyalty(teferi) == 5 && f.b.players[0].hand.size() == hand + 1, name, "loyalty 5, draws a card");
        report(f.tapped(a) && f.tapped(c) && f.tapped(d), name, "nothing untaps yet");
        advance_to(f.b, turn_step::end);
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        const auto view = permanent_choice_for(f.b, 0);
        report(view && view->purpose == permanent_choice_purpose::untap && view->count == 2 && view->min == 0, name,
               "at the end step: untap up to two");
        if (view) {
            const bool only_lands = std::all_of(view->options.begin(), view->options.end(), [&](const auto& o) {
                return o.object_id == a || o.object_id == c || o.object_id == d || o.object_id == theirs;
            });
            report(only_lands && view->options.size() == 4, name, "any lands, the opponent's too");
            report(!choose_permanents(f.b, 0, view->request_id, {a, c, d}), name, "not three");
            report(!choose_permanents(f.b, 0, view->request_id, {a, ring}), name, "not an artifact");
            report(choose_permanents(f.b, 0, view->request_id, {a, d}), name, "two lands");
        }
        resolve_pending(f.b);
        report(!f.tapped(a) && f.tapped(c) && !f.tapped(d) && f.tapped(ring) && f.tapped(theirs), name,
               "the two chosen lands untap");
        // Only the next end step.
        f.next_upkeep_of(1);
        for (int id : {a, d}) find_permanent(f.b, id)->tapped = true;
        advance_to(f.b, turn_step::end);
        engine_detail::grant_priority(f.b, 1);
        resolve_pending(f.b);
        report(!permanent_choice_for(f.b, 0) && f.tapped(a) && f.tapped(d), name, "not at a later end step");
    }
    {   // −3: target nonland permanent goes into its owner's library third from the top.
        fixture f(deck, all);
        const int teferi = f.field(0, name);
        find_permanent(f.b, teferi)->counters["loyalty"] = 4;
        const int bear = f.field(1, "Grizzly Bear");
        const int land = f.field(1, "Mountain");
        report(!f.activate(0, teferi, 2, {at(land)}), name, "-3 can't target a land");
        report(f.activate(0, teferi, 2, {at(bear)}), name, "-3 on a creature");
        resolve_pending(f.b);
        const auto& library = f.b.players[1].library;
        report(f.loyalty(teferi) == 1 && !find_permanent(f.b, bear), name, "loyalty 1; the creature is gone");
        report(library.size() >= 3 && library[library.size() - 3].source->card_name == "Grizzly Bear" &&
               library[library.size() - 2].source->card_name != "Grizzly Bear", name, "third from the top");
    }
    {   // −8: an emblem; whenever you draw a card, exile target permanent an opponent controls.
        fixture f(deck, all);
        const int teferi = f.field(0, name);
        find_permanent(f.b, teferi)->counters["loyalty"] = 8;
        report(f.activate(0, teferi, 3), name, "-8");
        resolve_pending(f.b);
        report(!find_permanent(f.b, teferi) && f.b.emblems.size() == 1, name, "an emblem; Teferi is gone");
        const int bear = f.field(1, "Grizzly Bear");
        const int land = f.field(1, "Mountain");
        const int mine = f.field(0, "Grizzly Bear");
        engine_detail::draw_cards(f.b, 0, 2);
        engine_detail::grant_priority(f.b, 0);
        report(f.b.priority.pending.size() == 2 && trigger_choice_player(f.b) == 0, name,
               "two cards drawn: two triggers");
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(mine)}}}), name, "not your own permanent");
        report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "an opponent's creature");
        report(apply_game_action(f.b, {0, trigger_action{0, {at(land)}}}), name, "an opponent's land");
        resolve_pending(f.b);
        const auto exiled = [&](const std::string& card_name) {
            return std::any_of(f.b.exile.begin(), f.b.exile.end(),
                               [&](const auto& each) { return each.source->card_name == card_name; });
        };
        report(!find_permanent(f.b, bear) && !find_permanent(f.b, land) && exiled("Grizzly Bear") &&
               exiled("Mountain") && find_permanent(f.b, mine), name, "both exiled");
        f.field(1, "Grizzly Bear");   // a legal target remains
        engine_detail::draw_cards(f.b, 1, 1);
        engine_detail::grant_priority(f.b, 1);
        report(f.b.priority.pending.empty() && f.b.priority.stack.empty(), name, "not when the opponent draws");
    }
}

void test_torsten(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Torsten, Founder of Benalia";
    {
        fixture f(deck, all);
        const card printed = f.get(name);
        report(printed.power == 7 && printed.toughness == 7 && printed.has_supertype(card_supertype::legendary) &&
               printed.has_subtype("Human") && printed.has_subtype("Soldier"), name, "a legendary 7/7 Human Soldier");
        const auto ids = f.set_library(0, {"Divination", "Healing Salve", "Tusked Charger", "Lightning Bolt", "Forest",
                                           "Mountain", "Grizzly Bear", "Divination"});
        f.b.players[0].hand.clear();
        report(!f.cast(name, pool_of(1, 0, 0, 0, 1, 4)), name, "not for six mana");
        f.b.players[0].hand.clear();
        report(f.cast(name, pool_of(1, 0, 0, 0, 1, 5)), name, "cast for {5}{G}{W}");
        resolve_pending(f.b);
        const auto view = library_look_for(f.b, 0);
        report(view && view->cards.size() == 7, name, "enters: the top seven cards");
        if (view) {
            const auto can_take = [&](int id) {
                for (const auto& each : view->cards)
                    if (each.object_id == id) return each.can_take;
                return false;
            };
            report(can_take(ids[2]) && can_take(ids[4]) && can_take(ids[5]) && can_take(ids[6]) &&
                   !can_take(ids[1]) && !can_take(ids[3]) && !can_take(ids[7]), name,
                   "creature and land cards may go to hand");
            library_look_choice bad;
            bad.hand = {ids[3]};
            bad.bottom = {ids[1], ids[2], ids[4], ids[5], ids[6], ids[7]};
            report(!choose_library_look(f.b, 0, view->request_id, bad), name, "not an instant");
            library_look_choice choice;
            choice.hand = {ids[2], ids[4], ids[5], ids[6]};
            choice.bottom = {ids[1], ids[3], ids[7]};
            report(choose_library_look(f.b, 0, view->request_id, choice), name, "any number: all four");
        }
        resolve_pending(f.b);
        const auto& library = f.b.players[0].library;
        report(f.in_hand(0, "Tusked Charger") && f.in_hand(0, "Forest") && f.in_hand(0, "Mountain") &&
               f.in_hand(0, "Grizzly Bear") && f.b.players[0].hand.size() == 4, name, "four cards to hand");
        report(library.size() == 4 && library.back().id == ids[0], name, "the rest on the bottom");
    }
    {   // Any number: none at all.
        fixture f(deck, all);
        f.set_library(0, {"Grizzly Bear", "Forest"});
        f.b.players[0].hand.clear();
        report(f.cast(name, pool_of(1, 0, 0, 0, 1, 5)), name, "cast again");
        resolve_pending(f.b);
        const auto view = library_look_for(f.b, 0);
        report(view && view->cards.size() == 2, name, "fewer than seven: all of them");
        if (view) {
            library_look_choice none;
            for (const auto& each : view->cards) none.bottom.push_back(each.object_id);
            report(choose_library_look(f.b, 0, view->request_id, none), name, "may take none");
        }
        report(f.b.players[0].hand.empty() && f.b.players[0].library.size() == 2, name, "nothing to hand");
    }
    {   // When Torsten dies, seven 1/1 white Soldier tokens.
        fixture f(deck, all);
        const int torsten = f.field(0, name);
        engine_detail::move_card(f.b, torsten, {zone::graveyard});
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        report(f.count(0, "White Soldier") == 7, name, "dies: seven Soldier tokens");
        const int soldier = f.first(0, "White Soldier");
        report(soldier > 0 && f.power(soldier) == 1 && f.toughness(soldier) == 1 &&
               current_characteristics(f.b, *find_permanent(f.b, soldier)).colors == white &&
               find_permanent(f.b, soldier)->source->token, name, "1/1 white tokens");
        fixture g(deck, all);
        engine_detail::move_card(g.b, g.field(0, name), {zone::exile});
        engine_detail::grant_priority(g.b, 0);
        resolve_pending(g.b);
        report(g.count(0, "White Soldier") == 0, name, "exiled: no tokens");
        fixture h(deck, all);
        h.field(0, name);
        engine_detail::move_card(h.b, h.field(0, "Grizzly Bear"), {zone::graveyard});
        engine_detail::grant_priority(h.b, 0);
        resolve_pending(h.b);
        report(h.count(0, "White Soldier") == 0, name, "not another creature dying");
    }
}

void test_castle_doom(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Castle Doom";
    {   // {T}: Add {C}.
        fixture f(deck, all);
        const card printed = f.get(name);
        report(printed.has_type(card_type::land) && printed.types.size() == 1, name, "a land");
        const int castle = f.field(0, name);
        report(activate_mana_ability(f.b, 0, castle, 0, 0) && f.b.players[0].mana.colorless == 1 &&
               f.b.players[0].mana.total() == 1, name, "{T}: add {C}");
        report(!activate_mana_ability(f.b, 0, castle, 1, 0), name, "tapped: no more mana");
    }
    {   // {T}: one mana of any color, only for artifact spells.
        fixture f(deck, all);
        const int castle = f.field(0, name);
        report(activate_mana_ability(f.b, 0, castle, 1, 4), name, "{T}: green");
        const auto& restricted = f.b.players[0].restricted_mana;
        report(restricted.size() == 1 && restricted.front().mana.green == 1 && f.b.players[0].mana.total() == 0, name,
               "restricted mana");
        report(f.tapped(castle), name, "by tapping it");
        report(!play_card(f.b, 0, put_in_hand(f.b, 0, f.get("Healing Salve"))), name, "not a nonartifact spell");
        report(play_card(f.b, 0, put_in_hand(f.b, 0, f.get("Sol Ring"))), name, "an artifact spell ({1})");
        report(f.b.players[0].restricted_mana.empty(), name, "spent");
        fixture g(deck, all);
        const int other = g.field(0, name);
        report(activate_mana_ability(g.b, 0, other, 1, 0), name, "{T}: white");
        report(g.b.players[0].restricted_mana.size() == 1 && g.b.players[0].restricted_mana.front().mana.white == 1,
               name, "white, restricted");
        report(!play_card(g.b, 0, put_in_hand(g.b, 0, g.get("Healing Salve"))), name,
               "white mana, still not for a white instant");
    }
    {   // {3}, {T}, Sacrifice an artifact: a 3/3 Doombot. Sorcery speed.
        fixture f(deck, all);
        const int castle = f.field(0, name);
        const int ring = f.field(0, "Sol Ring");
        const int bear = f.field(0, "Grizzly Bear");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        report(!f.activate(0, castle, 1, {}, {ring}), name, "costs {3}");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
        report(!f.activate(0, castle, 1, {}, {bear}), name, "sacrifice an artifact, not a creature");
        report(!f.activate(0, castle, 1, {}, {castle}), name, "not the land itself");
        // Not with a spell on the stack.
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 3);
        const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 3), {at(bear)});
        report(bolt > 0 && !f.activate(0, castle, 1, {}, {ring}), name, "only as a sorcery");
        resolve_pending(f.b);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
        report(f.activate(0, castle, 1, {}, {ring}) && !find_permanent(f.b, ring) && f.tapped(castle), name,
               "{3}, {T}, sacrifice Sol Ring");
        resolve_pending(f.b);
        const int bot = f.first(0, "Doombot");
        report(bot > 0 && f.power(bot) == 3 && f.toughness(bot) == 3 && find_permanent(f.b, bot)->source->token, name,
               "a 3/3 Doombot token");
        report(f.count(0, "Doombot") == 1, name, "just one");
        if (bot > 0) {
            const permanent& object = *find_permanent(f.b, bot);
            const auto view = current_characteristics(f.b, object);
            report(view.colors == 0 && current_has_type(f.b, object, card_type::artifact) &&
                   current_has_type(f.b, object, card_type::creature) && object.source->has_subtype("Robot") &&
                   object.source->has_subtype("Villain"), name, "a colorless Robot Villain artifact creature");
        }
        // Not on the opponent's turn.
        fixture g(deck, all);
        const int castle2 = g.field(0, name);
        const int ring2 = g.field(0, "Sol Ring");
        g.next_upkeep_of(1);
        advance_to(g.b, turn_step::main1);
        g.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
        report(!g.activate(0, castle2, 1, {}, {ring2}), name, "not on the opponent's turn");
    }
}
}

void run_cube_stage7b_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 1 (batch b)\n";
    test_teferi(deck, all);
    test_torsten(deck, all);
    test_castle_doom(deck, all);
}
