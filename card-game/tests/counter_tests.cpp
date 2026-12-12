// Engine tests for counters (Stage 3 part 2): +1/+1 and -1/-1 counters in the stat layers,
// annihilation, entering with counters, put_counters and double_counters. Fixture cards 107-108.
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

namespace {
card creature(int power, int toughness) {
    card result;
    result.card_name = "Counter fixture";
    result.types = {card_type::creature};
    result.power = power;
    result.toughness = toughness;
    return result;
}

int field(Battle& b, int player, const card& c) {
    return b.players[player].battlefield[put_on_battlefield(b, player, c)].id;
}

bool stats_are(Battle& b, int id, int power, int toughness) {
    const permanent* object = find_permanent(b, id);
    return object && current_power(b, *object) == power && current_toughness(b, *object) == toughness;
}

// Puts counters through the put_counters instruction, as a resolving ability would.
void put(Battle& b, int id, const std::string& kind, int amount) {
    effect e(effect_event::cast, effect_action::put_counters, amount, target_kind::creature);
    e.counter_kind = kind;
    const permanent* object = find_permanent(b, id);
    for (int player = 0; player < 2; ++player)
        for (std::size_t i = 0; i < b.players[player].battlefield.size(); ++i)
            if (object && b.players[player].battlefield[i].id == id)
                engine_detail::apply_effect(b, 0, e, target{player, static_cast<int>(i)});
}

void test_stats(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int bear = field(b, 0, creature(2, 2));
    put(b, bear, "+1/+1", 2);
    CHECK(stats_are(b, bear, 4, 4) && find_permanent(b, bear)->counter_count("+1/+1") == 2);
    // Named counters don't change stats.
    put(b, bear, "wish", 3);
    CHECK(stats_are(b, bear, 4, 4) && find_permanent(b, bear)->counter_count("wish") == 3);
    // Counters apply after effects that set power and toughness (rule 613.4c).
    continuous_effect set;
    set.target_id = bear;
    set.change.operation = continuous_operation::set_stats;
    set.change.stats = {0, 1};
    CHECK(add_continuous_effect(b, set) && stats_are(b, bear, 2, 3));
    // ... and before switching them.
    continuous_effect swap;
    swap.target_id = bear;
    swap.change.operation = continuous_operation::swap_stats;
    CHECK(add_continuous_effect(b, swap) && stats_are(b, bear, 3, 2));
}

void test_annihilation_and_death(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int bear = field(b, 0, creature(2, 2));
    put(b, bear, "+1/+1", 3);
    put(b, bear, "-1/-1", 2);
    CHECK(stats_are(b, bear, 3, 3));
    engine_detail::grant_priority(b, 0);   // state-based actions
    const permanent* object = find_permanent(b, bear);
    CHECK(object && object->counter_count("+1/+1") == 1 && object->counter_count("-1/-1") == 0 &&
          object->counters.count("-1/-1") == 0 && stats_are(b, bear, 3, 3));
    // -1/-1 counters that bring toughness to 0 put it into the graveyard.
    put(b, bear, "-1/-1", 4);
    engine_detail::grant_priority(b, 0);
    CHECK(!find_permanent(b, bear) && b.players[0].graveyard.size() == 1);
}

void test_entering_counters(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int index = put_in_hand(b, 0, find_card(all, "Seasoned Recruit"));
    b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
    CHECK(play_card(b, 0, index, {}) && pass_pair(b));
    const permanent* recruit = b.players[0].battlefield.empty() ? nullptr : &b.players[0].battlefield.back();
    CHECK(recruit && recruit->source->card_name == "Seasoned Recruit" && recruit->counter_count("+1/+1") == 2 &&
          stats_are(b, recruit->id, 2, 2));
    // A 0/0 that enters with +1/+1 counters survives; leaving the battlefield loses them.
    const int id = recruit ? recruit->id : 0;
    const auto returned = engine_detail::move_card(b, id, {zone::exile});
    CHECK(returned.has_value());
    if (returned) {
        const auto back = engine_detail::move_card(b, *returned, {zone::battlefield, 0});
        CHECK(back && find_permanent(b, *back) && find_permanent(b, *back)->counter_count("+1/+1") == 2);
    }
    // -1/-1 counters on entering.
    Battle c = started_battle(deck);
    advance_to(c, turn_step::main1);
    const int cast = put_in_hand(c, 0, find_card(all, "Withering Shade"));
    c.players[0].mana = pool_of(0, 0, 1, 0, 0, 1);
    CHECK(play_card(c, 0, cast, {}) && pass_pair(c));
    const permanent* shade_object = c.players[0].battlefield.empty() ? nullptr : &c.players[0].battlefield.back();
    CHECK(shade_object && shade_object->counter_count("-1/-1") == 2 && stats_are(c, shade_object->id, 1, 1));
    // Counters stay through a change of control: it is the same object.
    const int kept = shade_object ? shade_object->id : 0;
    CHECK(engine_detail::change_control(c, kept, 1) && find_permanent(c, kept)->counter_count("-1/-1") == 2);
}

void test_double_counters(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int mine = field(b, 0, creature(1, 1));
    const int bare = field(b, 0, creature(1, 1));
    const int theirs = field(b, 1, creature(1, 1));
    put(b, mine, "+1/+1", 3);
    put(b, theirs, "+1/+1", 1);
    effect doubling(effect_event::cast, effect_action::double_counters, 0, target_kind::each_creature);
    doubling.counter_kind = "+1/+1";
    target_filter yours;
    yours.alternatives.push_back({});
    yours.alternatives.back().controller = filter_controller::you;
    doubling.filter = yours;
    engine_detail::apply_effect(b, 0, doubling, {});
    CHECK(find_permanent(b, mine)->counter_count("+1/+1") == 6 && find_permanent(b, bare)->counters.empty() &&
          find_permanent(b, theirs)->counter_count("+1/+1") == 1);
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind) "
         "VALUES (5, 2, 'cast', 'put_counters', 1, 'creature', 'plus one')", "a badly named counter"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target) "
         "VALUES (5, 2, 'cast', 'put_counters', 1, 'creature')", "put_counters without a kind"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind) "
         "VALUES (5, 2, 'cast', 'put_counters', 0, 'creature', '+1/+1')", "put_counters with no amount"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind) "
         "VALUES (5, 2, 'cast', 'put_counters', 1, 'player', '+1/+1')", "counters on a player"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind) "
         "VALUES (5, 2, 'cast', 'double_counters', 2, 'each_creature', '+1/+1')", "double_counters with an amount"},
        {"UPDATE card_effects SET counter_kind = '+1/+1' WHERE card_id = 5", "counter_kind on gain_life"},
        {"INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (5, '+1/+1', 1)", "an instant entering with counters"},
        {"INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (107, 'Wish', 1)", "an entering counter with a bad name"},
    };
    expect_rejected_rows(cases, "counter rows");
}
}

void run_counter_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Counters\n";
    test_stats(deck);
    test_annihilation_and_death(deck);
    test_entering_counters(deck, all);
    test_double_counters(deck);
    test_rejected_rows();
}
