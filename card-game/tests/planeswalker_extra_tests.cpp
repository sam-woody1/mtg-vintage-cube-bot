// Engine tests for the Stage 7 part 6 (lane P) mechanics the remaining planeswalkers need:
// exchanging control (rule 701.12b), "becomes a <creature type>" (rule 205.1b), and the
// 'colored', 'colorless' and keyword target filter terms. Fixture cards 500-519.
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "stack.h"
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
    int controller(int id) const {
        const permanent* object = find_permanent(b, id);
        return object ? object->controller : -1;
    }
    int token(int who, const std::string& name) {
        const auto ids = engine_detail::create_tokens(b, who, card_ref{get(name)}, 1);
        return ids.empty() ? 0 : ids.front();
    }
    std::vector<std::string> subtypes(int id) const {
        return current_characteristics(b, *find_permanent(b, id)).subtypes;
    }
};

void test_exchange_control(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "remaining planeswalkers: exchanging control\n";
    {
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int charger = f.field(1, "Tusked Charger");
        const mana_pool blue = pool_of(0, 1, 0, 0, 0, 1);
        CHECK(f.start(0, "Swap Rune", blue, {at(charger), at(bear)}) == 0);   // yours first
        CHECK(f.cast("Swap Rune", blue, {at(bear), at(charger)}));
        CHECK(f.controller(bear) == 1 && f.controller(charger) == 0 && f.index_of(0, charger) >= 0 &&
              f.index_of(1, bear) >= 0);
        CHECK(f.b.priority.stack.empty());
    }
    {   // One target gone: nothing is exchanged (rule 701.12b).
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int charger = f.field(1, "Tusked Charger");
        const int other = f.field(1, "Grizzly Bear");
        CHECK(f.start(0, "Swap Rune", pool_of(0, 1, 0, 0, 0, 1), {at(bear), at(other)}) > 0);
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(other)}) > 0);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, other) && f.controller(bear) == 0 && f.controller(charger) == 1);
    }
    {   // Both now controlled by the same player: nothing happens.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int charger = f.field(1, "Tusked Charger");
        CHECK(f.start(0, "Swap Rune", pool_of(0, 1, 0, 0, 0, 1), {at(bear), at(charger)}) > 0);
        CHECK(engine_detail::change_control(f.b, charger, 0));
        resolve_pending(f.b);
        // The Charger is no longer "a creature an opponent controls": its target is illegal.
        CHECK(f.controller(bear) == 0 && f.controller(charger) == 0);
    }
}

void test_creature_types(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "remaining planeswalkers: becoming a creature type\n";
    fixture f(deck, all);
    const int raider = f.field(0, "Choosing Raider");
    CHECK((f.subtypes(raider) == std::vector<std::string>{"Human", "Warrior"}));
    CHECK(f.cast("Beast Mask", pool_of(0, 0, 0, 0, 1, 0), {at(raider)}));
    CHECK((f.subtypes(raider) == std::vector<std::string>{"Beast"}));
    // Artifact and land types stay (a Food Elk); a creature type is replaced.
    const int food = f.token(0, "Food");
    continuous_effect elk;
    elk.target_id = food;
    elk.change.operation = continuous_operation::set_creature_types;
    elk.change.subtypes = {"Elk"};
    CHECK(add_continuous_effect(f.b, elk));
    CHECK((f.subtypes(food) == std::vector<std::string>{"Food", "Elk"}));
    CHECK(is_noncreature_subtype("Forest") && is_noncreature_subtype("Equipment") && is_noncreature_subtype("Saga") &&
          !is_noncreature_subtype("Elk") && !is_noncreature_subtype("Human"));
    f.next_upkeep_of(1);
    CHECK((f.subtypes(raider) == std::vector<std::string>{"Human", "Warrior"}));
}

void test_filter_terms(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "remaining planeswalkers: colored, colorless and keyword filters\n";
    const mana_pool red = pool_of(0, 0, 0, 1, 0, 0);
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int servo = f.token(1, "Servo");
        CHECK(f.start(0, "Prism Shot", red, {at(servo)}) == 0);
        CHECK(f.start(0, "Hollow Shot", red, {at(bear)}) == 0);
        CHECK(f.cast("Prism Shot", red, {at(bear)}) && !find_permanent(f.b, bear));
        CHECK(f.cast("Hollow Shot", red, {at(servo)}) && !find_permanent(f.b, servo));
    }
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int charger = f.field(1, "Tusked Charger");
        CHECK(f.start(0, "Keen Shot", red, {at(bear)}) == 0);   // no trample or haste
        CHECK(f.cast("Keen Shot", red, {at(charger)}) && find_permanent(f.b, charger)->damage_marked == 2);
        // Its keywords as they are now: a granted haste counts.
        continuous_effect haste;
        haste.target_id = bear;
        haste.change.operation = continuous_operation::grant_keyword;
        haste.change.ability = keyword::haste;
        CHECK(add_continuous_effect(f.b, haste));
        CHECK(f.cast("Keen Shot", red, {at(bear)}) && !find_permanent(f.b, bear));
    }
}

void test_rejected_rows() {
    std::cout << "remaining planeswalkers: rows the loader refuses\n";
    const bad_row rows[] = {
        {"DELETE FROM card_effects WHERE card_id = 500 AND position = 2", "exchange_control with one row"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 500 AND position = 1",
         "exchange_control of a player"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 500 AND position = 2", "an optional exchange"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 500 AND position = 1", "an exchange with an amount"},
        {"UPDATE card_effects SET target_optional = 1 WHERE card_id = 500 AND position = 2",
         "an exchange with an 'up to' target"},
        {"UPDATE card_effects SET continuous_argument = 'Food' WHERE card_id = 501",
         "set_creature_types naming an artifact type"},
        {"UPDATE card_effects SET continuous_argument = NULL WHERE card_id = 501", "set_creature_types naming nothing"},
        {"UPDATE card_effects SET target_filter = 'colored colorless' WHERE card_id = 502", "colored and colorless"},
        {"UPDATE card_effects SET target_filter = 'trample trample' WHERE card_id = 504", "a keyword term twice"},
        {"UPDATE card_effects SET target_filter = 'nontrample' WHERE card_id = 504", "a negated keyword term"},
    };
    expect_rejected_rows(rows, "lane P rows");
}
}

void run_planeswalker_extra_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_exchange_control(deck, all);
    test_creature_types(deck, all);
    test_filter_terms(deck, all);
    test_rejected_rows();
}
