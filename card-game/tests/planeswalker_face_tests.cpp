// Engine tests for transforming cards with planeswalker back faces: exile_return_transformed,
// graveyard_at_least, until_your_next_turn, target_card_matches, emblems, half_library,
// once_per_batch, reflexive triggers and sacrifice_unchosen. Fixture cards 186-190.
#include "continuous_effects.h"
#include "effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "permanent_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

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

target card_in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int loyalty(int id) const { return counters(id, "loyalty"); }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    bool in_graveyard(int who, const std::string& name) const {
        const auto& zone = b.players[who].graveyard;
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    bool in_hand(int who, const std::string& name) const {
        const auto& zone = b.players[who].hand;
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // Ember Apprentice loots with `graveyard` cards already there (and an empty hand, so the
    // discard needs no choice). Returns the Apprentice's object ID.
    int loot(int graveyard) {
        b.players[0].graveyard.clear();
        for (int i = 0; i < graveyard; ++i) add_to_graveyard(b, 0, get("Mountain"));
        b.players[0].hand.clear();
        const int apprentice = field(0, "Ember Apprentice");
        CHECK(activate(0, apprentice, 1));
        return apprentice;
    }
    // Ember Adept, returned transformed by its front's ability. Returns its object ID.
    int adept() {
        loot(2);
        resolve_pending(b);
        b.players[0].hand.clear();
        return first(0, "Ember Adept");
    }
    // Hound Marshal, returned transformed when a Hound died. Returns its object ID.
    int marshal() {
        field(0, "Hound Keeper");
        const int hound = field(0, "Hound");
        engine_detail::move_card(b, hound, {zone::graveyard});
        answer_optional(true);
        return first(0, "Hound Marshal");
    }
    // Resolves until the "you may" is asked, answers it, then resolves the rest.
    void answer_optional(bool accept) {
        engine_detail::grant_priority(b, 0);
        resolve_pending(b);
        if (const auto ask = optional_choice_for(b, 0))
            CHECK(apply_game_action(b, {0, optional_action{ask->request_id, accept}}));
        resolve_pending(b);
    }
};

void test_exile_return_transformed(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Two cards in the graveyard before the loot: three after it, so it returns transformed.
        fixture f(deck, all);
        const int apprentice = f.loot(2);
        resolve_pending(f.b);
        const int adept = f.first(0, "Ember Adept");
        CHECK(adept > 0 && adept != apprentice && !find_permanent(f.b, apprentice));
        CHECK(adept > 0 && find_permanent(f.b, adept) && find_permanent(f.b, adept)->transformed);
        // A new object with the back face's printed loyalty, under its owner's control.
        CHECK(f.loyalty(adept) == 5 && f.count(0, "Ember Apprentice") == 0);
        CHECK(f.b.players[0].graveyard.size() == 3 && f.b.exile.empty());
        // A new object can use a loyalty ability this turn.
        CHECK(adept > 0 && f.activate(0, adept, 1, {at(f.field(1, "Grizzly Bear"))}));
    }
    {   // One card short: no exile.
        fixture f(deck, all);
        const int apprentice = f.loot(1);
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, apprentice) && f.count(0, "Ember Adept") == 0);
        CHECK(f.b.players[0].graveyard.size() == 2 && f.b.exile.empty());
    }
    {   // Gone before it resolves: nothing is exiled and nothing returns (rule 400.7).
        fixture f(deck, all);
        const int apprentice = f.loot(2);
        engine_detail::move_card(f.b, apprentice, {zone::hand});
        resolve_pending(f.b);
        CHECK(f.count(0, "Ember Adept") == 0 && f.in_hand(0, "Ember Apprentice") && f.b.exile.empty());
    }
    {   // Already transformed when it resolves: the same object no longer has that face up.
        fixture f(deck, all);
        const int apprentice = f.loot(2);
        CHECK(engine_detail::transform_permanent(f.b, apprentice));
        find_permanent(f.b, apprentice)->counters["loyalty"] = 1;   // a planeswalker now: keep it alive
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, apprentice) && f.b.exile.empty());
    }
}

void test_until_your_next_turn(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int adept = f.adept();
    const int bear = f.field(1, "Grizzly Bear");
    // +1: up to one target creature gets -2/-0 until your next turn.
    CHECK(f.activate(0, adept, 1, {at(bear)}));
    resolve_pending(f.b);
    CHECK(f.loyalty(adept) == 6 && f.power(bear) == 0);
    // Past this turn's cleanup and through the opponent's whole turn.
    f.next_upkeep_of(1);
    CHECK(f.power(bear) == 0);
    advance_to(f.b, turn_step::end);
    CHECK(f.power(bear) == 0);
    // It ends as its controller's next turn begins.
    f.next_upkeep_of(0);
    CHECK(f.power(bear) == 2);
    // With no target chosen, it still resolves.
    advance_to(f.b, turn_step::main1);
    CHECK(f.activate(0, adept, 1, {target{}}));
    resolve_pending(f.b);
    CHECK(f.loyalty(adept) == 7 && f.power(bear) == 2);
}

void test_green_card_check(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool green : {true, false}) {
        fixture f(deck, all);
        const int adept = f.adept();
        const std::string returned = green ? "Tonic Ration" : "Lightning Bolt";
        const int card = add_to_graveyard(f.b, 0, f.get(returned));
        // -2: return target instant or sorcery card; if it's a green card, add one mana of any color.
        CHECK(f.activate(0, adept, 2, {card_in_graveyard(card)}));
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        CHECK(f.in_hand(0, returned) && f.loyalty(adept) == 3);
        const auto choice = event_choice_for(f.b, 0);
        CHECK(static_cast<bool>(choice) == green);
        if (choice) {
            CHECK(choice->kind == event_choice_kind::mana && choice->options.size() == 5);
            CHECK(apply_game_action(f.b, {0, game_event_action{choice->id, 4}}));
            CHECK(f.b.players[0].mana.green == 1);
        } else {
            const auto& pool = f.b.players[0].mana;
            CHECK(pool.white + pool.blue + pool.black + pool.red + pool.green == 0);
        }
    }
}

void test_emblems(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // -3: an emblem with "Whenever you cast a spell, target opponent loses 1 life."
        fixture f(deck, all);
        const int adept = f.adept();
        CHECK(f.activate(0, adept, 3));
        resolve_pending(f.b);
        CHECK(f.b.emblems.size() == 1 && f.loyalty(adept) == 2);
        // It outlasts its planeswalker and the turn.
        engine_detail::move_card(f.b, adept, {zone::graveyard});
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        const int life = f.b.players[1].life;
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(trigger_choice_player(f.b) == 0 && choose_trigger(f.b, 0, 0, {player(1)}));
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == life - 4);
        // Only its owner's spells.
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0);
        engine_detail::grant_priority(f.b, 1);
        CHECK(trigger_choice_player(f.b) < 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == life - 4);
    }
    {   // -5: draw half the library, rounded up, and no maximum hand size.
        fixture f(deck, all);
        const int adept = f.adept();
        auto& library = f.b.players[0].library;
        while (library.size() > 9) library.pop_back();
        CHECK(f.activate(0, adept, 4));
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == 5 && library.size() == 4 && f.b.players[0].no_max_hand_size);
        CHECK(!find_permanent(f.b, adept));   // 0 loyalty
        // Cleanup asks for no discard with ten cards.
        for (int i = 0; i < 5; ++i) put_in_hand(f.b, 0, f.get("Mountain"));
        advance_to(f.b, turn_step::cleanup);
        CHECK(current_decision(f.b).kind != decision_kind::discard && f.b.players[0].hand.size() == 10);
        CHECK(!f.b.players[1].no_max_hand_size);
    }
}

void test_once_per_batch(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Two Hounds die together: one trigger.
        fixture f(deck, all);
        const int keeper = f.field(0, "Hound Keeper");
        const int a = f.field(0, "Hound");
        const int b = f.field(0, "Hound");
        engine_detail::move_cards_simultaneously(f.b, {{a, {zone::graveyard}}, {b, {zone::graveyard}}});
        CHECK(f.b.priority.pending.size() == 1);
        f.answer_optional(true);
        const int marshal = f.first(0, "Hound Marshal");
        CHECK(marshal > 0 && marshal != keeper && f.loyalty(marshal) == 4);
    }
    {   // One at a time: one trigger each; declining leaves it.
        fixture f(deck, all);
        const int keeper = f.field(0, "Hound Keeper");
        const int a = f.field(0, "Hound");
        const int b = f.field(0, "Hound");
        engine_detail::move_card(f.b, a, {zone::graveyard});
        engine_detail::move_card(f.b, b, {zone::graveyard});
        CHECK(f.b.priority.pending.size() == 2);
        f.b.priority.pending.clear();
        CHECK(find_permanent(f.b, keeper));
    }
    {   // Not for an opponent's Hound, a Hound leaving another way, or a non-Hound.
        fixture f(deck, all);
        f.field(0, "Hound Keeper");
        engine_detail::move_card(f.b, f.field(1, "Hound"), {zone::graveyard});
        engine_detail::move_card(f.b, f.field(0, "Hound"), {zone::exile});
        engine_detail::move_card(f.b, f.field(0, "Grizzly Bear"), {zone::graveyard});
        CHECK(f.b.priority.pending.empty());
    }
    {   // "You may": declined, it stays.
        fixture f(deck, all);
        const int keeper = f.field(0, "Hound Keeper");
        engine_detail::move_card(f.b, f.field(0, "Hound"), {zone::graveyard});
        f.answer_optional(false);
        CHECK(find_permanent(f.b, keeper) && f.count(0, "Hound Marshal") == 0);
    }
}

void test_granted_until_your_next_turn(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int marshal = f.marshal();
    CHECK(marshal > 0);
    // +1: until your next turn, an opponent's attacking creature gets -1/-0.
    CHECK(f.activate(0, marshal, 1));
    resolve_pending(f.b);
    CHECK(f.loyalty(marshal) == 5);
    const int bear = f.field(1, "Grizzly Bear");
    const int mine = f.field(0, "Grizzly Bear");
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(apply_game_action(f.b, {1, attack_action{{bear}}}));
    engine_detail::grant_priority(f.b, 1);
    resolve_pending(f.b);
    CHECK(f.power(bear) == 1);
    // Until end of turn only, and the grant ends as its controller's turn begins.
    f.next_upkeep_of(0);
    CHECK(f.power(bear) == 2 && f.b.turn_triggers.empty());
    // My own attackers never were affected.
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(apply_game_action(f.b, {0, attack_action{{mine}}}));
    resolve_pending(f.b);
    CHECK(f.power(mine) == 2);
}

void test_reflexive_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool red : {true, false}) {
        fixture f(deck, all);
        const int marshal = f.marshal();
        f.field(0, "Grizzly Bear");
        if (red) f.field(0, "Ember Apprentice");
        const int life = f.b.players[1].life;
        // 0: a Hound token; when you do, if another red permanent, damage equal to your creatures.
        CHECK(f.activate(0, marshal, 2));
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);   // the token is made; the reflexive trigger waits for its target
        CHECK(f.count(0, "Hound") == 1);
        const bool waiting = trigger_choice_player(f.b) == 0;
        CHECK(waiting == red);
        if (waiting) {
            // Its target is chosen now, as it goes on the stack.
            CHECK(choose_trigger(f.b, 0, 0, {player(1)}));
            resolve_pending(f.b);
        }
        // Grizzly Bear, the Hound, and (red) Ember Apprentice: three creatures.
        CHECK(f.b.players[1].life == (red ? life - 3 : life));
    }
}

void test_sacrifice_unchosen(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int marshal = f.marshal();
    if (auto* walker = find_permanent(f.b, marshal)) walker->counters["loyalty"] = 3;
    const int golem = f.field(1, "Charged Golem");      // artifact creature
    find_permanent(f.b, golem)->counters["+1/+1"] = 2;  // it would otherwise be 0/0
    const int bear = f.field(1, "Grizzly Bear");
    const int ledger = f.field(1, "Ruin Ledger");       // artifact
    const int ward = f.field(1, "Quiet Lantern Ward");  // enchantment
    const int other_ward = f.field(1, "Quiet Lantern Ward");
    const int mountain = f.field(1, "Mountain");
    CHECK(f.activate(0, marshal, 3));
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    const auto view = permanent_choice_for(f.b, 1);
    CHECK(view && view->purpose == permanent_choice_purpose::keep && view->count == 4 && view->min == 2);
    CHECK(view && view->options.size() == 5 && view->categories.size() == 4);   // not the land
    if (!view) return;
    // Two enchantments for one category, or no enchantment, or a permanent kept twice: refused.
    CHECK(!choose_permanents(f.b, 1, view->request_id, {ward, other_ward, golem}));
    CHECK(!choose_permanents(f.b, 1, view->request_id, {golem, ledger}));
    {   // The golem as both the artifact and the creature (a ruling of Ajani, Nacatl Avenger).
        auto g = f;
        CHECK(choose_permanents(g.b, 1, view->request_id, {golem, ward}));
        CHECK(!find_permanent(g.b, ledger) && !find_permanent(g.b, bear) && find_permanent(g.b, golem));
    }
    CHECK(!choose_permanents(f.b, 1, view->request_id, {golem, golem, ward}));
    // The golem can be kept as the creature, with the ledger as the artifact.
    CHECK(choose_permanents(f.b, 1, view->request_id, {golem, ledger, ward}));
    resolve_pending(f.b);
    CHECK(find_permanent(f.b, golem) && find_permanent(f.b, ledger) && find_permanent(f.b, ward));
    CHECK(!find_permanent(f.b, bear) && !find_permanent(f.b, other_ward) && find_permanent(f.b, mountain));
    CHECK(f.in_graveyard(1, "Grizzly Bear") && f.in_graveyard(1, "Quiet Lantern Ward"));
    // Its controller's own permanents are untouched.
    CHECK(find_permanent(f.b, marshal) == nullptr || find_permanent(f.b, marshal)->controller == 0);
    CHECK(f.count(0, "Hound Keeper") == 0 && f.b.players[0].battlefield.size() == 0);
}

void test_keep_without_choice(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Everything can be kept, or the golem alone, as both the artifact and the creature.
        fixture f(deck, all);
        const int marshal = f.marshal();
        if (auto* walker = find_permanent(f.b, marshal)) walker->counters["loyalty"] = 3;
        const int golem = f.field(1, "Charged Golem");
        find_permanent(f.b, golem)->counters["+1/+1"] = 2;   // it would otherwise be 0/0
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.activate(0, marshal, 3));
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        const auto view = permanent_choice_for(f.b, 1);
        CHECK(view && view->min == 1);
        if (!view) return;
        CHECK(!choose_permanents(f.b, 1, view->request_id, {bear}));
        CHECK(choose_permanents(f.b, 1, view->request_id, {golem, bear}));
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, golem) && find_permanent(f.b, bear));
    }
    {   // The suggested set is a largest one, even when the first fit for a category is wrong.
        fixture f(deck, all);
        const int marshal = f.marshal();
        if (auto* walker = find_permanent(f.b, marshal)) walker->counters["loyalty"] = 3;
        const int golem = f.field(1, "Charged Golem");
        find_permanent(f.b, golem)->counters["+1/+1"] = 2;   // it would otherwise be 0/0
        const int ledger = f.field(1, "Ruin Ledger");
        f.field(1, "Ruin Ledger");
        CHECK(f.activate(0, marshal, 3));
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        const auto view = permanent_choice_for(f.b, 1);
        CHECK(view && view->min == 1);
        if (!view) return;
        const auto suggested = default_permanent_choice(*view);
        CHECK(suggested.size() == 2 && std::count(suggested.begin(), suggested.end(), golem) == 1);
        CHECK(choose_permanents(f.b, 1, view->request_id, {golem, ledger}));
        resolve_pending(f.b);
        CHECK(f.count(1, "Ruin Ledger") == 1 && find_permanent(f.b, golem));
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 186 AND position = 3",
         "exile_return_transformed with a chosen target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 186 AND position = 3", "exile_return_transformed amount"},
        {"UPDATE card_effects SET action = 'exile_return_transformed', amount = 0, target = 'self', mana = NULL, "
         "condition = NULL, condition_filter = NULL WHERE card_id = 187 AND position = 3",
         "exile_return_transformed on a back face"},
        {"UPDATE card_effects SET condition_count = 0 WHERE card_id = 186 AND position = 3",
         "graveyard_at_least without a count"},
        {"UPDATE card_effects SET condition_filter = 'land' WHERE card_id = 186 AND position = 3",
         "graveyard_at_least with a filter"},
        {"UPDATE card_effects SET until_your_next_turn = 1 WHERE card_id = 187 AND position = 2",
         "until_your_next_turn on a return"},
        {"UPDATE card_effects SET condition_filter = NULL WHERE card_id = 187 AND position = 3",
         "target_card_matches without a filter"},
        {"UPDATE card_effects SET ability_index = 1 WHERE card_id = 187 AND position = 3",
         "target_card_matches with no earlier graveyard target"},
        {"UPDATE card_effects SET target = 'none' WHERE card_id = 187 AND position = 4", "create_emblem without 'you'"},
        {"UPDATE card_effects SET amount = 3 WHERE card_id = 187 AND position = 4",
         "create_emblem naming no granted trigger"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 187 AND position = 7", "no_maximum_hand_size amount"},
        {"UPDATE card_effects SET amount_from = 'half_library' WHERE card_id = 186 AND position = 2",
         "half_library on a discard"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 187 AND position = 6",
         "half_library for an opponent"},
        {"UPDATE card_triggers SET once_per_batch = 1 WHERE card_id = 187", "once_per_batch on a cast trigger"},
        {"UPDATE card_effects SET amount = 7 WHERE card_id = 189 AND position = 4",
         "reflexive_trigger naming no reflexive rows"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 189 AND position = 4",
         "reflexive_trigger with a target"},
        {"UPDATE card_effects SET ability_index = 7 WHERE card_id = 189 AND position = 5",
         "reflexive rows nothing triggers"},
        {"UPDATE card_effects SET choice_filter = 'artifact' WHERE card_id = 189 AND position = 6",
         "sacrifice_unchosen with one category"},
        {"UPDATE card_effects SET choice_filter = 'artifact|land' WHERE card_id = 189 AND position = 6",
         "sacrifice_unchosen keeping a land"},
        {"UPDATE card_effects SET choice_filter = 'artifact creature|enchantment' WHERE card_id = 189 AND position = 6",
         "sacrifice_unchosen with a two-type category"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 189 AND position = 6", "sacrifice_unchosen amount"},
    };
    expect_rejected_rows(cases, "planeswalker face rows");
}
}

void run_planeswalker_face_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Planeswalker back faces\n";
    test_exile_return_transformed(deck, all);
    test_until_your_next_turn(deck, all);
    test_green_card_check(deck, all);
    test_emblems(deck, all);
    test_once_per_batch(deck, all);
    test_granted_until_your_next_turn(deck, all);
    test_reflexive_trigger(deck, all);
    test_sacrifice_unchosen(deck, all);
    test_keep_without_choice(deck, all);
    test_rejected_rows();
}
