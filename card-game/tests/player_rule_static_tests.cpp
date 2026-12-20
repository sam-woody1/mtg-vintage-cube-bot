// Engine tests for player-rule statics (Stage 7 part 2, lane D): play_lands_from_graveyard,
// draw_limit, sorcery_speed_casting, the sorceries_as_flash instruction and the
// you_become_target trigger event. Fixture cards 260-266.
#include "game_actions.h"
#include "static_abilities.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Plays (or tries to play) a land from `who`'s graveyard; returns whether it was allowed.
    bool from_graveyard(int who, int id, std::vector<target> targets = {}, cost_choice choice = {}) {
        return apply_game_action(b, {who, graveyard_cast_action{id, std::move(targets), std::nullopt, choice}});
    }
    bool in_graveyard(int who, int id) const {
        const auto& zone = b.players[who].graveyard;
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.id == id; });
    }
    // `who` gets priority and starts casting a card from hand: the stack item's ID, or 0.
    int start_with_priority(int who, const std::string& name, const mana_pool& pool, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return start(who, name, pool, std::move(targets));
    }
    // Triggered abilities waiting or on the stack.
    int triggers() const {
        const auto& stack = b.priority.stack;
        return static_cast<int>(b.priority.pending.size()) +
               static_cast<int>(std::count_if(stack.begin(), stack.end(), [](const stack_entry& each) {
                   return each.kind == stack_entry_kind::trigger;
               }));
    }
    void remove(int id) {
        engine_detail::move_card(b, id, {zone::graveyard});
        resolve_pending(b);
    }
};

void test_lands_from_graveyard(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.b.players[0].lands_played_this_turn = 0;
    const int forest = add_to_graveyard(f.b, 0, f.get("Forest"));
    const int mountain = add_to_graveyard(f.b, 0, f.get("Mountain"));
    const int divination = add_to_graveyard(f.b, 0, f.get("Divination"));
    CHECK(!f.from_graveyard(0, forest));                   // not without a permission
    const int kiln = f.field(1, "Rootbound Kiln");
    CHECK(!f.from_graveyard(0, forest));                   // an opponent's doesn't help
    f.remove(kiln);
    f.field(0, "Rootbound Kiln");
    const int theirs = add_to_graveyard(f.b, 1, f.get("Forest"));
    CHECK(!f.from_graveyard(0, theirs));                   // only your own graveyard
    CHECK(!f.from_graveyard(0, divination));               // lands only; a spell still needs flashback
    CHECK(!f.from_graveyard(0, forest, {player(1)}));      // a land play has no targets
    // Nor cost choices.
    std::vector<cost_choice> choices(12);
    choices[0].x = 1;
    choices[1].hybrid = {0};
    choices[2].phyrexian_life = {true};
    choices[3].option = 1;
    choices[4].kicked = true;
    choices[5].pitch_ids = {divination};
    choices[6].return_ids = {kiln};
    choices[7].modes = {1};
    choices[8].discard_ids = {divination};
    choices[9].sacrifice_ids = {kiln};
    choices[10].adventure = true;
    choices[11].back_face = true;
    for (const auto& choice : choices) CHECK(!f.from_graveyard(0, forest, {}, choice));
    CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{forest, {}, pool_of(0, 0, 0, 0, 0, 0), {}}}));
    // Not while a spell is on the stack.
    CHECK(f.start(0, "Healing Salve", pool_of(1, 0, 0, 0, 0, 0)) > 0);
    CHECK(!f.from_graveyard(0, forest));
    resolve_pending(f.b);
    CHECK(f.from_graveyard(0, forest));
    CHECK(!f.in_graveyard(0, forest) && f.first(0, "Forest") != 0);
    CHECK(f.b.players[0].lands_played_this_turn == 1);     // it is the land play for the turn
    CHECK(!f.from_graveyard(0, mountain));
    CHECK(!apply_game_action(f.b, {0, play_action{f.b.players[0].hand[put_in_hand(f.b, 0, f.get("Mountain"))].id}}));
    // Not on an opponent's turn.
    fixture g(deck, all);
    g.field(0, "Rootbound Kiln");
    g.next_upkeep_of(1);
    advance_to(g.b, turn_step::main1);
    const int land = add_to_graveyard(g.b, 0, g.get("Mountain"));
    engine_detail::grant_priority(g.b, 0);
    CHECK(!g.from_graveyard(0, land));
    // Its controller's next turn: again.
    g.next_upkeep_of(0);
    advance_to(g.b, turn_step::main1);
    const int again = add_to_graveyard(g.b, 0, g.get("Mountain"));
    CHECK(g.from_graveyard(0, again) && g.first(0, "Mountain") != 0);
}

void test_draw_limit(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // "Each opponent can't draw more than one card each turn."
        fixture f(deck, all);
        f.b.players[0].cards_drawn_this_turn = f.b.players[1].cards_drawn_this_turn = 0;
        const int sigil = f.field(0, "Hushing Sigil");
        const auto theirs = f.b.players[1].hand.size();
        const auto mine = f.b.players[0].hand.size();
        engine_detail::draw_cards(f.b, 1, 3);
        CHECK(f.b.players[1].hand.size() == theirs + 1);   // one of three
        engine_detail::draw_cards(f.b, 1, 1);
        CHECK(f.b.players[1].hand.size() == theirs + 1);   // and no more this turn
        engine_detail::draw_cards(f.b, 0, 3);
        CHECK(f.b.players[0].hand.size() == mine + 3);     // its controller isn't limited
        // A draw that can't happen from an empty library doesn't lose the game.
        f.b.players[1].library.clear();
        engine_detail::draw_cards(f.b, 1, 1);
        CHECK(!f.b.players[1].drew_from_empty);
        // Nor can it be replaced: Final Index would win the game instead.
        f.field(1, "Final Index");
        engine_detail::draw_cards(f.b, 1, 1);
        CHECK(f.b.step != turn_step::game_over);
        // Once it leaves, the opponent draws again.
        put_on_library_top(f.b, 1, f.get("Forest"));
        f.remove(sigil);
        engine_detail::draw_cards(f.b, 1, 1);
        CHECK(f.b.players[1].hand.size() == theirs + 2);
    }
    {   // Draws before it arrived count; the next turn starts again.
        fixture f(deck, all);
        f.b.players[1].cards_drawn_this_turn = 0;
        engine_detail::draw_cards(f.b, 1, 1);
        f.field(0, "Hushing Sigil");
        const auto theirs = f.b.players[1].hand.size();
        engine_detail::draw_cards(f.b, 1, 1);
        CHECK(f.b.players[1].hand.size() == theirs);
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        CHECK(f.b.players[1].hand.size() == 1);            // the draw step's card
        engine_detail::draw_cards(f.b, 1, 2);
        CHECK(f.b.players[1].hand.size() == 1);
    }
    {   // A replaced draw: "draw two instead" draws just one.
        fixture f(deck, all);
        f.b.players[1].cards_drawn_this_turn = 0;
        f.field(1, "Echo Reservoir");
        auto theirs = f.b.players[1].hand.size();
        engine_detail::draw_cards(f.b, 1, 1);
        CHECK(f.b.players[1].hand.size() == theirs + 2);   // without the limit, two
        f.b.players[1].cards_drawn_this_turn = 0;
        f.field(0, "Hushing Sigil");
        theirs = f.b.players[1].hand.size();
        engine_detail::draw_cards(f.b, 1, 1);
        CHECK(f.b.players[1].hand.size() == theirs + 1);
    }
    {   // "Each player can't draw more than two cards each turn"; two limits: the lower one.
        fixture f(deck, all);
        f.b.players[0].cards_drawn_this_turn = f.b.players[1].cards_drawn_this_turn = 0;
        f.field(0, "Quiet Carrel");
        const auto mine = f.b.players[0].hand.size();
        const auto theirs = f.b.players[1].hand.size();
        engine_detail::draw_cards(f.b, 0, 3);
        engine_detail::draw_cards(f.b, 1, 3);
        CHECK(f.b.players[0].hand.size() == mine + 2);
        CHECK(f.b.players[1].hand.size() == theirs + 2);
        fixture g(deck, all);
        g.b.players[0].cards_drawn_this_turn = g.b.players[1].cards_drawn_this_turn = 0;
        g.field(0, "Hushing Sigil");   // the lower limit first: the lower one wins, not the last
        g.field(0, "Quiet Carrel");
        const auto own = g.b.players[0].hand.size();
        const auto other = g.b.players[1].hand.size();
        engine_detail::draw_cards(g.b, 0, 3);
        engine_detail::draw_cards(g.b, 1, 3);
        CHECK(g.b.players[0].hand.size() == own + 2);
        CHECK(g.b.players[1].hand.size() == other + 1);
        CHECK(draws_allowed_per_turn(g.b, 1) == 1 && draws_allowed_per_turn(g.b, 0) == 2);
    }
}

void test_sorcery_speed_casting(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int warden = f.field(0, "Hourglass Warden");
        // On its controller's turn the opponent can't cast an instant or a flash spell.
        CHECK(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) == 0);
        CHECK(f.start_with_priority(1, "Many-Gifted Sentinel", pool_of(0, 0, 0, 0, 0, 9)) == 0);
        const int ember = add_to_graveyard(f.b, 1, f.get("Quick Ember"));
        f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
        engine_detail::grant_priority(f.b, 1);
        CHECK(!cast_from_graveyard(f.b, 1, ember, {player(0)}, std::nullopt));   // flashback too
        // Its controller can.
        CHECK(f.start_with_priority(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0);
        resolve_pending(f.b);
        f.remove(warden);
        CHECK(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0);
        resolve_pending(f.b);
    }
    {   // On the opponent's own turn: in a main phase with an empty stack only.
        fixture f(deck, all);
        f.field(0, "Hourglass Warden");
        f.next_upkeep_of(1);
        CHECK(f.start_with_priority(1, "Healing Salve", pool_of(1, 0, 0, 0, 0, 0)) == 0);   // upkeep
        advance_to(f.b, turn_step::main1);
        CHECK(f.start_with_priority(1, "Healing Salve", pool_of(1, 0, 0, 0, 0, 0)) > 0);
        CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) == 0);   // not in response
        CHECK(f.start_with_priority(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0);
        resolve_pending(f.b);
        CHECK(casts_only_at_sorcery_speed(f.b, 1) && !casts_only_at_sorcery_speed(f.b, 0));
    }
}

void test_sorceries_as_flash(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        CHECK(f.start_with_priority(1, "Divination", pool_of(0, 1, 0, 0, 0, 2)) == 0);   // not normally
        CHECK(f.start_with_priority(0, "Quickened Study", pool_of(0, 1, 0, 0, 0, 0)) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].sorceries_as_flash && !f.b.players[1].sorceries_as_flash);
        CHECK(f.start_with_priority(1, "Divination", pool_of(0, 1, 0, 0, 0, 2)) == 0);   // only its controller
        // With a spell on the stack.
        CHECK(f.start_with_priority(0, "Healing Salve", pool_of(1, 0, 0, 0, 0, 0)) > 0);
        CHECK(f.start(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)) > 0);
        resolve_pending(f.b);
        // On the opponent's turn.
        f.next_upkeep_of(1);
        CHECK(f.start_with_priority(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0)) == 0);   // sorceries only
        CHECK(f.start_with_priority(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].sorceries_as_flash);
        // It ends as its controller's next turn begins.
        f.next_upkeep_of(0);
        CHECK(!f.b.players[0].sorceries_as_flash);
        CHECK(f.start_with_priority(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)) == 0);
    }
    {   // Not past an opponent's "only at sorcery speed".
        fixture f(deck, all);
        CHECK(f.cast("Quickened Study", pool_of(0, 1, 0, 0, 0, 0)));
        f.field(1, "Hourglass Warden");
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        CHECK(f.start_with_priority(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)) == 0);
    }
}

void test_you_become_target(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int hermit = f.field(0, "Watchful Hermit");
    f.b.players[0].life = f.b.players[1].life = 20;
    // An opponent's spell targeting you.
    CHECK(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0);
    CHECK(f.triggers() == 1);
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == 18);
    // Not one targeting the opponent, or your creature, or your own spell targeting you.
    CHECK(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0);
    CHECK(f.triggers() == 0);
    resolve_pending(f.b);
    CHECK(f.start_with_priority(1, "Infernal Grasp", pool_of(0, 0, 1, 0, 0, 1), {at(hermit)}) > 0);
    CHECK(f.triggers() == 0);
    resolve_pending(f.b);
    f.field(0, "Watchful Hermit");
    CHECK(f.start_with_priority(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0);
    CHECK(f.triggers() == 0);
    resolve_pending(f.b);
    // Targeted twice by one spell: once.
    const int life = f.b.players[0].life;
    CHECK(f.start_with_priority(1, "Twin Summons", pool_of(0, 0, 0, 1, 0, 1), {player(0), player(0)}) > 0);
    CHECK(f.triggers() == 1);
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == life - 2 + 1);
    // An opponent's ability targeting you.
    fixture g(deck, all);
    g.field(0, "Watchful Hermit");
    g.b.players[0].life = 20;
    const int bombardment = g.field(1, "Goblin Bombardment");
    const int fodder = g.field(1, "Grizzly Bear");
    engine_detail::grant_priority(g.b, 1);
    activation_payment payment;
    payment.choice.sacrifice_ids = {fodder};
    CHECK(apply_game_action(g.b, {1, activate_action{bombardment, 1, {player(0)}, payment}}));
    CHECK(g.triggers() == 1);
    resolve_pending(g.b);
    CHECK(g.b.players[0].life == 20);
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_static_abilities SET amount = 1 WHERE card_id = 260", "play_lands_from_graveyard amount"},
        {"UPDATE card_static_abilities SET player = 'you' WHERE card_id = 260", "play_lands_from_graveyard player"},
        {"UPDATE card_static_abilities SET filter = 'land' WHERE card_id = 260", "play_lands_from_graveyard filter"},
        {"UPDATE card_static_abilities SET affects = 'self' WHERE card_id = 260", "play_lands_from_graveyard self"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 261", "draw_limit without an amount"},
        {"UPDATE card_static_abilities SET amount = -1 WHERE card_id = 261", "draw_limit with a negative amount"},
        {"UPDATE card_static_abilities SET player = NULL WHERE card_id = 261", "draw_limit without a player"},
        {"UPDATE card_static_abilities SET filter = 'creature' WHERE card_id = 262", "draw_limit filter"},
        {"UPDATE card_static_abilities SET player = NULL WHERE card_id = 263", "sorcery_speed_casting without a player"},
        {"UPDATE card_static_abilities SET amount = 1 WHERE card_id = 263", "sorcery_speed_casting amount"},
        {"UPDATE card_static_abilities SET affects = 'self' WHERE card_id = 263", "sorcery_speed_casting self"},
        {"UPDATE card_effects SET until_your_next_turn = NULL WHERE card_id = 264", "sorceries_as_flash for ever"},
        {"UPDATE card_effects SET until_your_next_turn = 0 WHERE card_id = 264", "sorceries_as_flash until 0"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 264", "sorceries_as_flash for an opponent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 264", "sorceries_as_flash amount"},
        {"UPDATE card_effects SET until_your_next_turn = 1 WHERE card_id = 265", "until_your_next_turn on gain_life"},
        {"UPDATE card_triggers SET subject = 'self' WHERE card_id = 265", "you_become_target about itself"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 265", "you_become_target about another"},
        {"UPDATE card_triggers SET filter = 'creature' WHERE card_id = 265", "you_become_target with a filter"},
    };
    expect_rejected_rows(cases, "player-rule static rows");
}
}

void run_player_rule_static_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Player-rule statics\n";
    test_lands_from_graveyard(deck, all);
    test_draw_limit(deck, all);
    test_sorcery_speed_casting(deck, all);
    test_sorceries_as_flash(deck, all);
    test_you_become_target(deck, all);
    test_rejected_rows();
}
