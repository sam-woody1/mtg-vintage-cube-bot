// Behaviour tests for the Stage 7 part 2 (lane A) cube cards: Fatal Push, Doctor Doom, Carnage
// Interpreter, Scythecat Cub, Omnath, Locus of Creation, Jace, Wielder of Mysteries, Formidable
// Speaker, Sewer-veillance Cam, Leatherhead, Swamp Stalker and Arwen, Mortal Queen.
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_search.h"
#include "optional_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7d_cards_with_tests = {
    "Fatal Push", "Doctor Doom", "Carnage Interpreter", "Scythecat Cub", "Omnath, Locus of Creation",
    "Jace, Wielder of Mysteries", "Formidable Speaker", "Sewer-veillance Cam", "Leatherhead, Swamp Stalker",
    "Arwen, Mortal Queen"};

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

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool has(int id, keyword ability) const {
        return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), ability);
    }
    bool tapped(int id) const { return find_permanent(b, id) && find_permanent(b, id)->tapped; }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // Player 0 plays a land from hand; true if the play was accepted.
    bool play_land(const std::string& name) {
        engine_detail::grant_priority(b, 0);
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].lands_played_this_turn = 0;
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {}, {}}});
    }
    // A pending trigger is put on the stack with `targets`; true if it was accepted.
    bool aim(std::vector<target> targets) {
        engine_detail::grant_priority(b, 0);
        return trigger_choice_player(b) == 0 && apply_game_action(b, {0, trigger_action{0, std::move(targets)}});
    }
    // Resolves until a "you may" is asked of player 0 and answers it. False if nothing was asked.
    bool answer(bool accept, const std::string& action = {}) {
        engine_detail::grant_priority(b, 0);
        resolve_pending(b);
        const auto ask = optional_choice_for(b, 0);
        if (!ask || (!action.empty() && ask->action != action)) return false;
        CHECK(apply_game_action(b, {0, optional_action{ask->request_id, accept}}));
        return true;
    }
    void lose(int id) { engine_detail::move_card(b, id, {zone::graveyard}); }
};

void test_fatal_push(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fatal Push";
    const mana_pool cost = pool_of(0, 0, 1, 0, 0, 0);
    {   // Mana value 2 or less.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int boar = f.field(1, "Raging Boar");
        report(f.cast(name, cost, {at(bear)}) && !find_permanent(f.b, bear), name, "destroys a mana value 2 creature");
        report(f.cast(name, cost, {at(boar)}) && find_permanent(f.b, boar), name, "not mana value 3 without revolt");
        report(f.in_zone(f.b.players[0].graveyard, name), name, "and still resolves");
    }
    {   // Revolt: mana value 4 or less.
        fixture f(deck, all);
        const int boar = f.field(1, "Raging Boar");
        const int brute = f.field(1, "Venomhide Brute");
        const int charger = f.field(1, "Tusked Charger");
        f.lose(f.field(0, "Sol Ring"));
        report(f.cast(name, cost, {at(boar)}) && !find_permanent(f.b, boar), name, "revolt: mana value 3 dies");
        report(f.cast(name, cost, {at(brute)}) && !find_permanent(f.b, brute), name, "revolt: mana value 4 dies");
        report(f.cast(name, cost, {at(charger)}) && find_permanent(f.b, charger), name, "mana value 5 survives");
    }
    {   // A fetch land cracked this turn is revolt.
        fixture f(deck, all);
        const int brute = f.field(1, "Venomhide Brute");
        const int mesa = f.field(0, "Arid Mesa");
        report(f.activate(0, mesa, 1), name, "crack a fetch land");
        resolve_pending(f.b);
        if (const auto view = library_search_for(f.b, 0)) choose_library_card(f.b, 0, view->request_id, std::nullopt);
        report(f.cast(name, cost, {at(brute)}) && !find_permanent(f.b, brute), name, "the fetch land leaving is revolt");
    }
    {   // The opponent's permanent leaving isn't revolt, nor one of yours last turn.
        fixture f(deck, all);
        const int brute = f.field(1, "Venomhide Brute");
        f.lose(f.field(1, "Sol Ring"));
        report(f.cast(name, cost, {at(brute)}) && find_permanent(f.b, brute), name, "not the opponent's permanent");
        f.lose(f.field(0, "Sol Ring"));
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        report(f.cast(name, cost, {at(brute)}) && find_permanent(f.b, brute), name, "nor one in an earlier turn");
    }
}

void test_doctor_doom(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Doctor Doom";
    fixture f(deck, all);
    report(!f.cast(name, pool_of(0, 0, 1, 0, 0, 5)), name, "costs {4}{B}{B}");
    report(f.cast(name, pool_of(0, 0, 2, 0, 0, 4)), name, "cast for {4}{B}{B}");
    const int doom = f.first(0, name);
    report(f.count(0, "Doombot") == 2, name, "creates two Doombots");
    std::vector<int> bots;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == "Doombot") bots.push_back(each.id);
    if (bots.size() != 2) return;
    const auto& bot = *find_permanent(f.b, bots.front());
    report(bot.source->token && bot.source->has_type(card_type::artifact) && bot.source->has_type(card_type::creature) &&
           f.power(bot.id) == 3 && f.toughness(bot.id) == 3 && current_characteristics(f.b, bot).colors == 0, name,
           "3/3 colorless artifact creature tokens");
    report(f.has(doom, keyword::indestructible), name, "indestructible with an artifact creature");
    f.lose(bots[0]);
    report(f.has(doom, keyword::indestructible), name, "one Doombot is enough");
    f.lose(bots[1]);
    report(!f.has(doom, keyword::indestructible), name, "no artifact creature: not indestructible");
    f.field(0, "Sol Ring");
    f.field(1, "Doombot");
    report(!f.has(doom, keyword::indestructible), name, "a noncreature artifact or the opponent's doesn't count");
    f.field(0, "Doombot");
    report(f.has(doom, keyword::indestructible), name, "another artifact creature: indestructible again");
    // At the beginning of your end step: draw a card and lose 1 life.
    const auto hand = f.b.players[0].hand.size();
    const int life = f.b.players[0].life;
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].life == life - 1, name,
           "your end step: draw a card and lose 1 life");
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::end);   // the opponent's end step
    resolve_pending(f.b);
    report(f.b.active_player == 1 && f.b.players[0].life == life - 1, name, "not on the opponent's end step");
}

void test_carnage_interpreter(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Carnage Interpreter";
    fixture f(deck, all);
    set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Lightning Bolt"), f.get("Sol Ring")});
    report(f.cast(name, pool_of(0, 0, 1, 1, 0, 1)), name, "cast for {1}{B/R}{B/R}");
    const int interpreter = f.first(0, name);
    report(f.b.players[0].hand.empty() && f.b.players[0].graveyard.size() == 3, name, "discards the hand");
    report(f.count(0, "Clue") == 4, name, "investigates four times");
    report(f.power(interpreter) == 5 && f.toughness(interpreter) == 5 && f.has(interpreter, keyword::menace), name,
           "no cards in hand: 5/5 with menace");
    put_in_hand(f.b, 0, f.get("Grizzly Bear"));
    report(f.power(interpreter) == 5 && f.has(interpreter, keyword::menace), name, "one card: still");
    put_in_hand(f.b, 0, f.get("Grizzly Bear"));
    report(f.power(interpreter) == 3 && f.toughness(interpreter) == 3 && !f.has(interpreter, keyword::menace), name,
           "two cards: a 3/3 without menace");
    set_hand(f.b, 1, {});
    report(f.power(interpreter) == 3, name, "only your hand counts");
}

void test_scythecat_cub(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Scythecat Cub";
    fixture f(deck, all);
    const int cub = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    report(f.has(cub, keyword::trample) && f.power(cub) == 2, name, "a 2/2 with trample");
    report(f.play_land("Forest"), name, "play a land");
    report(!f.aim({at(theirs)}), name, "landfall: not the opponent's creature");
    report(f.aim({at(bear)}), name, "a creature you control");
    resolve_pending(f.b);
    report(f.counters(bear, "+1/+1") == 1, name, "first: a +1/+1 counter");
    find_permanent(f.b, bear)->counters["+1/+1"] = 3;
    report(f.play_land("Forest") && f.aim({at(bear)}), name, "second land");
    resolve_pending(f.b);
    report(f.counters(bear, "+1/+1") == 6, name, "second time: doubled instead (3 -> 6)");
    report(f.play_land("Forest") && f.aim({at(cub)}), name, "third land");
    resolve_pending(f.b);
    report(f.counters(cub, "+1/+1") == 1 && f.counters(bear, "+1/+1") == 6, name, "third time: a counter again");
    // The opponent's land doesn't trigger it.
    const int their_land = put_in_hand(f.b, 1, f.get("Forest"));
    engine_detail::move_card(f.b, f.b.players[1].hand[their_land].id, {zone::battlefield, 1});
    engine_detail::grant_priority(f.b, 0);
    report(trigger_choice_player(f.b) == -1 && f.b.priority.stack.empty(), name, "not the opponent's land");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(f.play_land("Forest") && f.aim({at(cub)}), name, "next turn");
    resolve_pending(f.b);
    report(f.counters(cub, "+1/+1") == 2, name, "first time again: a counter");
    report(f.play_land("Forest") && f.aim({at(cub)}), name, "and a second");
    resolve_pending(f.b);
    report(f.counters(cub, "+1/+1") == 4, name, "doubled");
}

void test_omnath(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Omnath, Locus of Creation";
    fixture f(deck, all);
    const auto hand = f.b.players[0].hand.size();
    report(f.cast(name, pool_of(1, 1, 0, 1, 1, 0)), name, "cast for {R}{G}{W}{U}");
    report(f.b.players[0].hand.size() == hand + 1, name, "enters: draw a card");
    const int walker = f.field(1, "Ashen Tactician");
    find_permanent(f.b, walker)->counters["loyalty"] = 5;
    const int mine = f.field(0, "Ashen Tactician");
    find_permanent(f.b, mine)->counters["loyalty"] = 5;
    const int theirs = f.field(1, "Grizzly Bear");
    const int life = f.b.players[0].life;
    const int their_life = f.b.players[1].life;
    // The opponent's land doesn't trigger it.
    const int their_land = put_in_hand(f.b, 1, f.get("Forest"));
    engine_detail::move_card(f.b, f.b.players[1].hand[their_land].id, {zone::battlefield, 1});
    resolve_pending(f.b);
    report(f.b.players[0].life == life, name, "not the opponent's land");
    report(f.play_land("Forest"), name, "first land");
    resolve_pending(f.b);
    report(f.b.players[0].life == life + 4 && f.b.players[0].mana.total() == 0, name, "first time: gain 4 life");
    report(f.play_land("Forest"), name, "second land");
    resolve_pending(f.b);
    const auto& pool = f.b.players[0].mana;
    report(pool.red == 1 && pool.green == 1 && pool.white == 1 && pool.blue == 1 && pool.total() == 4 &&
           f.b.players[0].life == life + 4 && f.b.players[1].life == their_life, name,
           "second time: add {R}{G}{W}{U}, and no damage");
    f.b.players[0].mana = {};
    report(f.play_land("Forest"), name, "third land");
    resolve_pending(f.b);
    report(f.b.players[1].life == their_life - 4 && f.counters(walker, "loyalty") == 1, name,
           "third time: 4 damage to the opponent and their planeswalker");
    report(f.counters(mine, "loyalty") == 5 && f.b.players[0].life == life + 4 && f.b.players[0].mana.total() == 0,
           name, "not your planeswalker; no life or mana");
    report(find_permanent(f.b, theirs) && find_permanent(f.b, theirs)->damage_marked == 0, name,
           "not their creatures");
    report(f.play_land("Forest"), name, "fourth land");
    resolve_pending(f.b);
    report(f.b.players[1].life == their_life - 4 && f.b.players[0].life == life + 4 &&
           f.b.players[0].mana.total() == 0, name, "fourth time: nothing");
}

void test_jace(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Jace, Wielder of Mysteries";
    {   // +1: target player mills two cards. Draw a card.
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 3, 0, 0, 0, 1)), name, "cast for {1}{U}{U}{U}");
        const int jace = f.first(0, name);
        report(f.counters(jace, "loyalty") == 4, name, "4 loyalty");
        const auto their_library = f.b.players[1].library.size();
        const auto their_graveyard = f.b.players[1].graveyard.size();
        const auto hand = f.b.players[0].hand.size();
        report(f.activate(0, jace, 1, {player(1)}), name, "+1 targeting the opponent");
        resolve_pending(f.b);
        report(f.b.players[1].library.size() == their_library - 2 &&
               f.b.players[1].graveyard.size() == their_graveyard + 2, name, "they mill two");
        report(f.b.players[0].hand.size() == hand + 1 && f.counters(jace, "loyalty") == 5, name,
               "you draw a card; 5 loyalty");
    }
    {   // Drawing from an empty library wins instead.
        fixture f(deck, all);
        const int jace = f.field(0, name);
        find_permanent(f.b, jace)->counters["loyalty"] = 4;
        f.b.players[0].library.clear();
        report(f.activate(0, jace, 1, {player(1)}), name, "+1 with an empty library");
        resolve_pending(f.b);
        report(f.b.step == turn_step::game_over && f.b.winner == 0, name, "the draw wins the game");
    }
    for (const int cards : {7, 8}) {   // −8: draw seven, then win if the library is empty.
        fixture f(deck, all);
        const int jace = f.field(0, name);
        find_permanent(f.b, jace)->counters["loyalty"] = 8;
        f.b.players[0].library.resize(static_cast<std::size_t>(cards));
        report(f.activate(0, jace, 2), name, "-8");
        resolve_pending(f.b);
        if (cards == 7)
            report(f.b.step == turn_step::game_over && f.b.winner == 0, name, "seven drawn, library empty: you win");
        else
            report(f.b.step != turn_step::game_over && f.b.players[0].library.size() == 1, name,
                   "a card left: no win");
    }
    {   // −8 needs 8 loyalty.
        fixture f(deck, all);
        const int jace = f.field(0, name);
        find_permanent(f.b, jace)->counters["loyalty"] = 7;
        report(!f.activate(0, jace, 2), name, "-8 with 7 loyalty: no");
    }
}

void test_formidable_speaker(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Formidable Speaker";
    {   // Discard a card: search for a creature card.
        fixture f(deck, all);
        auto& library = f.b.players[0].library;
        library.insert(library.begin() + 3, engine_detail::make_card_instance(f.b, 0, f.get("Raging Boar")));
        const int boar = library[3].id;
        library.insert(library.begin() + 4, engine_detail::make_card_instance(f.b, 0, f.get("Lightning Bolt")));
        const int bolt = library[4].id;
        set_hand(f.b, 0, {f.get("Sol Ring"), f.get("Lightning Bolt")});
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(0, 0, 0, 0, 1, 2)) > 0, name, "cast for {2}{G}");
        report(f.answer(true, "discard"), name, "you may discard a card");
        const auto pick = hand_choice_for(f.b, 0);
        report(pick && pick->count == 1, name, "choose the card to discard");
        if (pick) CHECK(choose_hand_cards(f.b, 0, pick->request_id, {pick->cards.front().object_id}));
        resolve_pending(f.b);
        const auto view = library_search_for(f.b, 0);
        const auto offered = [&](int id) {
            return view && std::any_of(view->options.begin(), view->options.end(),
                                       [&](const auto& option) { return option.object_id == id; });
        };
        report(offered(boar) && !offered(bolt), name, "a creature card only");
        if (view) CHECK(choose_library_card(f.b, 0, view->request_id, boar));
        report(f.in_zone(f.b.players[0].graveyard, "Sol Ring") && f.in_zone(f.b.players[0].hand, "Raging Boar") &&
               f.b.players[0].hand.size() == 2, name, "discarded one; the creature is in hand");
    }
    for (const bool empty : {false, true}) {   // Decline, or nothing to discard: no search.
        fixture f(deck, all);
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(0, 0, 0, 0, 1, 2)) > 0, name, "cast");
        set_hand(f.b, 0, empty ? std::vector<card>{} : std::vector<card>{f.get("Sol Ring")});
        report(f.answer(empty, "discard"), name, empty ? "yes, with an empty hand" : "decline");
        resolve_pending(f.b);
        report(!library_search_for(f.b, 0) && f.b.players[0].hand.size() == (empty ? 0u : 1u), name,
               "no search");
    }
    {   // {1}, {T}: untap another target permanent.
        fixture f(deck, all);
        const int speaker = f.field(0, name);
        const int ring = f.field(0, "Sol Ring");
        const int theirs = f.field(1, "Grizzly Bear");
        find_permanent(f.b, ring)->tapped = true;
        find_permanent(f.b, theirs)->tapped = true;
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        report(!f.activate(0, speaker, 1, {at(speaker)}), name, "not itself");
        report(f.activate(0, speaker, 1, {at(ring)}), name, "{1}, {T}");
        resolve_pending(f.b);
        report(!f.tapped(ring) && f.tapped(speaker), name, "untaps the Sol Ring");
        find_permanent(f.b, speaker)->tapped = false;
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        report(f.activate(0, speaker, 1, {at(theirs)}), name, "any player's permanent");
        resolve_pending(f.b);
        report(!f.tapped(theirs), name, "untapped");
    }
}

void test_sewer_cam(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sewer-veillance Cam";
    fixture f(deck, all);
    const int theirs = f.field(1, "Grizzly Bear");
    const int bear = f.field(0, "Grizzly Bear");
    find_permanent(f.b, bear)->tapped = true;
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "a spell on the stack");
    report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 0)) > 0, name, "flash: cast for {U}");
    resolve_pending(f.b);
    const int cam = f.first(0, name);
    report(cam > 0, name, "on the battlefield");
    report(f.aim({at(theirs)}), name, "enters: target creature");
    report(f.answer(true, "tap_or_untap"), name, "you may tap or untap it");
    resolve_pending(f.b);
    report(f.tapped(theirs), name, "the untapped creature is tapped");
    // {3}{U}, sacrifice: draw two; leaving the battlefield, untap your tapped creature.
    const auto hand = f.b.players[0].hand.size();
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 4);
    report(!f.activate(0, cam, 1), name, "costs {3}{U}");
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 3);
    report(f.activate(0, cam, 1), name, "{3}{U}, sacrifice it");
    report(!find_permanent(f.b, cam), name, "sacrificed");
    report(f.aim({at(bear)}), name, "leaves: target creature");
    report(f.answer(true, "tap_or_untap"), name, "yes");
    resolve_pending(f.b);
    report(!f.tapped(bear) && f.b.players[0].hand.size() == hand + 2, name, "untaps yours; draw two");
    // Declining leaves it alone.
    f.field(0, name);
    const int again = f.first(0, name);
    f.lose(again);
    report(f.aim({at(theirs)}) && f.answer(false, "tap_or_untap"), name, "decline");
    resolve_pending(f.b);
    report(f.tapped(theirs), name, "still tapped");
}

void test_leatherhead(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Leatherhead, Swamp Stalker";
    for (const bool accept : {true, false}) {
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 0, 0, 0, 2, 2)), name, "cast for {2}{G}{G}");
        const int croc = f.first(0, name);
        report(f.counters(croc, "hexproof") == 1 && f.has(croc, keyword::hexproof) && f.has(croc, keyword::trample),
               name, "enters with a hexproof counter: hexproof and trample");
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(croc)}) == 0, name,
               "the opponent can't target her");
        find_permanent(f.b, croc)->summoning_sick = false;
        const int ring = f.field(1, "Sol Ring");
        const int my_ring = f.field(0, "Sol Ring");
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {0, attack_action{{croc}}}), name, "attacks");
        for (int i = 0; i < 10 && !optional_choice_for(f.b, 0) && f.b.step != turn_step::main2; ++i)
            advance_one(f.b);
        report(f.b.players[1].life == 15, name, "5 combat damage to the player");
        report(f.answer(accept, "remove a hexproof counter"), name, "you may remove a counter");
        if (accept) {
            report(!f.aim({at(my_ring)}), name, "not your artifact");
            report(f.aim({at(ring)}), name, "when you do: target their artifact");
        }
        resolve_pending(f.b);
        report(f.counters(croc, "hexproof") == (accept ? 0 : 1) && f.has(croc, keyword::hexproof) == !accept, name,
               accept ? "the counter is gone, and hexproof with it" : "declined: she keeps it");
        report((find_permanent(f.b, ring) == nullptr) == accept && find_permanent(f.b, my_ring) &&
               f.in_zone(f.b.players[1].graveyard, "Sol Ring") == accept, name,
               accept ? "their artifact is destroyed" : "nothing destroyed");
    }
    {   // With no counter, nothing is asked.
        fixture f(deck, all);
        const int croc = f.field(0, name);
        f.field(1, "Sol Ring");
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {0, attack_action{{croc}}}), name, "attacks without counters");
        for (int i = 0; i < 10 && !optional_choice_for(f.b, 0) && f.b.step != turn_step::main2; ++i)
            advance_one(f.b);
        report(!optional_choice_for(f.b, 0) && trigger_choice_player(f.b) == -1, name, "nothing to remove");
    }
}

void test_arwen(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Arwen, Mortal Queen";
    fixture f(deck, all);
    report(f.cast(name, pool_of(1, 0, 0, 0, 1, 1)), name, "cast for {1}{G}{W}");
    const int arwen = f.first(0, name);
    report(f.counters(arwen, "indestructible") == 1 && f.has(arwen, keyword::indestructible), name,
           "enters with an indestructible counter: indestructible");
    const int bear = f.field(0, "Grizzly Bear");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(!f.activate(0, arwen, 1, {at(arwen)}), name, "another target creature");
    report(f.activate(0, arwen, 1, {at(bear)}), name, "{1}, remove the counter");
    report(f.counters(arwen, "indestructible") == 0, name, "the counter is the cost");
    resolve_pending(f.b);
    report(f.has(bear, keyword::indestructible) && f.counters(bear, "+1/+1") == 1 && f.counters(bear, "lifelink") == 1 &&
           f.has(bear, keyword::lifelink) && f.power(bear) == 3, name,
           "it gains indestructible, a +1/+1 and a lifelink counter");
    report(f.counters(arwen, "+1/+1") == 1 && f.has(arwen, keyword::lifelink) && f.power(arwen) == 3 &&
           !f.has(arwen, keyword::indestructible), name, "Arwen gets them too, and isn't indestructible now");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(!f.activate(0, arwen, 1, {at(bear)}), name, "no counter: can't activate again");
    f.next_upkeep_of(1);
    report(!f.has(bear, keyword::indestructible) && f.has(bear, keyword::lifelink) && f.power(bear) == 3, name,
           "indestructible ends with the turn; the counters stay");
}
}

void run_cube_stage7d_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 7 part 2 (lane A)\n";
    test_fatal_push(deck, all);
    test_doctor_doom(deck, all);
    test_carnage_interpreter(deck, all);
    test_scythecat_cub(deck, all);
    test_omnath(deck, all);
    test_jace(deck, all);
    test_formidable_speaker(deck, all);
    test_sewer_cam(deck, all);
    test_leatherhead(deck, all);
    test_arwen(deck, all);
}
