// Behaviour tests for the Stage 7 part 5 (lane N) cube cards: modal triggered abilities and Sagas.
// Territorial Kavu, Cosmogrand Zenith, Fable of the Mirror-Breaker and The Legend of Roku.
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "stack.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7q_cards_with_tests = {
    "Territorial Kavu", "Cosmogrand Zenith", "Fable of the Mirror-Breaker // Reflection of Kiki-Jiki",
    "The Legend of Roku // Avatar Roku"};

namespace {
// A permanent as a game action's target.
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // A permanent as a target of a direct engine call: where it is on the battlefield.
    target spot(int id) const {
        for (int who = 0; who < 2; ++who)
            if (const int index = index_of(who, id); index >= 0) return target{who, index};
        return {};
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    void to_attack(int who) {
        if (b.active_player != who || b.step > turn_step::declare_attackers) next_upkeep_of(who);
        advance_to(b, turn_step::declare_attackers);
    }
    bool attack(int who, const std::vector<int>& ids) {
        std::vector<int> indexes;
        for (int id : ids) indexes.push_back(index_of(who, id));
        return declare_attackers(b, indexes, {});
    }
    // On to `who`'s next precombat main phase, its chapter abilities left waiting.
    void next_main_of(int who) {
        next_upkeep_of(who);
        for (int i = 0; i < 10 && b.step != turn_step::main1; ++i) {
            resolve_pending(b);
            if (!pass_pair(b)) advance_step(b);
        }
    }
    bool activate(int who, int id, std::vector<target> targets, const mana_pool& pool) {
        b.players[who].mana = pool;
        return apply_game_action(b, {who, activate_action{id, 1, std::move(targets), {}}});
    }
};

void test_territorial_kavu(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Territorial Kavu";
    {   // Domain stats; attacking, discard a card to draw a card.
        fixture f(deck, all);
        f.field(0, "Forest");
        f.field(0, "Mountain");
        const int kavu = f.field(0, name);
        report(f.power(kavu) == 2, name, "power and toughness equal its controller's basic land types");
        f.to_attack(0);
        const auto ids = set_hand(f.b, 0, {f.get("Grizzly Bear")});
        const auto library = f.b.players[0].library.size();
        CHECK(f.attack(0, {kavu}));
        report(trigger_choice_player(f.b) == 0 && !choose_trigger(f.b, 0, 0), name, "attacking: choose a mode");
        CHECK(choose_trigger(f.b, 0, 0, {}, {}, {1}));
        resolve_pending(f.b);
        for (int i = 0; i < 3; ++i)
            if (const auto ask = hand_choice_for(f.b, 0)) {
                CHECK(choose_hand_cards(f.b, 0, ask->request_id, {ids[0]}));
                resolve_pending(f.b);
            }
        report(f.in_zone(f.b.players[0].graveyard, "Grizzly Bear") && f.b.players[0].hand.size() == 1 &&
                   f.b.players[0].library.size() == library - 1, name, "mode 1: discard a card, then draw a card");
    }
    {   // With an empty hand there is no discard, so no draw.
        fixture f(deck, all);
        f.field(0, "Forest");   // a 1/1
        const int kavu = f.field(0, name);
        f.to_attack(0);
        f.b.players[0].hand.clear();
        CHECK(f.attack(0, {kavu}));
        CHECK(choose_trigger(f.b, 0, 0, {}, {}, {1}));
        resolve_pending(f.b);
        report(f.b.players[0].hand.empty(), name, "mode 1 with no card to discard: no draw");
    }
    {   // Exile up to one target card from a graveyard.
        fixture f(deck, all);
        f.field(0, "Forest");   // a 1/1
        const int kavu = f.field(0, name);
        f.to_attack(0);
        const int card = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        CHECK(f.attack(0, {kavu}));
        CHECK(choose_trigger(f.b, 0, 0, {in_graveyard(card)}, {}, {2}));
        resolve_pending(f.b);
        report(f.b.players[1].graveyard.empty() && f.in_zone(f.b.exile, "Grizzly Bear"), name,
               "mode 2: exile a card from a graveyard");
    }
    {   // "Up to one": mode 2 with no target.
        fixture f(deck, all);
        f.field(0, "Forest");   // a 1/1
        const int kavu = f.field(0, name);
        f.to_attack(0);
        CHECK(f.attack(0, {kavu}));
        report(choose_trigger(f.b, 0, 0, {target{}}, {}, {2}), name, "mode 2 with no target");
        resolve_pending(f.b);
    }
}

void test_cosmogrand_zenith(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Cosmogrand Zenith";
    const auto cast_two = [&](fixture& f) {
        CHECK(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)));
        report(f.b.priority.pending.empty(), name, "not the first spell");
        CHECK(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)) > 0);
        report(trigger_choice_player(f.b) == 0, name, "the second spell each turn: choose a mode");
    };
    {
        fixture f(deck, all);
        f.field(0, name);
        cast_two(f);
        CHECK(choose_trigger(f.b, 0, 0, {}, {}, {1}));
        resolve_pending(f.b);
        report(f.count(0, "Human Soldier") == 2, name, "mode 1: two 1/1 Human Soldier tokens");
    }
    {
        fixture f(deck, all);
        const int zenith = f.field(0, name);
        cast_two(f);
        CHECK(choose_trigger(f.b, 0, 0, {}, {}, {2}));
        resolve_pending(f.b);
        const int bear = f.first(0, "Grizzly Bear");
        report(f.counters(zenith, "+1/+1") == 1 && f.counters(bear, "+1/+1") == 1, name,
               "mode 2: a +1/+1 counter on each creature you control");
        report(f.count(0, "Grizzly Bear") == 2 && f.counters(f.b.players[0].battlefield.back().id, "+1/+1") == 0,
               name, "it resolves before the spell that triggered it");
    }
    {   // An opponent's spells don't count.
        fixture f(deck, all);
        f.field(1, name);
        CHECK(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)));
        CHECK(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)) > 0);
        report(f.b.priority.pending.empty(), name, "only its controller's spells");
    }
}

void test_fable(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fable of the Mirror-Breaker // Reflection of Kiki-Jiki";
    fixture f(deck, all);
    CHECK(f.cast("Fable of the Mirror-Breaker", pool_of(0, 0, 0, 1, 0, 2)));
    const int fable = f.first(0, "Fable of the Mirror-Breaker");
    const int goblin = f.first(0, "Goblin Shaman");
    report(fable > 0 && f.counters(fable, "lore") == 1 && goblin > 0, name, "I: a 2/2 Goblin Shaman token");
    find_permanent(f.b, goblin)->summoning_sick = false;
    f.to_attack(0);
    CHECK(f.attack(0, {goblin}));
    resolve_pending(f.b);
    report(f.count(0, "Treasure") == 1, name, "the Goblin Shaman's attack makes a Treasure");
    f.next_main_of(0);
    const auto ids = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Grizzly Bear"), f.get("Forest")});
    const auto library = f.b.players[0].library.size();
    resolve_pending(f.b);
    for (int i = 0; i < 3; ++i)
        if (const auto ask = hand_choice_for(f.b, 0)) {
            report(ask->min == 0 && ask->count == 2, name, "II: discard up to two cards");
            CHECK(choose_hand_cards(f.b, 0, ask->request_id, {ids[0], ids[1]}));
            resolve_pending(f.b);
        }
    report(f.b.players[0].hand.size() == 3 && f.b.players[0].library.size() == library - 2, name,
           "II: draw as many as were discarded");
    f.next_main_of(0);
    resolve_pending(f.b);
    const int reflection = f.first(0, "Reflection of Kiki-Jiki");
    report(!find_permanent(f.b, fable) && reflection > 0 && f.power(reflection) == 2 &&
               current_has_type(f.b, *find_permanent(f.b, reflection), card_type::creature), name,
           "III: exiled and returned transformed: a 2/2 enchantment creature");
    find_permanent(f.b, reflection)->summoning_sick = false;
    report(!f.activate(0, reflection, {at(reflection)}, pool_of(0, 0, 0, 1, 0, 0)), name,
           "not a copy of itself");
    CHECK(f.activate(0, reflection, {at(goblin)}, pool_of(0, 0, 0, 1, 0, 0)));
    resolve_pending(f.b);
    int copy = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.id != goblin && each.source->card_name == "Goblin Shaman") copy = each.id;
    report(copy > 0 && current_has_keyword(f.b, *find_permanent(f.b, copy), keyword::haste), name,
           "{1}, {T}: a hasty token copy of another nonlegendary creature");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(!find_permanent(f.b, copy) && find_permanent(f.b, goblin), name, "the copy is sacrificed at the end step");
}

void test_legend_of_roku(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Legend of Roku // Avatar Roku";
    fixture f(deck, all);
    const auto library = f.b.players[0].library.size();
    CHECK(f.cast("The Legend of Roku", pool_of(0, 0, 0, 2, 0, 2)));
    const int roku = f.first(0, "The Legend of Roku");
    report(f.b.players[0].library.size() == library - 3 && f.b.exile.size() == 3 &&
               !temporary_cast_options(f.b, 0, f.b.exile.front().id).empty(), name,
           "I: exile the top three cards; you may play them");
    f.next_main_of(0);
    resolve_pending(f.b);
    const auto choice = event_choice_for(f.b, 0);
    report(choice && choice->kind == event_choice_kind::mana && choice->options.size() == 5, name,
           "II: one mana of any color");
    if (choice) {
        CHECK(apply_game_action(f.b, {0, game_event_action{choice->id, 0}}));
        report(f.b.players[0].mana.white == 1, name, "II: adds the chosen color");
    }
    f.next_main_of(0);
    resolve_pending(f.b);
    const int avatar = f.first(0, "Avatar Roku");
    report(!find_permanent(f.b, roku) && avatar > 0 && f.power(avatar) == 4, name,
           "III: returned transformed: Avatar Roku, 4/4");
    find_permanent(f.b, avatar)->summoning_sick = false;
    f.to_attack(0);
    CHECK(f.attack(0, {f.first(0, "Avatar Roku")}));
    resolve_pending(f.b);
    report(f.b.players[0].mana.red == 4, name, "firebending 4: {R}{R}{R}{R} as it attacks");
    CHECK(pass_pair(f.b));
    report(f.b.step == turn_step::declare_blockers && f.b.players[0].mana.red == 4, name, "it lasts through combat");
    advance_to(f.b, turn_step::main2);
    report(f.b.players[0].mana.red == 0, name, "and ends with it");
    const int again = f.first(0, "Avatar Roku");
    CHECK(f.activate(0, again, {}, pool_of(0, 0, 0, 0, 0, 8)));
    resolve_pending(f.b);
    const int dragon = f.first(0, "Dragon");
    report(dragon > 0 && f.power(dragon) == 4 &&
               current_has_keyword(f.b, *find_permanent(f.b, dragon), keyword::flying), name,
           "{8}: a 4/4 flying Dragon token");
    find_permanent(f.b, dragon)->summoning_sick = false;
    f.to_attack(0);
    CHECK(f.attack(0, {dragon}));
    resolve_pending(f.b);
    report(f.b.players[0].mana.red == 4, name, "the Dragon has firebending 4");
}
}

void run_cube_stage7q_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 7 part 5 (lane N)\n";
    test_territorial_kavu(deck, all);
    test_cosmogrand_zenith(deck, all);
    test_fable(deck, all);
    test_legend_of_roku(deck, all);
}
