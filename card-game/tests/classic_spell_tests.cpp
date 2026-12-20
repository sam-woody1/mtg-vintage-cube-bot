// Engine tests for Stage 7 part 6 (lane Q): the mechanics behind the classic spells and creatures,
// with original fixture cards 520-539 (cards.sql).
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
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

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int life(int who) const { return b.players[who].life; }
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    const permanent* object(int id) const { return find_permanent(b, id); }
    bool graveyard_cast(int who, int id, std::vector<target> targets, const cost_choice& choice, const mana_pool& pool) {
        engine_detail::grant_priority(b, who);
        b.players[who].mana = pool;
        return apply_game_action(b, {who, graveyard_cast_action{id, std::move(targets), std::nullopt, choice}});
    }
};

void test_graveyard_grants(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // grant_retrace: instant and sorcery cards, for their mana cost and a land card.
        fixture f(deck, all);
        f.field(0, "Retrace Totem");
        f.b.players[0].graveyard.clear();
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const auto hand = set_hand(f.b, 0, {f.get("Forest"), f.get("Forest")});
        cost_choice land;
        land.discard_ids = {hand[0]};
        CHECK(!f.graveyard_cast(0, bear, {}, land, pool_of(0, 0, 0, 0, 2, 0)));   // not a creature card
        CHECK(f.graveyard_cast(0, bolt, {player(1)}, land, pool_of(0, 0, 0, 1, 0, 0)));
        resolve_pending(f.b);
        CHECK(f.life(1) == 17 && f.in_zone(f.b.players[0].graveyard, "Lightning Bolt"));
        // An opponent's graveyard isn't its controller's.
        const int theirs = add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
        CHECK(!has_granted_retrace(f.b, 1, f.b.players[1].graveyard.back().source));
        (void)theirs;
        // It works on any turn (no condition), and stops once the permanent is gone.
        f.b.players[0].battlefield.clear();
        CHECK(!has_granted_retrace(f.b, 0, f.b.players[0].graveyard.front().source));
    }
    {   // grant_escape: creature cards, for their mana cost and two other cards.
        fixture f(deck, all);
        f.field(0, "Escape Hatch");
        f.b.players[0].graveyard.clear();
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        const int forest = add_to_graveyard(f.b, 0, f.get("Forest"));
        cost_choice two, three;
        two.exile_ids = {bolt, forest};
        three.exile_ids = {bolt, forest, bear};
        CHECK(granted_escape_exiles(f.b, 0, f.b.players[0].graveyard[1].source) == 0);   // an instant card
        CHECK(!f.graveyard_cast(0, bolt, {player(1)}, cost_choice{}, pool_of(0, 0, 0, 1, 0, 0)));
        CHECK(!f.graveyard_cast(0, bear, {}, three, pool_of(0, 0, 0, 0, 2, 0)));
        CHECK(f.graveyard_cast(0, bear, {}, two, pool_of(0, 0, 0, 0, 2, 0)));
        // Escape makes the spell "escaped" (rule 702.138c).
        CHECK(!f.b.priority.stack.empty() && f.b.priority.stack.back().escaped);
        resolve_pending(f.b);
        const int creature = f.first(0, "Grizzly Bear");
        CHECK(creature != 0 && f.object(creature)->escaped && f.b.exile.size() == 2);
        // legal_game_actions lists the escape with exactly two other cards.
        add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        add_to_graveyard(f.b, 0, f.get("Forest"));
        add_to_graveyard(f.b, 0, f.get("Forest"));
        engine_detail::grant_priority(f.b, 0);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
        bool listed = false;
        for (const auto& action : legal_game_actions(f.b, 0)) {
            const auto* cast = std::get_if<graveyard_cast_action>(&action.payload);
            listed = listed || (cast && cast->choice.exile_ids.size() == 2);
        }
        CHECK(listed);
    }
    {   // cant_cast_spells with condition your_turn: opponents can't cast spells during your turn.
        fixture f(deck, all);
        f.field(0, "Hush Warden");
        CHECK(cant_cast_spells(f.b, 1) && !cant_cast_spells(f.b, 0));
        CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) == 0);
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0);
        resolve_pending(f.b);
        f.next_upkeep_of(1);
        CHECK(!cant_cast_spells(f.b, 1));
        engine_detail::grant_priority(f.b, 1);
        CHECK(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0);
    }
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_static_abilities SET spell_filter = 'instant|sorcery' WHERE card_id = 520",
         "a graveyard grant that could name a land card"},
        {"UPDATE card_static_abilities SET spell_filter = NULL WHERE card_id = 520", "retrace for every card"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 521", "escape that exiles nothing"},
        {"UPDATE card_static_abilities SET amount = 1 WHERE card_id = 520", "retrace with an amount"},
        {"UPDATE card_static_abilities SET spell_filter = 'creature nonland you_control' WHERE card_id = 521",
         "a controller term in a graveyard grant"},
        {"UPDATE card_static_abilities SET player = NULL WHERE card_id = 522", "a casting ban on nobody"},
        {"UPDATE card_static_abilities SET condition = 'your_turn' WHERE card_id = 170 AND position = 1", "your_turn on a stat change"},
        {"UPDATE card_static_abilities SET affects = 'self' WHERE card_id = 522", "a casting ban on a permanent"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 1002 AND action = 'endure'", "endure 0"},
        {"UPDATE card_effects SET token_card_id = NULL WHERE card_id = 1002 AND action = 'endure'",
         "endure with no Spirit token"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 1002 AND action = 'endure'", "endure on a player"},
        {"UPDATE card_effects SET token_card_id = NULL WHERE card_id = 1141 AND action = 'amass' AND ability_index = 1",
         "amass with no Army token"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 1141 AND action = 'amass' AND ability_index = 1", "amass 0"},
        {"UPDATE card_triggers SET except_first_draw_step = 1 WHERE card_id = 1141 AND ability_index = 1",
         "the draw-step exception on an enters trigger"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 1440 AND action = 'draw'",
         "a counted draw with a fixed amount too"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 1440 AND action = 'discard'",
         "a counted discard for an opponent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 1440 AND action = 'put_counters'",
         "counters for each discarded nonland card with a fixed amount"},
        {"UPDATE card_effects SET then_delayed = 1 WHERE card_id = 1032",
         "created tokens followed by no delayed instruction"},
        {"UPDATE card_effects SET target = 'each_opponent' WHERE card_id = 1048 AND position = 1",
         "over_fewest for one player"},
        {"UPDATE card_effects SET choice_filter = NULL WHERE card_id = 1048 AND position = 3",
         "over_fewest sacrifices of any permanent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 1048 AND position = 2", "over_fewest with an amount"},
        {"UPDATE card_effects SET amount_from = 'over_fewest' WHERE card_id = 1226", "over_fewest damage"},
        {"DELETE FROM card_cost_options WHERE card_id = 1299", "kicker_picks without a kicker"},
        {"UPDATE card_modes SET choose_max = 2 WHERE card_id = 1299", "kicker_picks with two modes chosen"},
        {"UPDATE card_effects SET count_filter = 'blue black' WHERE card_id = 1066 AND position = 1",
         "devotion to two colors"},
        {"UPDATE card_effects SET count_filter = NULL WHERE card_id = 1066 AND position = 1", "devotion to no color"},
        {"UPDATE card_effects SET amount_from = 'devotion', count_filter = 'blue' WHERE card_id = 1226",
         "devotion damage"},
        {"UPDATE card_effects SET condition = 'looked_at_library' WHERE card_id = 1226", "looked_at_library with no look"},
        {"UPDATE card_effects SET target = 'creature', target_filter = NULL WHERE card_id = 1084",
         "spell_to_library for a creature"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 1084", "spell_to_library with an amount"},
        {"DELETE FROM card_effects WHERE card_id = 1103 AND position = 1", "sacrifice_put_unless_pays with nothing put"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 1103 AND position = 2",
         "sacrifice_put_unless_pays for an opponent"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 1103 AND position = 1",
         "sacrifice_put_unless_pays after a put of two cards"},
        {"UPDATE card_effects SET look_optional = 0 WHERE card_id = 1449", "one card per type that must be taken"},
        {"UPDATE card_effects SET look_one_per_type = 1 WHERE card_id = 1066 AND position = 1",
         "one card per type kept on top"},
    };
    expect_rejected_rows(rows, "lane Q rows");
}
}

void run_classic_spell_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_graveyard_grants(deck, all);
    test_rejected_rows();
}
