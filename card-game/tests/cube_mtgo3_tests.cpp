// Behaviour tests for the MTGO Vintage Cube additions, part 3.
#include "mtgo_support.h"

using namespace mtgo;

namespace {
// Answers a "choose one of these cards" question with the card of this name (or none). False if it isn't offered.
bool choose_card(fixture& f, int player, const std::string& name) {
    const auto view = event_choice_for(f.b, player);
    if (!view) return false;
    for (std::size_t i = 0; i < view->options.size(); ++i)
        if (view->options[i].description.rfind(name, 0) == 0)
            return choose_game_event(f.b, player, view->id, static_cast<int>(i));
    return false;
}
// Casts the card a resolving "you may cast that card" offers.
bool cast_offered(fixture& f, int player, const mana_pool& pool, const std::vector<target>& targets = {}, const cost_choice& choice = {}) {
    const auto view = optional_choice_for(f.b, player);
    f.b.players[player].mana = pool;
    return view && view->cast_object_id != 0 && cast_during_resolution(f.b, player, view->cast_object_id, targets, std::nullopt, 0, choice);
}

const card_scenario table[] = {
{"Bilbo, Thief in the Night", SCENARIO {
    fixture f(deck, all);
    const int bilbo = f.field(0, name);
    f.bury(0, "Grizzly Bear"); f.bury(0, "Forest");
    const int walk = f.bury(0, "Time Walk");
    f.bury(0, "Sol Ring");
    f.attack({bilbo});
    f.resolve();
    report(!choose_card(f, 0, "Grizzly Bear") && !choose_card(f, 0, "Forest") && choose_card(f, 0, "Time Walk"), name,
           "attacks: an artifact, instant or sorcery card from your graveyard");
    report(cast_offered(f, 0, pool_of(0, 1, 0, 0, 0, 0)), name, "a sorcery during combat, for {1} less");
    f.resolve();
    report(!f.in(f.me.graveyard, "Time Walk") && f.in(f.b.exile, "Time Walk") && walk, name, "exiled instead of going to the graveyard");
    fixture g(deck, all);
    const int other = g.field(0, name);
    g.bury(0, "Sol Ring");
    g.attack({other});
    g.resolve();
    report(cast_offered(g, 0, {}), name, "an only card is offered at once, for {1} less");
    g.resolve();
    report(g.first(0, "Sol Ring") > 0, name, "Sol Ring for nothing");
    report(g.put(0, "Mana Leak", pool_of(0, 1, 0, 0, 0, 0), {on_player(1)}) == 0, name, "from hand spells cost the same");
}},
{"Exhume", SCENARIO {
    fixture f(deck, all);
    f.bury(0, "Griselbrand"); f.bury(0, "Grizzly Bear"); f.bury(0, "Sol Ring");
    f.bury(1, "Grizzly Bear"); f.bury(1, "Elvish Reclaimer");
    report(f.cast(name, pool_of(0, 0, 1, 0, 0, 1)) && !choose_card(f, 0, "Sol Ring") && choose_card(f, 0, "Griselbrand"), name,
           "you choose a creature card");
    report(!f.first(0, "Griselbrand") && !choose_card(f, 0, "Elvish Reclaimer") && choose_card(f, 1, "Elvish Reclaimer"), name, "then your opponent does");
    report(f.first(0, "Griselbrand") && f.first(1, "Elvish Reclaimer") && f.in(f.you.graveyard, "Grizzly Bear"), name, "they enter together");
    fixture g(deck, all);
    g.bury(1, "Grizzly Bear");
    report(g.cast(name, pool_of(0, 0, 1, 0, 0, 1)) && g.first(1, "Grizzly Bear"), name, "a lone creature card needs no choice, an empty graveyard gives none");
}},
{"Expressive Iteration", SCENARIO {
    fixture f(deck, all);
    f.stock(0, "Sol Ring"); f.stock(0, "Lightning Bolt"); f.stock(0, "Forest");
    const auto size = f.me.library.size();
    report(f.cast(name, pool_of(0, 1, 0, 1, 0, 0)) && !event_choice_for(f.b, 1) && choose_card(f, 0, "Lightning Bolt"), name, "one to hand");
    report(choose_card(f, 0, "Sol Ring"), name, "one on the bottom");
    report(f.in(f.me.hand, "Lightning Bolt") && f.me.library.front().source->card_name == "Sol Ring" && f.me.library.size() == size - 2 &&
               f.in(f.b.exile, "Forest"), name, "the last one is exiled");
    f.me.lands_played_this_turn = 0;
    report(f.from_exile(0, f.in(f.b.exile, "Forest"), {}) && f.first(0, "Forest"), name, "a land played from exile");
    f.stock(0, "Grizzly Bear"); f.stock(0, "Grizzly Bear"); f.stock(0, "Sol Ring");
    f.cast(name, pool_of(0, 1, 0, 1, 0, 0));
    choose_card(f, 0, "Grizzly Bear");
    choose_card(f, 0, "Grizzly Bear");
    f.next_turn_of(0);
    report(!f.from_exile(0, f.in(f.b.exile, "Sol Ring"), any_mana()), name, "this turn only");
}},
{"Escape to the Wilds", SCENARIO {
    fixture f(deck, all);
    for (int i = 0; i < 4; ++i) f.stock(0, "Forest");
    f.stock(0, "Sol Ring");
    report(f.cast(name, pool_of(0, 0, 0, 1, 1, 3)) && f.b.exile.size() == 5, name, "exiles five");
    f.me.lands_played_this_turn = 0;
    report(f.from_exile(0, f.in(f.b.exile, "Forest"), {}) && f.from_exile(0, f.in(f.b.exile, "Forest"), {}) &&
               !f.from_exile(0, f.in(f.b.exile, "Forest"), {}), name, "two lands this turn");
    f.next_turn_of(0);
    report(f.from_exile(0, f.in(f.b.exile, "Sol Ring"), pool_of(0, 0, 0, 0, 0, 1)), name, "still on your next turn");
    f.resolve();
    report(f.from_exile(0, f.in(f.b.exile, "Forest"), {}) && !f.from_exile(0, f.in(f.b.exile, "Forest"), {}), name, "one land that turn");
    f.next_turn_of(0);
    report(!f.from_exile(0, f.in(f.b.exile, "Forest"), {}), name, "not after it");
}},
{"Hit It!", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    f.find(bear)->summoning_sick = true;
    for (const char* each : {"Grizzly Bear", "Sol Ring", "Mox Ruby", "Lightning Bolt"}) f.stock(0, each);
    const int land = f.stock(0, "Strip Mine");
    f.put(0, name, pool_of(0, 0, 0, 1, 1, 1));
    f.resolve();
    const auto view = library_look_for(f.b, 0);
    report(view && view->must_take == 1 && view->cards.size() == 5, name, "reveals five; a land must be put onto the battlefield");
    if (!view) return;
    library_look_choice choice;
    for (const auto& each : view->cards) (each.object_id == land ? choice.hand : choice.graveyard).push_back(each.object_id);
    report(f.look(0, choice) && f.first(0, "Strip Mine") && f.find(f.first(0, "Strip Mine"))->tapped && f.me.graveyard.size() == 4, name,
           "it enters tapped, the rest to the graveyard");
    report(f.keyword_of(bear, keyword::haste) && f.attack({bear}), name, "creatures have haste");
}},
{"Deliver from Chaos", SCENARIO {
    fixture f(deck, all);
    const int target_id = f.field(1, "Griselbrand"), land = f.field(1, "Forest");
    report(!f.put(0, name, pool_of(1, 0, 1, 0, 0, 3), {on(land)}), name, "an artifact or creature");
    report(f.cast(name, pool_of(1, 0, 1, 0, 0, 3), {on(target_id)}) && f.in(f.b.exile, "Griselbrand") && f.count(0, "Borg") == 8, name,
           "exiled; eight Borg for mana value 8");
}},
{"Fabled Passage", SCENARIO {
    for (const int others : {2, 3}) {
        fixture f(deck, all);
        const int passage = f.field(0, name);
        for (int i = 0; i < others; ++i) f.field(0, "Mountain");
        f.stock(0, "Forest"); f.stock(0, "Strip Mine");
        report(f.activate(0, passage, 1) && !f.find(passage), name, "{T}, sacrifice it");
        f.resolve();
        report(!f.can_find(0, "Strip Mine") && f.search(0, "Forest"), name, "a basic land");
        f.resolve();
        const int forest = f.first(0, "Forest");
        report(forest && f.find(forest)->tapped == (others == 2), name, others == 2 ? "three lands: it stays tapped" : "four lands: it untaps");
    }
}},
{"Toph, Greatest Earthbender", SCENARIO {
    fixture f(deck, all);
    const int land = f.field(0, "Forest");
    report(f.put(0, name, pool_of(0, 0, 0, 1, 1, 2)) > 0, name, "cast for four mana");
    f.resolve();
    report(f.aim(0, {on(land)}), name, "enters: a land you control");
    f.resolve();
    report(f.power(land) == 4 && f.toughness(land) == 4 && f.keyword_of(land, keyword::haste) && f.keyword_of(land, keyword::double_strike), name,
           "a 4/4 with haste and double strike");
    engine_detail::move_battlefield_to_graveyard(f.b, {land});
    engine_detail::grant_priority(f.b, 0);
    f.resolve();
    report(f.first(0, "Forest") && f.find(f.first(0, "Forest"))->tapped, name, "it returns tapped when it dies");
    fixture g(deck, all);
    const int other = g.field(0, "Forest"), toph = g.hold(0, name);
    engine_detail::move_card(g.b, toph, {zone::battlefield});
    engine_detail::grant_priority(g.b, 0);
    g.aim(0, {on(other)});
    g.resolve();
    report(g.first(0, name) && !g.find(other) && g.first(0, "Forest") && g.find(g.first(0, "Forest"))->tapped, name,
           "put onto the battlefield: no mana spent, so a 0/0 that dies and returns tapped");
}},
{"Cecil, Dark Knight // Cecil, Redeemed Paladin", SCENARIO {
    fixture f(deck, all);
    const int cecil = f.field(0, name), bear = f.field(0, "Grizzly Bear");
    f.attack({cecil});
    advance_to(f.b, turn_step::combat_damage);
    f.resolve();
    report(f.you.life == 18 && f.me.life == 18 && f.find(cecil)->tapped, name, "deals 2 damage: you lose 2 life; above 10 it stays");
    f.me.life = 12;
    f.next_turn_of(0);
    f.attack({cecil});
    advance_to(f.b, turn_step::combat_damage);
    f.resolve();
    report(f.me.life == 10 && f.find(cecil)->transformed && !f.find(cecil)->tapped && f.power(cecil) == 4, name, "at 10 life: untaps and transforms");
    f.next_turn_of(0);
    f.attack({cecil, bear});
    f.resolve();
    report(f.keyword_of(bear, keyword::indestructible) && !f.keyword_of(cecil, keyword::indestructible) && f.keyword_of(cecil, keyword::lifelink),
           name, "Protect: the other attackers are indestructible");
    fixture g(deck, all);
    const int blocker = g.field(1, name), attacker = g.field(0, "Grizzly Bear"), second = g.field(1, "Grizzly Bear");
    static_cast<void>(second);
    g.attack({attacker});
    advance_to(g.b, turn_step::declare_blockers);
    declare_blockers(g.b, {{attacker, blocker}});
    advance_to(g.b, turn_step::combat_damage);
    g.resolve();
    report(g.you.life == 18 && g.me.life == 20, name, "damage to a creature counts too");
}},
{"Gau, Feral Youth", SCENARIO {
    fixture f(deck, all);
    const int gau = f.field(0, name);
    f.attack({gau});
    f.resolve();
    report(f.power(gau) == 3, name, "Rage: a +1/+1 counter");
    advance_to(f.b, turn_step::end);
    report(f.b.priority.stack.empty(), name, "no trigger when no card left your graveyard");
    f.next_turn_of(1);
    const int bear = f.bury(0, "Grizzly Bear");
    engine_detail::move_card(f.b, bear, {zone::exile});
    const int life = f.you.life;
    advance_to(f.b, turn_step::end);
    f.resolve();
    report(f.you.life == life - 3, name, "each end step, if one did: damage equal to its power");
    f.next_turn_of(1);
    engine_detail::move_card(f.b, f.bury(1, "Grizzly Bear"), {zone::exile});
    const int before = f.you.life;
    advance_to(f.b, turn_step::end);
    f.resolve();
    report(f.you.life == before, name, "not for an opponent's graveyard");
}},
{"Night Nurse, Healer of Heroes", SCENARIO {
    fixture f(deck, all);
    const int old = f.bury(0, "Sol Ring"), bear = f.field(0, "Grizzly Bear");
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(bear)});
    const int dead = f.in(f.me.graveyard, "Grizzly Bear"), bolt = f.in(f.me.graveyard, "Lightning Bolt");
    report(f.put(0, name, pool_of(1, 0, 0, 0, 0, 1)) > 0, name, "cast");
    f.resolve();
    report(!f.aim(0, {on_card(old)}) && !f.aim(0, {on_card(bolt)}) && f.aim(0, {on_card(dead)}), name, "a permanent card put there this turn");
    f.resolve();
    report(f.in(f.me.hand, "Grizzly Bear"), name, "returned to hand");
}},
{"Bonecrusher Giant // Stomp", SCENARIO {
    fixture f(deck, all);
    const int giant = f.field(1, name);
    report(f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(giant)}) > 0, name, "a spell targets it");
    f.resolve();
    report(f.me.life == 18, name, "2 damage to that spell's controller");
    const int board = f.field(0, "Skateboard"), again = f.field(0, name);
    f.activate(0, board, 1, pool_of(0, 0, 0, 0, 0, 1), {on(again)});
    f.resolve();
    report(f.me.life == 18, name, "an ability doesn't count");
    cost_choice stomp;
    stomp.adventure = true;
    add_damage_shield(f.b, {1}, 5, "test shield");
    const int life = f.you.life;
    report(f.put(0, name, pool_of(0, 0, 0, 1, 0, 1), {on_player(1)}, stomp) > 0, name, "Stomp");
    f.resolve();
    report(f.you.life == life - 2 && f.in(f.b.exile, name), name, "2 damage that can't be prevented; then on an adventure");
    report(f.from_exile(0, f.in(f.b.exile, name), pool_of(0, 0, 0, 1, 0, 2)), name, "cast the Giant from exile");
}},
{"Garruk, Curse Breaker", SCENARIO {
    fixture f(deck, all);
    const int garruk = f.field(0, name), a = f.field(0, "Forest"), b = f.field(0, "Forest"), bear = f.field(0, "Grizzly Bear");
    f.find(garruk)->counters["loyalty"] = 5;
    f.find(a)->tapped = f.find(b)->tapped = true;
    report(f.activate(0, garruk, 1, {}, {on(a), on(b)}), name, "+2 with two lands");
    f.resolve();
    report(!f.find(a)->tapped && !f.find(b)->tapped && f.counters(garruk, "loyalty") == 7, name, "untaps them");
    f.next_turn_of(0);
    const auto hand = f.me.hand.size();
    report(f.activate(0, garruk, 2), name, "-3");
    f.resolve();
    report(f.count(0, "Trample Beast") == 1 && f.keyword_of(f.first(0, "Trample Beast"), keyword::trample) && f.me.hand.size() == hand + 1, name,
           "a 4/4 trampler, which draws a card");
    f.next_turn_of(0);
    const int walker = f.field(1, "Jace, the Mind Sculptor");
    f.find(walker)->counters["loyalty"] = 3;
    const int beast = f.first(0, "Trample Beast");
    report(f.activate(0, garruk, 3) && !f.find(garruk), name, "-4");
    f.resolve();
    advance_to(f.b, turn_step::declare_attackers);
    std::vector<int> attackers;
    for (int id : {bear, beast})
        for (std::size_t i = 0; i < f.me.battlefield.size(); ++i)
            if (f.me.battlefield[i].id == id) attackers.push_back(static_cast<int>(i));
    report(declare_attackers(f.b, attackers, {0, walker}), name, "attack the player and a planeswalker");
    f.resolve();
    report(f.power(bear) == 4 && f.keyword_of(bear, keyword::trample) && f.power(beast) == 4, name, "only those attacking the opponent get +2/+2 and trample");
}},
{"The Theorist, Jace Beleren", SCENARIO {
    fixture f(deck, all);
    const int jace = f.field(0, name), bear = f.field(1, "Grizzly Bear"), land = f.field(1, "Forest"), mine = f.field(0, "Grizzly Bear");
    f.find(jace)->counters["loyalty"] = 8;
    report(!f.activate(0, jace, 2, {}, {on(land)}) && !f.activate(0, jace, 2, {}, {on(mine)}) && f.activate(0, jace, 2, {}, {on(bear)}), name,
           "-2: an opponent's artifact or creature");
    f.resolve();
    report(f.in(f.you.hand, "Grizzly Bear") && f.counters(jace, "loyalty") == 6, name, "returned to hand");
    f.next_turn_of(1);
    report(f.me.cards_drawn_this_turn == 1, name, "a card in the opponent's draw step");
    f.next_turn_of(0);
    report(f.me.cards_drawn_this_turn == 1, name, "not in your own");
    f.find(jace)->counters["loyalty"] = 6;
    set_hand(f.b, 0, {f.get("Forest")});
    report(f.activate(0, jace, 3), name, "-6");
    f.resolve();
    report(f.me.hand.size() == 4 && f.counters(mine, "+1/+1") == 4, name, "draw three, then counters for four cards in hand");
    const int other = f.field(0, name);
    f.find(other)->counters["loyalty"] = 3;
    f.activate(0, other, 1);
    f.resolve();
    report(f.count(0, "Blue Illusion") == 1, name, "+1: an Illusion");
}},
{"Wan Shi Tong, Librarian", SCENARIO {
    fixture f(deck, all);
    set_hand(f.b, 0, {});
    cost_choice x;
    x.x = 5;
    report(f.put(0, name, pool_of(0, 2, 0, 0, 0, 5), {}, x) > 0, name, "X = 5");
    f.resolve();
    const int bird = f.first(0, name);
    report(bird && f.counters(bird, "+1/+1") == 5 && f.me.cards_drawn_this_turn == 2, name, "five counters, two cards");
    const auto hand = f.me.hand.size();
    f.stock(1, "Forest");
    f.b.active_player = 1;
    engine_detail::grant_priority(f.b, 1);
    f.put(1, "Entomb", pool_of(0, 0, 1, 0, 0, 0));
    f.resolve();
    f.search(1, "Forest");
    f.resolve();
    report(f.counters(bird, "+1/+1") == 6 && f.me.hand.size() == hand + 1, name, "an opponent's search: a counter and a card");
    f.b.active_player = 0;
    engine_detail::grant_priority(f.b, 0);
    f.stock(0, "Forest");
    f.put(0, "Entomb", pool_of(0, 0, 1, 0, 0, 0));
    f.resolve();
    f.search(0, "Forest");
    f.resolve();
    report(f.counters(bird, "+1/+1") == 6, name, "not your own");
}},
{"Into the Flood Maw", SCENARIO {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear"), ring = f.field(1, "Sol Ring"), land = f.field(1, "Forest");
    cost_choice plain, gift;
    plain.modes = {1};
    gift.modes = {2};
    gift.kicked = true;
    report(!f.put(0, name, pool_of(0, 1, 0, 0, 0, 0), {on(ring)}, plain) && f.put(0, name, pool_of(0, 1, 0, 0, 0, 0), {on(bear)}, plain) > 0, name,
           "without the gift: a creature");
    f.resolve();
    report(f.in(f.you.hand, "Grizzly Bear") && f.count(1, "Fish") == 0, name, "returned, and no Fish");
    report(!f.put(0, name, pool_of(0, 1, 0, 0, 0, 0), {on(land)}, gift) && f.put(0, name, pool_of(0, 1, 0, 0, 0, 0), {on(ring)}, gift) > 0, name,
           "with the gift: a nonland permanent");
    f.resolve();
    report(f.in(f.you.hand, "Sol Ring") && f.count(1, "Fish") == 1 && f.find(f.first(1, "Fish"))->tapped, name, "they get a tapped Fish");
}},
{"Paradoxical Outcome", SCENARIO {
    fixture f(deck, all);
    const int ring = f.field(0, "Sol Ring"), jet = f.field(0, "Mox Jet"), ruby = f.field(0, "Mox Ruby"), theirs = f.field(1, "Mox Pearl"),
              land = f.field(0, "Forest");
    set_hand(f.b, 0, {});
    report(!f.put(0, name, pool_of(0, 1, 0, 0, 0, 3), {on(theirs)}) && !f.put(0, name, pool_of(0, 1, 0, 0, 0, 3), {on(land)}) &&
               !f.put(0, name, pool_of(0, 1, 0, 0, 0, 3), {on(ring), on(ring)}), name, "nonland permanents you control, each once");
    set_hand(f.b, 0, {});
    const int held = f.hold(0, name);
    f.me.mana = pool_of(0, 1, 0, 0, 0, 3);
    std::set<std::size_t> sizes;
    for (const auto& each : legal_game_actions(f.b, 0))
        if (const auto* play = std::get_if<play_action>(&each.payload); play && play->object_id == held) sizes.insert(play->targets.size());
    report(sizes == std::set<std::size_t>{0, 1, 2, 3}, name, "any number is a legal action");
    set_hand(f.b, 0, {});
    report(f.put(0, name, pool_of(0, 1, 0, 0, 0, 3), {on(ring), on(jet)}) > 0, name, "two targets");
    f.resolve();
    report(!f.find(ring) && !f.find(jet) && f.find(ruby) && f.me.hand.size() == 4 && f.me.cards_drawn_this_turn == 2, name, "returned; two cards drawn");
    set_hand(f.b, 0, {});
    report(f.put(0, name, pool_of(0, 1, 0, 0, 0, 3)) > 0, name, "no targets");
    f.resolve();
    report(f.me.hand.empty(), name, "draws nothing");
}},
{"Seasoned Cryomancer", SCENARIO {
    fixture f(deck, all);
    const int a = f.field(1, "Grizzly Bear"), b = f.field(1, "Grizzly Bear");
    set_hand(f.b, 0, {});
    const int bolt = f.hold(0, "Lightning Bolt"), forest = f.hold(0, "Forest");
    f.put(0, name, pool_of(0, 2, 0, 0, 0, 1));
    f.resolve();
    report(f.me.hand.size() == 4 && f.pick_hand(0, {bolt, forest}), name, "draw two, discard two");
    report(!f.aim(0, {on(a), on(b)}) && f.aim(0, {on(a)}), name, "one nonland card: up to one target");
    f.resolve();
    report(f.find(a)->tapped && f.counters(a, "stun") == 1 && !f.find(b)->tapped, name, "tapped and stunned");
    const int buried = f.bury(0, name);
    const auto hand = f.me.hand.size();
    report(f.activate(0, buried, 1, pool_of(0, 2, 0, 0, 0, 3)) && f.in(f.b.exile, name), name, "exile it from the graveyard");
    f.resolve();
    report(f.me.hand.size() == hand + 2, name, "draw two");
    fixture g(deck, all);
    set_hand(g.b, 0, {});
    const int one = g.hold(0, "Forest"), two = g.hold(0, "Forest");
    g.put(0, name, pool_of(0, 2, 0, 0, 0, 1));
    g.resolve();
    g.pick_hand(0, {one, two});
    report(trigger_choice_player(g.b) < 0 && g.b.priority.stack.empty(), name, "two lands: nothing more");
}},
{"Murktide Regent", SCENARIO {
    fixture f(deck, all);
    cost_choice delve;
    for (const char* each : {"Lightning Bolt", "Time Walk", "Forest", "Grizzly Bear", "Brainstorm"}) delve.delve_ids.push_back(f.bury(0, each));
    report(f.put(0, name, pool_of(0, 2, 0, 0, 0, 0), {}, delve) > 0, name, "delve five for {U}{U}");
    f.resolve();
    const int dragon = f.first(0, name);
    report(dragon && f.counters(dragon, "+1/+1") == 3 && f.power(dragon) == 6, name, "a counter for each instant and sorcery card");
    engine_detail::move_card(f.b, f.bury(0, "Lightning Bolt"), {zone::exile});
    engine_detail::move_card(f.b, f.bury(0, "Forest"), {zone::exile});
    engine_detail::move_card(f.b, f.bury(1, "Lightning Bolt"), {zone::exile});
    engine_detail::grant_priority(f.b, 0);
    f.resolve();
    report(f.counters(dragon, "+1/+1") == 4, name, "another when one leaves your graveyard, and only yours");
    const int looting = f.bury(0, "Faithless Looting");
    f.from_graveyard(0, looting, pool_of(0, 0, 0, 1, 0, 2));
    f.resolve();
    report(f.counters(dragon, "+1/+1") == 5, name, "also when it is cast from there");
}},
};
}

const std::vector<std::string> cube_mtgo3_cards_with_tests = names_of(table);

void run_cube_mtgo3_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "MTGO Vintage Cube additions, part 3\n";
    run_scenarios(table, deck, all);
}
