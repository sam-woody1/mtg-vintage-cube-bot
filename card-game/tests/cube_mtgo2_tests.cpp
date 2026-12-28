// Behaviour tests for the MTGO Vintage Cube additions, part 2.
#include "mtgo_support.h"

using namespace mtgo;

namespace {
const card_scenario table[] = {
{"Geist of Saint Thalia", SCENARIO {
    fixture f(deck, all);
    const int geist = f.field(0, name);
    report(f.keyword_of(geist, keyword::flying), name, "flying");
    report(f.put(0, "Counterspell", pool_of(0, 1, 0, 0, 0, 0)) == 0, name, "colored mana isn't reduced");
    report(f.put(0, "Mana Leak", pool_of(0, 1, 0, 0, 0, 0), {on_stack(f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)}))}) > 0,
           name, "a noncreature spell costs {1} less");
    f.resolve();
    report(!f.put(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 0)), name, "a creature spell doesn't");
    engine_detail::grant_priority(f.b, 1);
    const card& leak = f.get("Mana Leak");
    report(adjusted_spell_cost(f.b, 1, leak, leak.cost).mana_value() == 2 && adjusted_spell_cost(f.b, 0, leak, leak.cost).mana_value() == 1,
           name, "only yours");
}},
{"Emry, Lurker of the Loch", SCENARIO {
    fixture f(deck, all);
    f.field(0, "Sol Ring"); f.field(0, "Mox Ruby"); f.field(1, "Mox Jet");
    report(!f.put(0, name, {}), name, "affinity never pays colored mana");
    for (int i = 0; i < 4; ++i) f.stock(0, i == 0 ? "Strip Mine" : i == 1 ? "Mox Pearl" : "Forest");
    report(f.put(0, name, pool_of(0, 1, 0, 0, 0, 0)) > 0, name, "{U} with two artifacts of your own");
    f.resolve();
    report(f.me.graveyard.size() == 4, name, "mills four");
    const int emry = f.first(0, name), pearl = f.in(f.me.graveyard, "Mox Pearl"), forest = f.in(f.me.graveyard, "Forest");
    f.find(emry)->summoning_sick = false;
    report(!f.activate(0, emry, 1, {}, {on_card(forest)}) && f.activate(0, emry, 1, {}, {on_card(pearl)}), name, "targets an artifact card");
    f.resolve();
    report(f.from_exile(0, pearl, {}), name, "cast from the graveyard for its cost");
    f.resolve();
    report(f.first(0, "Mox Pearl") > 0, name, "it resolves");
}},
{"Council of Reeds", SCENARIO {
    fixture f(deck, all);
    const int council = f.field(0, name);
    advance_to(f.b, turn_step::begin_combat);
    f.resolve();
    report(f.count(0, name) == 1, name, "nothing without a noncreature spell");
    f.next_turn_of(0);
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
    advance_to(f.b, turn_step::begin_combat);
    f.resolve();
    report(f.count(0, name) == 2 && !f.b.pending_event_choice, name, "a token copy, and no legend rule");
    f.field(1, name); f.field(1, name);
    f.find(council)->controller = 0;
    f.field(0, "Mox Opal"); f.field(0, "Mox Opal");
    engine_detail::grant_priority(f.b, 0);
    report(f.b.pending_event_choice && f.b.pending_event_choice->player == 0 && f.count(1, name) == 2, name,
           "noncreature legends still can't be doubled; an opponent's Councils exempt their own");
}},
{"Proft's Eidetic Memory", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear"), theirs = f.field(1, "Grizzly Bear");
    f.next_turn_of(0);   // one card drawn
    report(f.put(0, name, pool_of(0, 1, 0, 0, 0, 1)) > 0, name, "cast");
    f.resolve();
    report(f.me.cards_drawn_this_turn == 2, name, "draws a card as it enters");
    f.cast("Brainstorm", pool_of(0, 1, 0, 0, 0, 0));
    f.pick_hand(0, {f.me.hand[0].id, f.me.hand[1].id});
    f.resolve();
    report(f.me.cards_drawn_this_turn == 5, name, "five cards drawn");
    advance_to(f.b, turn_step::begin_combat);
    report(!f.aim(0, {on(theirs)}) && f.aim(0, {on(bear)}), name, "targets a creature you control");
    f.resolve();
    report(f.counters(bear, "+1/+1") == 4, name, "as many counters as cards drawn, minus one");
    for (int i = 0; i < 9; ++i) f.hold(0, "Forest");
    const auto hand = f.me.hand.size();
    for (int i = 0; i < 40 && f.b.active_player == 0; ++i) {
        f.b.players[1].hand.clear();
        advance_one(f.b);
    }
    report(hand > 7 && f.b.active_player == 1 && f.me.hand.size() == hand, name, "no maximum hand size");
    f.next_turn_of(0);
    advance_to(f.b, turn_step::begin_combat);
    report(trigger_choice_player(f.b) < 0 && f.b.priority.stack.empty(), name, "no trigger with one card drawn");
}},
{"Dead // Gone", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear"), mine = f.field(0, "Grizzly Bear"), dragon = f.field(1, "Griselbrand");
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 0), {on(bear)}) && !f.find(bear), name, "2 damage");
    cost_choice gone;
    gone.back_face = true;
    report(!f.put(0, name, pool_of(0, 0, 0, 1, 0, 2), {on(mine)}, gone), name, "Gone can't target your own creature");
    report(f.put(0, name, pool_of(0, 0, 0, 1, 0, 2), {on(dragon)}, gone) > 0, name, "Gone for {2}{R}");
    f.resolve();
    report(!f.find(dragon) && f.in(f.you.hand, "Griselbrand"), name, "returned to its owner's hand");
}},
{"Boomerang Basics", SCENARIO {
    fixture f(deck, all);
    const int ring = f.field(0, "Sol Ring"), theirs = f.field(1, "Sol Ring"), land = f.field(1, "Forest");
    set_hand(f.b, 0, {});
    report(!f.put(0, name, pool_of(0, 1, 0, 0, 0, 0), {on(land)}), name, "not a land");
    set_hand(f.b, 0, {});
    report(f.cast(name, pool_of(0, 1, 0, 0, 0, 0), {on(theirs)}) && f.me.hand.empty() && f.in(f.you.hand, "Sol Ring"), name, "theirs: no card");
    report(f.cast(name, pool_of(0, 1, 0, 0, 0, 0), {on(ring)}) && f.me.hand.size() == 2, name, "yours: draw a card too");
}},
{"Lava Dart", SCENARIO {
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 0), {on_player(1)}) && f.you.life == 19, name, "1 damage");
    const int dart = f.in(f.me.graveyard, name), forest = f.field(0, "Forest"), mountain = f.field(0, "Mountain");
    cost_choice wrong, right;
    wrong.sacrifice_ids = {forest};
    right.sacrifice_ids = {mountain};
    engine_detail::grant_priority(f.b, 0);
    report(!f.from_graveyard(0, dart, {}, {on_player(1)}) && !f.from_graveyard(0, dart, {}, {on_player(1)}, wrong), name,
           "flashback needs a Mountain sacrificed");
    const auto listed = legal_game_actions(f.b, 0);
    report(std::any_of(listed.begin(), listed.end(), [&](const auto& each) {
               const auto* cast = std::get_if<graveyard_cast_action>(&each.payload);
               return cast && cast->object_id == dart && cast->choice.sacrifice_ids == std::vector<int>{mountain};
           }), name, "listed as a legal action");
    report(f.from_graveyard(0, dart, {}, {on_player(1)}, right) && !f.find(mountain) && f.find(forest), name, "sacrifices it");
    f.resolve();
    report(f.you.life == 18 && f.in(f.b.exile, name), name, "another damage, then exiled");
}},
{"Mole Man, Moloid Master", SCENARIO {
    fixture f(deck, all);
    f.field(0, name);
    const int forest = f.bury(0, "Forest");
    engine_detail::grant_priority(f.b, 0);
    report(f.from_graveyard(0, forest, {}), name, "plays a land from the graveyard");
    f.resolve();
    const int moloid = f.first(0, "Moloid");
    report(moloid && f.power(moloid) == 1 && f.count(0, "Moloid") == 1, name, "landfall: a Moloid");
    f.field(1, "Forest");
    f.next_turn_of(0);
    f.stock(0, "Black Lotus");
    report(f.attack({moloid}), name, "it attacks");
    f.resolve();
    report(f.answer(0, true) && f.in(f.me.graveyard, "Black Lotus"), name, "you may mill a card");
}},
{"Wight of the Reliquary", SCENARIO {
    fixture f(deck, all);
    const int wight = f.field(0, name), bear = f.field(0, "Grizzly Bear");
    report(f.power(wight) == 2 && f.keyword_of(wight, keyword::vigilance), name, "2/2 vigilance");
    f.bury(0, "Grizzly Bear"); f.bury(0, "Forest"); f.bury(1, "Grizzly Bear");
    report(f.power(wight) == 3 && f.toughness(wight) == 3, name, "+1/+1 for each creature card in your graveyard");
    f.stock(0, "Library of Alexandria");
    cost_choice self, other;
    self.sacrifice_ids = {wight};
    other.sacrifice_ids = {bear};
    report(!f.activate(0, wight, 1, {}, {}, self) && f.activate(0, wight, 1, {}, {}, other), name, "sacrifices another creature");
    f.resolve();
    report(f.search(0, "Library of Alexandria"), name, "searches for any land card");
    const int land = f.first(0, "Library of Alexandria");
    report(land && f.find(land)->tapped && f.power(wight) == 4, name, "tapped; the creature sacrificed counts");
}},
{"Elvish Reclaimer", SCENARIO {
    fixture f(deck, all);
    const int elf = f.field(0, name), forest = f.field(0, "Forest");
    f.bury(0, "Forest"); f.bury(0, "Island"); f.bury(0, "Grizzly Bear"); f.bury(1, "Forest");
    report(f.power(elf) == 1 && f.toughness(elf) == 2, name, "two land cards aren't enough");
    f.stock(0, "Strip Mine");
    cost_choice land;
    land.sacrifice_ids = {forest};
    report(f.activate(0, elf, 1, pool_of(0, 0, 0, 0, 0, 2), {}, land) && f.power(elf) == 3 && f.toughness(elf) == 4, name, "3/4 with three");
    f.resolve();
    report(f.search(0, "Strip Mine") && f.find(f.first(0, "Strip Mine"))->tapped, name, "a land, tapped");
}},
{"Spider-Woman, Stunning Savior", SCENARIO {
    fixture f(deck, all);
    f.field(0, name);
    f.put(1, "Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
    engine_detail::grant_priority(f.b, 0);
    f.b.active_player = 1;
    report(f.put(1, "Sol Ring", pool_of(0, 0, 0, 0, 0, 1)) > 0, name, "an opponent's artifact");
    f.resolve();
    report(f.find(f.first(1, "Sol Ring"))->tapped, name, "enters tapped");
    f.put(1, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    f.resolve();
    f.put(1, "Oath of Druids", pool_of(0, 0, 0, 0, 1, 1));
    f.resolve();
    report(f.find(f.first(1, "Grizzly Bear"))->tapped && !f.find(f.first(1, "Oath of Druids"))->tapped, name, "a creature too, not an enchantment");
    card bear_token = f.get("Grizzly Bear");
    bear_token.token = true;
    const auto token = engine_detail::create_tokens(f.b, 1, card_ref{bear_token}, 1);
    report(token.size() == 1 && f.find(token.front())->tapped, name, "a token too");
    f.b.active_player = 0;
    f.put(0, "Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
    f.resolve();
    report(!f.find(f.first(0, "Sol Ring"))->tapped, name, "not yours");
}},
{"Everflowing Chalice", SCENARIO {
    fixture f(deck, all);
    cost_choice twice;
    twice.replicate = 2;
    report(f.put(0, name, pool_of(0, 0, 0, 0, 0, 4), {}, twice) > 0, name, "multikicked twice for {4}");
    f.resolve();
    const int chalice = f.first(0, name);
    f.me.mana = {};
    report(f.counters(chalice, "charge") == 2 && f.make_mana(0, chalice, 1) && f.me.mana.colorless == 2, name, "{C} for each charge counter");
    report(f.put(0, name, {}) > 0, name, "or for nothing");
    f.resolve();
    report(f.count(0, name) == 2, name, "it stays, without counters");
}},
{"Engineered Explosives", SCENARIO {
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring"), bear = f.field(1, "Grizzly Bear"), mine = f.field(0, "Grizzly Bear"),
              mox = f.field(1, "Mox Jet"), land = f.field(1, "Forest");
    cost_choice x;
    x.x = 2;
    report(f.put(0, name, pool_of(0, 1, 0, 1, 0, 0), {}, x) > 0, name, "X = 2 with two colors");
    f.resolve();
    const int bomb = f.first(0, name);
    report(f.counters(bomb, "charge") == 2, name, "sunburst: two charge counters");
    report(f.activate(0, bomb, 1, pool_of(0, 0, 0, 0, 0, 2)) && !f.find(bomb), name, "{2}, sacrifice it");
    f.resolve();
    report(!f.find(bear) && !f.find(mine) && f.find(ring) && f.find(mox) && f.find(land), name, "destroys exactly mana value 2");
    f.put(0, name, {});
    f.resolve();
    report(f.activate(0, f.first(0, name), 1, pool_of(0, 0, 0, 0, 0, 2)), name, "with no counters");
    f.resolve();
    report(!f.find(mox) && f.find(land) && f.find(ring), name, "mana value 0, never a land");
}},
{"Quirion Ranger", SCENARIO {
    fixture f(deck, all);
    const int elf = f.field(0, name), forest = f.field(0, "Forest"), island = f.field(0, "Island"), theirs = f.field(1, "Forest");
    f.find(elf)->tapped = true;
    f.find(elf)->summoning_sick = true;
    cost_choice wrong, not_yours, right;
    wrong.return_ids = {island};
    not_yours.return_ids = {theirs};
    right.return_ids = {forest};
    report(!f.activate(0, elf, 1, {}, {on(elf)}) && !f.activate(0, elf, 1, {}, {on(elf)}, wrong) &&
               !f.activate(0, elf, 1, {}, {on(elf)}, not_yours), name, "needs a Forest you control");
    const auto listed = legal_game_actions(f.b, 0);
    report(std::any_of(listed.begin(), listed.end(), [&](const auto& each) {
               const auto* use = std::get_if<activate_action>(&each.payload);
               return use && use->object_id == elf && use->payment.choice.return_ids == std::vector<int>{forest};
           }), name, "listed as a legal action");
    report(f.activate(0, elf, 1, {}, {on(elf)}, right) && f.in(f.me.hand, "Forest"), name, "returns it to hand");
    f.resolve();
    report(!f.find(elf)->tapped, name, "untaps a creature");
    right.return_ids = {f.field(0, "Forest")};
    report(!f.activate(0, elf, 1, {}, {on(elf)}, right), name, "only once each turn");
}},
{"Roiling Canopy", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    f.me.lands_played_this_turn = 0;
    report(f.put(0, name, {}) != 0 && f.find(f.first(0, name))->tapped, name, "enters tapped");
    for (int i = 0; i < 4; ++i) f.field(0, "Forest");
    f.me.lands_played_this_turn = 0;
    f.put(0, "Forest", {});
    report(trigger_choice_player(f.b) < 0, name, "four other Forests aren't enough");
    f.me.lands_played_this_turn = 0;
    f.put(0, "Forest", {});
    report(f.aim(0, {on(bear)}), name, "five other Forests: targets a creature you control");
    engine_detail::move_battlefield_to_graveyard(f.b, {f.first(0, "Forest")});
    engine_detail::grant_priority(f.b, 0);
    f.resolve();
    report(f.power(bear) == 2, name, "checked again as it resolves");
    f.me.lands_played_this_turn = 0;
    f.put(0, "Forest", {});
    f.aim(0, {on(bear)});
    f.resolve();
    report(f.power(bear) == 5 && f.toughness(bear) == 5, name, "+3/+3");
}},
{"The Echoverse Fulcrum", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear"), mine = f.field(0, "Grizzly Bear");
    set_hand(f.b, 0, {});
    const int forest = f.hold(0, "Forest");
    f.put(0, name, pool_of(0, 0, 0, 0, 0, 2));
    f.resolve();
    report(f.pick_hand(0, {forest}) && f.me.hand.size() == 1, name, "draw, then discard");
    f.resolve();
    const int fulcrum = f.first(0, name);
    report(f.activate(0, fulcrum, 1, pool_of(0, 0, 0, 0, 0, 5)) && f.in(f.b.exile, name), name, "{5}, {T}, exile it");
    f.resolve();
    report(!f.find(bear) && !f.find(mine), name, "destroys all creatures");
}},
{"Myr Battlesphere", SCENARIO {
    fixture f(deck, all);
    f.put(0, name, pool_of(0, 0, 0, 0, 0, 7));
    f.resolve();
    const int sphere = f.first(0, name);
    report(f.count(0, "Myr") == 4, name, "four Myr tokens");
    f.next_turn_of(0);
    std::vector<int> myr;
    for (const auto& each : f.me.battlefield) if (each.source->card_name == "Myr") myr.push_back(each.id);
    f.find(myr[0])->tapped = true;
    f.attack({sphere});
    f.resolve();
    report(!f.pick_permanents(0, {myr[0], myr[1]}) && f.pick_permanents(0, {myr[1], myr[2], myr[3]}), name, "taps untapped Myr");
    f.resolve();
    report(f.power(sphere) == 7 && f.you.life == 17 && f.find(myr[2])->tapped, name, "+3/+0 and 3 damage to the player");
}},
{"Mystic Forge", SCENARIO {
    fixture f(deck, all);
    const int forge = f.field(0, name);
    f.stock(0, "Forest");
    const int ring = f.stock(0, "Sol Ring");
    engine_detail::grant_priority(f.b, 0);
    report(known_library_cards(f.b, 0, 0) == std::vector<int>{ring} && known_library_cards(f.b, 1, 0).empty(), name, "you see the top card");
    report(!f.from_graveyard(0, ring, {}) && f.from_graveyard(0, ring, pool_of(0, 0, 0, 0, 0, 1)), name, "an artifact spell for its cost");
    f.resolve();
    const int forest = f.me.library.back().id;
    f.me.lands_played_this_turn = 0;
    report(f.first(0, "Sol Ring") && !f.from_graveyard(0, forest, {}), name, "not a land");
    report(f.activate(0, forge, 1) && f.me.life == 19, name, "{T}, pay 1 life");
    f.resolve();
    report(f.in(f.b.exile, "Forest"), name, "exiles the top card");
    const int bolt = f.stock(0, "Lightning Bolt");
    report(!f.from_graveyard(0, bolt, any_mana(), {on_player(1)}), name, "not a colored spell");
    const int emrakul = f.stock(0, "Emrakul, the Aeons Torn");
    const auto listed = legal_game_actions(f.b, 0);
    static_cast<void>(listed);
    report(f.from_graveyard(0, emrakul, pool_of(0, 0, 0, 0, 0, 15)), name, "a colorless spell");
}},
};
}

const std::vector<std::string> cube_mtgo2_cards_with_tests = names_of(table);

void run_cube_mtgo2_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "MTGO Vintage Cube additions, part 2\n";
    run_scenarios(table, deck, all);
}
