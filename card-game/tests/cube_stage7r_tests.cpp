// Behaviour tests for the Stage 7 part 5 (lane O) cube cards: the channel lands Boseiju, Who
// Endures and Otawara, Soaring City, the Lhurgoyfs Barrowgoyf and Pyrogoyf, and Council's Judgment.
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_look.h"
#include "library_search.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "stack.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7r_cards_with_tests = {
    "Boseiju, Who Endures", "Otawara, Soaring City", "Barrowgoyf", "Pyrogoyf", "Council's Judgment"};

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
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    int in_hand(int who, const std::string& name) { return b.players[who].hand[put_in_hand(b, who, get(name))].id; }
    // Activates the channel ability of a card in player 0's hand with exactly this mana.
    bool channel(int id, const mana_pool& pool, std::vector<target> targets) {
        b.players[0].mana = pool;
        return apply_game_action(b, {0, activate_action{id, 1, std::move(targets), {}}});
    }
    void empty_graveyards() {
        b.players[0].graveyard.clear();
        b.players[1].graveyard.clear();
    }
    void place(const std::vector<target>& targets) {
        for (int i = 0; i < 10 && trigger_choice_player(b) >= 0; ++i) {
            const int who = trigger_choice_player(b);
            if (!choose_trigger(b, who, 0) && !choose_trigger(b, who, 0, targets)) break;
        }
        resolve_pending(b);
    }
    bool vote(int who, int id) {
        const auto ask = permanent_choice_for(b, who);
        return ask && apply_game_action(b, {who, permanent_choice_action{ask->request_id, {id}}});
    }
};

void test_boseiju(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Boseiju, Who Endures";
    report(fixture(deck, all).get(name).produces.g_cost == 1, name, "{T}: Add {G}");
    for (const bool accept : {true, false}) {
        fixture f(deck, all);
        const int strip = f.field(1, "Strip Mine");
        const int forest = f.field(1, "Forest");
        const int bear = f.field(1, "Grizzly Bear");
        const int mine = f.field(0, "Wasteland");
        const int dual = put_on_library_top(f.b, 1, f.get("Tropical Island"));
        const int other = put_on_library_top(f.b, 1, f.get("Strip Mine"));
        const int boseiju = f.in_hand(0, name);
        report(!f.channel(boseiju, pool_of(0, 0, 0, 0, 1, 0), {at(strip)}), name, "{1}{G} with no legendary creature");
        report(!f.channel(boseiju, pool_of(0, 0, 0, 0, 2, 0), {at(forest)}), name, "not a basic land");
        report(!f.channel(boseiju, pool_of(0, 0, 0, 0, 2, 0), {at(bear)}), name, "not a creature");
        report(!f.channel(boseiju, pool_of(0, 0, 0, 0, 2, 0), {at(mine)}), name, "only an opponent's permanent");
        report(f.channel(boseiju, pool_of(0, 0, 0, 0, 2, 0), {at(strip)}), name, "channel: their nonbasic land");
        report(f.in_zone(f.b.players[0].graveyard, name), name, "discarded to pay");
        resolve_pending(f.b);
        report(!find_permanent(f.b, strip), name, "destroyed");
        const auto ask = optional_choice_for(f.b, 1);
        report(ask && !optional_choice_for(f.b, 0), name, "that player may search");
        if (!ask) continue;
        CHECK(apply_game_action(f.b, {1, optional_action{ask->request_id, accept}}));
        if (!accept) {
            report(!library_search_for(f.b, 1) && f.count(1, "Tropical Island") == 0, name, "declined: no land");
            continue;
        }
        const auto view = library_search_for(f.b, 1);
        report(view.has_value(), name, "they search their library");
        if (!view) continue;
        const auto offered = [&](int id) {
            return std::any_of(view->options.begin(), view->options.end(), [&](const auto& o) { return o.object_id == id; });
        };
        report(offered(dual) && !offered(other), name, "a land card with a basic land type");
        CHECK(apply_game_action(f.b, {1, search_action{view->request_id, dual}}));
        const int land = f.first(1, "Tropical Island");
        report(land && !find_permanent(f.b, land)->tapped, name, "onto the battlefield untapped, under their control");
    }
    {   // An artifact or an enchantment; {1} less for each legendary creature you control.
        fixture f(deck, all);
        const int mox = f.field(1, "Mox Jet");
        f.field(0, "Thalia, Guardian of Thraben");
        const int boseiju = f.in_hand(0, name);
        report(!f.channel(boseiju, pool_of(0, 0, 0, 0, 0, 1), {at(mox)}), name, "the {G} is still due");
        report(f.channel(boseiju, pool_of(0, 0, 0, 0, 1, 0), {at(mox)}), name, "{G} with a legendary creature");
        resolve_pending(f.b);
        if (const auto ask = optional_choice_for(f.b, 1)) CHECK(apply_game_action(f.b, {1, optional_action{ask->request_id, false}}));
        report(!find_permanent(f.b, mox), name, "an artifact is destroyed");
    }
}

void test_otawara(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Otawara, Soaring City";
    report(fixture(deck, all).get(name).produces.u_cost == 1, name, "{T}: Add {U}");
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int land = f.field(1, "Forest");
    const int mine = f.field(0, "Grizzly Bear");
    const int otawara = f.in_hand(0, name);
    report(!f.channel(otawara, pool_of(0, 3, 0, 0, 0, 0), {at(bear)}), name, "{3}{U}");
    report(!f.channel(otawara, pool_of(0, 4, 0, 0, 0, 0), {at(land)}), name, "not a land");
    f.field(0, "Thalia, Guardian of Thraben");
    f.field(0, "Ragavan, Nimble Pilferer");
    report(f.channel(otawara, pool_of(0, 2, 0, 0, 0, 0), {at(bear)}), name, "{1}{U} with two legendary creatures");
    resolve_pending(f.b);
    report(!find_permanent(f.b, bear) && f.in_zone(f.b.players[1].hand, "Grizzly Bear"), name,
           "returned to its owner's hand");
    const int second = f.in_hand(0, name);
    report(f.channel(second, pool_of(0, 2, 0, 0, 0, 0), {at(mine)}), name, "your own creature too");
    resolve_pending(f.b);
    report(!find_permanent(f.b, mine) && f.in_zone(f.b.players[0].graveyard, name), name, "bounced; Otawara discarded");
}

void test_barrowgoyf(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Barrowgoyf";
    const card printed = find_card(all, name);
    report(printed.has_keyword(keyword::deathtouch) && printed.has_keyword(keyword::lifelink) && printed.power == 0 &&
               printed.toughness == 1,
           name, "deathtouch, lifelink, printed */1+*");
    fixture f(deck, all);
    f.empty_graveyards();
    const int goyf = f.field(0, name);
    report(f.power(goyf) == 0 && f.toughness(goyf) == 1, name, "0/1 with empty graveyards");
    add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
    report(f.power(goyf) == 2 && f.toughness(goyf) == 3, name, "creature and instant: 2/3");
    f.next_upkeep_of(0);
    f.empty_graveyards();
    add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
    advance_to(f.b, turn_step::declare_attackers);
    // The draw step drew the top card; put two known cards back on top.
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    CHECK(declare_attackers(f.b, {f.index_of(0, goyf)}, {}));
    for (int i = 0; i < 40 && !optional_choice_for(f.b, 0) && f.b.step != turn_step::end_combat; ++i) advance_one(f.b);
    report(f.b.players[1].life == 18 && f.b.players[0].life == 22, name, "2 combat damage, lifelink");
    const auto ask = optional_choice_for(f.b, 0);
    report(ask.has_value(), name, "you may mill that many");
    if (!ask) return;
    CHECK(apply_game_action(f.b, {0, optional_action{ask->request_id, true}}));
    const auto look = library_look_for(f.b, 0);
    report(look && look->cards.size() == 2 && look->cards[0].can_take && !look->cards[1].can_take, name,
           "two cards milled; a creature card may be put into your hand");
    if (!look) return;
    library_look_choice choice;
    choice.hand = {look->cards[0].object_id};
    choice.graveyard = {look->cards[1].object_id};
    CHECK(apply_game_action(f.b, {0, look_action{look->request_id, choice}}));
    report(f.in_zone(f.b.players[0].hand, "Grizzly Bear") && f.in_zone(f.b.players[0].graveyard, "Forest"), name,
           "the creature card to hand, the land stays milled");
    report(f.power(goyf) == 3, name, "the milled land is a new card type");
}

void test_pyrogoyf(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Pyrogoyf";
    {
        fixture f(deck, all);
        f.empty_graveyards();
        add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
        add_to_graveyard(f.b, 1, f.get("Forest"));
        report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 3)) > 0, name, "cast for {3}{R}");
        resolve_pending(f.b);
        const int goyf = f.first(0, name);
        report(f.power(goyf) == 3 && f.toughness(goyf) == 4, name, "3/4 with three card types");
        f.place({player(1)});
        report(f.b.players[1].life == 17, name, "enters: damage equal to its power");
    }
    {   // Another Lhurgoyf you control: that creature deals the damage (Barrowgoyf's lifelink).
        fixture f(deck, all);
        f.empty_graveyards();
        add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
        f.field(0, name);
        const int bear = f.field(1, "Grizzly Bear");
        add_to_graveyard(f.b, 1, f.get("Forest"));
        report(f.start(0, "Barrowgoyf", pool_of(0, 0, 1, 0, 0, 2)) > 0, name, "cast Barrowgoyf");
        resolve_pending(f.b);
        report(trigger_choice_player(f.b) == 0, name, "another Lhurgoyf you control triggers it");
        CHECK(choose_trigger(f.b, 0, 0, {target{1, f.index_of(1, bear)}}));
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && f.b.players[0].life == 22, name,
               "Barrowgoyf deals 2: deathtouch and lifelink");
    }
}

void test_councils_judgment(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Council's Judgment";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int mox = f.field(1, "Mox Jet");
    const int land = f.field(1, "Forest");
    const int mine = f.field(0, "Grizzly Bear");
    report(f.start(0, name, pool_of(2, 0, 0, 0, 0, 1)) > 0, name, "cast for {1}{W}{W}");
    resolve_pending(f.b);
    const auto ask = permanent_choice_for(f.b, 0);
    report(ask && ask->options.size() == 2, name, "you vote first, for a nonland permanent you don't control");
    report(!f.vote(0, land) && !f.vote(0, mine), name, "not a land, not your own");
    report(f.vote(0, bear), name, "you vote for the creature");
    report(f.vote(1, mox), name, "the opponent votes for the artifact");
    resolve_pending(f.b);
    report(!find_permanent(f.b, bear) && !find_permanent(f.b, mox) && f.in_zone(f.b.exile, "Mox Jet"), name,
           "tied for most votes: both exiled");
    report(find_permanent(f.b, land) && find_permanent(f.b, mine), name, "the rest stay");
}
}

void run_cube_stage7r_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube Stage 7 part 5 (lane O) cards\n";
    test_boseiju(deck, all);
    test_otawara(deck, all);
    test_barrowgoyf(deck, all);
    test_pyrogoyf(deck, all);
    test_councils_judgment(deck, all);
}
