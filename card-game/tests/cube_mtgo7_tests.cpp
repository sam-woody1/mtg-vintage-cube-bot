// Behaviour tests for the MTGO Vintage Cube additions, part 7: a planeswalker that is a creature elsewhere, collect
// evidence, gained static abilities, "when it dies this turn" and copies of graveyard cards.
#include "game_actions.h"
#include "mtgo_support.h"

using namespace mtgo;

namespace {
const card_scenario table[] = {
{"Voq, Torchbearer", SCENARIO {
    fixture f(deck, all);
    const int bear = f.bury(1, "Grizzly Bear");
    f.put(0, name, pool_of(0, 0, 1, 0, 0, 3));
    pass_pair(f.b);
    const auto view = zone_choice_for(f.b, 0);
    report(view && choose_zone_replacement(f.b, 0, view->id, 1), name, "a creature card in any graveyard");
    f.resolve();
    const int voq = f.first(0, "Grizzly Bear");
    report(voq && f.power(voq) == 2 && f.keyword_of(voq, keyword::menace) && f.find(voq)->source->has_subtype("Klingon") &&
               f.find(voq)->source->has_subtype("Spy"), name, "a Klingon Spy with menace");
    report(f.in(f.you.graveyard, "Grizzly Bear") == bear, name, "the card stays there");
    fixture g(deck, all);
    g.put(0, name, pool_of(0, 0, 1, 0, 0, 3));
    g.resolve();
    report(g.power(g.first(0, name)) == 4, name, "itself with nothing to copy");
}},
{"Dr. Leonard \"Bones\" McCoy", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int own = f.bury(0, "Grizzly Bear"), bolt = f.bury(0, "Lightning Bolt");
    f.next_turn_of(1);
    report(f.put(0, name, pool_of(0, 0, 0, 0, 2, 1)) != 0, name, "flash");
    pass_pair(f.b);
    const auto choose = [&](fixture& g, int mode, std::vector<target> targets) {
        return apply_game_action(g.b, {0, trigger_action{0, std::move(targets), {}, {mode}}});
    };
    report(!choose(f, 1, {on_card(bolt)}), name, "not an instant card");
    report(choose(f, 1, {on_card(own)}), name, "a permanent card of yours");
    f.resolve();
    report(f.in(f.me.hand, "Grizzly Bear") != 0, name, "back to hand");
    fixture g(deck, all);
    const int theirs = g.field(1, "Grizzly Bear");
    g.put(0, name, pool_of(0, 0, 0, 0, 2, 1));
    pass_pair(g.b);
    const int mccoy = g.first(0, name);
    report(!choose(g, 2, {on(mccoy)}), name, "another creature");
    report(choose(g, 2, {on(theirs)}), name, "up to one other target creature");
    g.resolve();
    g.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(theirs)});
    g.resolve();
    report(g.in(g.you.graveyard, "Grizzly Bear") != 0 && !g.first(1, "Grizzly Bear"), name, "it dies");
    advance_to(g.b, turn_step::end);
    g.resolve();
    const int back = g.first(1, "Grizzly Bear");
    report(back && g.power(back) == 3 && g.counters(back, "+1/+1") == 1, name, "back under its owner's control with a counter");
    (void)bear;
}},
{"Nog, Ambitious Cadet", SCENARIO {
    fixture f(deck, all);
    const int nog = f.field(0, name);
    f.next_turn_of(0);
    f.activate(0, nog, 2, pool_of(0, 0, 0, 0, 0, 3));
    f.resolve();
    report(f.power(nog) == 2 && current_has_subtype(f.b, *f.find(nog), "Rogue"), name, "{3} does nothing for a Rogue");
    report(f.activate(0, nog, 1, pool_of(0, 0, 0, 0, 0, 1)), name, "{1}");
    f.resolve();
    report(f.power(nog) == 3 && f.toughness(nog) == 4 && !current_has_subtype(f.b, *f.find(nog), "Rogue") &&
               current_has_subtype(f.b, *f.find(nog), "Scout"), name, "a 3/4 Scout");
    const int land = f.bury(0, "Forest");
    report(!may_play_lands_from_graveyard(f.b, 0), name, "not yet an Officer");
    f.attack({nog});
    pass_pair(f.b);
    report(library_look_for(f.b, 0) && library_look_for(f.b, 0)->cards.size() == 2, name, "becomes tapped: surveil 2");
    fixture g(deck, all);
    const int cadet = g.field(0, name);
    g.next_turn_of(0);
    g.activate(0, cadet, 1, pool_of(0, 0, 0, 0, 0, 1));
    g.resolve();
    g.activate(0, cadet, 2, pool_of(0, 0, 0, 0, 0, 3));
    g.resolve();
    report(g.power(cadet) == 3 && current_has_subtype(g.b, *g.find(cadet), "Officer"), name, "a 3/4 Officer");
    const int first = g.bury(0, "Forest"), second = g.hold(0, "Island");
    report(may_play_lands_from_graveyard(g.b, 0) && g.play(0, second, {}) && !g.first(0, "Forest"), name, "a land from hand");
    bool played = false;
    for (const auto& each : legal_game_actions(g.b))
        if (const auto* a = std::get_if<graveyard_cast_action>(&each.payload); a && a->object_id == first) {
            played = apply_game_action(g.b, each);
            break;
        }
    report(played && g.first(0, "Forest"), name, "and another from the graveyard");
    (void)land;
}},
{"Grist, the Hunger Tide", SCENARIO {
    fixture f(deck, all);
    const int held = f.hold(0, name);
    const card_ref card = f.me.hand.back().source;
    report(card->has_type(card_type::creature) && card->has_type(card_type::planeswalker) && card->has_subtype("Insect") &&
               card->power == 1, name, "a 1/1 Insect creature card in hand");
    f.next_turn_of(0);
    const int grist_card = f.hold(0, name);
    f.play(0, grist_card, pool_of(0, 0, 1, 0, 1, 1));
    report(f.b.priority.stack.back().source->has_type(card_type::creature), name, "a creature spell");
    f.resolve();
    const int grist = f.first(0, name);
    report(grist && !current_has_type(f.b, *f.find(grist), card_type::creature) && f.counters(grist, "loyalty") == 3 &&
               !current_has_subtype(f.b, *f.find(grist), "Insect"), name, "just a planeswalker on the battlefield");
    f.stock(0, "Forest");
    f.stock(0, name);
    report(f.activate(0, grist, 1), name, "+1");
    f.resolve();
    report(f.count(0, "Black and Green Insect") == 2 && f.counters(grist, "loyalty") == 5 && f.in(f.me.graveyard, "Forest") &&
               f.in(f.me.graveyard, name), name, "an Insect card milled: a counter and again");
    f.bury(0, "Grizzly Bear");
    f.next_turn_of(1);
    f.next_turn_of(0);
    const int life = f.you.life, creatures = static_cast<int>(std::count_if(f.me.graveyard.begin(), f.me.graveyard.end(),
        [](const auto& each) { return each.source->has_type(card_type::creature); }));
    report(creatures >= 2 && f.activate(0, grist, 3), name, "-5");
    f.resolve();
    report(f.you.life == life - creatures - 1 && !f.find(grist), name, "life for each creature card, Grist among them");
    const int dead = f.in(f.me.graveyard, name);
    report(dead != 0, name, "in the graveyard again");
    for (const auto& each : f.me.graveyard)
        if (each.source->card_name == name) report(each.source->has_type(card_type::creature), name, "and a creature card there");
    fixture g(deck, all);
    const int walker = g.field(0, name), bear = g.field(1, "Grizzly Bear"), mine = g.field(0, "Grizzly Bear");
    g.find(walker)->counters["loyalty"] = 3;
    g.next_turn_of(0);
    report(g.activate(0, walker, 2), name, "-2");
    pass_pair(g.b);
    if (optional_choice_for(g.b, 0)) g.answer(0, true);
    if (permanent_choice_for(g.b, 0)) g.pick_permanents(0, {mine});
    report(!g.find(mine) && g.aim(0, {on(bear)}), name, "sacrifice a creature, then a target");
    g.resolve();
    report(!g.find(bear) && g.counters(walker, "loyalty") == 1, name, "destroyed");
    (void)held;
}},
{"Detective's Phoenix", SCENARIO {
    fixture f(deck, all);
    f.next_turn_of(0);
    const int bear = f.field(0, "Grizzly Bear"), phoenix = f.bury(0, name);
    const auto bestow = [&](std::vector<int> exiles) {
        cost_choice choice;
        choice.option = 1;
        choice.exile_ids = std::move(exiles);
        return choice;
    };
    const int two = f.bury(0, "Grizzly Bear"), three = f.bury(0, "Raging Boar");
    report(!f.from_graveyard(0, phoenix, pool_of(0, 0, 0, 1, 0, 0), {on(bear)}, bestow({two, three})), name, "six mana value needed");
    report(!f.from_graveyard(0, phoenix, pool_of(0, 0, 0, 1, 0, 2)), name, "not for its mana cost");
    const int more = f.bury(0, "Grizzly Bear");
    report(!f.from_graveyard(0, phoenix, pool_of(0, 0, 0, 1, 0, 0), {on(bear)}, bestow({two, three, phoenix})), name, "not itself");
    int offered = 0;
    f.me.mana = pool_of(0, 0, 0, 1, 0, 0);
    for (const auto& each : legal_game_actions(f.b))
        if (const auto* a = std::get_if<graveyard_cast_action>(&each.payload)) offered += a->object_id == phoenix;
    report(offered > 0, name, "offered as a legal action");
    report(f.from_graveyard(0, phoenix, pool_of(0, 0, 0, 1, 0, 0), {on(bear)}, bestow({two, three, more})), name, "{R} and evidence");
    f.resolve();
    const int aura = f.first(0, name);
    report(aura && f.find(aura)->attached_to == bear && f.power(bear) == 4 && f.keyword_of(bear, keyword::flying) &&
               f.keyword_of(bear, keyword::haste) && f.b.exile.size() == 3, name, "enchants the creature");
    const int hand = f.put(0, name, pool_of(0, 0, 0, 1, 0, 2));
    f.resolve();
    report(hand != 0 && f.count(0, name) == 2, name, "a creature from hand");
}},
};
}

const std::vector<std::string> cube_mtgo7_cards_with_tests = names_of(table);

void run_cube_mtgo7_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "MTGO Vintage Cube additions, part 7\n";
    run_scenarios(table, deck, all);
}
