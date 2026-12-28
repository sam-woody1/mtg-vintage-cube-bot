// Behaviour tests for the MTGO Vintage Cube additions, part 1: cards written with the rules the engine had.
#include "mtgo_support.h"

using namespace mtgo;

namespace {
const card_scenario table[] = {
{"Damn", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear"), other = f.field(1, "Grizzly Bear"), mine = f.field(0, "Grizzly Bear");
    report(f.cast(name, pool_of(0, 0, 2, 0, 0, 0), {on(bear)}) && !f.find(bear) && f.find(other), name, "destroys the target only");
    cost_choice overload;
    overload.option = 1;
    report(f.put(0, name, pool_of(2, 0, 0, 0, 0, 2), {}, overload) > 0, name, "overload for {2}{W}{W}, without a target");
    f.resolve();
    report(!f.find(other) && !f.find(mine), name, "destroys each creature");
}},
{"Erode", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    f.stock(1, "Forest");
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {on(bear)}) && !f.find(bear), name, "destroys a creature");
    report(!optional_choice_for(f.b, 0) && f.answer(1, true) && f.search(1, "Forest"), name, "its controller may search");
    const int forest = f.first(1, "Forest");
    report(forest && f.find(forest)->tapped, name, "a basic land, tapped");
    const int land = f.field(1, "Mountain");
    report(!f.put(0, name, pool_of(1, 0, 0, 0, 0, 0), {on(land)}), name, "a land isn't a legal target");
    const int walker = f.field(1, "Jace, the Mind Sculptor");
    f.find(walker)->counters["loyalty"] = 3;
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {on(walker)}) && !f.find(walker) && f.answer(1, false), name, "a planeswalker; it may decline");
}},
{"Mana Tithe", SCENARIO {
    fixture f(deck, all);
    const int bolt = f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    pass_priority(f.b, 0);
    report(f.put(1, name, pool_of(1, 0, 0, 0, 0, 0), {on_stack(bolt)}) > 0, name, "targets a spell");
    f.resolve();
    report(f.pay(0, false), name, "asks its controller for {1}");
    f.resolve();
    report(f.b.priority.stack.empty() && f.you.life == 20 && f.in(f.me.graveyard, "Lightning Bolt"), name, "countered: {1} wasn't paid");
}},
{"Consider", SCENARIO {
    fixture f(deck, all);
    f.stock(0, "Black Lotus");
    const int top = f.stock(0, "Grizzly Bear");
    report(f.cast(name, pool_of(0, 1, 0, 0, 0, 0)) && f.look(0, {{}, {}, {top}, {}}), name, "surveil 1: into the graveyard");
    report(f.in(f.me.graveyard, "Grizzly Bear") && f.in(f.me.hand, "Black Lotus"), name, "then draw the next card");
}},
{"Ledger Shredder", SCENARIO {
    fixture f(deck, all);
    const int bird = f.field(0, name);
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    report(!hand_choice_for(f.b, 0), name, "nothing for the first spell");
    const auto hand = f.me.hand.size();
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    const int bear = f.hold(0, "Grizzly Bear");
    report(f.me.hand.size() == hand + 2 && f.pick_hand(0, {bear}), name, "the second spell: draws, then discards");
    f.resolve();
    report(f.counters(bird, "+1/+1") == 1 && f.keyword_of(bird, keyword::flying), name, "a +1/+1 counter for a nonland card");
    // An opponent's second spell too, and a land discarded gives no counter.
    set_hand(f.b, 0, {});
    f.put(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(0)});
    f.resolve();
    f.stock(0, "Forest");
    f.put(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(0)});
    f.resolve();
    report(f.in(f.me.graveyard, "Forest") && f.counters(bird, "+1/+1") == 1, name, "an opponent's second spell; a land gives none");
}},
{"Mental Note", SCENARIO {
    fixture f(deck, all);
    f.stock(0, "Black Lotus"); f.stock(0, "Forest"); f.stock(0, "Grizzly Bear");
    report(f.cast(name, pool_of(0, 1, 0, 0, 0, 0)) && f.in(f.me.graveyard, "Forest") && f.in(f.me.graveyard, "Grizzly Bear") &&
               f.in(f.me.hand, "Black Lotus"), name, "mills two, then draws");
}},
{"Thought Scour", SCENARIO {
    fixture f(deck, all);
    const auto library = f.you.library.size(), hand = f.me.hand.size();
    report(f.cast(name, pool_of(0, 1, 0, 0, 0, 0), {on_player(1)}) && f.you.library.size() == library - 2 && f.you.graveyard.size() == 2 &&
               f.me.hand.size() == hand + 1, name, "target player mills two and you draw");
}},
{"Treasure Cruise", SCENARIO {
    fixture f(deck, all);
    cost_choice delve;
    for (int i = 0; i < 7; ++i) delve.delve_ids.push_back(f.bury(0, "Forest"));
    const auto hand = f.me.hand.size();
    report(f.put(0, name, pool_of(0, 1, 0, 0, 0, 0), {}, delve) > 0, name, "delve seven pays {7}");
    f.resolve();
    report(f.me.hand.size() == hand + 3 && f.b.exile.size() == 7, name, "draws three; the cards are exiled");
    report(!f.put(0, name, pool_of(0, 7, 0, 0, 0, 0)), name, "seven mana without delve isn't enough");
}},
{"Armus, Skin of Evil", SCENARIO {
    fixture f(deck, all);
    const int armus = f.field(0, name);
    set_hand(f.b, 1, {f.get("Forest"), f.get("Forest"), f.get("Forest")});
    report(f.keyword_of(armus, keyword::menace), name, "menace");
    advance_to(f.b, turn_step::end);
    report(f.aim(0, {on_player(1)}), name, "at your end step, target opponent");
    f.resolve();
    const auto view = hand_choice_for(f.b, 1);
    report(view && view->min == 2 && f.pick_hand(1, {view->cards[0].object_id, view->cards[1].object_id}) && f.you.hand.size() == 1, name,
           "discards two of their choice");
    fixture g(deck, all);
    const int bear = g.field(1, "Grizzly Bear"), card = g.hold(0, name);
    report(g.activate(0, card, 1, pool_of(0, 0, 1, 0, 0, 2), {on(bear)}) && g.in(g.me.graveyard, name), name, "discarded from hand as a cost");
    g.resolve();
    report(!g.find(bear), name, "-4/-4");
}},
{"Bloodchief's Thirst", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear"), big = f.field(1, "Primeval Titan");
    report(!f.put(0, name, pool_of(0, 0, 1, 0, 0, 0), {on(big)}), name, "not mana value 6 unkicked");
    cost_choice plain;
    plain.modes = {1};
    report(!f.put(0, name, pool_of(0, 0, 1, 0, 0, 0), {on(big)}, plain) &&
           f.put(0, name, pool_of(0, 0, 1, 0, 0, 0), {on(bear)}, plain) > 0, name, "mana value 2");
    f.resolve();
    report(!f.find(bear), name, "destroys it");
    cost_choice kicked;
    kicked.kicked = true;
    kicked.modes = {2};
    report(f.put(0, name, pool_of(0, 0, 2, 0, 0, 2), {on(big)}, kicked) > 0, name, "kicked for {2}{B}: any creature or planeswalker");
    f.resolve();
    report(!f.find(big), name, "destroyed");
}},
{"Damnation", SCENARIO {
    fixture f(deck, all);
    const int a = f.field(0, "Grizzly Bear"), c = f.field(1, "Primeval Titan"), d = f.field(1, "Memnarch, the Warden");
    report(f.cast(name, pool_of(0, 0, 2, 0, 0, 2)) && !f.find(a) && !f.find(c) && f.find(d), name, "all creatures but an indestructible one");
}},
{"Harvester of Misery", SCENARIO {
    fixture f(deck, all);
    const int mine = f.field(0, "Grizzly Bear"), big = f.field(1, "Primeval Titan");
    report(f.cast(name, pool_of(0, 0, 2, 0, 0, 3)), name, "cast");
    const int harvester = f.first(0, name);
    report(!f.find(mine) && f.power(big) == 4 && f.power(harvester) == 5 && f.toughness(harvester) == 4, name, "each other creature gets -2/-2");
    const int card = f.hold(0, name);
    report(f.activate(0, card, 1, pool_of(0, 0, 1, 0, 0, 1), {on(big)}), name, "discard it for {1}{B}");
    f.resolve();
    report(f.toughness(big) == 2 && f.in(f.me.graveyard, name), name, "-2/-2 more");
}},
{"Infernal Grasp", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    report(f.cast(name, pool_of(0, 0, 1, 0, 0, 1), {on(bear)}) && !f.find(bear) && f.me.life == 18, name, "destroys it; you lose 2 life");
}},
{"Iron-Shield Elf", SCENARIO {
    fixture f(deck, all);
    const int elf = f.field(0, name), card = f.hold(0, "Forest");
    cost_choice discard;
    discard.discard_ids = {card};
    report(f.activate(0, elf, 1, {}, {}, discard) && f.in(f.me.graveyard, "Forest"), name, "discard a card");
    f.resolve();
    report(f.keyword_of(elf, keyword::indestructible) && f.find(elf)->tapped, name, "indestructible and tapped");
}},
{"Salt Vampire", SCENARIO {
    fixture f(deck, all);
    const auto ids = set_hand(f.b, 1, {f.get("Forest"), f.get("Lightning Bolt"), f.get("Black Lotus")});
    f.stock(1, "Grizzly Bear");
    report(f.put(0, name, pool_of(0, 0, 1, 0, 0, 1)) && f.aim(0, {on_player(1)}), name, "enters: target opponent");
    f.resolve();
    report(f.answer(0, true) && !f.pick_hand(0, {ids[0]}) && f.pick_hand(0, {ids[1]}), name, "you choose a nonland card");
    f.resolve();
    report(f.in(f.b.exile, "Lightning Bolt") && f.in(f.you.hand, "Grizzly Bear"), name, "exiled, and they draw a card");
    set_hand(f.b, 1, {f.get("Lightning Bolt")});
    f.put(0, name, pool_of(0, 0, 1, 0, 0, 1));
    f.aim(0, {on_player(1)});
    f.resolve();
    report(f.answer(0, false), name, "you may choose nothing");
    f.resolve();
    report(f.you.hand.size() == 1, name, "then they don't draw");
    set_hand(f.b, 1, {f.get("Forest")});
    f.put(0, name, pool_of(0, 0, 1, 0, 0, 1));
    f.aim(0, {on_player(1)});
    f.resolve();
    report(!f.answer(0, true) && f.you.hand.size() == 1, name, "nor with no nonland card to choose");
}},
{"Fireblast", SCENARIO {
    fixture f(deck, all);
    cost_choice sacrifice;
    sacrifice.option = 1;
    sacrifice.sacrifice_ids = {f.field(0, "Mountain"), f.field(0, "Forest")};
    report(!f.put(0, name, {}, {on_player(1)}, sacrifice), name, "a Forest won't do");
    sacrifice.sacrifice_ids[1] = f.field(0, "Mountain");
    report(f.put(0, name, {}, {on_player(1)}, sacrifice) > 0 && f.count(0, "Mountain") == 0, name, "sacrifice two Mountains instead of mana");
    f.resolve();
    report(f.you.life == 16, name, "4 damage");
}},
{"Goblin Engineer", SCENARIO {
    fixture f(deck, all);
    f.stock(0, "Black Lotus"); f.stock(0, "Grizzly Bear");
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 1)) && f.answer(0, true) && !f.can_find(0, "Grizzly Bear") && f.search(0, "Black Lotus"), name,
           "enters: may search for an artifact");
    const int lotus = f.in(f.me.graveyard, "Black Lotus"), big = f.bury(0, "Myr Battlesphere");
    report(lotus > 0, name, "into the graveyard");
    const int engineer = f.first(0, name);
    f.find(engineer)->summoning_sick = false;
    cost_choice sacrifice;
    sacrifice.sacrifice_ids = {f.field(0, "Sol Ring")};
    report(!f.activate(0, engineer, 1, pool_of(0, 0, 0, 1, 0, 0), {on_card(big)}, sacrifice), name, "not mana value 7");
    report(f.activate(0, engineer, 1, pool_of(0, 0, 0, 1, 0, 0), {on_card(lotus)}, sacrifice), name, "{R}, {T}, sacrifice an artifact");
    f.resolve();
    report(f.count(0, "Black Lotus") == 1 && f.count(0, "Sol Ring") == 0, name, "returns the artifact to the battlefield");
}},
{"Monastery Swiftspear", SCENARIO {
    fixture f(deck, all);
    f.cast(name, pool_of(0, 0, 0, 1, 0, 0));
    const int monk = f.first(0, name);
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    report(f.power(monk) == 2 && f.toughness(monk) == 3 && f.attack({monk}), name, "prowess, and haste to attack at once");
}},
{"Pompous Battlemage // Improvised Act", SCENARIO {
    fixture f(deck, all);
    f.cast("Pompous Battlemage", pool_of(0, 0, 0, 1, 0, 0));
    const int mage = f.first(0, "Pompous Battlemage");
    report(f.find(mage)->prepared, name, "enters prepared");
    const int forest = f.hold(0, "Forest");
    f.stock(0, "Black Lotus");
    f.me.mana = pool_of(0, 0, 0, 1, 0, 0);
    report(apply_game_action(f.b, {0, prepared_cast_action{mage}}), name, "cast its spell for {R}");
    f.resolve();
    report(f.power(mage) == 2 && !f.find(mage)->prepared, name, "prowess sees it, and it is unprepared");
    if (optional_choice_for(f.b, 0)) f.answer(0, true);
    if (hand_choice_for(f.b, 0)) f.pick_hand(0, {forest});
    f.resolve();
    report(f.in(f.me.graveyard, "Forest") && f.in(f.me.hand, "Black Lotus"), name, "discard a card, then draw one");
}},
{"Samut, Hazoret's Champion", SCENARIO {
    fixture f(deck, all);
    const int samut = f.field(0, name), bear = f.field(0, "Grizzly Bear"), theirs = f.field(1, "Grizzly Bear");
    f.find(bear)->summoning_sick = true;
    report(f.keyword_of(samut, keyword::haste) && f.keyword_of(bear, keyword::haste) && !f.keyword_of(theirs, keyword::haste), name,
           "creatures you control have haste");
    report(f.attack({bear}), name, "a new creature attacks");
}},
{"Seal of Fire", SCENARIO {
    fixture f(deck, all);
    const int seal = f.field(0, name), bear = f.field(1, "Grizzly Bear");
    report(f.activate(0, seal, 1, {}, {on(bear)}) && !f.find(seal), name, "sacrifice it");
    f.resolve();
    report(!f.find(bear), name, "2 damage to any target");
}},
{"Slickshot Show-Off", SCENARIO {
    fixture f(deck, all);
    const int card = f.hold(0, name);
    f.me.mana = pool_of(0, 0, 0, 1, 0, 1);
    report(apply_game_action(f.b, {0, plot_action{card}}), name, "plot for {1}{R}");
    const int bird = f.field(0, name);
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    report(f.power(bird) == 3 && f.toughness(bird) == 2, name, "+2/+0 for a noncreature spell");
    f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    report(f.power(bird) == 3 && f.keyword_of(bird, keyword::flying) && f.keyword_of(bird, keyword::haste), name, "not for a creature spell");
    f.next_turn_of(0);
    report(f.from_exile(0, f.in(f.b.exile, name), {}), name, "cast from exile on a later turn for nothing");
}},
{"Stingcaster Mage", SCENARIO {
    fixture f(deck, all);
    const int bolt = f.bury(0, "Lightning Bolt");
    report(f.put(0, name, pool_of(0, 0, 0, 1, 0, 1)) && f.aim(0, {on_card(bolt)}), name, "enters: target instant or sorcery card");
    f.resolve();
    report(f.keyword_of(f.first(0, name), keyword::haste), name, "haste");
    f.me.mana = pool_of(0, 0, 0, 1, 0, 0);
    bool cast = false;
    for (const auto& permission : f.b.cast_permissions)
        cast = cast || apply_game_action(f.b, {0, permitted_cast_action{bolt, permission.id, {on_player(1)}}});
    f.resolve();
    report(cast && f.you.life == 17 && f.in(f.b.exile, "Lightning Bolt"), name, "flashback for its mana cost, then exiled");
}},
{"Tarfire", SCENARIO {
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 0), {on_player(1)}) && f.you.life == 18, name, "2 damage");
    report(f.get(name).has_type(card_type::kindred) && f.get(name).has_type(card_type::instant) && f.get(name).has_subtype("Goblin"), name,
           "a kindred instant and a Goblin card");
    f.bury(0, "Grizzly Bear"); f.bury(0, "Forest");
    report(has_delirium(f.b, 0), name, "kindred counts as a card type: four with a creature and a land");
    f.stock(0, "Black Lotus");
    const int held = f.hold(0, name);
    cost_choice one;
    one.x = 1;
    const auto tokens = f.me.battlefield.size();
    f.put(0, "Occult Epiphany", pool_of(0, 1, 0, 0, 0, 1), {}, one);
    f.resolve();
    report(f.pick_hand(0, {held}), name, "discarded to Occult Epiphany");
    f.resolve();
    report(f.me.battlefield.size() == tokens + 2, name, "it has two card types among cards discarded: kindred and instant");
}},
{"Tasha Yar, Out of Time", SCENARIO {
    fixture f(deck, all);
    const int tasha = f.field(0, name);
    f.stock(0, "Black Lotus");
    engine_detail::move_battlefield_to_graveyard(f.b, {tasha});
    engine_detail::grant_priority(f.b, 0);
    f.resolve();
    const int lotus = f.in(f.b.exile, "Black Lotus");
    report(lotus && !f.b.cast_permissions.empty(), name, "dies: the top card is exiled");
    report(f.from_exile(0, lotus, {}), name, "and may be played");
    f.resolve();
    const int card = f.in(f.me.graveyard, name);
    report(!f.activate(0, card, 1, pool_of(0, 0, 0, 1, 0, 1)), name, "not for two mana");
    report(f.activate(0, card, 1, pool_of(0, 0, 0, 1, 0, 2)) && f.in(f.b.exile, name), name, "{2}{R}, exile it from the graveyard");
    f.resolve();
    const int copy = f.first(0, name);
    report(copy && f.find(copy)->source->token && f.keyword_of(copy, keyword::haste) && f.power(copy) == 2, name, "a token copy with haste");
    advance_to(f.b, turn_step::end);
    f.resolve();
    report(!f.find(copy), name, "sacrificed at the next end step");
}},
{"Voldaren Epicure", SCENARIO {
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 0)) && f.you.life == 19 && f.me.life == 20 && f.count(0, "Blood") == 1, name,
           "1 damage to the opponent and a Blood token");
}},
{"Ba Sing Se", SCENARIO {
    fixture f(deck, all);
    f.put(0, name, {});
    const int land = f.first(0, name);
    report(land && f.find(land)->tapped, name, "enters tapped without a basic land");
    f.find(land)->tapped = false;
    const int forest = f.field(0, "Forest");
    report(f.activate(0, land, 1, pool_of(0, 0, 0, 0, 1, 2), {on(forest)}), name, "{2}{G}, {T}: earthbend 2");
    f.resolve();
    report(f.power(forest) == 2 && f.toughness(forest) == 2 && f.keyword_of(forest, keyword::haste), name, "a 0/0 land creature with two counters and haste");
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(forest)});
    f.resolve();
    const int back = f.first(0, "Forest");
    report(back && back != forest && f.find(back)->tapped, name, "it dies: back to the battlefield tapped");
    f.b.players[0].lands_played_this_turn = 0;
    f.put(0, name, {});
    report(!f.find(f.me.battlefield.back().id)->tapped, name, "untapped with a basic land");
}},
{"Carnivorous Cultivator // Enroot", SCENARIO {
    fixture f(deck, all);
    f.cast("Carnivorous Cultivator", pool_of(0, 0, 0, 0, 1, 1));
    const int elf = f.first(0, "Carnivorous Cultivator");
    f.stock(0, "Wasteland");
    f.me.mana = pool_of(0, 0, 0, 0, 1, 0);
    report(f.find(elf)->prepared && apply_game_action(f.b, {0, prepared_cast_action{elf}}), name, "enters prepared; cast Enroot for {G}");
    f.resolve();
    report(f.search(0, "Wasteland") && f.in(f.me.graveyard, "Wasteland"), name, "a land card into the graveyard");
    f.find(elf)->summoning_sick = false;
    report(f.attack({elf}) && f.keyword_of(elf, keyword::deathtouch), name, "attacks");
    f.resolve();
    advance_to(f.b, turn_step::declare_blockers);
    declare_blockers(f.b, {});
    const int land = f.in(f.me.graveyard, "Wasteland");
    for (int i = 0; i < 6 && trigger_choice_player(f.b) != 0; ++i) pass_pair(f.b);
    report(f.aim(0, {on_card(land)}), name, "combat damage to a player: target land card");
    f.resolve();
    report(f.in(f.me.hand, "Wasteland"), name, "back to hand");
}},
{"Crop Rotation", SCENARIO {
    fixture f(deck, all);
    f.stock(0, "Wasteland");
    report(!f.put(0, name, pool_of(0, 0, 0, 0, 1, 0)), name, "needs a land to sacrifice");
    cost_choice sacrifice;
    sacrifice.sacrifice_ids = {f.field(0, "Forest")};
    report(f.put(0, name, pool_of(0, 0, 0, 0, 1, 0), {}, sacrifice) > 0, name, "sacrifice a land");
    f.resolve();
    report(f.search(0, "Wasteland") && f.count(0, "Wasteland") == 1 && f.count(0, "Forest") == 0 && !f.find(f.first(0, "Wasteland"))->tapped, name,
           "any land card, untapped");
}},
{"Exploration", SCENARIO {
    fixture f(deck, all);
    f.field(0, name);
    report(f.put(0, "Forest", {}) && f.put(0, "Forest", {}) && !f.put(0, "Forest", {}), name, "two lands a turn");
}},
{"Force of Vigor", SCENARIO {
    fixture f(deck, all);
    const int ring = f.field(0, "Sol Ring"), seal = f.field(0, "Seal of Fire");
    cost_choice pitch;
    pitch.option = 1;
    pitch.pitch_ids = {f.hold(1, "Fyndhorn Elves")};
    report(f.put(1, name, {}, {on(ring), on(seal)}, pitch) > 0, name, "on the opponent's turn: exile a green card");
    f.resolve();
    report(!f.find(ring) && !f.find(seal), name, "destroys both");
    cost_choice mine;
    mine.option = 1;
    mine.pitch_ids = {f.hold(0, "Fyndhorn Elves")};
    const int other = f.field(1, "Sol Ring");
    report(!f.put(0, name, {}, {on(other), {}}, mine), name, "not on your own turn");
    report(f.put(0, name, pool_of(0, 0, 0, 0, 2, 2), {on(other), {}}) > 0, name, "for its mana cost with one target");
    f.resolve();
    report(!f.find(other), name, "destroys it");
}},
{"Fyndhorn Elves", SCENARIO {
    fixture f(deck, all);
    const int elves = f.field(0, name);
    report(f.make_mana(0, elves, 1) && f.me.mana.green == 1 && f.find(elves)->tapped, name, "{T}: Add {G}");
}},
{"Primeval Titan", SCENARIO {
    fixture f(deck, all);
    f.stock(0, "Wasteland"); f.stock(0, "Strip Mine");
    report(f.cast(name, pool_of(0, 0, 0, 0, 2, 4)) && f.answer(0, true) && f.search(0, "Wasteland") && f.search(0, "Strip Mine"), name,
           "enters: up to two land cards");
    report(f.find(f.first(0, "Wasteland"))->tapped && f.find(f.first(0, "Strip Mine"))->tapped, name, "onto the battlefield tapped");
    const int titan = f.first(0, name);
    f.find(titan)->summoning_sick = false;
    f.attack({titan});
    f.resolve();
    report(f.keyword_of(titan, keyword::trample) && f.answer(0, false), name, "attacks: may again");
}},
{"Tamiyo's Safekeeping", SCENARIO {
    fixture f(deck, all);
    const int ring = f.field(0, "Sol Ring"), theirs = f.field(1, "Sol Ring");
    report(!f.put(0, name, pool_of(0, 0, 0, 0, 1, 0), {on(theirs)}), name, "only a permanent you control");
    report(f.cast(name, pool_of(0, 0, 0, 0, 1, 0), {on(ring)}) && f.keyword_of(ring, keyword::hexproof) &&
               f.keyword_of(ring, keyword::indestructible) && f.me.life == 22, name, "hexproof, indestructible and 2 life");
    f.next_turn_of(1);
    report(!f.keyword_of(ring, keyword::hexproof), name, "until end of turn");
}},
{"Test of Courage", SCENARIO {
    fixture f(deck, all);
    const int card = f.bury(1, "Lightning Bolt"), ring = f.field(1, "Sol Ring"), forge = f.field(1, "Mystic Forge");
    cost_choice mode;
    mode.modes = {1};
    f.put(0, name, pool_of(0, 0, 0, 0, 1, 0), {on_card(card)}, mode);
    f.resolve();
    report(f.in(f.b.exile, "Lightning Bolt") && f.me.life == 22, name, "exile a card from a graveyard and gain 2 life");
    mode.modes = {2};
    report(!f.put(0, name, pool_of(0, 0, 0, 0, 1, 0), {on(forge)}, mode), name, "not mana value 4");
    f.put(0, name, pool_of(0, 0, 0, 0, 1, 0), {on(ring)}, mode);
    f.resolve();
    report(!f.find(ring) && f.me.life == 22, name, "or destroy an artifact or enchantment of mana value 3 or less");
}},
{"Shorikai, Genesis Engine", SCENARIO {
    fixture f(deck, all);
    const int shorikai = f.field(0, name);
    const auto hand = f.me.hand.size();
    report(f.power(shorikai) <= 0 || !current_has_type(f.b, *f.find(shorikai), card_type::creature), name, "not a creature by itself");
    report(f.activate(0, shorikai, 1, pool_of(0, 0, 0, 0, 0, 1)), name, "{1}, {T}");
    f.resolve();
    report(f.me.hand.size() == hand + 2 && f.pick_hand(0, {f.me.hand.front().id}), name, "draw two, discard one");
    f.resolve();
    const int pilot = f.first(0, "Pilot");
    report(pilot > 0, name, "a Pilot token");
    f.find(shorikai)->tapped = false;
    f.find(pilot)->summoning_sick = false;
    cost_choice crew;
    crew.tap_ids = {pilot, f.field(0, "Grizzly Bear"), f.field(0, "Grizzly Bear")};
    report(!f.activate(0, shorikai, 2, {}, {}, crew), name, "Pilot (3) and two Bears (4) are 7: not enough");
    crew.tap_ids.push_back(f.field(0, "Grizzly Bear"));
    report(f.activate(0, shorikai, 2, {}, {}, crew), name, "crew 8");
    f.resolve();
    report(current_has_type(f.b, *f.find(shorikai), card_type::creature) && f.power(shorikai) == 8, name, "an 8/8 artifact creature");
}},
{"Gloomlake Verge", SCENARIO {
    fixture f(deck, all);
    const int land = f.field(0, name);
    report(!f.make_mana(0, land, 1), name, "no {B} without an Island or a Swamp");
    f.field(0, "Swamp");
    report(f.make_mana(0, land, 1) && f.me.mana.black == 1, name, "{B} with a Swamp");
    f.find(land)->tapped = false;
    report(f.make_mana(0, land, 0) && f.me.mana.blue == 1, name, "{U} always");
}},
{"Theorix Charm", SCENARIO {
    fixture f(deck, all);
    cost_choice mode;
    const int bear = f.field(1, "Grizzly Bear");
    mode.modes = {2};
    f.put(0, name, pool_of(0, 1, 1, 0, 0, 0), {on(bear)}, mode);
    f.resolve();
    report(!f.find(bear), name, "-2/-2");
    mode.modes = {3};
    const auto hand = f.me.hand.size(), grave = f.me.graveyard.size();
    f.put(0, name, pool_of(0, 1, 1, 0, 0, 0), {}, mode);
    f.resolve();
    report(f.me.hand.size() == hand + 1 && f.me.graveyard.size() == grave + 4, name, "mill three, then draw");
    const int bolt = f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    mode.modes = {1};
    f.put(1, name, pool_of(0, 1, 1, 0, 0, 0), {on_stack(bolt)}, mode);
    f.resolve();
    report(f.you.life == 20, name, "counters a noncreature spell unless {2} is paid");
    const int creature = f.put(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    report(!f.put(1, name, pool_of(0, 1, 1, 0, 0, 0), {on_stack(creature)}, mode), name, "not a creature spell");
}},
{"Questing Druid // Seek the Beast", SCENARIO {
    fixture f(deck, all);
    const int druid = f.field(0, "Questing Druid");
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    f.cast("Theorix Charm", pool_of(0, 0, 0, 0, 0, 0));
    report(f.counters(druid, "+1/+1") == 1, name, "a red spell: a counter");
    f.cast("Fyndhorn Elves", pool_of(0, 0, 0, 0, 1, 0));
    f.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
    report(f.counters(druid, "+1/+1") == 1, name, "not a green or a colorless one");
    f.stock(0, "Black Lotus"); f.stock(0, "Forest");
    cost_choice adventure;
    adventure.adventure = true;
    report(f.put(0, "Questing Druid", pool_of(0, 0, 0, 1, 0, 1), {}, adventure) > 0, name, "Seek the Beast for {1}{R}");
    f.resolve();
    report(f.from_exile(0, f.in(f.b.exile, "Forest"), {}) && f.from_exile(0, f.in(f.b.exile, "Black Lotus"), {}), name, "play the top two cards");
    f.resolve();
    report(f.counters(druid, "+1/+1") == 2 && f.from_exile(0, f.in(f.b.exile, "Questing Druid"), pool_of(0, 0, 0, 0, 1, 1)), name,
           "then the creature from exile");
}},
{"Riverpyre Verge", SCENARIO {
    fixture f(deck, all);
    const int land = f.field(0, name);
    report(!f.make_mana(0, land, 1), name, "no {U} without an Island or a Mountain");
    f.field(0, "Mountain");
    report(f.make_mana(0, land, 1) && f.me.mana.blue == 1, name, "{U} with a Mountain");
    f.find(land)->tapped = false;
    report(f.make_mana(0, land, 0) && f.me.mana.red == 1, name, "{R} always");
}},
{"Zero, Incorporeal Sensate", SCENARIO {
    fixture f(deck, all);
    const auto ids = set_hand(f.b, 1, {f.get("Lightning Bolt"), f.get("Forest"), f.get("Black Lotus")});
    report(f.put(0, name, pool_of(1, 0, 1, 0, 0, 1)) && f.aim(0, {on_player(1)}), name, "hybrid {W/B}{W/B}; target opponent");
    f.resolve();
    report(f.answer(0, true) && !f.pick_hand(0, {ids[1]}) && f.pick_hand(0, {ids[0]}), name, "exile a nonland card");
    f.resolve();
    const int bolt = f.in(f.b.exile, "Lightning Bolt");
    pass_priority(f.b, 0);
    report(!f.from_exile(1, bolt, pool_of(0, 0, 0, 1, 0, 1), {on_player(0)}) && f.from_exile(1, bolt, pool_of(0, 0, 0, 1, 0, 2), {on_player(0)}), name,
           "its owner may cast it for {2} more");
}},
{"Memnarch, the Warden", SCENARIO {
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 10)) && f.count(0, "Myr") == 2, name, "enters with two Myr");
    const int memnarch = f.first(0, name);
    f.find(memnarch)->summoning_sick = false;
    f.field(1, "Sol Ring");
    const auto hand = f.me.hand.size();
    f.attack({memnarch});
    f.resolve();
    report(f.me.hand.size() == hand + 3 && f.keyword_of(memnarch, keyword::indestructible), name, "attacks: a card for each artifact you control");
}},
{"Mutagenic Growth", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    report(f.cast(name, {}, {on(bear)}) && f.power(bear) == 4 && f.toughness(bear) == 4 && f.me.life == 18, name, "+2/+2 for 2 life");
}},
{"Skateboard", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear"), wall = f.field(1, "Grizzly Bear");
    f.find(bear)->summoning_sick = true;
    report(f.put(0, name, pool_of(0, 0, 0, 0, 0, 1)) && f.aim(0, {on(wall)}), name, "enters: tap target permanent");
    f.resolve();
    report(f.find(wall)->tapped && f.activate(0, f.first(0, name), 1, pool_of(0, 0, 0, 0, 0, 1), {on(bear)}), name, "tapped; equip {1}");
    f.resolve();
    report(f.power(bear) == 3 && f.toughness(bear) == 2 && f.attack({bear}), name, "+1/+0 and haste");
}},
{"Tormod's Crypt", SCENARIO {
    fixture f(deck, all);
    f.bury(1, "Forest"); f.bury(1, "Forest"); f.bury(0, "Forest");
    const int crypt = f.field(0, name);
    report(f.activate(0, crypt, 1, {}, {on_player(1)}) && !f.find(crypt), name, "{T}, sacrifice it");
    f.resolve();
    report(f.you.graveyard.empty() && f.me.graveyard.size() == 2 && f.b.exile.size() == 2, name, "exiles that graveyard only");
}},
};
}

const std::vector<std::string> cube_mtgo1_cards_with_tests = names_of(table);

void run_cube_mtgo1_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "MTGO Vintage Cube additions, part 1\n";
    run_scenarios(table, deck, all);
}
