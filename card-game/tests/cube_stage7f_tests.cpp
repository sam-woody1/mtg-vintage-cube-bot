// Behaviour tests for the Stage 7 part 2 (lane C) cube cards: converge, sunburst, counter mana
// costs, Map tokens (explore), fight and "exile it instead".
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_look.h"
#include "mana_abilities.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7f_cards_with_tests = {
    "Prismatic Ending", "Together as One", "Pentad Prism", "Gemstone Mine", "Get Lost",
    "Sentinel of the Nameless City", "Suplex", "Mawloc"};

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

cost_choice with_x(int x) {
    cost_choice choice;
    choice.x = x;
    return choice;
}

cost_choice mode(int chosen) {
    cost_choice choice;
    choice.modes = {chosen};
    return choice;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Casts a card from `who`'s hand with this pool; returns the stack ID (0 if refused).
    int cast_with(int who, const std::string& name, const mana_pool& pool, std::vector<target> targets = {},
                  const cost_choice& choice = {}) {
        const int index = put_in_hand(b, who, get(name));
        b.players[who].mana = pool;
        engine_detail::grant_priority(b, who);
        if (!apply_game_action(b, {who, play_action{b.players[who].hand[index].id, std::move(targets), choice}}))
            return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int in(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    int damage(int id) const { return find_permanent(b, id) ? find_permanent(b, id)->damage_marked : -1; }
    bool tapped(int id) const { return find_permanent(b, id) && find_permanent(b, id)->tapped; }
    void untap(int id) {
        if (permanent* object = find_permanent(b, id)) object->tapped = false;
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    // Player 0's creature spell resolves and its enters trigger targets `targets`.
    void enter_with(std::vector<target> targets) {
        engine_detail::grant_priority(b, 0);
        resolve_pending(b);
        engine_detail::grant_priority(b, 0);
        for (int i = 0; i < 5 && trigger_choice_player(b) < 0 && !b.priority.stack.empty(); ++i) pass_pair(b);
        if (trigger_choice_player(b) == 0) CHECK(apply_game_action(b, {0, trigger_action{0, std::move(targets)}}));
        resolve_pending(b);
    }
    // Answers a pending explore choice: keep the revealed card on top or put it in the graveyard.
    void answer_explore(bool keep) {
        const auto view = library_look_for(b, 0);
        CHECK(view && view->cards.size() == 1);
        if (!view) return;
        library_look_choice choice;
        (keep ? choice.top : choice.graveyard).push_back(view->cards.front().object_id);
        CHECK(apply_game_action(b, {0, look_action{view->request_id, choice}}));
        resolve_pending(b);
    }
};

void test_prismatic_ending(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Prismatic Ending";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int forest = f.field(1, "Forest");
        report(!f.cast_with(0, name, pool_of(1, 1, 0, 0, 0, 0), {at(forest)}, with_x(1)), name, "nonland only");
        f.b.players[0].hand.clear();
        // X = 1 paid with white and blue: two colors, enough for mana value 2.
        CHECK(f.cast_with(0, name, pool_of(1, 1, 0, 0, 0, 0), {at(bear)}, with_x(1)) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && f.in(f.b.exile, "Grizzly Bear") == 1, name, "two colors exile mana value 2");
    }
    {   // The same X paid with white twice: one color.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with(0, name, pool_of(2, 0, 0, 0, 0, 0), {at(bear)}, with_x(1)) > 0);
        resolve_pending(f.b);
        report(find_permanent(f.b, bear) && f.b.exile.empty(), name, "one color: mana value 2 stays");
        report(f.in(f.b.players[0].graveyard, name) == 1, name, "still resolves");
    }
    {   // Three colors, mana value 3: exiled; a land-only check doesn't stop artifacts.
        fixture f(deck, all);
        const int sentinel = f.field(1, "Sentinel of the Nameless City");
        CHECK(f.cast_with(0, name, pool_of(1, 0, 1, 0, 1, 0), {at(sentinel)}, with_x(2)) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, sentinel), name, "three colors exile mana value 3");
        // Any nonland permanent: an artifact.
        const int prism = f.field(1, "Pentad Prism");
        CHECK(f.cast_with(0, name, pool_of(1, 0, 0, 0, 1, 0), {at(prism)}, with_x(1)) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, prism) && f.in(f.b.exile, "Pentad Prism") == 1, name, "a noncreature permanent");
    }
}

void test_together_as_one(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Together as One";
    {   // Five colors and one colorless: X is 5.
        fixture f(deck, all);
        const int sentinel = f.field(1, "Sentinel of the Nameless City");
        const auto hand = f.b.players[1].hand.size();
        f.b.players[0].life = 10;
        CHECK(f.cast_with(0, name, pool_of(1, 1, 1, 1, 1, 1), {player(1), at(sentinel)}) > 0);
        resolve_pending(f.b);
        report(f.b.players[1].hand.size() == hand + 5, name, "target player draws X");
        report(!find_permanent(f.b, sentinel), name, "X damage kills a 3/4");
        report(f.b.players[0].life == 15, name, "you gain X life");
    }
    {   // Two colors: X is 2, to a player this time.
        fixture f(deck, all);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 2, 1, 3), {player(0), player(1)}) > 0);
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == hand + 2 && f.b.players[1].life == 18 && f.b.players[0].life == 22,
               name, "two colors");
    }
    {   // Colorless only: nothing.
        fixture f(deck, all);
        const auto hand = f.b.players[1].hand.size();
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 0, 0, 6), {player(1), player(1)}) > 0);
        resolve_pending(f.b);
        report(f.b.players[1].hand.size() == hand && f.b.players[1].life == 20 && f.b.players[0].life == 20, name,
               "no colors");
    }
}

void test_pentad_prism(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Pentad Prism";
    {
        fixture f(deck, all);
        CHECK(f.cast_with(0, name, pool_of(1, 0, 0, 1, 0, 0)) > 0);
        resolve_pending(f.b);
        const int prism = f.first(0, name);
        report(f.counters(prism, "charge") == 2, name, "sunburst: two colors, two charge counters");
        engine_detail::grant_priority(f.b, 0);
        // Remove a counter: one mana of any color, without tapping.
        report(activate_mana_ability(f.b, 0, prism, 1, 2), name, "black");
        report(f.b.players[0].mana.black == 1 && f.counters(prism, "charge") == 1 && !f.tapped(prism),
               name, "a counter for one mana, untapped");
        report(activate_mana_ability(f.b, 0, prism, 1, 4), name, "green, straight away");
        report(f.b.players[0].mana.green == 1 && f.counters(prism, "charge") == 0, name, "the last counter");
        report(!activate_mana_ability(f.b, 0, prism, 1, 0), name, "no counters left");
        report(find_permanent(f.b, prism) != nullptr && f.b.players[0].mana.total() == 2, name, "it stays");
    }
    {   // Colorless mana: no counters, no mana.
        fixture f(deck, all);
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 0, 0, 2)) > 0);
        resolve_pending(f.b);
        const int prism = f.first(0, name);
        report(f.counters(prism, "charge") == 0 && !activate_mana_ability(f.b, 0, prism, 1, 0), name,
               "colorless: no charge counters");
    }
}

void test_gemstone_mine(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Gemstone Mine";
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get(name));
    CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
    const int mine = f.first(0, name);
    report(f.counters(mine, "mining") == 3, name, "enters with three mining counters");
    for (int color = 0; color < 3; ++color) {
        report(activate_mana_ability(f.b, 0, mine, 1, color), name, "tap and remove a counter");
        report(!activate_mana_ability(f.b, 0, mine, 1, color), name, "it taps");
        if (color < 2) {
            report(f.counters(mine, "mining") == 2 - color && find_permanent(f.b, mine), name, "counters left: it stays");
            f.untap(mine);
        }
    }
    report(f.b.players[0].mana.white == 1 && f.b.players[0].mana.blue == 1 && f.b.players[0].mana.black == 1, name,
           "one mana of the chosen color each time");
    report(!find_permanent(f.b, mine) && f.in(f.b.players[0].graveyard, name) == 1, name,
           "sacrificed once no mining counters are left");
}

void test_get_lost(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Get Lost";
    const auto mana = pool_of(1, 0, 0, 0, 0, 1);
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int lattice = f.field(1, "Prism Lattice");
        report(!f.cast_with(0, name, mana, {at(lattice)}), name, "not an artifact");
        f.b.players[0].hand.clear();
        CHECK(f.cast_with(0, name, mana, {at(bear)}) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && f.in(f.b.players[1].graveyard, "Grizzly Bear") == 1, name, "destroyed");
        report(f.count(1, "Map") == 2 && f.count(0, "Map") == 0, name, "its controller creates two Maps");
        const int map = f.first(1, "Map");
        const permanent* token = find_permanent(f.b, map);
        report(token && token->source->token && current_has_type(f.b, *token, card_type::artifact) &&
                   !current_has_type(f.b, *token, card_type::creature) && token->source->has_subtype("Map") &&
                   current_characteristics(f.b, *token).colors == 0,
               name, "Map is a colorless artifact token");
    }
    {   // An enchantment and a planeswalker; your own creature gives you the Maps.
        fixture f(deck, all);
        const int ward = f.field(1, "Quiet Lantern Ward");
        CHECK(f.cast_with(0, name, mana, {at(ward)}) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, ward), name, "an enchantment");
        const int walker = f.field(1, "Ashen Tactician");
        find_permanent(f.b, walker)->counters["loyalty"] = 3;
        CHECK(f.cast_with(0, name, mana, {at(walker)}) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, walker) && f.count(1, "Map") == 4, name, "a planeswalker");
        const int mine = f.field(0, "Grizzly Bear");
        CHECK(f.cast_with(0, name, mana, {at(mine)}) > 0);
        resolve_pending(f.b);
        report(f.count(0, "Map") == 2, name, "your own creature: you get the Maps");
    }
}

// The Map token: {1}, {T}, Sacrifice this token: Target creature you control explores. Sorcery speed.
void test_map(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Map";
    {
        fixture f(deck, all);
        const int sentinel = f.field(0, "Sentinel of the Nameless City");
        const int theirs = f.field(1, "Grizzly Bear");
        const auto maps = engine_detail::create_tokens(f.b, 0, card_ref{f.get("Map")}, 1);
        const int map = maps.front();
        report(!f.activate(0, map, 1, {at(sentinel)}), name, "costs {1}");
        f.b.players[0].mana.colorless = 1;
        report(!f.activate(0, map, 1, {at(theirs)}), name, "a creature you control");
        put_on_library_top(f.b, 0, f.get("Get Lost"));
        report(f.activate(0, map, 1, {at(sentinel)}), name, "activate");
        report(!find_permanent(f.b, map) && f.count(0, "Map") == 0, name, "sacrificed as a cost");
        resolve_pending(f.b);
        report(f.counters(sentinel, "+1/+1") == 1, name, "a nonland card: a +1/+1 counter");
        f.answer_explore(false);
        report(f.in(f.b.players[0].graveyard, "Get Lost") == 1, name, "the revealed card may go to the graveyard");
    }
    {   // A land goes to hand; only as a sorcery.
        fixture f(deck, all);
        const int sentinel = f.field(0, "Sentinel of the Nameless City");
        const int map = engine_detail::create_tokens(f.b, 0, card_ref{f.get("Map")}, 1).front();
        put_on_library_top(f.b, 0, f.get("Gemstone Mine"));
        f.b.players[0].mana.colorless = 1;
        f.b.players[1].mana.red = 1;
        f.cast_with(1, "Searing Hold", pool_of(0, 0, 0, 1, 0, 0), {at(f.field(1, "Grizzly Bear"))});
        report(!f.activate(0, map, 1, {at(sentinel)}), name, "not with a spell on the stack");
        resolve_pending(f.b);
        f.b.players[0].mana.colorless = 1;
        report(f.activate(0, map, 1, {at(sentinel)}), name, "activate");
        resolve_pending(f.b);
        report(f.in(f.b.players[0].hand, "Gemstone Mine") == 1 && f.counters(sentinel, "+1/+1") == 0, name,
               "a land: to hand, no counter");
        report(!library_look_for(f.b, 0), name, "no choice for a land");
    }
}

void test_sentinel(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sentinel of the Nameless City";
    fixture f(deck, all);
    CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 0, 1, 2)) > 0);
    f.enter_with({});
    const int sentinel = f.first(0, name);
    report(sentinel > 0 && f.count(0, "Map") == 1, name, "enters: a Map");
    find_permanent(f.b, sentinel)->summoning_sick = false;
    advance_to(f.b, turn_step::declare_attackers);
    report(apply_game_action(f.b, {0, attack_action{{sentinel}}}), name, "attacks");
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, "Map") == 2, name, "attacks: another Map");
    report(!f.tapped(sentinel), name, "vigilance");
}

void test_suplex(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Suplex";
    const auto mana = pool_of(0, 0, 0, 1, 0, 1);
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int prism = f.field(1, "Pentad Prism");
        report(!f.cast_with(0, name, mana, {at(prism)}, mode(1)), name, "mode 1: a creature");
        report(!f.cast_with(0, name, mana, {at(bear)}, mode(2)), name, "mode 2: an artifact");
        cost_choice both;
        both.modes = {1, 2};
        report(!f.cast_with(0, name, mana, {at(bear), at(prism)}, both), name, "choose one");
        f.b.players[0].hand.clear();
        CHECK(f.cast_with(0, name, mana, {at(bear)}, mode(1)) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && f.in(f.b.exile, "Grizzly Bear") == 1 &&
                   f.in(f.b.players[1].graveyard, "Grizzly Bear") == 0,
               name, "3 damage; exiled instead of dying");
        CHECK(f.cast_with(0, name, mana, {at(prism)}, mode(2)) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, prism) && f.in(f.b.exile, "Pentad Prism") == 1, name, "exile target artifact");
    }
    {   // A 3/4 survives, but dies later this turn: still exiled.
        fixture f(deck, all);
        const int sentinel = f.field(1, "Sentinel of the Nameless City");
        CHECK(f.cast_with(0, name, mana, {at(sentinel)}, mode(1)) > 0);
        resolve_pending(f.b);
        report(f.damage(sentinel) == 3, name, "exactly 3 damage");
        CHECK(f.cast_with(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(sentinel)}) > 0);
        resolve_pending(f.b);
        report(f.in(f.b.exile, "Sentinel of the Nameless City") == 1, name, "dies later this turn: exiled");
    }
}

void test_mawloc(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mawloc";
    {   // X = 2: a 4/4 that fights a 2/2, which is exiled instead of dying.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int mine = f.field(0, "Grizzly Bear");
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 1, 2), {}, with_x(2)) > 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(pass_pair(f.b));
        CHECK(trigger_choice_player(f.b) == 0);
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(mine)}}}), name, "a creature an opponent controls");
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        resolve_pending(f.b);
        const int mawloc = f.first(0, name);
        report(f.counters(mawloc, "+1/+1") == 2 && f.power(mawloc) == 4, name, "ravenous: X counters");
        report(!find_permanent(f.b, bear) && f.in(f.b.exile, "Grizzly Bear") == 1, name, "fights; exiled instead");
        report(f.damage(mawloc) == 2, name, "takes the other's power in damage");
    }
    {   // It may fight nothing; a survivor that dies later this turn is still exiled.
        fixture f(deck, all);
        const int sentinel = f.field(1, "Sentinel of the Nameless City");
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 1, 1), {}, with_x(1)) > 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(pass_pair(f.b));
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(sentinel)}}}));
        resolve_pending(f.b);
        const int mawloc = f.first(0, name);
        report(f.damage(sentinel) == 3 && !find_permanent(f.b, mawloc), name, "3 damage to a 3/4; the 3/3 dies");
        report(f.in(f.b.players[0].graveyard, name) == 1, name, "Mawloc itself dies normally");
        CHECK(f.cast_with(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(sentinel)}) > 0);
        resolve_pending(f.b);
        report(f.in(f.b.exile, "Sentinel of the Nameless City") == 1, name, "exiled when it dies later");
    }
    {   // Each deals damage equal to its power: a 4/4 Mawloc takes 3 from a 3/4 and survives.
        fixture f(deck, all);
        const int sentinel = f.field(1, "Sentinel of the Nameless City");
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 1, 2), {}, with_x(2)) > 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(pass_pair(f.b));
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(sentinel)}}}));
        resolve_pending(f.b);
        const int mawloc = f.first(0, name);
        report(mawloc > 0 && f.damage(mawloc) == 3 && !find_permanent(f.b, sentinel), name,
               "power, not toughness");
    }
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with(0, name, pool_of(0, 0, 0, 1, 1, 0), {}, with_x(0)) > 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(pass_pair(f.b));
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {target{}}}}));
        resolve_pending(f.b);
        report(f.damage(bear) == 0 && f.damage(f.first(0, name)) == 0, name, "up to one: no fight");
    }
}
}

void run_cube_stage7f_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 2 (lane C)\n";
    test_prismatic_ending(deck, all);
    test_together_as_one(deck, all);
    test_pentad_prism(deck, all);
    test_gemstone_mine(deck, all);
    test_get_lost(deck, all);
    test_map(deck, all);
    test_sentinel(deck, all);
    test_suplex(deck, all);
    test_mawloc(deck, all);
}
