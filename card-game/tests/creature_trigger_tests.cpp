// Engine tests for Stage 7 part 6 (lane T): creatures with counters, triggers and small statics,
// with original fixture cards 580-599 (cards.sql). "If it was kicked" triggers and offspring-style
// token copies, backup's "if that's another creature", and devoid.
#include "continuous_effects.h"
#include "game_actions.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    bool has(int id, keyword ability) const { return object(id) && current_has_keyword(b, *object(id), ability); }
    // Casts a card from player 0's hand with this cost choice; true if the cast was accepted.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}});
    }
    // Passes priority until a trigger of player 0's waits for its targets, or everything is done.
    bool until_trigger() {
        for (int i = 0; i < 20; ++i) {
            if (trigger_choice_player(b) == 0) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) return false;
        }
        return false;
    }
};

void test_kicked_triggers(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: \"if it was kicked\" cast and enters triggers, a 1/1 token copy\n";
    {   // Kicked: 2 life as it is cast, and a 1/1 copy as it enters.
        fixture f(deck, all);
        f.b.players[0].life = 20;
        cost_choice kicked;
        kicked.kicked = true;
        CHECK(f.cast_with("Brood Kicker", pool_of(0, 0, 0, 0, 1, 3), kicked));
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == 22);
        CHECK(f.count(0, "Brood Kicker") == 2);
        int original = 0, token = 0;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Brood Kicker") (each.source->token ? token : original) = each.id;
        CHECK(original && token && f.object(original)->kicked && !f.object(token)->kicked);
        CHECK(f.power(original) == 3 && f.toughness(original) == 3);
        CHECK(f.power(token) == 1 && f.toughness(token) == 1);
    }
    {   // Not kicked: neither trigger.
        fixture f(deck, all);
        f.b.players[0].life = 20;
        CHECK(f.cast_with("Brood Kicker", pool_of(0, 0, 0, 0, 1, 1), {}));
        resolve_pending(f.b);
        CHECK(f.b.players[0].life == 20 && f.count(0, "Brood Kicker") == 1);
        CHECK(!f.object(f.first(0, "Brood Kicker"))->kicked);
    }
    {   // Put onto the battlefield without being cast: not kicked.
        fixture f(deck, all);
        const int card = add_to_graveyard(f.b, 0, f.get("Brood Kicker"));
        CHECK(engine_detail::request_card_move(f.b, card, {zone::battlefield}));
        resolve_pending(f.b);
        CHECK(f.count(0, "Brood Kicker") == 1);
    }
}

void test_backup(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane T: backup's \"if that's another creature\"\n";
    {   // Another creature: the counter and flying until end of turn.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        CHECK(f.start(0, "Backup Squire", pool_of(1, 0, 0, 0, 0, 1)) > 0);
        CHECK(f.until_trigger());
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        resolve_pending(f.b);
        CHECK(f.counters(bear, "+1/+1") == 1 && f.power(bear) == 3 && f.has(bear, keyword::flying));
        advance_to(f.b, turn_step::cleanup);
        CHECK(!f.has(bear, keyword::flying) && f.counters(bear, "+1/+1") == 1);
    }
    {   // Itself: only the counter.
        fixture f(deck, all);
        CHECK(f.start(0, "Backup Squire", pool_of(1, 0, 0, 0, 0, 1)) > 0);
        CHECK(f.until_trigger());
        const int squire = f.first(0, "Backup Squire");
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(squire)}}}));
        resolve_pending(f.b);
        CHECK(f.counters(squire, "+1/+1") == 1 && !f.has(squire, keyword::flying));
    }
}

void test_devoid(const std::vector<card>& all) {
    std::cout << "Lane T: devoid\n";
    const card sprite = find_card(all, "Void Sprite");
    CHECK(sprite.has_keyword(keyword::devoid) && printed_colors(sprite) == 0 && sprite.cost.u_cost == 1);
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_triggers SET event = 'step_begins', subject = 'any', step = 'upkeep' WHERE card_id = 580 AND "
         "ability_index = 2",
         "if_kicked on an upkeep trigger"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 580 AND ability_index = 2",
         "if_kicked about another permanent"},
        {"UPDATE card_effects SET copy_toughness = NULL WHERE card_id = 580 AND ability_index = 2",
         "copy_power without copy_toughness"},
        {"UPDATE card_effects SET copy_power = 1, copy_toughness = 1 WHERE card_id = 581 AND position = 1",
         "copy_power on put_counters"},
        {"UPDATE card_effects SET copy_power = -1 WHERE card_id = 580 AND ability_index = 2", "a negative copy_power"},
        {"UPDATE card_effects SET target = 'self' WHERE card_id = 581 AND position = 2",
         "another_target without a chosen target"},
        {"INSERT INTO card_keywords VALUES (581, 'devoidd')", "an unknown keyword"},
    };
    expect_rejected_rows(rows, "lane T rows");
}
}

void run_creature_trigger_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_kicked_triggers(deck, all);
    test_backup(deck, all);
    test_devoid(all);
    test_rejected_rows();
}
