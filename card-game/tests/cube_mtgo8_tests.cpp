// Behaviour tests for the MTGO Vintage Cube additions, part 8: everything one color more, abilities an Equipment gives,
// emerge, and an exiled card that can be copied.
#include "game_actions.h"
#include "mana_abilities.h"
#include "static_abilities.h"
#include "mtgo_support.h"

using namespace mtgo;

namespace {
bool choose_zone(Battle& b, int player, int option) {
    const auto view = zone_choice_for(b, player);
    return view && choose_zone_replacement(b, player, view->id, option);
}
template <class A>
int offers(const Battle& b, int id) {
    int found = 0;
    for (const auto& each : legal_game_actions(b))
        if (const auto* a = std::get_if<A>(&each.payload)) found += a->object_id == id;
    return found;
}
// Casts the card an ability is asking about, for `pool`.
bool cast_offered(fixture& f, int player, const mana_pool& pool, std::vector<target> targets = {}) {
    const auto view = optional_choice_for(f.b, player);
    if (!view || view->cast_object_id == 0) return false;
    f.b.players[player].mana = pool;
    return cast_during_resolution(f.b, player, view->cast_object_id, targets);
}

const card_scenario table[] = {
{"Astrologian's Planisphere", SCENARIO {
    fixture f(deck, all);
    f.next_turn_of(0);
    f.put(0, name, pool_of(0, 1, 0, 0, 0, 1));
    f.resolve();
    const int hero = f.first(0, "Hero"), sphere = f.first(0, name);
    report(hero && f.find(sphere)->attached_to == hero && f.power(hero) == 1, name, "job select: a Hero with it attached");
    report(current_has_subtype(f.b, *f.find(hero), "Wizard") && current_has_subtype(f.b, *f.find(hero), "Hero"), name, "also a Wizard");
    f.put(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    f.resolve();
    report(f.counters(hero, "+1/+1") == 0, name, "not for a creature spell");
    f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    f.resolve();
    report(f.counters(hero, "+1/+1") == 1, name, "for a noncreature spell");
    for (int i = 0; i < 4; ++i) f.stock(0, "Forest");
    const int drawn = f.me.cards_drawn_this_turn;
    engine_detail::draw_cards(f.b, 0, 2 - drawn);
    f.resolve();
    report(f.counters(hero, "+1/+1") == 1, name, "not for the second card");
    engine_detail::draw_cards(f.b, 0, 1);
    engine_detail::grant_priority(f.b, 0);
    f.resolve();
    report(f.counters(hero, "+1/+1") == 2, name, "for the third card drawn");
    engine_detail::draw_cards(f.b, 0, 1);
    engine_detail::grant_priority(f.b, 0);
    f.resolve();
    report(f.counters(hero, "+1/+1") == 2, name, "and not the fourth");
    const int bear = f.first(0, "Grizzly Bear");
    report(f.activate(0, sphere, 1, pool_of(0, 0, 0, 0, 0, 2), {on(bear)}), name, "equip {2}");
    f.resolve();
    report(current_has_subtype(f.b, *f.find(bear), "Wizard") && !current_has_subtype(f.b, *f.find(hero), "Wizard"), name, "the Bear is the Wizard now");
}},
{"Crabomination", SCENARIO {
    fixture f(deck, all);
    f.next_turn_of(0);
    const int rock = f.field(0, "Mind Stone"), bear = f.field(0, "Grizzly Bear");
    f.stock(1, "Forest");
    f.bury(1, "Lightning Bolt");
    f.you.hand.clear();
    f.hold(1, "Ancestral Recall");
    cost_choice emerge;
    emerge.option = 1;
    emerge.sacrifice_ids = {bear};
    report(f.put(0, name, pool_of(0, 0, 2, 0, 0, 5), {}, emerge) == 0, name, "emerge from an artifact only");
    emerge.sacrifice_ids = {rock};
    const int card = f.in(f.me.hand, name);
    f.me.mana = pool_of(0, 0, 2, 0, 0, 2);
    report(offers<play_action>(f.b, card) == 0, name, "{5}{B}{B} less the Stone's mana value");
    f.me.mana = pool_of(0, 0, 2, 0, 0, 3);
    report(offers<play_action>(f.b, card) > 0, name, "offered with {3}{B}{B}");
    report(f.play(0, card, pool_of(0, 0, 2, 0, 0, 3), {}, emerge) != 0 && !f.find(rock), name, "the Stone is sacrificed");
    pass_pair(f.b);
    report(f.aim(0, {on_player(1)}) || trigger_choice_player(f.b) < 0, name, "target opponent");
    if (!library_look_for(f.b, 0) && f.b.priority.stack.size()) pass_pair(f.b);
    report(f.b.exile.size() == 3 && f.you.hand.empty() && f.you.graveyard.empty(), name, "one from each place");
    const auto view = event_choice_for(f.b, 0);
    report(view && view->options.size() == 3, name, "none, or one of two spells");
    int recall = -1;
    for (std::size_t i = 0; view && i < view->options.size(); ++i)
        if (view->options[i].description.find("Ancestral Recall") == 0) recall = static_cast<int>(i);
    report(recall > 0 && choose_game_event(f.b, 0, view->id, recall), name, "one of them");
    const auto hand = f.me.hand.size();
    report(cast_offered(f, 0, {}, {on_player(0)}), name, "without paying its mana cost");
    f.resolve();
    report(f.me.hand.size() == hand + 3 && f.b.exile.size() == 2 && f.amount(f.you.graveyard, "Ancestral Recall") == 1, name, "cast; the others stay exiled");
}},
{"Painter's Servant", SCENARIO {
    fixture f(deck, all);
    f.next_turn_of(0);
    const int bear = f.field(1, "Grizzly Bear"), land = f.field(0, "Forest");
    f.put(0, name, pool_of(0, 0, 0, 0, 0, 2));
    pass_pair(f.b);
    const auto view = zone_choice_for(f.b, 0);
    report(view && view->options.size() == 5 && view->options[1].source_name == "blue", name, "choose a color");
    report(choose_zone(f.b, 0, 1), name, "blue");
    f.resolve();
    const int servant = f.first(0, name);
    const auto colors = [&](int id) { return current_characteristics(f.b, *f.find(id)).colors; };
    report(servant && colors(servant) == 2 && colors(land) == 2 && colors(bear) == (2 | 16), name, "permanents are blue too");
    const int force = f.hold(1, "Force of Will"), pitch = f.hold(1, "Lightning Bolt");
    f.put(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    const int spell = f.b.priority.stack.back().id;
    pass_priority(f.b, 0);
    cost_choice choice;
    choice.option = 1;
    choice.pitch_ids = {pitch};
    report(f.play(1, force, {}, {on_stack(spell)}, choice) != 0, name, "a Lightning Bolt in hand is a blue card");
    f.resolve();
    report(f.count(0, "Grizzly Bear") == 0, name, "countered");
    fixture g(deck, all);
    g.next_turn_of(0);
    const int will = g.hold(1, "Force of Will"), bolt = g.hold(1, "Lightning Bolt");
    g.put(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    const int other = g.b.priority.stack.back().id;
    pass_priority(g.b, 0);
    choice.pitch_ids = {bolt};
    report(g.play(1, will, {}, {on_stack(other)}, choice) == 0, name, "but not without the Servant");
}},
{"Q, Stacking the Deck", SCENARIO {
    fixture f(deck, all);
    f.next_turn_of(0);
    f.me.library.clear();
    f.me.hand.clear();
    f.stock(0, "Lightning Bolt");
    f.stock(0, "Forest");
    f.put(0, name, pool_of(0, 0, 0, 2, 0, 2));
    f.resolve();
    const int bolt = f.in(f.b.exile, "Lightning Bolt");
    report(bolt != 0 && f.me.library.size() + f.b.exile.size() == 2, name, "exiles until a nonland card");
    report(offers<activate_action>(f.b, bolt) == 0, name, "a card from hand is the cost");
    const int first = f.hold(0, "Forest"), second = f.hold(0, "Island");
    engine_detail::grant_priority(f.b, 0);
    report(offers<activate_action>(f.b, bolt) == 2, name, "offered with each card in hand");
    cost_choice cost;
    cost.pitch_ids = {first};
    report(f.activate(0, bolt, 1, {}, {}, cost) && f.in(f.b.exile, "Forest"), name, "exile a card from hand");
    pass_pair(f.b);
    report(!cast_offered(f, 0, {}, {on_player(1)}), name, "the copy costs its mana");
    report(cast_offered(f, 0, pool_of(0, 0, 0, 1, 0, 0), {on_player(1)}), name, "cast the copy");
    f.resolve();
    report(f.you.life == 17 && f.in(f.b.exile, "Lightning Bolt") == bolt && f.amount(f.b.exile, "Lightning Bolt") == 1 &&
               f.amount(f.me.graveyard, "Lightning Bolt") == 0, name, "3 damage; the card stays and the copy is gone");
    cost.pitch_ids = {second};
    f.activate(0, bolt, 1, {}, {}, cost);
    pass_pair(f.b);
    report(f.answer(0, false), name, "or don't cast it");
    f.resolve();
    report(f.amount(f.b.exile, "Lightning Bolt") == 1 && f.you.life == 17, name, "nothing is left of it");
    f.next_turn_of(1);
    f.hold(0, "Island");
    engine_detail::grant_priority(f.b, 0);
    report(offers<activate_action>(f.b, bolt) == 0, name, "only during your turn");
    // A permanent card: the copy becomes a token.
    fixture g(deck, all);
    g.next_turn_of(0);
    g.me.library.clear();
    g.stock(0, "Walking Ballista");
    g.put(0, name, pool_of(0, 0, 0, 2, 0, 2));
    g.resolve();
    cost.pitch_ids = {g.hold(0, "Forest")};
    report(g.activate(0, g.in(g.b.exile, "Walking Ballista"), 1, {}, {}, cost), name, "a creature card");
    pass_pair(g.b);
    const auto view = optional_choice_for(g.b, 0);
    cost_choice x;
    x.x = 2;
    g.me.mana = pool_of(0, 0, 0, 0, 0, 4);
    report(view && cast_during_resolution(g.b, 0, view->cast_object_id, {}, std::nullopt, 0, x), name, "cast with X 2");
    g.resolve();
    const int token = g.first(0, "Walking Ballista");
    report(token && g.find(token)->source->token && g.counters(token, "+1/+1") == 2, name, "a token with two counters");
}},
{"Agatha's Soul Cauldron", SCENARIO {
    fixture f(deck, all);
    f.next_turn_of(0);
    const int cauldron = f.field(0, name), bear = f.field(0, "Grizzly Bear"), other = f.field(0, "Raging Boar");
    const auto lent = [&](int id, const std::string& from, int own) {
        for (const auto& each : lent_abilities(f.b, *f.find(id)))
            if (each.source->card_name == from && each.own_index == own) return each.index;
        return 0;
    };
    const auto exile_with = [&](const std::string& card, int on_whom) {
        f.find(cauldron)->tapped = false;
        return f.activate(0, cauldron, 1, {}, {on_card(f.bury(1, card))}) && (on_whom == 0 || f.aim(0, {on(on_whom)}));
    };
    report(exile_with("Lightning Bolt", 0), name, "exile any card");
    f.resolve();
    report(f.in(f.b.exile, "Lightning Bolt") && f.counters(bear, "+1/+1") == 0, name, "a noncreature card gives no counter");
    report(exile_with("Walking Ballista", bear), name, "a creature card: target creature you control");
    f.resolve();
    report(f.counters(bear, "+1/+1") == 1 && f.counters(other, "+1/+1") == 0, name, "a +1/+1 counter");
    const int grow = lent(bear, "Walking Ballista", 1), ping = lent(bear, "Walking Ballista", 2);
    report(grow && ping && !lent(other, "Walking Ballista", 1), name, "it has the Ballista's abilities; one without a counter doesn't");
    report(!f.activate(0, other, ping, {}, {on_player(1)}), name, "which can't use them");
    report(f.activate(0, bear, grow, pool_of(4, 0, 0, 0, 0, 0)), name, "{4}: a counter");
    f.resolve();
    report(f.counters(bear, "+1/+1") == 2, name, "on the Bear");
    engine_detail::grant_priority(f.b, 0);
    report(offers<activate_action>(f.b, bear) > 0, name, "offered among the legal actions");
    report(f.activate(0, bear, ping, {}, {on_player(1)}) && f.counters(bear, "+1/+1") == 1, name, "remove a counter");
    f.resolve();
    report(f.you.life == 19, name, "1 damage");
    exile_with("Birds of Paradise", other);
    f.resolve();
    f.find(bear)->summoning_sick = f.find(other)->summoning_sick = false;
    f.me.mana = {};
    int birds = -1;
    for (const auto& each : mana_abilities_of(f.b, *f.find(bear)))
        if (each.index >= lent_ability_base) birds = each.index;
    report(birds > 0 && f.make_mana(0, bear, birds, 1) && f.me.mana.blue == 1 && f.find(bear)->tapped, name, "mana abilities too");
    report(lent(other, "Walking Ballista", 2) != 0, name, "all of the exiled cards' abilities");
    const int mystic = f.field(0, "Stoneforge Mystic");
    f.find(mystic)->summoning_sick = false;
    f.hold(0, "Sword of the Meek");
    report(f.activate(0, mystic, 2, pool_of(0, 2, 0, 0, 0, 0)), name, "{U}{U} pays {1}{W} for a creature's ability");
    f.resolve();
    const int stone = f.field(0, name);
    f.find(cauldron)->counters.clear();
    engine_detail::move_card(f.b, cauldron, zone_destination{zone::graveyard});
    report(stone && lent_abilities(f.b, *f.find(bear)).empty(), name, "nothing once the Cauldron is gone, nor from another one");
}},
};
}

const std::vector<std::string> cube_mtgo8_cards_with_tests = names_of(table);

void run_cube_mtgo8_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "MTGO Vintage Cube additions, part 8\n";
    run_scenarios(table, deck, all);
}
