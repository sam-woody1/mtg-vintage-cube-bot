// Behaviour tests for the MTGO Vintage Cube additions, part 5.
#include "game_actions.h"
#include "mtgo_support.h"

using namespace mtgo;

namespace {
// Answers the pending card choice with this object (0: none).
bool pick_card(fixture& f, int player, int object_id) {
    const auto view = event_choice_for(f.b, player);
    if (!view) return false;
    for (std::size_t i = 0; i < view->options.size(); ++i)
        if (view->options[i].source_id == object_id) return choose_game_event(f.b, player, view->id, static_cast<int>(i));
    return false;
}
template <class Action, class Test>
int listed(const Battle& b, Test test) {
    int found = 0;
    for (const auto& each : legal_game_actions(b))
        if (const auto* action = std::get_if<Action>(&each.payload)) found += test(*action);
    return found;
}

const card_scenario table[] = {
{"Nethergoyf", SCENARIO {
    fixture f(deck, all);
    const int goyf = f.field(0, name);
    f.bury(1, "Lightning Bolt");
    engine_detail::grant_priority(f.b, 0);
    report(!f.find(goyf) || f.power(goyf) == 0, name, "an opponent's graveyard doesn't count");
    fixture g(deck, all);
    const int bolt = g.bury(0, "Lightning Bolt"), forest = g.bury(0, "Forest"), bear = g.bury(0, "Grizzly Bear"),
              ring = g.bury(0, "Sol Ring"), other = g.bury(0, "Lightning Bolt"), card = g.bury(0, name);
    const int second = g.field(0, name);
    report(g.power(second) == 4 && g.toughness(second) == 5, name, "4/5 with four card types in your graveyard");
    const mana_pool mana = pool_of(0, 0, 1, 0, 0, 2);
    cost_choice few, enough, more;
    few.exile_ids = {bolt, forest, bear, other};
    enough.exile_ids = {bolt, forest, bear, ring};
    more.exile_ids = {bolt, forest, bear, ring, other};
    engine_detail::grant_priority(g.b, 0);
    g.me.mana = mana;
    report(listed<graveyard_cast_action>(g.b, [&](const auto& a) { return a.object_id == card && a.choice.exile_ids.size() == 4; }) == 2, name,
           "both smallest sets are listed");
    report(listed<graveyard_cast_action>(g.b, [&](const auto& a) { return a.object_id == card && a.choice.exile_ids.size() == 5; }) == 1, name,
           "and exiling everything");
    report(!g.from_graveyard(0, card, mana, {}, few), name, "three card types are too few");
    fixture h = g;
    report(h.from_graveyard(0, card, mana, {}, more), name, "more cards than needed may be exiled");
    report(g.from_graveyard(0, card, mana, {}, enough), name, "escape for {2}{B}");
    g.resolve();
    report(g.count(0, name) == 2 && g.me.graveyard.size() == 1 && g.power(second) == 1, name, "it escaped");
}},
{"Kinnan, Bonder Prodigy", SCENARIO {
    fixture f(deck, all);
    f.field(0, name);
    const int ring = f.field(0, "Sol Ring"), forest = f.field(0, "Forest"), signet = f.field(0, "Relic of Sauron"), theirs = f.field(1, "Sol Ring");
    report(f.make_mana(0, ring, 0) && f.me.mana.colorless == 3, name, "Sol Ring gives one more");
    report(f.make_mana(0, forest, 0) && f.me.mana.green == 1, name, "a land doesn't");
    f.me.mana = {};
    report(f.make_mana(0, signet, 1, 1), name, "{U}{B} from Relic of Sauron");
    const auto view = event_choice_for(f.b, 0);
    report(view && view->options.size() == 2, name, "asks which of its two types");
    if (view) choose_game_event(f.b, 0, view->id, 1);
    report(f.me.mana.blue == 1 && f.me.mana.black == 2 && priority_player(f.b) == 0, name, "one more black");
    engine_detail::grant_priority(f.b, 1);
    report(f.make_mana(1, theirs, 0) && f.you.mana.colorless == 2, name, "only for you");
    fixture g(deck, all);
    const int kinnan = g.field(0, name);
    g.stock(0, "Forest"); g.stock(0, "Snapcaster Mage"); g.stock(0, "Griselbrand"); g.stock(0, "Forest"); g.stock(0, "Forest");
    report(g.activate(0, kinnan, 1, pool_of(0, 1, 0, 0, 1, 5)), name, "{5}{G}{U}");
    pass_pair(g.b);
    const auto look = library_look_for(g.b, 0);
    report(look && look->cards.size() == 5, name, "looks at five cards");
    library_look_choice human, big;
    if (look)
        for (const auto& each : look->cards) {
            if (each.name == "Snapcaster Mage") human.hand = {each.object_id};
            if (each.name == "Griselbrand") big.hand = {each.object_id};
        }
    if (look) for (const auto& each : look->cards) for (auto* choice : {&human, &big}) if (choice->hand.empty() || choice->hand.front() != each.object_id) choice->bottom.push_back(each.object_id);
    report(!g.look(0, human), name, "not a Human");
    report(g.look(0, big), name, "a non-Human creature");
    g.resolve();
    report(g.count(0, "Griselbrand") == 1, name, "onto the battlefield");
}},
{"Phyrexian Dragon Engine", SCENARIO {
    fixture f(deck, all);
    const int engine = f.bury(0, name);
    f.hold(0, "Forest");
    for (int i = 0; i < 8; ++i) f.stock(0, "Island");
    report(f.activate(0, engine, 2, pool_of(0, 0, 0, 2, 0, 3)), name, "unearth {3}{R}{R}");
    pass_pair(f.b);
    const int dragon = f.first(0, name);
    report(dragon && f.keyword_of(dragon, keyword::haste) && f.keyword_of(dragon, keyword::double_strike), name, "returns with haste");
    pass_pair(f.b);
    report(f.answer(0, true), name, "you may discard your hand");
    report(f.me.hand.size() == 3 && f.in(f.me.graveyard, "Forest"), name, "and draw three cards");
    fixture g = f;
    f.put(0, "Boomerang Basics", pool_of(0, 1, 0, 0, 0, 0), {on(dragon)});
    f.resolve();
    report(!f.find(dragon) && f.in(f.b.exile, name) && !f.in(f.me.hand, name), name, "exiled instead of going to hand");
    advance_to(g.b, turn_step::end);
    g.resolve();
    report(!g.find(dragon) && g.in(g.b.exile, name), name, "exiled at the next end step");
    fixture h(deck, all);
    h.hold(0, "Forest");
    h.put(0, name, pool_of(0, 0, 0, 0, 0, 3));
    h.resolve();
    report(h.count(0, name) == 1 && !optional_choice_for(h.b, 0), name, "no trigger when it was cast");
    fixture k(deck, all);
    k.next_turn_of(1);
    const int card = k.bury(0, name);
    engine_detail::grant_priority(k.b, 0);
    report(!k.activate(0, card, 2, pool_of(0, 0, 0, 2, 0, 3)), name, "unearth only as a sorcery");
}},
{"Overlord of the Balemurk", SCENARIO {
    fixture f(deck, all);
    f.stock(0, "Forest"); f.stock(0, "Forest"); f.stock(0, "Griselbrand"); f.stock(0, name);
    cost_choice impending;
    impending.option = 1;
    report(f.put(0, name, pool_of(0, 0, 1, 0, 0, 1), {}, impending) != 0, name, "impending for {1}{B}");
    pass_pair(f.b);
    const int id = f.first(0, name);
    report(id && f.counters(id, "time") == 5 && !current_has_type(f.b, *f.find(id), card_type::creature) &&
               current_has_type(f.b, *f.find(id), card_type::enchantment), name, "five time counters and no creature");
    pass_pair(f.b);
    const auto view = event_choice_for(f.b, 0);
    report(f.me.graveyard.size() == 4 && view && view->options.size() == 2, name, "mills four; only a non-Avatar creature can return");
    report(pick_card(f, 0, f.in(f.me.graveyard, "Griselbrand")) && f.in(f.me.hand, "Griselbrand"), name, "returns it to hand");
    advance_to(f.b, turn_step::end);
    f.resolve();
    report(f.counters(id, "time") == 4, name, "one fewer at your end step");
    f.next_turn_of(1);
    advance_to(f.b, turn_step::end);
    f.resolve();
    report(f.counters(id, "time") == 4, name, "not at the opponent's");
    f.next_turn_of(0);
    f.find(id)->counters.erase("time");
    report(current_has_type(f.b, *f.find(id), card_type::creature) && f.power(id) == 5, name, "a 5/5 creature once they're gone");
    f.stock(0, "Karn, Scion of Urza");
    report(f.attack({id}), name, "it can attack");
    pass_pair(f.b);
    report(pick_card(f, 0, f.in(f.me.graveyard, "Karn, Scion of Urza")) && f.in(f.me.hand, "Karn, Scion of Urza"), name, "attacking: a planeswalker card");
    fixture g(deck, all);
    g.put(0, name, pool_of(0, 0, 2, 0, 0, 3));
    pass_pair(g.b);
    report(g.power(g.first(0, name)) == 5 && g.counters(g.first(0, name), "time") == 0, name, "a creature at once for its mana cost");
}},
{"Beseech the Mirror", SCENARIO {
    const mana_pool mana = pool_of(0, 0, 3, 0, 0, 1);
    fixture f(deck, all);
    const int ring = f.field(0, "Sol Ring"), bear = f.field(0, "Grizzly Bear");
    f.stock(0, "Forest"); f.stock(0, "Thassa's Oracle"); f.stock(0, "Griselbrand");
    cost_choice bargain, wrong;
    bargain.kicked = wrong.kicked = true;
    bargain.sacrifice_ids = {ring};
    wrong.sacrifice_ids = {bear};
    report(f.put(0, name, mana, {}, wrong) == 0, name, "a creature can't be the bargain");
    const int card = f.in(f.me.hand, name);
    engine_detail::grant_priority(f.b, 0);
    f.me.mana = mana;
    report(listed<play_action>(f.b, [&](const auto& a) { return a.object_id == card && a.choice.kicked; }) == 1 &&
               listed<play_action>(f.b, [&](const auto& a) { return a.object_id == card && !a.choice.kicked; }) == 1, name, "listed with and without bargain");
    report(f.play(0, card, mana, {}, bargain) != 0 && !f.find(ring), name, "sacrifices an artifact");
    fixture g = f, h = f;
    pass_pair(f.b);
    f.search(0, "Thassa's Oracle");
    const int found = f.in(f.b.exile, "Thassa's Oracle");
    report(found && f.b.exile.back().face_down && !may_look_at_exiled(f.b, 1, f.b.exile.back()), name, "exiled face down");
    const auto asked = optional_choice_for(f.b, 0);
    report(asked && asked->cast_object_id == found && f.from_exile(0, found, {}), name, "cast without paying its mana cost");
    f.resolve();
    report(f.count(0, "Thassa's Oracle") == 1 && !f.in(f.me.hand, "Thassa's Oracle"), name, "it is cast");
    pass_pair(g.b);
    g.search(0, "Thassa's Oracle");
    report(g.answer(0, false) && g.in(g.me.hand, "Thassa's Oracle") && g.b.cast_permissions.empty(), name, "or it goes to hand");
    pass_pair(h.b);
    h.search(0, "Griselbrand");
    report(!optional_choice_for(h.b, 0) && h.in(h.me.hand, "Griselbrand"), name, "mana value 8 only goes to hand");
    fixture k(deck, all);
    k.stock(0, "Thassa's Oracle");
    k.put(0, name, mana);
    pass_pair(k.b);
    k.search(0, "Thassa's Oracle");
    report(!optional_choice_for(k.b, 0) && k.in(k.me.hand, "Thassa's Oracle"), name, "not bargained: to hand");
}},
{"Delayed Blast Fireball", SCENARIO {
    fixture f(deck, all);
    const int mine = f.field(0, "Grizzly Bear"), theirs = f.field(1, "Grizzly Bear"), big = f.field(1, "Griselbrand");
    f.cast(name, pool_of(0, 0, 0, 2, 0, 1));
    report(f.find(mine) && !f.find(theirs) && f.you.life == 18 && f.find(big)->damage_marked == 2, name, "2 damage from hand");
    const int card = f.hold(0, name);
    f.me.mana = pool_of(0, 0, 0, 0, 0, 2);
    report(listed<plot_action>(f.b, [&](const auto& a) { return a.object_id == card; }) == 1, name, "foretelling is listed");
    f.put(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(0)});
    engine_detail::grant_priority(f.b, 0);
    f.me.mana = pool_of(0, 0, 0, 0, 0, 2);
    report(apply_game_action(f.b, {0, plot_action{card}}), name, "foretold for {2}, even with a spell on the stack");
    const int exiled = f.in(f.b.exile, name);
    report(exiled && !may_look_at_exiled(f.b, 1, f.b.exile.back()) && may_look_at_exiled(f.b, 0, f.b.exile.back()), name, "face down");
    const mana_pool mana = pool_of(0, 0, 0, 2, 0, 4);
    f.resolve();
    engine_detail::grant_priority(f.b, 0);
    report(!f.from_exile(0, exiled, mana), name, "not on the same turn");
    f.next_turn_of(1);
    engine_detail::grant_priority(f.b, 0);
    report(!f.from_exile(0, exiled, pool_of(0, 0, 0, 2, 0, 1)), name, "not for its mana cost");
    report(f.from_exile(0, exiled, mana), name, "for {4}{R}{R} on a later turn, as an instant");
    f.resolve();
    report(f.you.life == 13 && f.find(big) && f.find(big)->damage_marked == 5 && f.find(mine), name, "5 damage from exile");
    fixture g(deck, all);
    const int held = g.hold(1, name);
    engine_detail::grant_priority(g.b, 1);
    g.you.mana = pool_of(0, 0, 0, 0, 0, 2);
    report(!apply_game_action(g.b, {1, plot_action{held}}), name, "foretell only during your own turn");
}},
};
}

const std::vector<std::string> cube_mtgo5_cards_with_tests = names_of(table);

void run_cube_mtgo5_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "MTGO Vintage Cube additions, part 5\n";
    run_scenarios(table, deck, all);
}
