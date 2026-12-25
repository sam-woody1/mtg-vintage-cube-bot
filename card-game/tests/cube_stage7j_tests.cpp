// Behaviour tests for the Stage 7 part 3 (lane G) cube cards: impulse play and dash. Ragavan,
// Laelia, Elite Spellbinder and Practiced Scrollsmith.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "optional_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7j_cards_with_tests = {
    "Ragavan, Nimble Pilferer", "Laelia, the Blade Reforged", "Elite Spellbinder", "Practiced Scrollsmith",
    "Tersa Lightshatter"};

namespace {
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
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool has(int id, keyword ability) const {
        return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), ability);
    }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // The latest exiled card with this name, or 0.
    int exiled(const std::string& name) const {
        for (auto it = b.exile.rbegin(); it != b.exile.rend(); ++it)
            if (it->source->card_name == name) return it->id;
        return 0;
    }
    // Answers "you may" with `accept`; false if nothing asked.
    bool may(int who, bool accept) {
        const auto ask = optional_choice_for(b, who);
        return ask && choose_optional(b, who, ask->request_id, accept);
    }
    std::size_t options(int who, int id) const { return temporary_cast_options(b, who, id).size(); }
    bool cast_exiled(int who, int id, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, permitted_cast_action{id, 0, std::move(targets), std::nullopt, {}}});
    }
    // Casts `name` from player 0's hand with cost option `option` (0: its mana cost).
    bool cast_option(const std::string& name, const mana_pool& pool, int option) {
        const int index = put_in_hand(b, 0, get(name));
        cost_choice choice;
        choice.option = option;
        b.players[0].mana = pool;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {}, choice}})) return false;
        resolve_pending(b);
        return true;
    }
    // Player 0 attacks with `id` alone, unblocked; the triggers resolve and the game reaches main 2.
    void attack(int id) {
        advance_to(b, turn_step::declare_attackers);
        CHECK(apply_game_action(b, {0, attack_action{{id}}}));
        resolve_pending(b);
        advance_to(b, turn_step::main2);
        resolve_pending(b);
    }
};

void test_ragavan(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ragavan, Nimble Pilferer";
    {   // Dash {1}{R}: haste; combat damage makes a Treasure and exiles their top card to cast this turn.
        fixture f(deck, all);
        report(!f.cast_option(name, pool_of(0, 0, 0, 1, 0, 0), 1), name, "dash costs {1}{R}");
        f.b.players[0].hand.clear();
        report(f.cast_option(name, pool_of(0, 0, 0, 1, 0, 1), 1), name, "dash for {1}{R}");
        const int ragavan = f.first(0, name);
        report(ragavan > 0 && f.power(ragavan) == 2 && f.toughness(ragavan) == 1 && f.has(ragavan, keyword::haste),
               name, "a 2/1 with haste when dashed");
        put_on_library_top(f.b, 1, f.get("Lightning Bolt"));
        f.attack(ragavan);
        report(f.b.players[1].life == 18, name, "deals 2 combat damage");
        report(f.count(0, "Treasure") == 1, name, "creates a Treasure");
        const int bolt = f.exiled("Lightning Bolt");
        report(bolt > 0 && f.options(0, bolt) == 1 && f.options(1, bolt) == 0, name,
               "exiles the top card of that player's library; you may cast it");
        f.b.players[0].mana = mana_pool{};
        report(!f.cast_exiled(0, bolt, {player(1)}), name, "not without paying");
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
        report(f.cast_exiled(0, bolt, {player(1)}), name, "cast it for its mana cost");
        resolve_pending(f.b);
        report(f.b.players[1].life == 15 && f.in_zone(f.b.players[1].graveyard, "Lightning Bolt"), name,
               "it resolves and goes to its owner's graveyard");
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.first(0, name) == 0 && f.in_zone(f.b.players[0].hand, name), name,
               "dashed: returns to its owner's hand at the next end step");
    }
    {   // Cast for {R}: no haste and it stays. A land exiled this way can't be played; the chance ends.
        fixture f(deck, all);
        report(f.cast_option(name, pool_of(0, 0, 0, 1, 0, 0), 0), name, "cast for {R}");
        const int ragavan = f.first(0, name);
        report(!f.has(ragavan, keyword::haste), name, "no haste when cast for its mana cost");
        find_permanent(f.b, ragavan)->summoning_sick = false;
        put_on_library_top(f.b, 1, f.get("Mountain"));
        put_on_library_top(f.b, 1, f.get("Lightning Bolt"));
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(apply_game_action(f.b, {0, attack_action{{ragavan}}}));
        resolve_pending(f.b);
        report(f.count(0, "Treasure") == 0 && f.b.exile.empty(), name, "attacking alone does nothing");
        advance_to(f.b, turn_step::main2);
        resolve_pending(f.b);
        const int bolt = f.exiled("Lightning Bolt");
        report(bolt > 0 && f.exiled("Mountain") == 0, name, "only the top card");
        f.next_upkeep_of(1);
        report(find_permanent(f.b, ragavan) != nullptr, name, "stays on the battlefield");
        report(f.options(0, bolt) == 0 && f.exiled("Lightning Bolt") == bolt, name,
               "until end of turn only; the card stays exiled");
    }
    {   // "Cast": a land among the exiled cards gets no permission.
        fixture f(deck, all);
        const int ragavan = f.field(0, name);
        put_on_library_top(f.b, 1, f.get("Mountain"));
        f.attack(ragavan);
        const int mountain = f.exiled("Mountain");
        report(mountain > 0 && f.options(0, mountain) == 0 && !f.cast_exiled(0, mountain), name,
               "a land can't be played this way");
    }
}

void test_laelia(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Laelia, the Blade Reforged";
    fixture f(deck, all);
    report(f.cast_option(name, pool_of(0, 0, 0, 1, 0, 2), 0), name, "cast for {2}{R}");
    const int laelia = f.first(0, name);
    report(f.power(laelia) == 2 && f.toughness(laelia) == 2 && f.has(laelia, keyword::haste), name, "a 2/2 with haste");
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get("Mountain"));
    f.attack(laelia);   // haste: attacks at once
    const int mountain = f.exiled("Mountain");
    report(mountain > 0 && f.options(0, mountain) == 1 && f.exiled("Forest") == 0, name,
           "exiles the top card; you may play it");
    report(f.counters(laelia, "+1/+1") == 1 && f.b.players[1].life == 17, name,
           "a counter for the card exiled from your library, before damage");
    report(f.cast_exiled(0, mountain) && f.count(0, "Mountain") == 1, name, "play the exiled land");
    // Your graveyard counts too, once for cards exiled together; others' cards and hands don't.
    const int a = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    const int b2 = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    engine_detail::move_cards_simultaneously(f.b, {{a, {zone::exile}}, {b2, {zone::exile}}});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.counters(laelia, "+1/+1") == 2, name, "one counter for cards exiled together from your graveyard");
    const int theirs = add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
    engine_detail::move_card(f.b, theirs, {zone::exile});
    put_in_hand(f.b, 0, f.get("Lightning Bolt"));
    engine_detail::move_card(f.b, f.b.players[0].hand.back().id, {zone::exile});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.counters(laelia, "+1/+1") == 2, name, "not the opponent's cards or a card from hand");
    // A nonland card exiled by the attack may be cast this turn only.
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    f.attack(laelia);
    const int bolt = f.exiled("Lightning Bolt");
    report(bolt > 0 && f.options(0, bolt) == 1, name, "a spell may be cast");
    f.next_upkeep_of(1);
    report(f.options(0, bolt) == 0, name, "this turn only");
}

void test_elite_spellbinder(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Elite Spellbinder";
    {
        fixture f(deck, all);
        const auto ids = set_hand(f.b, 1, {f.get("Lightning Bolt"), f.get("Grizzly Bear"), f.get("Mountain")});
        report(f.start(0, name, pool_of(1, 0, 0, 0, 0, 2)) > 0, name, "cast for {2}{W}");
        resolve_pending(f.b, true);
        const int binder = f.first(0, name);
        report(f.power(binder) == 3 && f.toughness(binder) == 1 && f.has(binder, keyword::flying), name,
               "a 3/1 flier");
        const auto known = known_hand_cards(f.b, 0);
        report(known.size() == 3, name, "looks at the opponent's hand");
        report(f.may(0, true), name, "you may exile a card");
        const auto ask = hand_choice_for(f.b, 0);
        report(ask && ask->count == 1, name, "one card");
        if (!ask) return;
        for (const auto& each : ask->cards)
            report(each.eligible == (each.object_id != ids[2]), name, "only a nonland card");
        report(choose_hand_cards(f.b, 0, ask->request_id, {ids[0]}), name, "exile Lightning Bolt");
        resolve_pending(f.b, true);
        const int bolt = f.exiled("Lightning Bolt");
        report(bolt > 0 && f.options(1, bolt) == 1 && f.options(0, bolt) == 0, name, "its owner may play it");
        f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 1);
        report(!f.cast_exiled(1, bolt, {player(0)}), name, "it costs {2} more");
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        report(f.options(1, bolt) == 1, name, "for as long as it remains exiled");
        f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 2);
        report(f.cast_exiled(1, bolt, {player(0)}), name, "cast for {2}{R}");
        resolve_pending(f.b, true);
        report(f.b.players[0].life == 17 && f.in_zone(f.b.players[1].graveyard, "Lightning Bolt"), name,
               "the owner casts it");
    }
    {   // "You may": exile nothing.
        fixture f(deck, all);
        set_hand(f.b, 1, {f.get("Lightning Bolt")});
        report(f.start(0, name, pool_of(1, 0, 0, 0, 0, 2)) > 0, name, "cast again");
        resolve_pending(f.b, true);
        report(f.may(0, false), name, "decline to exile");
        resolve_pending(f.b, true);
        report(f.b.exile.empty() && f.b.players[1].hand.size() == 1, name, "nothing is exiled");
    }
}

void test_practiced_scrollsmith(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Practiced Scrollsmith";
    fixture f(deck, all);
    const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    const int mountain = add_to_graveyard(f.b, 0, f.get("Mountain"));
    report(f.start(0, name, pool_of(2, 0, 0, 2, 0, 0)) > 0, name, "cast for {R}{R/W}{W}");
    resolve_pending(f.b, true);
    const int smith = f.first(0, name);
    report(f.power(smith) == 3 && f.toughness(smith) == 2 && f.has(smith, keyword::first_strike), name,
           "a 3/2 with first strike");
    report(trigger_choice_player(f.b) == 0, name, "its trigger targets a card in your graveyard");
    report(!choose_trigger(f.b, 0, 0, {card_in_graveyard(bear)}), name, "not a creature card");
    report(!choose_trigger(f.b, 0, 0, {card_in_graveyard(mountain)}), name, "not a land card");
    report(choose_trigger(f.b, 0, 0, {card_in_graveyard(bolt)}), name, "a noncreature, nonland card");
    resolve_pending(f.b, true);
    const int exiled = f.exiled("Lightning Bolt");
    report(exiled > 0 && f.options(0, exiled) == 1, name, "exiled; you may cast it");
    f.next_upkeep_of(1);
    report(f.options(0, exiled) == 1, name, "still on the opponent's turn");
    f.next_upkeep_of(0);
    f.b.players[0].mana = mana_pool{};
    report(!f.cast_exiled(0, exiled, {player(1)}), name, "not without paying");
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(f.cast_exiled(0, exiled, {player(1)}), name, "cast it during your next turn");
    resolve_pending(f.b, true);
    report(f.b.players[1].life == 17, name, "it resolves");
    // Unused, the permission ends with your next turn.
    fixture g(deck, all);
    const int other = add_to_graveyard(g.b, 0, g.get("Lightning Bolt"));
    report(g.start(0, name, pool_of(2, 0, 0, 2, 0, 0)) > 0, name, "cast again");
    resolve_pending(g.b, true);
    if (trigger_choice_player(g.b) == 0) CHECK(choose_trigger(g.b, 0, 0, {card_in_graveyard(other)}));
    resolve_pending(g.b, true);
    const int kept = g.exiled("Lightning Bolt");
    g.next_upkeep_of(1);
    g.next_upkeep_of(0);
    g.next_upkeep_of(1);
    report(kept > 0 && g.options(0, kept) == 0 && g.exiled("Lightning Bolt") == kept, name,
           "until the end of your next turn");
}

void test_tersa(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tersa Lightshatter";
    {   // Enters: discard up to two cards, then draw that many.
        fixture f(deck, all);
        const auto hand = set_hand(f.b, 0, {f.get("Lightning Bolt"), f.get("Mountain"), f.get("Grizzly Bear")});
        const auto library = f.b.players[0].library.size();
        report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 2)) > 0, name, "cast for {2}{R}");
        resolve_pending(f.b, true);
        const int tersa = f.first(0, name);
        report(f.power(tersa) == 3 && f.toughness(tersa) == 3 && f.has(tersa, keyword::haste), name, "a 3/3 with haste");
        const auto ask = hand_choice_for(f.b, 0);
        report(ask && ask->min == 0 && ask->count == 2, name, "discard up to two cards");
        if (!ask) return;
        report(choose_hand_cards(f.b, 0, ask->request_id, {hand[0], hand[1]}), name, "discard two");
        resolve_pending(f.b, true);
        report(f.b.players[0].graveyard.size() == 2 && f.b.players[0].hand.size() == 3 &&
                   f.b.players[0].library.size() == library - 2,
               name, "then draw that many");
    }
    {   // Discarding none draws none.
        fixture f(deck, all);
        set_hand(f.b, 0, {f.get("Lightning Bolt")});
        const auto library = f.b.players[0].library.size();
        report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 2)) > 0, name, "cast again");
        resolve_pending(f.b, true);
        if (const auto ask = hand_choice_for(f.b, 0)) report(choose_hand_cards(f.b, 0, ask->request_id, {}), name, "discard none");
        resolve_pending(f.b, true);
        report(f.b.players[0].hand.size() == 1 && f.b.players[0].library.size() == library, name, "draw none");
    }
    for (int cards = 6; cards <= 7; ++cards) {   // attacks: only with seven or more cards in your graveyard
        fixture f(deck, all);
        const int tersa = f.field(0, name);
        for (int i = 0; i < cards; ++i) add_to_graveyard(f.b, 0, f.get("Mountain"));
        f.attack(tersa);
        report(f.b.exile.size() == static_cast<std::size_t>(cards - 6) && f.b.players[1].life == 17, name,
               cards == 7 ? "seven cards: exiles a card at random" : "six cards: nothing");
        if (cards == 7) {
            const int mountain = f.exiled("Mountain");
            report(f.options(0, mountain) == 1 && f.cast_exiled(0, mountain) && f.count(0, "Mountain") == 1, name,
                   "you may play that card this turn");
            f.b.players[0].graveyard.clear();
            for (int i = 0; i < 7; ++i) add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
            f.next_upkeep_of(0);
            advance_to(f.b, turn_step::main1);
            f.attack(tersa);
            const int bolt = f.exiled("Lightning Bolt");
            report(bolt > 0 && f.options(0, bolt) == 1, name, "a spell exiled this way may be cast");
            f.next_upkeep_of(1);
            report(f.options(0, bolt) == 0, name, "this turn only");
        }
    }
}
}

void run_cube_stage7j_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube Stage 7 part 3 (lane G): impulse play and dash\n";
    test_ragavan(deck, all);
    test_laelia(deck, all);
    test_elite_spellbinder(deck, all);
    test_practiced_scrollsmith(deck, all);
    test_tersa(deck, all);
}
