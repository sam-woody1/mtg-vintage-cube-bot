// Engine tests for sacrifice costs: spells' additional costs, activated abilities ("another",
// return to hand, sorcery speed) and mana abilities. Uses original fixture cards 88–92.
#include "game_actions.h"
#include "mana_abilities.h"
#include "zones.h"
#include "test_support.h"

namespace {
struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);   // player 0's turn
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    bool on_battlefield(int id) const { return find_permanent(const_cast<Battle&>(b), id) != nullptr; }
    static cost_choice sacrificing(std::vector<int> ids) {
        cost_choice choice;
        choice.sacrifice_ids = std::move(ids);
        return choice;
    }
    bool cast(const std::string& name, std::vector<target> targets, std::vector<int> sacrifices) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool_of(1, 1, 1, 1, 1, 3);
        const int id = b.players[0].hand[index].id;
        const bool cast = apply_game_action(b, {0, play_action{id, targets, sacrificing(std::move(sacrifices))}});
        if (!cast) b.players[0].hand.erase(b.players[0].hand.begin() + index);
        return cast;
    }
};

void test_additional_cost(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const std::vector<target> at_player{target{1, -1}};
    CHECK(!f.cast("Ritual Pyre", at_player, {}));   // no creature to sacrifice
    const int hound = f.field(0, "Ashen Hound");
    const int theirs = f.field(1, "Grizzly Bear");
    const int land = f.field(0, "Forest");
    CHECK(!f.cast("Ritual Pyre", at_player, {}));          // must name it
    CHECK(!f.cast("Ritual Pyre", at_player, {theirs}));    // only your own
    CHECK(!f.cast("Ritual Pyre", at_player, {land}));      // only a creature
    CHECK(!f.cast("Ritual Pyre", at_player, {hound, hound}));
    const int spare = f.field(0, "Grizzly Bear");
    CHECK(!f.cast("Ritual Pyre", at_player, {hound, spare}));   // one more than the cost
    CHECK(f.on_battlefield(spare));
    CHECK(f.on_battlefield(hound) && f.b.priority.stack.empty() && f.b.players[0].graveyard.empty());
    CHECK(f.cast("Ritual Pyre", at_player, {hound}));
    // Sacrificed as the spell is cast: gone already, and its dies trigger waits above the spell.
    CHECK(!f.on_battlefield(hound) && !f.b.players[0].graveyard.empty() &&
          f.b.players[0].graveyard.back().source->card_name == "Ashen Hound");
    CHECK(f.b.priority.stack.size() == 2 && f.b.priority.stack.back().kind == stack_entry_kind::trigger);
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 16);   // 1 from the Hound, 3 from the Pyre
}

// Targets are chosen before costs are paid, so sacrificing your own target makes it illegal.
void test_sacrificing_the_target(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    target at_bear;
    at_bear.permanent_id = bear;
    CHECK(f.cast("Ritual Pyre", {at_bear}, {bear}));
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == 20 && f.b.players[1].life == 20 && f.b.priority.stack.empty());
    CHECK(!f.b.players[0].graveyard.empty() && f.b.players[0].graveyard.back().source->card_name == "Ritual Pyre");
}

void test_two_requirements_in_order(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int land = f.field(0, "Forest");
    const int artifact = f.field(0, "Ruin Ledger");
    const auto hand = f.b.players[0].hand.size();
    CHECK(!f.cast("Twin Offering", {}, {artifact, land}));   // the land comes first
    CHECK(!f.cast("Twin Offering", {}, {land}));
    CHECK(!f.cast("Twin Offering", {}, {land, land}));
    CHECK(f.cast("Twin Offering", {}, {land, artifact}));
    CHECK(f.b.players[0].battlefield.empty());
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == hand + 2);
    // Each requirement needs its own permanent, even one that fits both.
    fixture g(deck, all);
    card twice = g.get("Twin Offering");
    twice.additional_sacrifices = {twice.additional_sacrifices.front(), twice.additional_sacrifices.front()};
    const int first = g.field(0, "Forest");
    const int second = g.field(0, "Forest");
    const int index = put_in_hand(g.b, 0, twice);
    g.b.players[0].mana.blue = 1;
    cost_choice same = fixture::sacrificing({first, first});
    CHECK(!play_card(g.b, 0, index, {}, same));
    CHECK(play_card(g.b, 0, index, {}, fixture::sacrificing({first, second})) && g.b.players[0].battlefield.empty());
}

void test_activated_sacrifices(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int altar = f.field(0, "Offering Altar");
    activation_payment payment;
    payment.choice.sacrifice_ids = {altar};
    CHECK(!activate_ability(f.b, 0, altar, 1, {}, payment));   // "another"
    const int ledger = f.field(0, "Ruin Ledger");
    const int bear = f.field(0, "Grizzly Bear");
    payment.choice.sacrifice_ids = {bear};
    CHECK(!activate_ability(f.b, 0, altar, 1, {}, payment));   // an artifact
    payment.choice.sacrifice_ids = {ledger};
    CHECK(apply_game_action(f.b, {0, activate_action{altar, 1, {}, payment}}));
    CHECK(!f.on_battlefield(ledger) && f.on_battlefield(altar));
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == 22);
}

// "Sacrifice a creature, Return this to its owner's hand", only as a sorcery.
void test_return_and_sorcery_speed(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int crypt = f.field(0, "Echoing Crypt");
    const int bear = f.field(0, "Grizzly Bear");
    activation_payment payment;
    payment.choice.sacrifice_ids = {bear};
    // Not with a spell on the stack.
    const int bolt = put_in_hand(f.b, 0, f.get("Lightning Bolt"));
    f.b.players[0].mana.red = 1;
    CHECK(play_card(f.b, 0, bolt, {target{1, -1}}));
    CHECK(!activate_ability(f.b, 0, crypt, 1, {}, payment));
    resolve_pending(f.b);
    const auto hand = f.b.players[0].hand.size();
    CHECK(activate_ability(f.b, 0, crypt, 1, {}, payment));
    CHECK(!f.on_battlefield(crypt) && !f.on_battlefield(bear) && f.b.players[0].hand.size() == hand + 1);
    CHECK(!f.b.players[0].hand.empty() && f.b.players[0].hand.back().source->card_name == "Echoing Crypt");
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == 23);
    // Not on the opponent's turn.
    fixture g(deck, all);
    const int theirs = g.field(1, "Echoing Crypt");
    const int their_bear = g.field(1, "Grizzly Bear");
    CHECK(pass_priority(g.b, 0));
    activation_payment other;
    other.choice.sacrifice_ids = {their_bear};
    CHECK(priority_player(g.b) == 1 && !activate_ability(g.b, 1, theirs, 1, {}, other));
}

void test_mana_ability_sacrifice(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int tapper = f.field(0, "Grove Tapper");
    const int bear = f.field(0, "Grizzly Bear");
    cost_choice choice;
    CHECK(!activate_mana_ability(f.b, 0, tapper, 1, 0, std::nullopt, choice));   // no Forest named
    choice.sacrifice_ids = {bear};
    CHECK(!activate_mana_ability(f.b, 0, tapper, 1, 0, std::nullopt, choice));   // not a Forest
    const int forest = f.field(0, "Forest");
    choice.sacrifice_ids = {forest};
    CHECK(apply_game_action(f.b, {0, mana_action{tapper, 1, 0, std::nullopt, choice}}));
    CHECK(f.b.players[0].mana.green == 3 && !f.on_battlefield(forest) && find_permanent(f.b, tapper) &&
          find_permanent(f.b, tapper)->tapped);
}

void test_loader_rejects_bad_sacrifices() {
    const bad_row cases[] = {
        {"UPDATE card_activated_abilities SET sacrifice = 'none' WHERE card_id = 89", "a filter without a sacrifice"},
        {"UPDATE card_activated_abilities SET sacrifice_filter = 'artifact you_control' WHERE card_id = 89",
         "a controller in a sacrifice filter"},
        {"UPDATE card_activated_abilities SET sacrifice_filter = 'tapped artifact' WHERE card_id = 89",
         "tapped in a sacrifice filter"},
        {"UPDATE card_activated_abilities SET sacrifice = 'source' WHERE card_id = 91", "sacrificed and returned"},
        {"UPDATE card_activated_abilities SET from_hand = 1, sacrifice = 'none', sacrifice_filter = NULL WHERE card_id = 91",
         "returned from hand"},
        {"UPDATE card_mana_abilities SET sacrifice_source = 1 WHERE card_id = 90", "both mana sacrifices"},
        {"UPDATE card_mana_abilities SET sacrifice_filter = 'For3st' WHERE card_id = 90", "a malformed subtype"},
        {"UPDATE card_additional_costs SET card_id = 89 WHERE card_id = 88", "an additional cost on an artifact"},
        {"UPDATE card_additional_costs SET filter = 'creature opponent_controls' WHERE card_id = 88",
         "a controller in an additional cost"},
    };
    expect_rejected_rows(cases, "bad sacrifice");
}
}

void run_sacrifice_cost_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Sacrifice costs\n";
    test_additional_cost(deck, all);
    test_sacrificing_the_target(deck, all);
    test_two_requirements_in_order(deck, all);
    test_activated_sacrifices(deck, all);
    test_return_and_sorcery_speed(deck, all);
    test_mana_ability_sacrifice(deck, all);
    test_loader_rejects_bad_sacrifices();
}
