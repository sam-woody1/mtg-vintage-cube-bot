// Behaviour tests for the Stage 5 part 1 cube cards: the first static abilities.
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_look.h"
#include "static_abilities.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage5a_cards_with_tests = {
    "Thalia, Guardian of Thraben", "Dragon's Rage Channeler", "Goblin Rabblemaster", "Fastbond"};

namespace {
target player_target(int player) {
    target t;
    t.player_index = player;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent& at(int id) const { return *find_permanent(b, id); }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, at(id)) : -99; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, at(id)) : -99; }
    bool play_land(const std::string& name) {
        const int index = put_in_hand(b, 0, get(name));
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {}, {}}});
    }
    std::vector<int> goblin_tokens(int player) const {
        std::vector<int> ids;
        for (const auto& each : b.players[player].battlefield)
            if (each.source->token && each.source->card_name == "Goblin") ids.push_back(each.id);
        return ids;
    }
};

void test_thalia(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Thalia, Guardian of Thraben";
    fixture f(deck, all);
    const int thalia = f.field(1, name);
    report(current_has_keyword(f.b, f.at(thalia), keyword::first_strike) && f.power(thalia) == 2 &&
               f.toughness(thalia) == 1,
           name, "a 2/1 with first strike");
    report(!f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}), name,
           "an opponent's noncreature spell costs {1} more");
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 1), {player_target(1)}) > 0, name,
           "and can be paid");
    resolve_pending(f.b);
    report(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) > 0, name, "creature spells cost the same");
    resolve_pending(f.b);
    // Its controller's own noncreature spells cost more too.
    f.b.active_player = 1;
    engine_detail::grant_priority(f.b, 1);
    report(!f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(0)}), name,
           "its controller's spells too");
}

void test_dragons_rage_channeler(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Dragon's Rage Channeler";
    fixture f(deck, all);
    f.b.players[0].graveyard.clear();
    const int channeler = f.field(0, name);
    report(f.power(channeler) == 1 && f.toughness(channeler) == 1 &&
               !current_has_keyword(f.b, f.at(channeler), keyword::flying),
           name, "a 1/1 without delirium");
    // A creature spell doesn't surveil.
    CHECK(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) > 0);
    resolve_pending(f.b);
    report(!library_look_for(f.b, 0), name, "not for a creature spell");
    // An opponent's noncreature spell doesn't either.
    engine_detail::grant_priority(f.b, 1);
    CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(0)}) > 0);
    resolve_pending(f.b);
    report(!library_look_for(f.b, 0) && !library_look_for(f.b, 1), name, "not for an opponent's spell");
    engine_detail::grant_priority(f.b, 0);
    // A noncreature spell surveils 1: the top card can go to the graveyard.
    const int top = put_on_library_top(f.b, 0, f.get("Sol Ring"));
    CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}) > 0);
    resolve_pending(f.b);
    const auto view = library_look_for(f.b, 0);
    report(view && view->cards.size() == 1 && view->cards.front().object_id == top, name,
           "surveils 1 when you cast a noncreature spell");
    CHECK(view && choose_library_look(f.b, 0, view->request_id, {{}, {}, {top}}));
    resolve_pending(f.b);
    // Graveyard: Sol Ring (artifact) and Lightning Bolt (instant): two types.
    report(!has_delirium(f.b, 0) && f.power(channeler) == 1, name, "two card types aren't delirium");
    add_to_graveyard(f.b, 0, f.get("Forest"));
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    report(f.power(channeler) == 3 && f.toughness(channeler) == 3 &&
               current_has_keyword(f.b, f.at(channeler), keyword::flying),
           name, "delirium: +2/+2 and flying");
    const int bear = f.field(0, "Grizzly Bear");   // able to attack, unlike the one just cast
    advance_to(f.b, turn_step::declare_attackers);
    report(must_attack(f.b, f.at(channeler)) && !declare_attackers(f.b, {f.index_of(0, bear)}), name,
           "delirium: attacks each combat if able");
    report(declare_attackers(f.b, {f.index_of(0, channeler)}), name, "attacking with it is enough");
    // Without delirium it may stay home.
    fixture g(deck, all);
    g.b.players[0].graveyard.clear();
    g.field(0, name);
    advance_to(g.b, turn_step::declare_attackers);
    report(declare_attackers(g.b, {}), name, "no attack requirement without delirium");
}

void test_goblin_rabblemaster(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Goblin Rabblemaster";
    fixture f(deck, all);
    const int rabblemaster = f.field(0, name);
    const int theirs = f.field(1, name);
    const int bear = f.field(0, "Grizzly Bear");
    advance_to(f.b, turn_step::begin_combat);
    resolve_pending(f.b);
    const auto tokens = f.goblin_tokens(0);
    report(tokens.size() == 1 && f.goblin_tokens(1).empty(), name,
           "at the beginning of combat on your turn, a Goblin token");
    CHECK(tokens.size() == 1);
    if (tokens.size() != 1) return;
    const int token = tokens.front();
    report(f.power(token) == 1 && f.toughness(token) == 1 && current_has_keyword(f.b, f.at(token), keyword::haste) &&
               current_has_type(f.b, f.at(token), card_type::creature) && f.at(token).source->has_subtype("Goblin") &&
               printed_colors(f.at(token).source) == color_bit(card_color::red),
           name, "a 1/1 red Goblin with haste");
    advance_to(f.b, turn_step::declare_attackers);
    report(must_attack(f.b, f.at(token)) && !must_attack(f.b, f.at(rabblemaster)) && !must_attack(f.b, f.at(bear)) &&
               !must_attack(f.b, f.at(theirs)),
           name, "other Goblins you control attack each combat");
    report(!declare_attackers(f.b, {f.index_of(0, rabblemaster)}), name, "the token must attack");
    report(declare_attackers(f.b, {f.index_of(0, rabblemaster), f.index_of(0, token), f.index_of(0, bear)}), name,
           "everyone attacks");
    resolve_pending(f.b);
    report(f.power(rabblemaster) == 3 && f.toughness(rabblemaster) == 2, name,
           "+1/+0 for each other attacking Goblin (not the Bear)");
    // A second token next turn: +2/+0, and only until end of turn.
    f.next_upkeep_of(0);
    report(f.power(rabblemaster) == 2, name, "only until end of turn");
    advance_to(f.b, turn_step::begin_combat);
    resolve_pending(f.b);
    f.field(0, "Goblin");   // a third Goblin, which will stay home tapped
    const auto goblins = f.goblin_tokens(0);
    CHECK(goblins.size() == 3);
    if (goblins.size() != 3) return;
    find_permanent(f.b, goblins[0])->tapped = true;
    advance_to(f.b, turn_step::declare_attackers);
    std::vector<int> attackers{f.index_of(0, rabblemaster), f.index_of(0, goblins[1]), f.index_of(0, goblins[2])};
    CHECK(declare_attackers(f.b, attackers));
    resolve_pending(f.b);
    report(f.power(rabblemaster) == 4, name, "counts every other attacking Goblin, not one at home");
}

void test_fastbond(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fastbond";
    fixture f(deck, all);
    f.b.players[0].hand.clear();
    f.field(1, name);   // an opponent's doesn't help you
    CHECK(f.play_land("Forest"));
    report(!f.play_land("Forest"), name, "only its controller plays more lands");
    f.field(0, "Grove Steward");   // a second land from elsewhere: the opponent's Fastbond ignores it
    const int their_life = f.b.players[1].life;
    CHECK(f.play_land("Forest"));
    resolve_pending(f.b);
    report(f.b.players[1].life == their_life, name, "only lands you play");
    fixture g(deck, all);
    g.b.players[0].hand.clear();
    g.field(0, name);
    const int life = g.b.players[0].life;
    CHECK(g.play_land("Forest"));
    resolve_pending(g.b);
    report(g.b.players[0].life == life, name, "the first land deals no damage");
    bool all_played = true;
    for (int i = 0; i < 4; ++i) {
        all_played &= g.play_land("Forest");
        resolve_pending(g.b);
    }
    report(all_played, name, "any number of lands");
    report(g.b.players[0].life == life - 4, name, "1 damage for each land after the first");
}
}

void run_cube_stage5a_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 5 part 1\n";
    test_thalia(deck, all);
    test_dragons_rage_channeler(deck, all);
    test_goblin_rabblemaster(deck, all);
    test_fastbond(deck, all);
}
