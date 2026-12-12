// Behaviour tests for the Stage 4 part 2 cube cards: variable amounts.
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_search.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage4b_cards_with_tests = {
    "Unexpectedly Absent", "Green Sun's Zenith", "Walking Ballista", "Jacked Rabbit", "Ouroboroid",
    "Bloodtithe Harvester", "Toxic Deluge", "Vicious Rivalry"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
const target opponent{1, -1};

struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        const int id = b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
        find_permanent(b, id)->summoning_sick = false;
        return id;
    }
    bool cast(const std::string& name, const mana_pool& pool, int x, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        cost_choice choice;
        choice.x = x;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}}))
            return false;
        resolve_pending(b);
        return true;
    }
    bool activate(int id, int index, std::vector<target> targets = {}, const mana_pool& pool = {}) {
        b.players[0].mana = pool;
        const bool ok = apply_game_action(b, {0, activate_action{id, index, std::move(targets), {}}});
        resolve_pending(b);
        return ok;
    }
    int first(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int count_on(int player, const std::string& name) const {
        const auto& field = b.players[player].battlefield;
        return static_cast<int>(std::count_if(field.begin(), field.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    int power(int id) { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -99; }
    int toughness(int id) { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -99; }
    int counters(int id, const std::string& kind) {
        return find_permanent(b, id) ? find_permanent(b, id)->counter_count(kind) : -1;
    }
};

void test_unexpectedly_absent(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Unexpectedly Absent";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    const int land = f.field(1, "Mountain");
    report(!f.cast(name, pool_of(2, 0, 0, 0, 0, 1), 1, {at(land)}), name, "nonland");
    CHECK(f.cast(name, pool_of(2, 0, 0, 0, 0, 1), 1, {at(ring)}));
    const auto& library = f.b.players[1].library;
    report(!find_permanent(f.b, ring) && library[library.size() - 2].source->card_name == "Sol Ring", name,
           "just beneath the top X cards");
    fixture g(deck, all);
    const int bear = g.field(1, "Grizzly Bear");
    CHECK(g.cast(name, pool_of(2, 0, 0, 0, 0, 0), 0, {at(bear)}));
    report(g.b.players[1].library.back().source->card_name == "Grizzly Bear", name, "X = 0: on top");
}

void test_green_suns_zenith(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Green Sun's Zenith";
    fixture f(deck, all);
    auto& library = f.b.players[0].library;
    library.clear();
    for (const char* each : {"Eternal Witness", "Lotus Cobra", "Ouroboroid", "Dark Confidant", "Forest"}) {
        add_to_graveyard(f.b, 0, f.get(each));
        engine_detail::move_card(f.b, f.b.players[0].graveyard.back().id, {zone::library});
    }
    CHECK(f.cast(name, pool_of(0, 0, 0, 0, 1, 3), 3));
    const auto view = library_search_for(f.b, 0);
    std::vector<std::string> names;
    if (view)
        for (const auto& option : view->options) names.push_back(option.name);
    std::sort(names.begin(), names.end());
    report(names == std::vector<std::string>{"Eternal Witness", "Lotus Cobra"}, name,
           "a green creature with mana value X or less");
    if (!view) return;
    for (const auto& option : view->options)
        if (option.name == "Eternal Witness") CHECK(choose_library_card(f.b, 0, view->request_id, option.object_id));
    resolve_pending(f.b);
    report(f.first(0, "Eternal Witness") != 0, name, "onto the battlefield");
    report(std::count_if(library.begin(), library.end(), [&](const auto& each) { return each.source->card_name == name; }) == 1 &&
               f.b.players[0].graveyard.empty(),
           name, "shuffles itself into its owner's library");
}

void test_walking_ballista(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Walking Ballista";
    fixture f(deck, all);
    CHECK(f.cast(name, pool_of(0, 0, 0, 0, 0, 4), 2));
    const int ballista = f.first(0, name);
    report(f.counters(ballista, "+1/+1") == 2 && f.power(ballista) == 2, name, "enters with X +1/+1 counters");
    if (!find_permanent(f.b, ballista)) return;
    report(f.activate(ballista, 2, {opponent}) && f.b.players[1].life == 19 && f.counters(ballista, "+1/+1") == 1,
           name, "remove a counter: 1 damage");
    report(!f.activate(ballista, 1, {}, pool_of(0, 0, 0, 0, 0, 3)), name, "{4} to grow");
    report(f.activate(ballista, 1, {}, pool_of(0, 0, 0, 0, 0, 4)) && f.counters(ballista, "+1/+1") == 2, name,
           "{4}: a +1/+1 counter");
    const int bear = f.field(1, "Grizzly Bear");
    CHECK(f.activate(ballista, 2, {at(bear)}) && f.activate(ballista, 2, {at(bear)}));
    report(!find_permanent(f.b, bear) && !find_permanent(f.b, ballista), name, "dies with no counters left");
}

void test_jacked_rabbit(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Jacked Rabbit";
    for (const int x : {2, 5}) {
        fixture f(deck, all);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast(name, pool_of(1, 0, 0, 0, 0, 1 + x), x));
        const int rabbit = f.first(0, name);
        report(f.counters(rabbit, "+1/+1") == x, name, "ravenous: X counters");
        if (!find_permanent(f.b, rabbit)) continue;
        report(f.b.players[0].hand.size() == hand + (x >= 5 ? 1 : 0), name, "draws when X is 5 or more");
        find_permanent(f.b, rabbit)->summoning_sick = false;
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(declare_attackers(f.b, {0}));
        resolve_pending(f.b);
        report(f.count_on(0, "Rabbit") == 1 + x, name, "attacks: tokens equal to its power");
    }
}

void test_ouroboroid(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ouroboroid";
    fixture f(deck, all);
    f.b.step = turn_step::upkeep;   // before combat this turn
    advance_to(f.b, turn_step::main1);
    const int ouro = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    advance_to(f.b, turn_step::begin_combat);
    resolve_pending(f.b);
    report(f.counters(ouro, "+1/+1") == 1 && f.counters(bear, "+1/+1") == 1 &&
               f.counters(theirs, "+1/+1") == 0,
           name, "X counters on each creature you control");
    f.b.players[0].hand.clear();   // no discarding to hand size along the way
    f.b.players[1].hand.clear();
    advance_to(f.b, turn_step::end);
    advance_to(f.b, turn_step::begin_combat);   // the opponent's turn
    resolve_pending(f.b);
    report(f.b.active_player == 1 && f.counters(bear, "+1/+1") == 1, name, "your turn only");
    advance_to(f.b, turn_step::end);
    advance_to(f.b, turn_step::begin_combat);
    resolve_pending(f.b);
    report(f.counters(bear, "+1/+1") == 3, name, "X is its power (now 2)");
}

void test_bloodtithe_harvester(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Bloodtithe Harvester";
    fixture f(deck, all);
    CHECK(f.cast(name, pool_of(0, 0, 1, 1, 0, 0), 0));
    report(f.count_on(0, "Blood") == 1, name, "enters: a Blood token");
    const int harvester = f.first(0, name);
    if (!find_permanent(f.b, harvester)) return;
    find_permanent(f.b, harvester)->summoning_sick = false;
    const int big = f.field(1, "Sheoldred, the Apocalypse");   // 4/5
    f.field(0, "Blood");
    f.field(0, "Sol Ring");   // an artifact, not a Blood token
    advance_to(f.b, turn_step::begin_combat);
    report(!f.activate(harvester, 1, {at(big)}), name, "only as a sorcery");
    advance_to(f.b, turn_step::main2);
    report(f.activate(harvester, 1, {at(big)}) && !find_permanent(f.b, harvester), name, "{T}, sacrifice it");
    report(find_permanent(f.b, big) && f.power(big) == 0 && f.toughness(big) == 1, name,
           "-X/-X, X twice your Blood tokens");
}

void test_toxic_deluge(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Toxic Deluge";
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    const int big = f.field(1, "Sheoldred, the Apocalypse");
    report(!f.cast(name, pool_of(0, 0, 1, 0, 0, 2), 21), name, "no more life than you have");
    CHECK(f.cast(name, pool_of(0, 0, 1, 0, 0, 2), 3));
    report(f.b.players[0].life == 17, name, "pay X life");
    report(!find_permanent(f.b, bear) && f.power(big) == 1 && f.toughness(big) == 2, name, "all creatures -X/-X");
    f.b.players[0].hand.clear();   // the uncast copy would be discarded to hand size first
    advance_to(f.b, turn_step::cleanup);
    report(f.power(big) == 4, name, "until end of turn");
}

void test_vicious_rivalry(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Vicious Rivalry";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    const int bear = f.field(0, "Grizzly Bear");
    const int witness = f.field(1, "Eternal Witness");   // mana value 3
    const int land = f.field(1, "Mountain");
    CHECK(f.cast(name, pool_of(0, 0, 1, 0, 1, 2), 2));
    report(f.b.players[0].life == 18, name, "pay X life");
    report(!find_permanent(f.b, ring) && !find_permanent(f.b, bear), name, "artifacts and creatures, mana value X or less");
    report(find_permanent(f.b, witness) && find_permanent(f.b, land), name, "not more, not lands");
}
}

void run_cube_stage4b_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 4 part 2\n";
    test_unexpectedly_absent(deck, all);
    test_green_suns_zenith(deck, all);
    test_walking_ballista(deck, all);
    test_jacked_rabbit(deck, all);
    test_ouroboroid(deck, all);
    test_bloodtithe_harvester(deck, all);
    test_toxic_deluge(deck, all);
    test_vicious_rivalry(deck, all);
}
