// Behaviour tests for the Stage 5 part 3 cube cards: modal spells and escalate.
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "mana_payment.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage5c_cards_with_tests = {
    "Mystic Confluence", "Fiery Confluence", "Kolaghan's Command", "Abrade", "Pyroblast", "Collective Brutality"};

namespace {
target spell(int id) {
    target t;
    t.stack_id = id;
    return t;
}
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target player_target(int player) {
    target t;
    t.player_index = player;
    return t;
}
target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}
cost_choice modes(std::vector<int> chosen, std::vector<int> discards = {}) {
    cost_choice choice;
    choice.modes = std::move(chosen);
    choice.discard_ids = std::move(discards);
    return choice;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int cast_with(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets,
                  const cost_choice& choice) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        if (!apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), choice}}))
            return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    int in_hand(int player, const std::string& name) {
        return b.players[player].hand[put_in_hand(b, player, get(name))].id;
    }
    int named(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    // Player 1 casts Lightning Bolt at player 0 on player 0's turn; returns its stack ID.
    int their_bolt() {
        engine_detail::grant_priority(b, 1);
        const int bolt = start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(0)});
        engine_detail::grant_priority(b, 0);
        return bolt;
    }
};

void test_mystic_confluence(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mystic Confluence";
    const auto mana = pool_of(0, 2, 0, 0, 0, 3);
    {
        fixture f(deck, all);
        report(!f.cast_with(0, name, mana, {}, modes({3, 3})), name, "choose three");
        const auto hand = f.b.players[0].hand.size();   // the refused copy is still there
        CHECK(f.cast_with(0, name, mana, {}, modes({3, 3, 3})) > 0);
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == hand + 3, name, "the same mode more than once: draw three");
    }
    for (const bool they_pay : {false, true}) {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int bolt = f.their_bolt();
        const auto hand = f.b.players[0].hand.size();
        const int their_bears = f.named(f.b.players[1].hand, "Grizzly Bear");
        CHECK(f.cast_with(0, name, mana, {spell(bolt), at(bear)}, modes({2, 1, 3})) > 0);
        CHECK(pass_pair(f.b));
        const auto request = mana_payment_for(f.b, 1);
        report(request.has_value(), name, "counter target spell unless its controller pays {3}");
        if (!request) return;
        f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 3);
        CHECK(apply_game_action(f.b, {1, payment_action{request->request_id, they_pay}}));
        resolve_pending(f.b);
        report(they_pay ? f.b.players[0].life == 17 : f.b.players[0].life == 20, name,
               they_pay ? "paying {3} keeps it" : "not paying counters it");
        report(!find_permanent(f.b, bear) && f.named(f.b.players[1].hand, "Grizzly Bear") == their_bears + 1 &&
                   f.b.players[0].hand.size() == hand + 1,
               name, "return target creature to its owner's hand; draw a card");
    }
}

// Two mana can't pay Mystic Confluence's {3}.
void test_mystic_confluence_three(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mystic Confluence";
    fixture f(deck, all);
    const int bolt = f.their_bolt();
    CHECK(f.cast_with(0, name, pool_of(0, 2, 0, 0, 0, 3), {spell(bolt)}, modes({1, 3, 3})) > 0);
    CHECK(pass_pair(f.b));
    const auto request = mana_payment_for(f.b, 1);
    CHECK(request.has_value());
    if (!request) return;
    f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 2);
    apply_game_action(f.b, {1, payment_action{request->request_id, true}});
    if (const auto again = mana_payment_for(f.b, 1))
        apply_game_action(f.b, {1, payment_action{again->request_id, false}});
    resolve_pending(f.b);
    report(f.b.players[0].life == 20, name, "two mana can't pay {3}");
}

void test_fiery_confluence(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fiery Confluence";
    const auto mana = pool_of(0, 0, 0, 2, 0, 2);
    {
        fixture f(deck, all);
        const int theirs = f.field(1, "Grizzly Bear");
        const int mine = f.field(0, "Grizzly Bear");
        const int ledger = f.field(1, "Ruin Ledger");
        CHECK(f.cast_with(0, name, mana, {}, modes({1, 2, 1})) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, theirs) && !find_permanent(f.b, mine), name,
               "1 damage to each creature, twice: yours too");
        report(f.b.players[1].life == 18 && f.b.players[0].life == 20, name, "2 damage to each opponent");
        CHECK(f.cast_with(0, name, mana, {at(ledger)}, modes({3, 2, 2})) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, ledger) && f.b.players[1].life == 14, name, "destroy target artifact");
    }
    {
        fixture f(deck, all);
        CHECK(f.cast_with(0, name, mana, {}, modes({2, 2, 2})) > 0);
        resolve_pending(f.b);
        report(f.b.players[1].life == 14, name, "6 damage to an opponent");
    }
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        report(!f.cast_with(0, name, mana, {at(bear)}, modes({3, 2, 2})), name, "an artifact, not a creature");
        CHECK(f.cast_with(0, name, mana, {}, modes({1, 2, 2})) > 0);
        resolve_pending(f.b);
        const auto* survivor = find_permanent(f.b, bear);
        report(survivor && survivor->damage_marked == 1, name, "1 damage, not 2");
    }
}

void test_kolaghans_command(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Kolaghan's Command";
    const auto mana = pool_of(0, 0, 1, 1, 0, 1);
    {
        fixture f(deck, all);
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int bolt_card = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        report(!f.cast_with(0, name, mana, {player_target(1)}, modes({4})), name, "choose two");
        report(!f.cast_with(0, name, mana, {player_target(1), player_target(1)}, modes({4, 4})), name,
               "two different modes");
        report(!f.cast_with(0, name, mana, {in_graveyard(bolt_card), player_target(1)}, modes({1, 4})), name,
               "a creature card");
        const int my_bears = f.named(f.b.players[0].hand, "Grizzly Bear");
        CHECK(f.cast_with(0, name, mana, {in_graveyard(bear), player_target(1)}, modes({4, 1})) > 0);
        resolve_pending(f.b);
        report(f.named(f.b.players[0].hand, "Grizzly Bear") == my_bears + 1 && f.b.players[1].life == 18, name,
               "return a creature card from your graveyard; 2 damage to any target");
    }
    {
        fixture f(deck, all);
        const int ledger = f.field(1, "Ruin Ledger");
        const int bear = f.field(1, "Grizzly Bear");
        set_hand(f.b, 1, {f.get("Forest"), f.get("Mountain")});
        report(!f.cast_with(0, name, mana, {player_target(1), at(bear)}, modes({2, 3})), name,
               "an artifact, not a creature");
        CHECK(f.cast_with(0, name, mana, {player_target(1), at(ledger)}, modes({2, 3})) > 0);
        resolve_pending(f.b);
        if (const auto view = hand_choice_for(f.b, 1)) {
            CHECK(choose_hand_cards(f.b, 1, view->request_id, {f.b.players[1].hand[0].id}));
            resolve_pending(f.b);
        }
        report(f.b.players[1].hand.size() == 1 && f.b.players[1].graveyard.size() == 2, name,   // and the Ledger
               "target player discards a card");
        report(!find_permanent(f.b, ledger), name, "destroy target artifact");
    }
    {
        fixture f(deck, all);   // any player: yourself too
        set_hand(f.b, 0, {f.get("Forest")});
        CHECK(f.cast_with(0, name, mana, {player_target(0), player_target(1)}, modes({2, 4})) > 0);
        resolve_pending(f.b);
        report(f.named(f.b.players[0].graveyard, "Forest") == 1, name, "target player: any player");
    }
}

void test_abrade(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Abrade";
    const auto mana = pool_of(0, 0, 0, 1, 0, 1);
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int ledger = f.field(1, "Ruin Ledger");
    report(!f.cast_with(0, name, mana, {at(bear), at(ledger)}, modes({1, 2})), name, "choose one");
    report(!f.cast_with(0, name, mana, {player_target(1)}, modes({1})), name, "a creature, not a player");
    report(!f.cast_with(0, name, mana, {at(bear)}, modes({2})), name, "an artifact, not a creature");
    const int herald = f.field(1, "Dawn Herald");
    CHECK(f.cast_with(0, name, mana, {at(herald)}, modes({1})) > 0);
    resolve_pending(f.b);
    report(!find_permanent(f.b, herald), name, "3 damage kills a 3/3");
    CHECK(f.cast_with(0, name, mana, {at(bear)}, modes({1})) > 0);
    resolve_pending(f.b);
    report(!find_permanent(f.b, bear) && find_permanent(f.b, ledger), name, "3 damage to target creature");
    CHECK(f.cast_with(0, name, mana, {at(ledger)}, modes({2})) > 0);
    resolve_pending(f.b);
    report(!find_permanent(f.b, ledger), name, "destroy target artifact");
}

void test_pyroblast(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Pyroblast";
    const auto red = pool_of(0, 0, 0, 1, 0, 0);
    {
        fixture f(deck, all);
        const int divination = f.start(0, "Divination", pool_of(0, 1, 0, 0, 0, 2));
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with(0, name, red, {spell(divination)}, modes({1})) > 0);
        resolve_pending(f.b);
        report(f.named(f.b.players[0].graveyard, "Divination") == 1 && f.b.players[0].hand.size() == hand, name,
               "counter target spell if it's blue");
    }
    {
        fixture f(deck, all);
        const int bolt = f.their_bolt();
        report(f.cast_with(0, name, red, {spell(bolt)}, modes({1})) > 0, name, "any spell can be the target");
        resolve_pending(f.b);
        report(f.b.players[0].life == 17, name, "a spell that isn't blue isn't countered");
    }
    {
        fixture f(deck, all);
        const int sprite = f.field(1, "Curious Sprite");
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with(0, name, red, {at(bear)}, modes({2})) > 0);
        resolve_pending(f.b);
        CHECK(f.cast_with(0, name, red, {at(sprite)}, modes({2})) > 0);
        resolve_pending(f.b);
        report(find_permanent(f.b, bear) && !find_permanent(f.b, sprite), name,
               "destroy target permanent if it's blue");
    }
}

void test_collective_brutality(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Collective Brutality";
    const auto black = pool_of(0, 0, 1, 0, 0, 1);
    {
        fixture f(deck, all);   // one mode costs nothing more
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with(0, name, black, {at(bear)}, modes({2})) > 0);
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear), name, "target creature gets -2/-2");
    }
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    set_hand(f.b, 1, {f.get("Lightning Bolt"), f.get("Grizzly Bear"), f.get("Divination")});
    const int forest = f.in_hand(0, "Forest");
    const int mountain = f.in_hand(0, "Mountain");
    const std::vector<target> targets{player_target(1), at(bear), player_target(1)};
    report(!f.cast_with(0, name, black, targets, modes({1, 2, 3}, {forest})), name,
           "escalate: discard a card for each mode after the first");
    const int life = f.b.players[0].life;
    CHECK(f.cast_with(0, name, black, targets, modes({1, 2, 3}, {forest, mountain})) > 0);
    report(f.named(f.b.players[0].graveyard, "Forest") == 1 && f.named(f.b.players[0].graveyard, "Mountain") == 1,
           name, "the escalate discards are paid as it is cast");
    CHECK(pass_pair(f.b));
    const auto view = hand_choice_for(f.b, 0);
    report(view.has_value(), name, "target opponent reveals their hand; you choose");
    if (!view) return;
    const auto eligible = std::count_if(view->cards.begin(), view->cards.end(),
                                        [](const auto& each) { return each.eligible; });
    report(eligible == 2, name, "an instant or sorcery card");
    int divination = 0;
    for (const auto& each : f.b.players[1].hand)
        if (each.source->card_name == "Divination") divination = each.id;
    CHECK(choose_hand_cards(f.b, 0, view->request_id, {divination}));
    resolve_pending(f.b);
    report(f.named(f.b.players[1].graveyard, "Divination") == 1 && f.b.players[1].hand.size() == 2, name,
           "that player discards that card");
    report(!find_permanent(f.b, bear), name, "-2/-2 kills a 2/2");
    report(f.b.players[1].life == 18 && f.b.players[0].life == life + 2, name,
           "target opponent loses 2 life and you gain 2 life");
}
}

void run_cube_stage5c_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 5 part 3\n";
    test_mystic_confluence(deck, all);
    test_mystic_confluence_three(deck, all);
    test_fiery_confluence(deck, all);
    test_kolaghans_command(deck, all);
    test_abrade(deck, all);
    test_pyroblast(deck, all);
    test_collective_brutality(deck, all);
}
