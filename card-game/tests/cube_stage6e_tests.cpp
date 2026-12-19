// Behaviour tests for the Stage 6 part 5 cube cards: transforming cards with planeswalker back faces.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "draws.h"
#include "effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage6e_cards_with_tests = {
    "Jace, Vryn's Prodigy // Jace, Telepath Unbound", "Ajani, Nacatl Pariah // Ajani, Nacatl Avenger",
    "Tamiyo, Inquisitive Student // Tamiyo, Seasoned Scholar"};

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

target card_in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int loyalty(int id) const { return counters(id, "loyalty"); }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool has(int id, keyword ability) const {
        return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), ability);
    }
    bool transformed(int id) const { return find_permanent(b, id) && find_permanent(b, id)->transformed; }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // A back face on the battlefield: its front, transformed, with `loyalty` counters.
    int back(const std::string& front, int loyalty) {
        const int id = field(0, front);
        CHECK(engine_detail::transform_permanent(b, id));
        find_permanent(b, id)->counters["loyalty"] = loyalty;
        b.priority.pending.clear();
        return id;
    }
    void fill_graveyard(int who, int count) {
        b.players[who].graveyard.clear();
        for (int i = 0; i < count; ++i) add_to_graveyard(b, who, get("Mountain"));
    }
    // Triggers wait for priority; any with a choice of targets are answered with `targets`.
    void settle(std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, 0);
        for (int i = 0; i < 20; ++i) {
            const int chooser = trigger_choice_player(b);
            if (chooser >= 0 && !targets.empty()) {
                CHECK(choose_trigger(b, chooser, 0, targets));
                continue;
            }
            if (const auto ask = optional_choice_for(b, 0)) {
                CHECK(apply_game_action(b, {0, optional_action{ask->request_id, true}}));
                continue;
            }
            if (b.priority.stack.empty() && b.priority.pending.empty()) break;
            resolve_pending(b);
            engine_detail::grant_priority(b, 0);
        }
    }
};

void test_jace(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Jace, Vryn's Prodigy";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 1, 0, 0, 0, 1)), name, "cast for {1}{U}");
        const int jace = f.first(0, name);
        report(f.power(jace) == 0 && f.toughness(jace) == 2, name, "a 0/2");
        report(!f.activate(0, jace, 1), name, "summoning sick: no {T} ability");
        find_permanent(f.b, jace)->summoning_sick = false;
        // Three cards, then four after the loot: he stays.
        f.fill_graveyard(0, 3);
        f.b.players[0].hand.clear();
        const auto library = f.b.players[0].library.size();
        report(f.activate(0, jace, 1), name, "{T}: loot");
        resolve_pending(f.b);
        report(f.b.players[0].library.size() == library - 1 && f.b.players[0].hand.empty() &&
               f.b.players[0].graveyard.size() == 4 && find_permanent(f.b, jace) && !f.transformed(jace), name,
               "draw, then discard; four cards: no transform");
    }
    {   // Four cards, five after the discard: exiled and returned transformed.
        fixture f(deck, all);
        const int jace = f.field(0, name);
        f.fill_graveyard(0, 4);
        f.b.players[0].hand.clear();
        report(f.activate(0, jace, 1), name, "{T}: loot");
        resolve_pending(f.b);
        const int unbound = f.first(0, "Jace, Telepath Unbound");
        report(unbound > 0 && unbound != jace && f.transformed(unbound) && f.loyalty(unbound) == 5, name,
               "five cards: returns transformed with 5 loyalty");
        report(f.b.players[0].graveyard.size() == 5, name, "Jace himself isn't left in the graveyard");
        // +1: up to one target creature gets -2/-0 until your next turn.
        const int bear = f.field(1, "Grizzly Bear");
        report(f.activate(0, unbound, 1, {at(bear)}), name, "+1");
        resolve_pending(f.b);
        report(f.loyalty(unbound) == 6 && f.power(bear) == 0, name, "-2/-0");
        f.next_upkeep_of(1);
        report(f.power(bear) == 0, name, "through the opponent's turn");
        f.next_upkeep_of(0);
        report(f.power(bear) == 2, name, "until your next turn");
    }
    {   // −3: cast target instant or sorcery card from your graveyard this turn, exiled after.
        fixture f(deck, all);
        const int unbound = f.back("Jace, Vryn's Prodigy", 5);
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        report(!f.activate(0, unbound, 2, {card_in_graveyard(bear)}), name, "-3 needs an instant or sorcery");
        report(f.activate(0, unbound, 2, {card_in_graveyard(bolt)}), name, "-3");
        resolve_pending(f.b);
        report(f.loyalty(unbound) == 2, name, "loyalty 5 - 3");
        const auto options = temporary_cast_options(f.b, 0, bolt);
        report(options.size() == 1, name, "the card may be cast");
        if (!options.empty()) {
            const int life = f.b.players[1].life;
            f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
            report(apply_game_action(f.b, {0, permitted_cast_action{bolt, options.front().id, {player(1)},
                                                                    std::nullopt, {}}}),
                   name, "cast from the graveyard");
            resolve_pending(f.b);
            report(f.b.players[1].life == life - 3 && f.in_zone(f.b.exile, "Lightning Bolt") &&
                   !f.in_zone(f.b.players[0].graveyard, "Lightning Bolt"), name, "then exiled");
        }
    }
    {   // −9: an emblem; each spell you cast mills target opponent five.
        fixture f(deck, all);
        const int unbound = f.back("Jace, Vryn's Prodigy", 9);
        report(f.activate(0, unbound, 3), name, "-9");
        resolve_pending(f.b);
        report(!find_permanent(f.b, unbound) && f.b.emblems.size() == 1, name, "an emblem; Jace is gone");
        const auto library = f.b.players[1].library.size();
        report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "cast a spell");
        f.settle({player(1)});
        report(f.b.players[1].library.size() == library - 5, name, "target opponent mills five");
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0, name, "opponent casts");
        engine_detail::grant_priority(f.b, 1);
        report(trigger_choice_player(f.b) < 0, name, "not for the opponent's spells");
    }
}

void test_tamiyo(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tamiyo, Inquisitive Student";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 1, 0, 0, 0, 0)), name, "cast for {U}");
        const int tamiyo = f.first(0, name);
        report(f.power(tamiyo) == 0 && f.toughness(tamiyo) == 3 && f.has(tamiyo, keyword::flying), name,
               "a 0/3 flier");
        // Whenever she attacks, investigate.
        find_permanent(f.b, tamiyo)->summoning_sick = false;
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {0, attack_action{{tamiyo}}}), name, "attacks");
        f.settle();
        report(f.count(0, "Clue") == 1, name, "investigate");
    }
    {   // When you draw your third card in a turn: exile, return transformed.
        fixture f(deck, all);
        const int tamiyo = f.field(0, name);
        f.b.players[0].cards_drawn_this_turn = 0;
        engine_detail::draw_cards(f.b, 0, 2);
        f.settle();
        report(find_permanent(f.b, tamiyo) && !f.transformed(tamiyo), name, "not on the second card");
        engine_detail::draw_cards(f.b, 1, 3);
        f.settle();
        report(find_permanent(f.b, tamiyo), name, "not on an opponent's third card");
        engine_detail::draw_cards(f.b, 0, 1);
        f.settle();
        const int scholar = f.first(0, "Tamiyo, Seasoned Scholar");
        report(scholar > 0 && scholar != tamiyo && f.loyalty(scholar) == 2, name,
               "the third card: returns transformed with 2 loyalty");
        // +2: until your next turn, an attacking creature of the opponent's gets -1/-0.
        report(f.activate(0, scholar, 1), name, "+2");
        resolve_pending(f.b);
        report(f.loyalty(scholar) == 4, name, "loyalty 2 + 2");
        const int bear = f.field(1, "Grizzly Bear");
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {1, attack_action{{bear}, {}}}), name, "the opponent attacks");
        engine_detail::grant_priority(f.b, 1);
        resolve_pending(f.b);
        report(f.power(bear) == 1, name, "it gets -1/-0");
        f.next_upkeep_of(0);
        report(f.power(bear) == 2 && f.b.turn_triggers.empty(), name, "it ends as your turn begins");
        // Not your own attackers.
        fixture g(deck, all);
        const int scholar2 = g.back("Tamiyo, Inquisitive Student", 2);
        report(g.activate(0, scholar2, 1), name, "+2 again");
        resolve_pending(g.b);
        const int mine = g.field(0, "Grizzly Bear");
        advance_to(g.b, turn_step::declare_attackers);
        report(apply_game_action(g.b, {0, attack_action{{mine}, {}}}), name, "you attack");
        engine_detail::grant_priority(g.b, 0);
        resolve_pending(g.b);
        report(g.power(mine) == 2, name, "your attackers aren't affected");
    }
    for (const bool green : {true, false}) {   // −3: return an instant or sorcery; green adds mana
        fixture f(deck, all);
        const int scholar = f.back("Tamiyo, Inquisitive Student", 3);
        const std::string returned = green ? "Tonic Ration" : "Lightning Bolt";
        const int card = add_to_graveyard(f.b, 0, f.get(returned));
        const int creature = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        report(!f.activate(0, scholar, 2, {card_in_graveyard(creature)}), name, "-3 needs an instant or sorcery");
        report(f.activate(0, scholar, 2, {card_in_graveyard(card)}), name, "-3");
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].hand, returned), name, "returned to hand");
        const auto choice = event_choice_for(f.b, 0);
        report(static_cast<bool>(choice) == green, name, green ? "green: one mana of any color" : "not green: no mana");
        if (choice) {
            CHECK(apply_game_action(f.b, {0, game_event_action{choice->id, 1}}));
            report(f.b.players[0].mana.blue == 1, name, "the chosen color");
        }
    }
    {   // −7: draw half the library, rounded up; no maximum hand size.
        fixture f(deck, all);
        const int scholar = f.back("Tamiyo, Inquisitive Student", 7);
        auto& library = f.b.players[0].library;
        while (library.size() > 11) library.pop_back();
        f.b.players[0].hand.clear();
        report(f.activate(0, scholar, 3), name, "-7");
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == 6 && library.size() == 5, name, "draws 6 of 11");
        report(f.b.players[0].no_max_hand_size, name, "no maximum hand size");
        for (int i = 0; i < 4; ++i) put_in_hand(f.b, 0, f.get("Mountain"));
        advance_to(f.b, turn_step::cleanup);
        report(current_decision(f.b).kind != decision_kind::discard, name, "ten cards at cleanup: no discard");
    }
}

void test_ajani(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ajani, Nacatl Pariah";
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(1, 0, 0, 0, 0, 1)), name, "cast for {1}{W}");
        f.settle();
        const int ajani = f.first(0, name);
        const int cat = f.first(0, "Cat Warrior");
        report(f.power(ajani) == 1 && f.toughness(ajani) == 2, name, "a 1/2");
        report(cat > 0 && f.power(cat) == 2 && f.toughness(cat) == 1, name, "enters: a 2/1 Cat Warrior token");
        // The Cat dies: you may exile Ajani and return him transformed.
        report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(cat)}), name, "the token is dealt 3");
        f.settle();
        const int avenger = f.first(0, "Ajani, Nacatl Avenger");
        report(avenger > 0 && avenger != ajani && f.loyalty(avenger) == 3, name,
               "a Cat died: returns transformed with 3 loyalty");
        const auto colors =
            avenger > 0 ? current_characteristics(f.b, *find_permanent(f.b, avenger)).colors : color_mask{0};
        report(colors == (static_cast<color_mask>(card_color::white) | static_cast<color_mask>(card_color::red)), name,
               "Ajani, Nacatl Avenger is red and white");
    }
    {   // Two Cats die together: one trigger. A non-Cat, an opponent's Cat or Ajani alone: none.
        fixture f(deck, all);
        f.field(0, name);
        const int a = f.field(0, "Cat Warrior");
        const int b = f.field(0, "Cat Warrior");
        engine_detail::move_cards_simultaneously(f.b, {{a, {zone::graveyard}}, {b, {zone::graveyard}}});
        report(f.b.priority.pending.size() == 1, name, "one or more Cats: one trigger");
        fixture g(deck, all);
        g.field(0, name);
        engine_detail::move_card(g.b, g.field(0, "Grizzly Bear"), {zone::graveyard});
        engine_detail::move_card(g.b, g.field(1, "Cat Warrior"), {zone::graveyard});
        report(g.b.priority.pending.empty(), name, "not a non-Cat, not an opponent's Cat");
        fixture h(deck, all);
        const int ajani = h.field(0, name);
        h.field(0, "Cat Warrior");
        engine_detail::move_card(h.b, ajani, {zone::graveyard});
        report(h.b.priority.pending.empty(), name, "not Ajani himself");
        // "You may": declined, he stays.
        fixture d(deck, all);
        const int stays = d.field(0, name);
        engine_detail::move_card(d.b, d.field(0, "Cat Warrior"), {zone::graveyard});
        engine_detail::grant_priority(d.b, 0);
        resolve_pending(d.b);
        const auto ask = optional_choice_for(d.b, 0);
        report(static_cast<bool>(ask), name, "you may exile him");
        if (ask) CHECK(apply_game_action(d.b, {0, optional_action{ask->request_id, false}}));
        resolve_pending(d.b);
        report(find_permanent(d.b, stays) && d.count(0, "Ajani, Nacatl Avenger") == 0, name, "declined: he stays");
    }
    {   // +2: a +1/+1 counter on each Cat you control.
        fixture f(deck, all);
        const int avenger = f.back("Ajani, Nacatl Pariah", 3);
        const int cat = f.field(0, "Cat Warrior");
        const int bear = f.field(0, "Grizzly Bear");
        const int theirs = f.field(1, "Cat Warrior");
        report(f.activate(0, avenger, 1), name, "+2");
        resolve_pending(f.b);
        report(f.loyalty(avenger) == 5 && f.counters(cat, "+1/+1") == 1 && f.counters(bear, "+1/+1") == 0 &&
               f.counters(theirs, "+1/+1") == 0, name, "only your Cats");
    }
    for (const bool red : {true, false}) {   // 0: a Cat; when you do, if another red permanent, damage
        fixture f(deck, all);
        const int avenger = f.back("Ajani, Nacatl Pariah", 3);
        f.field(0, "Grizzly Bear");
        if (red) f.field(0, "Ember Apprentice");
        const int life = f.b.players[1].life;
        report(f.activate(0, avenger, 2), name, "0");
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        report((trigger_choice_player(f.b) == 0) == red, name,
               red ? "the reflexive trigger" : "no other red permanent: it doesn't trigger");
        f.settle({player(1)});
        report(f.count(0, "Cat Warrior") == 1 && f.loyalty(avenger) == 3, name, "a Cat Warrior");
        report(f.b.players[1].life == (red ? life - 3 : life), name,
               red ? "a red permanent: damage equal to your creatures (3)" : "no other red permanent: no damage");
    }
    {   // −4: the opponent keeps an artifact, a creature, an enchantment and a planeswalker.
        fixture f(deck, all);
        const int avenger = f.back("Ajani, Nacatl Pariah", 4);
        const int bear = f.field(1, "Grizzly Bear");
        const int other = f.field(1, "Grizzly Bear");
        const int ledger = f.field(1, "Ruin Ledger");
        const int walker = f.field(1, "Ashen Tactician");
        find_permanent(f.b, walker)->counters["loyalty"] = 3;
        const int land = f.field(1, "Mountain");
        const int mine = f.field(0, "Grizzly Bear");
        report(f.activate(0, avenger, 3), name, "-4");
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        const auto view = permanent_choice_for(f.b, 1);
        report(view && view->purpose == permanent_choice_purpose::keep && view->min == 3, name,
               "the opponent chooses one of each type they can");
        if (view) {
            report(!choose_permanents(f.b, 1, view->request_id, {bear, other, ledger}), name, "not two creatures");
            report(choose_permanents(f.b, 1, view->request_id, {other, ledger, walker}), name, "keep three");
        }
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && find_permanent(f.b, other) && find_permanent(f.b, ledger) &&
               find_permanent(f.b, walker) && find_permanent(f.b, land), name, "sacrifices the rest, not lands");
        report(find_permanent(f.b, mine) && !find_permanent(f.b, avenger), name, "yours stay (Ajani at 0 is gone)");
    }
}
}

void run_cube_stage6e_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 6 part 5\n";
    test_jace(deck, all);
    test_tamiyo(deck, all);
    test_ajani(deck, all);
}
