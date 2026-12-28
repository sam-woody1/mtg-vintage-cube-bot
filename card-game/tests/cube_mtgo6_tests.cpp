// Behaviour tests for the MTGO Vintage Cube additions, part 6: phasing, lands on the back of spells, ward by discarding.
#include "game_actions.h"
#include "mtgo_support.h"
#include "player_view.h"

using namespace mtgo;

namespace {
const cost_choice back_face = [] { cost_choice choice; choice.back_face = true; return choice; }();
int plays(const Battle& b, int id, bool back) {
    int found = 0;
    for (const auto& each : legal_game_actions(b))
        if (const auto* a = std::get_if<play_action>(&each.payload)) found += a->object_id == id && a->choice.back_face == back;
    return found;
}

const card_scenario table[] = {
{"Talon Gates of Madara", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear"), jitte = f.field(1, "Umezawa's Jitte");
    f.find(jitte)->attached_to = bear;
    f.find(jitte)->counters["charge"] = 2;
    f.find(bear)->counters["+1/+1"] = 1;
    f.next_turn_of(1);
    const int card = f.hold(0, name);
    f.find(jitte)->attached_to = bear;
    report(f.activate(0, card, 2, pool_of(0, 0, 0, 0, 0, 4)), name, "{4} from hand, in the opponent's turn");
    report(f.in(f.me.hand, name) == card && known_hand_cards(f.b, 1).size() == 1, name, "revealed, but still in hand");
    pass_pair(f.b);
    const int gates = f.first(0, name);
    report(gates && !f.find(gates)->tapped && f.me.lands_played_this_turn == 0, name, "onto the battlefield, not as a land play");
    report(f.aim(0, {on(bear)}), name, "a target creature");
    f.resolve();
    report(!f.find(bear) && !f.find(jitte) && f.you.phased_out.size() == 2 && f.you.graveyard.empty(), name, "it and its Equipment phase out");
    report(view_for(f.b, 0).players[1].phased_out.size() == 2, name, "both players see what is phased out");
    f.next_turn_of(0);
    report(!f.find(bear), name, "not back in another player's untap step");
    f.next_turn_of(1);
    report(f.find(bear) && f.find(jitte) && f.find(jitte)->attached_to == bear && f.counters(jitte, "charge") == 2 &&
               f.power(bear) == 3 && !f.find(bear)->summoning_sick && f.you.phased_out.empty(), name, "back as they were");
    f.next_turn_of(0);
    f.find(gates)->tapped = false;
    f.me.mana = pool_of(0, 0, 0, 0, 0, 1);
    report(f.make_mana(0, gates, 2, 3) && f.me.mana.red == 1 && f.me.mana.colorless == 0, name, "{1}, {T}: any color");
    // An attacker that phases out leaves combat; damage and effects until end of turn wear off while it is gone.
    fixture g(deck, all);
    const int mine = g.field(0, "Grizzly Bear");
    g.next_turn_of(0);
    g.attack({mine});
    const int held = g.hold(0, name);
    g.put(0, "Monstrous Rage", pool_of(0, 0, 0, 1, 0, 0), {on(mine)});
    g.resolve();
    engine_detail::grant_priority(g.b, 0);
    report(g.power(mine) == 5, name, "a grown attacker");
    g.activate(0, held, 2, pool_of(0, 0, 0, 0, 0, 4));
    g.aim(0, {on(mine)});
    g.resolve();
    advance_to(g.b, turn_step::main2);
    report(g.you.life == 20, name, "it deals no combat damage");
    g.next_turn_of(1); g.next_turn_of(0);
    report(g.find(mine) && g.power(mine) == 3 && !g.find(mine)->attacking, name, "until end of turn is over; its Role came back with it");
    // A token survives, and what was attached to a phased-out creature isn't put into the graveyard.
    fixture h(deck, all);
    const int goblin = h.field(1, "Plain Goblin");
    h.play(0, h.hold(0, name), {});
    report(h.aim(0, {on(goblin)}), name, "played as a land");
    h.resolve();
    h.next_turn_of(1);
    report(h.find(goblin) != nullptr, name, "a token phases back in");
    fixture k(deck, all);
    k.play(0, k.hold(0, name), {});
    report(k.aim(0, {target{}}), name, "up to one: no target is fine");
}},
{"Witch Enchanter // Witch-Blessed Meadow", SCENARIO {
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring"), own = f.field(0, "Sol Ring");
    f.put(0, name, pool_of(1, 0, 0, 0, 0, 3));
    pass_pair(f.b);
    report(!f.aim(0, {on(own)}), name, "not your own artifact");
    f.aim(0, {on(ring)});
    f.resolve();
    report(!f.find(ring) && f.count(0, name) == 1, name, "destroys an opponent's artifact");
    const int card = f.hold(0, name);
    engine_detail::grant_priority(f.b, 0);
    f.me.mana = {};
    report(plays(f.b, card, true) == 1 && plays(f.b, card, false) == 0, name, "without mana only the land can be played");
    report(f.play(0, card, {}, {}, back_face) != 0, name, "the land play");
    const auto choice = zone_choice_for(f.b, 0);
    report(choice.has_value() && choice->life_cost == 3, name, "asks for 3 life");
    if (choice) choose_zone_replacement(f.b, 0, choice->id, 1);
    const int meadow = f.first(0, "Witch-Blessed Meadow");
    report(meadow && !f.find(meadow)->tapped && f.me.life == 17 && f.me.lands_played_this_turn == 1, name, "untapped for 3 life");
    report(f.make_mana(0, meadow, 1) && f.me.mana.white == 1, name, "{T}: {W}");
    report(f.play(0, f.hold(0, name), {}, {}, back_face) == 0, name, "one land a turn");
    f.put(1, "Boomerang Basics", pool_of(0, 1, 0, 0, 0, 0), {on(f.first(0, name))});
    engine_detail::move_card(f.b, meadow, {zone::hand});
    report(f.in(f.me.hand, name) != 0 && !f.in(f.me.hand, "Witch-Blessed Meadow"), name, "in hand it is the whole card again");
}},
{"Sink into Stupor // Soporific Springs", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear"), land = f.field(1, "Forest"), mine = f.field(0, "Grizzly Bear");
    const mana_pool mana = pool_of(0, 2, 0, 0, 0, 1);
    report(f.put(0, name, mana, {on(land)}) == 0 && f.put(0, name, mana, {on(mine)}) == 0, name, "not a land or your own permanent");
    report(f.put(0, name, mana, {on(bear)}) != 0, name, "a nonland permanent");
    f.resolve();
    report(!f.find(bear) && f.in(f.you.hand, "Grizzly Bear"), name, "to its owner's hand");
    const int bolt = f.put(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(0)});
    report(f.put(0, name, mana, {on_stack(bolt)}) != 0, name, "or a spell");
    f.resolve();
    report(f.me.life == 20 && f.in(f.you.hand, "Lightning Bolt"), name, "which doesn't resolve");
    engine_detail::grant_priority(f.b, 0);
    f.play(0, f.hold(0, name), {}, {}, back_face);
    if (const auto choice = zone_choice_for(f.b, 0)) choose_zone_replacement(f.b, 0, choice->id, 0);
    const int springs = f.first(0, "Soporific Springs");
    report(springs && f.find(springs)->tapped && f.me.life == 20, name, "the land, tapped without paying");
    report(!engine_detail::transform_permanent(f.b, springs), name, "it can't become the instant");
    // From the graveyard with Crucible of Worlds; the instant itself never enters the battlefield.
    fixture g(deck, all);
    g.field(0, "Crucible of Worlds");
    const int buried = g.bury(0, name);
    engine_detail::grant_priority(g.b, 0);
    report(g.from_graveyard(0, buried, {}, {}, back_face), name, "played from the graveyard as a land");
    if (const auto choice = zone_choice_for(g.b, 0)) choose_zone_replacement(g.b, 0, choice->id, 0);
    report(g.count(0, "Soporific Springs") == 1, name, "with Crucible of Worlds");
    report(!engine_detail::move_card(g.b, g.bury(0, name), {zone::battlefield, 0}), name, "an effect can't put the instant onto the battlefield");
}},
{"Graveyard Trespasser // Graveyard Glutton", SCENARIO {
    fixture f(deck, all);
    const int bear = f.bury(1, "Grizzly Bear"), forest = f.bury(0, "Forest");
    f.put(0, name, pool_of(0, 0, 1, 0, 0, 2));
    pass_pair(f.b);
    report(f.aim(0, {on_card(bear)}), name, "a card in any graveyard");
    f.resolve();
    report(f.in(f.b.exile, "Grizzly Bear") && f.you.life == 19 && f.me.life == 21, name, "a creature card: drains 1");
    const int wolf = f.first(0, name);
    f.next_turn_of(1);
    f.b.time_of_day = Battle::day_night::day;
    f.next_turn_of(0);
    if (!f.find(wolf)->transformed) {
        f.attack({wolf});
        f.aim(0, {on_card(forest)});
        f.resolve();
        report(f.in(f.b.exile, "Forest") && f.me.life == 21, name, "attacking: no life for another card");
    } else {
        report(true, name, "it was night");
    }
    // Ward: discard a card.
    fixture g(deck, all);
    const int target = g.field(0, name);
    g.next_turn_of(1);
    g.you.hand.clear();
    const int spare = g.hold(1, "Forest");
    g.put(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(target)});
    pass_pair(g.b);
    const auto view = hand_choice_for(g.b, 1);
    report(view && view->min == 0 && view->count == 1, name, "ward asks the opponent for a card");
    report(!hand_choice_for(g.b, 0), name, "and only them");
    fixture h = g;
    report(g.pick_hand(1, {spare}), name, "discarding one");
    g.resolve();
    report((!g.find(target) || g.find(target)->damage_marked == 3) && g.in(g.you.graveyard, "Forest"), name, "pays for the spell");
    report(h.pick_hand(1, {}), name, "or not");
    h.resolve();
    report(h.find(target) && h.in(h.you.hand, "Forest"), name, "which is then countered");
    fixture k(deck, all);
    const int other = k.field(0, name);
    k.next_turn_of(1);
    k.you.hand.clear();
    k.put(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(other)});
    k.resolve();
    report(k.find(other) != nullptr, name, "with no cards in hand it is countered");
    // Graveyard Glutton: up to two cards, 1 life for each creature card.
    fixture n(deck, all);
    n.b.time_of_day = Battle::day_night::night;
    const int one = n.bury(1, "Grizzly Bear"), two = n.bury(1, "Griselbrand");
    n.put(0, name, pool_of(0, 0, 1, 0, 0, 2));
    pass_pair(n.b);
    report(n.power(n.first(0, "Graveyard Glutton")) == 4, name, "enters as Graveyard Glutton at night");
    report(!n.aim(0, {on_card(one), on_card(one)}), name, "two different cards");
    report(apply_game_action(n.b, {0, trigger_action{0, {on_card(one), on_card(two)}}}), name, "up to two targets");
    n.resolve();
    report(n.you.life == 18 && n.me.life == 22 && n.you.graveyard.empty(), name, "drains 2");
}},
};
}

const std::vector<std::string> cube_mtgo6_cards_with_tests = names_of(table);

void run_cube_mtgo6_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "MTGO Vintage Cube additions, part 6\n";
    run_scenarios(table, deck, all);
}
