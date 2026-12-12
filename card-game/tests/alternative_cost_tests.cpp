// Engine tests for alternative costs, evoke and kicker (card_cost_options), and
// graveyard_to_bottom. Fixture cards 154-160.
#include "test_support.h"

#include <algorithm>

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

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Puts the card in the player's hand and casts it with these choices. Returns its stack ID,
    // 0 if refused.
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
    bool in_zone(const std::vector<card_instance>& zone, int id) const {
        return std::any_of(zone.begin(), zone.end(), [id](const card_instance& each) { return each.id == id; });
    }
    // Object IDs change when a card moves (rule 400.7), so these check by name.
    int named(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
};

cost_choice option(int position, std::vector<int> pitch = {}, std::vector<int> returns = {}) {
    cost_choice choice;
    choice.option = position;
    choice.pitch_ids = std::move(pitch);
    choice.return_ids = std::move(returns);
    return choice;
}

void test_pitch_and_life(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int bear = f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
        CHECK(bear > 0);
        const int blue = f.in_hand(0, "Tidewater Trick");
        const int green = f.in_hand(0, "Grizzly Bear");
        const int life = f.b.players[0].life;
        // Wrong cards: none, a green one, two, or itself.
        CHECK(!f.cast_with(0, "Tidal Denial", {}, {spell(bear)}, option(1)));
        CHECK(!f.cast_with(0, "Tidal Denial", {}, {spell(bear)}, option(1, {green})));
        const int second_blue = f.in_hand(0, "Tidewater Trick");
        CHECK(!f.cast_with(0, "Tidal Denial", {}, {spell(bear)}, option(1, {blue, second_blue})));
        // Twin Denial exiles two: the same card twice is not two cards.
        CHECK(!f.cast_with(0, "Twin Denial", {}, {spell(bear)}, option(1, {blue, blue})));
        CHECK(!f.cast_with(0, "Twin Denial", {}, {spell(bear)}, option(1, {blue, green})));
        {
            fixture g(deck, all);
            const int their = g.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
            const int one = g.in_hand(0, "Tidewater Trick");
            const int two = g.in_hand(0, "Tidal Denial");
            CHECK(g.cast_with(0, "Twin Denial", {}, {spell(their)}, option(1, {one, two})) > 0);
            CHECK(g.named(g.b.exile, "Tidewater Trick") == 1 && g.named(g.b.exile, "Tidal Denial") == 1);
        }
        const int denial_in_hand = f.in_hand(0, "Tidal Denial");
        {
            cost_choice self = option(1, {denial_in_hand});
            const int index = static_cast<int>(f.b.players[0].hand.size()) - 1;
            CHECK(!apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {spell(bear)}, self}}));
        }
        // Pitch cards without the alternative, or an option it doesn't have.
        CHECK(!f.cast_with(0, "Tidal Denial", pool_of(0, 2, 0, 0, 0, 2), {spell(bear)}, option(0, {blue})));
        CHECK(!f.cast_with(0, "Tidal Denial", {}, {spell(bear)}, option(2, {blue})));
        CHECK(f.b.players[0].life == life && f.b.priority.stack.size() == 1);
        // The real thing: 2 life and a blue card, no mana.
        const int denial = f.cast_with(0, "Tidal Denial", {}, {spell(bear)}, option(1, {blue}));
        CHECK(denial > 0);
        CHECK(f.b.players[0].life == life - 2 && f.named(f.b.exile, "Tidewater Trick") == 1 &&
              !f.in_zone(f.b.players[0].hand, blue) && f.in_zone(f.b.players[0].hand, second_blue));
        resolve_pending(f.b);
        CHECK(f.count(0, "Grizzly Bear") == 0);   // countered
    }
    {   // Life can only be paid if you have that much (rule 119.4).
        fixture f(deck, all);
        const int bear = f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
        const int blue = f.in_hand(0, "Tidewater Trick");
        f.b.players[0].life = 1;
        CHECK(!f.cast_with(0, "Tidal Denial", {}, {spell(bear)}, option(1, {blue})));
        f.b.players[0].life = 2;
        CHECK(f.cast_with(0, "Tidal Denial", {}, {spell(bear)}, option(1, {blue})) > 0);
        CHECK(f.b.players[0].life == 0);
    }
    {   // Its mana cost still works, and cost increases apply to the alternative cost (rule 601.2f).
        fixture f(deck, all);
        const int bear = f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
        CHECK(f.cast_with(0, "Tidal Denial", pool_of(0, 2, 0, 0, 0, 2), {spell(bear)}, {}) > 0);
        fixture g(deck, all);
        g.field(1, "Tax Warden");
        const int other = g.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 2));
        const int blue = g.in_hand(0, "Tidewater Trick");
        CHECK(!g.cast_with(0, "Tidal Denial", {}, {spell(other)}, option(1, {blue})));
        CHECK(g.cast_with(0, "Tidal Denial", pool_of(0, 0, 0, 0, 0, 1), {spell(other)}, option(1, {blue})) > 0);
    }
}

void test_conditions(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // "If you control a Swamp": yours, not an opponent's.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        f.field(1, "Sablemere Hollow");
        CHECK(!f.cast_with(0, "Swamp Snare", {}, {at(bear)}, option(1)));
        f.field(0, "Sablemere Hollow");
        const int life = f.b.players[0].life;
        CHECK(f.cast_with(0, "Swamp Snare", {}, {at(bear)}, option(1)) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == life - 3 && !find_permanent(f.b, bear));
    }
    {   // "If it's not your turn": return a Forest you control.
        fixture f(deck, all);
        const int forest = f.field(0, "Forest");
        const int mountain = f.field(0, "Mountain");
        const int theirs = f.field(1, "Forest");
        CHECK(!f.cast_with(0, "Tidewater Trick", {}, {}, option(1, {}, {forest})));   // your turn
        f.b.active_player = 1;
        engine_detail::grant_priority(f.b, 0);
        CHECK(!f.cast_with(0, "Tidewater Trick", {}, {}, option(1)));
        CHECK(!f.cast_with(0, "Tidewater Trick", {}, {}, option(1, {}, {mountain})));
        CHECK(!f.cast_with(0, "Tidewater Trick", {}, {}, option(1, {}, {theirs})));
        CHECK(!f.cast_with(0, "Tidewater Trick", {}, {}, option(1, {}, {forest, forest})));
        const auto hand = f.b.players[0].hand.size();
        const int forests = f.named(f.b.players[0].hand, "Forest");
        CHECK(f.cast_with(0, "Tidewater Trick", {}, {}, option(1, {}, {forest})) > 0);
        CHECK(!find_permanent(f.b, forest) && f.named(f.b.players[0].hand, "Forest") == forests + 1);
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == hand + 2);   // the Forest and a draw
    }
    {   // "If it's your turn": not on an opponent's turn.
        fixture f(deck, all);
        const int life = f.b.players[0].life;
        CHECK(f.cast_with(0, "Quick Ember", {}, {player_target(1)}, option(1)) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == life - 2 && f.b.players[1].life == 18);
        f.b.active_player = 1;
        engine_detail::grant_priority(f.b, 0);
        CHECK(!f.cast_with(0, "Quick Ember", {}, {player_target(1)}, option(1)));
    }
}

void test_kicker(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    cost_choice kicked;
    kicked.kicked = true;
    const auto hand = f.b.players[0].hand.size();
    CHECK(f.cast_with(0, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}, {}) > 0);
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 19 && f.b.players[0].hand.size() == hand);   // 1 damage, no draw
    CHECK(!f.cast_with(0, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 1), {player_target(1)}, kicked));
    f.b.players[0].hand.clear();
    CHECK(f.cast_with(0, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 2), {player_target(1)}, kicked) > 0);
    CHECK(f.b.players[0].mana.total() == 0);
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 16 && f.b.players[0].hand.size() == 1);   // 3 damage, and a draw
    // Kicker on a card without one; a kicker isn't an alternative cost.
    CHECK(!f.cast_with(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 3), {}, kicked));
    CHECK(!f.cast_with(0, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 2), {player_target(1)}, option(1)));
    // A kicker adds to an alternative cost's payment (Thalia-style increases too).
    f.field(1, "Tax Warden");
    CHECK(!f.cast_with(0, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 2), {player_target(1)}, kicked));
    CHECK(f.cast_with(0, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 3), {player_target(1)}, kicked) > 0);
}

void test_evoke(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int life = f.b.players[0].life;
        CHECK(f.cast_with(0, "Dawn Herald", pool_of(1, 0, 0, 0, 0, 0), {}, option(1)) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == life + 3);              // its enters ability still happens
        CHECK(f.count(0, "Dawn Herald") == 0);               // and it is sacrificed
        CHECK(std::any_of(f.b.players[0].graveyard.begin(), f.b.players[0].graveyard.end(),
                          [](const card_instance& each) { return each.source->card_name == "Dawn Herald"; }));
    }
    {   // Cast for its mana cost, it stays.
        fixture f(deck, all);
        CHECK(f.cast_with(0, "Dawn Herald", pool_of(1, 0, 0, 0, 0, 3), {}, {}) > 0);
        resolve_pending(f.b);
        CHECK(f.count(0, "Dawn Herald") == 1);
        // Put onto the battlefield some other way, it stays too.
        f.field(0, "Dawn Herald");
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        CHECK(f.count(0, "Dawn Herald") == 2);
    }
    {   // An evoked permanent sacrificed is a sacrifice.
        fixture f(deck, all);
        CHECK(!f.cast_with(0, "Dawn Herald", {}, {}, option(1)));   // evoke {W} still costs {W}
        CHECK(f.cast_with(0, "Dawn Herald", pool_of(1, 0, 0, 0, 0, 0), {}, option(1)) > 0);
        resolve_pending(f.b);
        CHECK(f.count(0, "Dawn Herald") == 0);
    }
}

// Alternative costs are for casting from hand: Quick Ember's flashback pays {R}, never 2 life.
void test_alternatives_from_hand_only(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int ember = add_to_graveyard(f.b, 0, f.get("Quick Ember"));
    const int life = f.b.players[0].life;
    CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{ember, {player_target(1)}, std::nullopt, option(1)}}));
    CHECK(f.b.players[0].life == life && f.b.priority.stack.empty());
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    CHECK(apply_game_action(f.b, {0, graveyard_cast_action{ember, {player_target(1)}, std::nullopt, {}}}));
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 18 && f.b.players[0].life == life);
}

void test_graveyard_to_bottom(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::vector<std::string> names{"Grizzly Bear", "Forest", "Tidal Denial", "Mountain"};
    std::vector<std::vector<std::string>> orders;
    for (const unsigned seed : {1u, 2u, 3u, 4u, 5u, 6u}) {
        fixture f(deck, all);
        f.b.rng.seed(seed);
        auto& theirs = f.b.players[1];
        theirs.graveyard.clear();
        for (const auto& name : names) add_to_graveyard(f.b, 1, f.get(name));
        const int top = theirs.library.back().id;
        const auto size = theirs.library.size();
        const auto own = f.b.players[0].graveyard.size();
        CHECK(f.cast_with(0, "Silt Tide", pool_of(0, 0, 0, 0, 1, 1), {player_target(1)}, {}) > 0);
        resolve_pending(f.b);
        CHECK(theirs.graveyard.empty() && theirs.library.size() == size + names.size() &&
              theirs.library.back().id == top);   // on the bottom, under the rest
        std::vector<std::string> bottom;
        for (std::size_t i = 0; i < names.size(); ++i) bottom.push_back(theirs.library[i].source->card_name);
        auto sorted = bottom;
        auto expected = names;
        std::sort(sorted.begin(), sorted.end());
        std::sort(expected.begin(), expected.end());
        CHECK(sorted == expected);
        CHECK(f.b.players[0].graveyard.size() == own + 1);   // only the spell itself went to yours
        if (std::find(orders.begin(), orders.end(), bottom) == orders.end()) orders.push_back(bottom);
    }
    CHECK(orders.size() > 1);   // a random order, not the graveyard's
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_cost_options SET exile_filter = NULL WHERE card_id = 154", "pitching without a filter"},
        {"UPDATE card_cost_options SET exile_from_hand = 0 WHERE card_id = 154", "a filter with no pitch"},
        {"UPDATE card_cost_options SET return_filter = NULL WHERE card_id = 156", "returning anything"},
        {"UPDATE card_cost_options SET return_filter = 'Forest you_control' WHERE card_id = 156",
         "a controller in a cost filter"},
        {"UPDATE card_cost_options SET condition_filter = NULL WHERE card_id = 155", "control nothing"},
        {"UPDATE card_cost_options SET condition_filter = 'Swamp' WHERE card_id = 156", "a filter without control"},
        {"UPDATE card_cost_options SET life = 0 WHERE card_id = 155", "an alternative that pays nothing"},
        {"UPDATE card_cost_options SET mana_cost = '{X}' WHERE card_id = 158", "X in a cost option"},
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 157", "a free kicker"},
        {"UPDATE card_cost_options SET life = 1 WHERE card_id = 157", "a kicker paying life"},
        {"UPDATE card_cost_options SET condition = 'your_turn' WHERE card_id = 157", "a kicker with a condition"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (157, 2, 'kicker', '{1}')",
         "two kickers"},
        {"UPDATE card_cost_options SET kind = 'evoke' WHERE card_id = 155", "evoke on an instant"},
        {"INSERT INTO card_cost_options (card_id, position, kind, life) VALUES (3, 1, 'alternative', 1)",
         "an alternative cost on a land"},
        {"UPDATE card_effects SET condition = 'kicked' WHERE card_id = 156", "kicked without a kicker"},
        {"UPDATE card_effects SET amount_kicked = 2 WHERE card_id = 156", "amount_kicked without a kicker"},
        {"UPDATE card_effects SET amount_kicked = 1 WHERE card_id = 157 AND position = 1", "kicked to the same amount"},
        {"UPDATE card_effects SET amount_kicked = 2 WHERE card_id = 157 AND position = 2", "amount_kicked on a kicked-only row"},
        {"UPDATE card_effects SET amount_kicked = 2 WHERE card_id = 159", "amount_kicked without an amount"},
        {"UPDATE card_effects SET condition = 'kicked' WHERE card_id = 158", "kicked on an enters ability"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 159", "graveyard_to_bottom on a creature"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 159", "graveyard_to_bottom with an amount"},
        {"UPDATE card_effects SET action = 'sacrifice_source', amount = 0, target = 'none' WHERE card_id = 156",
         "sacrifice_source on a spell"},
    };
    expect_rejected_rows(cases, "cost option rows");
}
}

void run_alternative_cost_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Alternative costs, evoke and kicker\n";
    test_pitch_and_life(deck, all);
    test_conditions(deck, all);
    test_kicker(deck, all);
    test_evoke(deck, all);
    test_alternatives_from_hand_only(deck, all);
    test_graveyard_to_bottom(deck, all);
    test_rejected_rows();
}
