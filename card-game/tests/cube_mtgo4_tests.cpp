// Behaviour tests for the MTGO Vintage Cube additions, part 4.
#include "mtgo_support.h"

using namespace mtgo;

namespace {
cost_choice modes_of(std::vector<int> modes) { cost_choice choice; choice.modes = std::move(modes); return choice; }

const card_scenario table[] = {
{"Flame of Anor", SCENARIO {
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring"), bear = f.field(1, "Grizzly Bear");
    const mana_pool mana = pool_of(0, 1, 0, 1, 0, 1);
    report(f.put(0, name, mana, {on(ring), on(bear)}, modes_of({2, 3})) == 0, name, "without a Wizard only one mode");
    report(f.put(0, name, mana, {on(ring)}, modes_of({2})) != 0, name, "one mode");
    f.resolve();
    report(!f.find(ring) && f.find(bear), name, "destroys an artifact");
    fixture g(deck, all);
    const int other = g.field(1, "Sol Ring"), giant = g.field(1, "Grizzly Bear");
    g.field(0, "Soul-Scar Mage");
    g.stock(0, "Forest"); g.stock(0, "Forest");
    report(g.put(0, name, mana, {on_player(0), on(giant)}, modes_of({1, 3})) != 0, name, "with a Wizard two modes");
    const auto before = g.me.hand.size();
    g.resolve();
    report(g.me.hand.size() == before + 2 && !g.find(giant) && g.find(other), name, "two cards and 5 damage");
    report(g.put(0, name, mana, {on_player(0), on(other), on(other)}, modes_of({1, 2, 3})) == 0, name, "never three modes");
}},
{"Soul-Scar Mage", SCENARIO {
    fixture f(deck, all);
    const int mage = f.field(0, name), giant = f.field(1, "Griselbrand"), mine = f.field(0, "Griselbrand");
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(giant)});
    report(f.counters(giant, "-1/-1") == 3 && f.find(giant)->damage_marked == 0 && f.power(giant) == 4, name,
           "a Bolt puts three -1/-1 counters on an opponent's creature");
    report(f.power(mage) == 2, name, "prowess");
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(mine)});
    report(f.counters(mine, "-1/-1") == 0 && f.find(mine)->damage_marked == 3, name, "your own creature is dealt damage");
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    report(f.you.life == 17, name, "players are dealt damage");
    fixture g(deck, all);
    const int attacker = g.field(0, name), wall = g.field(1, "Griselbrand");
    g.attack({attacker});
    advance_to(g.b, turn_step::declare_blockers);
    declare_blockers(g.b, {{wall, attacker}});
    advance_to(g.b, turn_step::end_combat);
    report(g.counters(wall, "-1/-1") == 0, name, "combat damage is damage");
}},
{"Grindstone", SCENARIO {
    fixture f(deck, all);
    const int stone = f.field(0, name);
    f.you.library.clear();
    for (const char* each : {"Forest", "Island", "Sol Ring", "Lightning Bolt", "Brainstorm", "Ponder", "Lightning Bolt", "Tarfire"}) f.stock(1, each);
    report(f.activate(0, stone, 1, pool_of(0, 0, 0, 0, 0, 3), {on_player(1)}), name, "{3}, {T}");
    f.resolve();
    report(f.you.graveyard.size() == 6 && f.you.library.size() == 2, name, "repeats while the two cards share a color, not for colorless ones");
    fixture g(deck, all);
    const int other = g.field(0, name);
    g.you.library.clear();
    for (int i = 0; i < 5; ++i) g.stock(1, "Brainstorm");
    g.activate(0, other, 1, pool_of(0, 0, 0, 0, 0, 3), {on_player(1)});
    g.resolve();
    report(g.you.graveyard.size() == 5 && g.you.library.empty(), name, "a whole library of one color");
}},
{"Jeweled Amulet", SCENARIO {
    fixture f(deck, all);
    const int amulet = f.field(0, name);
    report(!f.make_mana(0, amulet, 1, 0), name, "no mana without a counter");
    report(f.activate(0, amulet, 1, pool_of(0, 1, 0, 0, 0, 0)), name, "{1}, {T}");
    f.resolve();
    report(f.counters(amulet, "charge") == 1 && f.find(amulet)->noted_mana == 2, name, "a charge counter and blue noted");
    f.find(amulet)->tapped = false;
    report(!f.activate(0, amulet, 1, pool_of(0, 1, 0, 0, 0, 0)), name, "not with a charge counter");
    f.me.mana = {};
    report(f.make_mana(0, amulet, 1, 0) && f.me.mana.blue == 1 && f.me.mana.total() == 1, name, "adds the noted type");
    report(f.counters(amulet, "charge") == 0, name, "the counter is removed");
    f.find(amulet)->tapped = false;
    f.activate(0, amulet, 1, pool_of(0, 0, 0, 0, 0, 1));
    f.resolve();
    f.find(amulet)->tapped = false;
    f.me.mana = {};
    report(f.make_mana(0, amulet, 1, 0) && f.me.mana.colorless == 1, name, "the last noted type, colorless too");
}},
{"Den of the Bugbear", SCENARIO {
    for (int others = 0; others < 3; ++others) {
        fixture f(deck, all);
        for (int i = 0; i < others; ++i) f.field(0, "Forest");
        const int id = f.hold(0, name);
        f.play(0, id, {});
        const int land = f.first(0, name);
        report(land && f.find(land)->tapped == (others >= 2), name, "enters tapped only with two or more other lands");
    }
    fixture f(deck, all);
    const int den = f.field(0, name);
    f.next_turn_of(0);
    report(f.activate(0, den, 1, pool_of(0, 0, 0, 1, 0, 3)), name, "{3}{R}");
    f.resolve();
    report(f.power(den) == 3 && f.toughness(den) == 2, name, "a 3/2");
    f.attack({den});
    f.resolve();
    const int token = f.first(0, "Plain Goblin");
    report(token && f.find(token)->tapped && f.find(token)->attacking, name, "a Goblin tapped and attacking");
    report(f.count(0, "Plain Goblin") == 1, name, "the token's own attack makes no other");
    advance_to(f.b, turn_step::end_combat);
    report(f.you.life == 16, name, "3 and 1 damage");
}},
{"Monstrous Rage", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    f.cast(name, pool_of(0, 0, 0, 1, 0, 0), {on(bear)});
    report(f.power(bear) == 5 && f.toughness(bear) == 3 && f.keyword_of(bear, keyword::trample), name, "+2/+0 and the Role's +1/+1 and trample");
    const int first = f.first(0, "Monster");
    f.cast(name, pool_of(0, 0, 0, 1, 0, 0), {on(bear)});
    report(f.count(0, "Monster") == 1 && !f.find(first) && f.power(bear) == 7 && f.toughness(bear) == 3, name, "a second Role replaces the first");
    f.next_turn_of(1);
    report(f.power(bear) == 3 && f.toughness(bear) == 3, name, "the Role stays");
    f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(bear)});
    f.resolve();
    report(!f.find(bear) && f.count(0, "Monster") == 0, name, "the Role goes with the creature");
}},
{"Dark Depths", SCENARIO {
    fixture f(deck, all);
    f.play(0, f.hold(0, name), {});
    const int depths = f.first(0, name);
    report(depths && f.counters(depths, "ice") == 10, name, "ten ice counters");
    f.activate(0, depths, 1, pool_of(0, 0, 0, 0, 0, 3));
    f.resolve();
    report(f.counters(depths, "ice") == 9, name, "{3}: removes one");
    f.find(depths)->counters["ice"] = 1;
    f.activate(0, depths, 1, pool_of(0, 0, 0, 0, 0, 3));
    f.resolve();
    const int lage = f.first(0, "Marit Lage");
    report(!f.find(depths) && lage && f.power(lage) == 20 && f.keyword_of(lage, keyword::flying) &&
               f.keyword_of(lage, keyword::indestructible) && f.count(0, "Marit Lage") == 1, name, "Marit Lage, once");
}},
{"Thespian's Stage", SCENARIO {
    fixture f(deck, all);
    const int stage = f.field(0, name), depths = f.field(0, "Dark Depths");
    f.find(depths)->counters["ice"] = 10;
    report(f.activate(0, stage, 1, pool_of(0, 0, 0, 0, 0, 2), {on(depths)}), name, "{2}, {T}");
    pass_pair(f.b);
    report(f.find(stage) && f.find(stage)->source->card_name == "Dark Depths", name, "a copy of Dark Depths");
    const auto view = event_choice_for(f.b, 0);
    report(view.has_value(), name, "the legend rule asks which to keep");
    if (view)
        for (std::size_t i = 0; i < view->options.size(); ++i)
            if (view->options[i].source_id == stage) { choose_game_event(f.b, 0, view->id, static_cast<int>(i)); break; }
    f.resolve();
    report(f.first(0, "Marit Lage") && !f.find(stage), name, "without ice counters it is sacrificed for Marit Lage");
    fixture g(deck, all);
    const int other = g.field(0, name), forest = g.field(1, "Forest"), mine = g.field(1, "Strip Mine");
    g.activate(0, other, 1, pool_of(0, 0, 0, 0, 0, 2), {on(forest)});
    g.resolve();
    g.next_turn_of(1); g.next_turn_of(0);
    report(g.find(other)->source->card_name == "Forest" && g.make_mana(0, other, 0) && g.me.mana.green == 1, name, "for good, with the land's abilities");
    g.find(other)->tapped = false;
    report(g.activate(0, other, 1, pool_of(0, 0, 0, 0, 0, 2), {on(mine)}), name, "it still has this ability");
    g.resolve();
    report(g.find(other)->source->card_name == "Strip Mine" && g.find(other)->source->activated_abilities.size() == 2, name, "a copy again");
}},
};
}

const std::vector<std::string> cube_mtgo4_cards_with_tests = names_of(table);

void run_cube_mtgo4_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "MTGO Vintage Cube additions, part 4\n";
    run_scenarios(table, deck, all);
}
