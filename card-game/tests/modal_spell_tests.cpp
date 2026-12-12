// Engine tests for modal spells (card_modes, effect modes), escalate and the target_matches
// condition ("if it's blue"). Fixture cards 162-165.
#include "continuous_effects.h"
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
cost_choice modes(std::vector<int> chosen, std::vector<int> discards = {}) {
    cost_choice choice;
    choice.modes = std::move(chosen);
    choice.discard_ids = std::move(discards);
    return choice;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Puts the card in the player's hand and casts it with these choices. Returns its stack ID,
    // 0 if refused.
    int cast_with(int player, const std::string& name, const mana_pool& pool, std::vector<target> targets,
                  const cost_choice& choice) {
        const int index = put_in_hand(b, player, get(name));
        return cast_held(player, b.players[player].hand[index].id, pool, std::move(targets), choice);
    }
    int cast_held(int player, int id, const mana_pool& pool, std::vector<target> targets, const cost_choice& choice) {
        b.players[player].mana = pool;
        if (!apply_game_action(b, {player, play_action{id, std::move(targets), choice}})) return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    int in_hand(int player, const std::string& name) {
        return b.players[player].hand[put_in_hand(b, player, get(name))].id;
    }
    int named(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
};

const mana_pool split_mana = pool_of(0, 0, 0, 1, 0, 1);
const mana_pool tide_mana = pool_of(0, 1, 0, 0, 0, 3);

void test_choosing_modes(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int ledger = f.field(1, "Ruin Ledger");
    // A choice the card doesn't allow: none, two of a choose-one, a mode it doesn't have.
    CHECK(!f.cast_with(0, "Split Decision", split_mana, {at(bear)}, {}));
    CHECK(!f.cast_with(0, "Split Decision", split_mana, {at(bear), at(ledger)}, modes({1, 2})));
    CHECK(!f.cast_with(0, "Split Decision", split_mana, {at(bear)}, modes({3})));
    CHECK(!f.cast_with(0, "Split Decision", split_mana, {}, modes({3})));   // a mode with nothing to target
    CHECK(!f.cast_with(0, "Split Decision", split_mana, {at(bear)}, modes({0})));
    // Each mode's own targets.
    CHECK(!f.cast_with(0, "Split Decision", split_mana, {at(bear)}, modes({2})));
    CHECK(!f.cast_with(0, "Split Decision", split_mana, {at(ledger)}, modes({1})));
    CHECK(!f.cast_with(0, "Split Decision", split_mana, {}, modes({2})));
    CHECK(f.b.players[0].mana.total() == 2 && f.b.priority.stack.empty());   // nothing was paid
    const int split = f.cast_with(0, "Split Decision", split_mana, {at(ledger)}, modes({2}));
    CHECK(split > 0);
    const auto* entry = engine_detail::find_spell(f.b, split);
    CHECK(entry && entry->modes == std::vector<int>{2});
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, ledger) && find_permanent(f.b, bear));   // only the chosen mode
    CHECK(f.cast_with(0, "Split Decision", split_mana, {at(bear)}, modes({1})) > 0);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, bear) && f.named(f.b.players[1].graveyard, "Grizzly Bear") == 1);
    // A spell that isn't modal chooses no modes; nor does a land.
    CHECK(!f.cast_with(0, "Kindled Spark", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)}, modes({1})));
    CHECK(!f.cast_with(0, "Forest", {}, {}, modes({1})));
}

void test_repeated_modes(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(!f.cast_with(0, "Triple Tide", tide_mana, {player_target(1)}, modes({1, 2})));      // three
        CHECK(!f.cast_with(0, "Triple Tide", tide_mana, {player_target(1)}, modes({1, 2, 3, 3}))); // exactly
        // Chosen out of order: done in printed order, each mode 1 with its own target.
        const auto hand = f.b.players[0].hand.size();
        const int tide = f.cast_with(0, "Triple Tide", tide_mana, {player_target(1), at(bear)}, modes({3, 1, 1}));
        CHECK(tide > 0);
        const auto* entry = engine_detail::find_spell(f.b, tide);
        CHECK(entry && (entry->modes == std::vector<int>{1, 1, 3}) && entry->targets.size() == 2);
        resolve_pending(f.b);
        const auto* survivor = find_permanent(f.b, bear);
        CHECK(f.b.players[1].life == 19 && survivor && survivor->damage_marked == 1 &&
              f.b.players[0].hand.size() == hand + 1);
    }
    {
        fixture f(deck, all);   // the same mode three times, no targets
        const int life = f.b.players[0].life;
        CHECK(f.cast_with(0, "Triple Tide", tide_mana, {}, modes({2, 2, 2})) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == life + 3);
    }
    {
        fixture f(deck, all);   // one target chosen for each "target" (rule 115.3)
        CHECK(f.cast_with(0, "Triple Tide", tide_mana, {player_target(1), player_target(1), player_target(1)},
                          modes({1, 1, 1})) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 17);
    }
    {
        fixture f(deck, all);   // a choose-one card never repeats
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(!f.cast_with(0, "Grim Choice", pool_of(0, 0, 1, 0, 0, 0), {at(bear), at(bear)}, modes({2, 2})));
    }
}

void test_escalate(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        fixture f(deck, all);   // one mode: no extra cost
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with(0, "Grim Choice", pool_of(0, 0, 1, 0, 0, 0), {}, modes({3})) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == hand + 1);
        const int spare = f.in_hand(0, "Forest");
        CHECK(!f.cast_with(0, "Grim Choice", pool_of(0, 0, 1, 0, 0, 0), {}, modes({3}, {spare})));   // no discard
    }
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int forest = f.in_hand(0, "Forest");
        const int mountain = f.in_hand(0, "Mountain");
        const int theirs = f.in_hand(1, "Forest");
        const int grim = f.in_hand(0, "Grim Choice");
        const auto black = pool_of(0, 0, 1, 0, 0, 0);
        const std::vector<target> two{player_target(1), at(bear)};
        CHECK(!f.cast_held(0, grim, black, {player_target(1)}, modes({1, 3})));                 // a discard is owed
        CHECK(!f.cast_held(0, grim, black, {player_target(1)}, modes({1, 3}, {grim})));         // not itself
        CHECK(!f.cast_held(0, grim, black, {player_target(1)}, modes({1, 3}, {theirs})));       // from your hand
        CHECK(!f.cast_held(0, grim, black, {player_target(1)}, modes({1, 3}, {forest, mountain})));
        CHECK(!f.cast_held(0, grim, black, two, modes({1, 2, 3}, {forest})));                   // two for three
        CHECK(!f.cast_held(0, grim, black, two, modes({1, 2, 3}, {forest, forest})));
        const int life = f.b.players[0].life;
        CHECK(f.cast_held(0, grim, black, two, modes({1, 2, 3}, {forest, mountain})) > 0);
        CHECK(f.named(f.b.players[0].graveyard, "Forest") == 1 && f.named(f.b.players[0].graveyard, "Mountain") == 1);
        const auto hand = f.b.players[0].hand.size();
        resolve_pending(f.b);
        const auto* shrunk = find_permanent(f.b, bear);
        // Mode 1 is two instructions: they lose 2 and you gain 2.
        CHECK(f.b.players[1].life == 18 && f.b.players[0].life == life + 2 && shrunk &&
              current_power(f.b, *shrunk) == 1 && current_toughness(f.b, *shrunk) == 1 &&
              f.b.players[0].hand.size() == hand + 1);
    }
}

void test_if_its_blue(const std::vector<card>& deck, const std::vector<card>& all) {
    const auto red = pool_of(0, 0, 0, 1, 0, 0);
    {
        fixture f(deck, all);
        const int divination = f.start(0, "Divination", pool_of(0, 1, 0, 0, 0, 2));
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with(0, "Azure Snuff", red, {spell(divination)}, modes({1})) > 0);
        resolve_pending(f.b);
        CHECK(f.named(f.b.players[0].graveyard, "Divination") == 1 && f.b.players[0].hand.size() == hand);
    }
    {
        fixture f(deck, all);   // any spell can be the target; a red one isn't countered
        const int ember = f.start(0, "Quick Ember", pool_of(0, 0, 0, 1, 0, 2), {player_target(1)});
        CHECK(f.cast_with(0, "Azure Snuff", red, {spell(ember)}, modes({1})) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 18);
    }
    {
        fixture f(deck, all);
        const int sprite = f.field(1, "Curious Sprite");
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with(0, "Azure Snuff", red, {at(bear)}, modes({2})) > 0);
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, bear));
        CHECK(f.cast_with(0, "Azure Snuff", red, {at(sprite)}, modes({2})) > 0);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, sprite));
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"DELETE FROM card_modes WHERE card_id = 162", "modal effects without card_modes"},
        {"INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (6, 1, 1)", "card_modes without modal effects"},
        {"UPDATE card_effects SET mode = 1 WHERE card_id = 162 AND position = 2", "a single mode"},
        {"UPDATE card_effects SET mode = NULL WHERE card_id = 162 AND position = 2", "half a modal spell"},
        {"UPDATE card_effects SET mode = 3 WHERE card_id = 162 AND position = 2", "a missing mode"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target) "
         "VALUES (162, 3, 'cast', 'draw', 1, 'you')",
         "an instruction outside every mode"},
        {"UPDATE card_modes SET choose_min = 2, choose_max = 1 WHERE card_id = 162", "max below min"},
        {"UPDATE card_modes SET choose_max = 3 WHERE card_id = 162", "more modes than printed"},
        {"UPDATE card_modes SET repeatable = 1 WHERE card_id = 162", "repeatable choose one"},
        {"UPDATE card_modes SET escalate_discard = 1 WHERE card_id = 162", "escalate on choose one"},
        {"UPDATE card_modes SET escalate_discard = 1 WHERE card_id = 163", "escalate with repeats"},
        {"UPDATE card_types SET type = 'Creature' WHERE card_id = 162", "a modal creature spell"},
        {"UPDATE card_effects SET event = 'enters' WHERE card_id = 162 AND position = 1", "a mode on a trigger"},
        {"INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (80, 1, 1); "
         "UPDATE card_effects SET mode = 1 WHERE card_id = 80 AND event = 'cast'; "
         "UPDATE card_effects SET mode = 2 WHERE card_id = 80 AND event = 'triggered'",
         "a spell's trigger in a mode"},
        {"UPDATE card_effects SET condition = 'if_you_did' WHERE card_id = 164 AND position = 2",
         "a mode reading an earlier instruction"},
        {"UPDATE card_effects SET condition_filter = NULL WHERE card_id = 165 AND position = 1",
         "target_matches without a filter"},
        {"UPDATE card_effects SET condition_filter = 'blue' WHERE card_id = 162 AND position = 1",
         "a filter without target_matches"},
        {"UPDATE card_effects SET condition = 'target_matches', condition_filter = 'blue' "
         "WHERE card_id = 163 AND position = 3",
         "target_matches without a target"},
        {"UPDATE card_effects SET condition_filter = 'another blue' WHERE card_id = 165 AND position = 1",
         "another in a condition filter"},
    };
    expect_rejected_rows(cases, "modal spell rows");
}
}

void run_modal_spell_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Modal spells and escalate\n";
    test_choosing_modes(deck, all);
    test_repeated_modes(deck, all);
    test_escalate(deck, all);
    test_if_its_blue(deck, all);
    test_rejected_rows();
}
