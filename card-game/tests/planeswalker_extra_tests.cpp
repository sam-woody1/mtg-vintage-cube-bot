// Engine tests for the Stage 7 part 6 (lane P) mechanics the remaining planeswalkers need:
// exchanging control (rule 701.12b), "becomes a <creature type>" (rule 205.1b), and the
// 'colored', 'colorless' and keyword target filter terms. Fixture cards 500-519.
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "permanent_choice.h"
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

target player(int index) {
    target t;
    t.player_index = index;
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

void test_search_into_exile(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "remaining planeswalkers: searching for any number of cards, into exile\n";
    fixture f(deck, all);
    const int mox = put_on_library_top(f.b, 0, f.get("Mox Pearl"));
    const int sol = put_on_library_top(f.b, 0, f.get("Sol Ring"));
    const int jet = put_on_library_top(f.b, 0, f.get("Mox Jet"));
    const int bear = put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    const auto size = f.b.players[0].library.size();
    CHECK(f.start(0, "Deep Vault", pool_of(0, 1, 0, 0, 0, 2)) > 0 && pass_pair(f.b));
    const auto view = library_search_for(f.b, 0);
    CHECK(view && view->options.size() == 3);
    if (!view) return;
    CHECK(!choose_library_card(f.b, 0, view->request_id, bear));
    CHECK(choose_library_card(f.b, 0, view->request_id, mox));
    CHECK(choose_library_card(f.b, 0, view->request_id, sol));
    CHECK(choose_library_card(f.b, 0, view->request_id, jet));
    // Every match picked: it still waits for the searcher to stop.
    const auto again = library_search_for(f.b, 0);
    CHECK(again && again->options.empty());
    CHECK(choose_library_card(f.b, 0, view->request_id, std::nullopt));
    CHECK(f.b.exile.size() == 3 && f.b.players[0].library.size() == size - 3 && f.b.cast_permissions.size() == 3);
    // Cast with its mana cost paid (not free).
    int sol_exiled = 0;
    for (const auto& each : f.b.exile)
        if (each.source->card_name == "Sol Ring") sol_exiled = each.id;
    f.b.players[0].mana = {};
    CHECK(!apply_game_action(f.b, {0, permitted_cast_action{sol_exiled, 0, {}, std::nullopt, {}}}));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(apply_game_action(f.b, {0, permitted_cast_action{sol_exiled, 0, {}, std::nullopt, {}}}));
    resolve_pending(f.b);
    CHECK(f.first(0, "Sol Ring") != 0);
}

void test_sacrifice_reflexive(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "remaining planeswalkers: \"Sacrifice a creature. When you do\"\n";
    const auto use = [](fixture& f, int pyre) {
        engine_detail::grant_priority(f.b, 0);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        return apply_game_action(f.b, {0, activate_action{pyre, 1, {}, {}}}) && pass_pair(f.b);
    };
    {   // A Warrior (Choosing Raider, 2/2) pumped to 4/4: 4 damage, 4 life, from its last power.
        fixture f(deck, all);
        const int pyre = f.field(0, "Offering Pyre");
        const int raider = f.field(0, "Choosing Raider");
        const int bear = f.field(0, "Grizzly Bear");
        find_permanent(f.b, raider)->counters["+1/+1"] = 2;
        CHECK(use(f, pyre));
        const auto choice = permanent_choice_for(f.b, 0);
        CHECK(choice && choice->options.size() == 2 && choose_permanents(f.b, 0, choice->request_id, {raider}));
        CHECK(trigger_choice_player(f.b) == 0);
        CHECK(choose_trigger(f.b, 0, 0, {player(1)}));
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 16 && f.b.players[0].life == 24 && find_permanent(f.b, bear));
    }
    {   // Not a Warrior: damage only.
        fixture f(deck, all);
        const int pyre = f.field(0, "Offering Pyre");
        f.field(0, "Grizzly Bear");
        CHECK(use(f, pyre));   // the only creature: sacrificed without a choice
        CHECK(choose_trigger(f.b, 0, 0, {player(1)}));
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 18 && f.b.players[0].life == 20);
    }
    {   // Nothing sacrificed: no "when you do".
        fixture f(deck, all);
        const int pyre = f.field(0, "Offering Pyre");
        CHECK(use(f, pyre));
        CHECK(f.b.priority.pending.empty() && f.b.priority.stack.empty() && f.b.players[1].life == 20);
    }
}

void test_mana_trigger_and_emblem(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "remaining planeswalkers: triggered mana abilities and keyword emblems\n";
    {
        fixture f(deck, all);
        const int chanter = f.field(0, "Ember Chanter");
        const int mountain = f.field(0, "Mountain");
        const int forest = f.field(0, "Forest");
        const auto tap = [&](int id) {
            engine_detail::grant_priority(f.b, 0);
            f.b.players[0].mana = {};
            return activate_mana_ability(f.b, 0, id, 0) ? f.b.players[0].mana : mana_pool{};
        };
        CHECK(tap(mountain).red == 3);
        CHECK(tap(forest).total() == 1);
        // A Forest that is also a Mountain now counts.
        continuous_effect both;
        both.target_id = forest;
        both.change.operation = continuous_operation::add_subtype;
        both.change.subtypes = {"Mountain"};
        both.expires_at_cleanup = false;
        CHECK(add_continuous_effect(f.b, both));
        find_permanent(f.b, forest)->tapped = false;
        const auto mixed = tap(forest);   // its {G}, and {R}{R} more
        CHECK(mixed.green == 1 && mixed.red == 2);
        // Without its abilities, nothing extra.
        continuous_effect silence;
        silence.target_id = chanter;
        silence.change.operation = continuous_operation::remove_abilities;
        CHECK(add_continuous_effect(f.b, silence));
        find_permanent(f.b, mountain)->tapped = false;
        CHECK(tap(mountain).total() == 1);
    }
    {
        fixture f(deck, all);
        const int sage = f.field(0, "Ward Sage");
        find_permanent(f.b, sage)->counters["loyalty"] = 3;
        const int mox = f.field(0, "Mox Pearl");
        const int theirs = f.field(1, "Mox Jet");
        engine_detail::grant_priority(f.b, 0);
        CHECK(apply_game_action(f.b, {0, activate_action{sage, 1, {}, {}}}));
        resolve_pending(f.b);
        const auto hexproof = [&](int id) {
            return current_has_keyword(f.b, *find_permanent(f.b, id), keyword::hexproof);
        };
        CHECK(hexproof(mox) && !hexproof(theirs) && !hexproof(sage));
        const int later = f.field(0, "Sol Ring");
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        CHECK(hexproof(later) && hexproof(mox));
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
        {"UPDATE card_effects SET amount = -2 WHERE card_id = 505", "a search for -2 cards"},
        {"UPDATE card_effects SET search_destination = 'hand' WHERE card_id = 505",
         "then_play after a search into a hand"},
        {"UPDATE card_effects SET search_destination = 'library_top' WHERE card_id = 505",
         "any number of cards on top of the library"},
        {"UPDATE card_effects SET search_enters_tapped = 1 WHERE card_id = 505", "a tapped card in exile"},
        {"DELETE FROM card_effects WHERE card_id = 506 AND event = 'activated' AND position = 1",
         "a reflexive power with no sacrifice"},
        {"UPDATE card_effects SET condition_filter = NULL WHERE card_id = 506 AND position = 2 AND event = 'reflexive'",
         "sacrificed_matches without a filter"},
        {"UPDATE card_effects SET event = 'activated', ability_index = 2, position = 3 "
         "WHERE card_id = 506 AND position = 2 AND event = 'reflexive'",
         "sacrificed_matches outside a reflexive ability"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 506 AND position = 1 AND event = 'reflexive'",
         "a reflexive power with an amount"},
        {"UPDATE card_effects SET action = 'lose_life', target = 'opponent' WHERE card_id = 506 AND position = 1 "
         "AND event = 'reflexive'",
         "a reflexive power for an unsupported action"},
        {"UPDATE card_static_abilities SET mana = NULL WHERE card_id = 507", "extra mana with no mana"},
        {"UPDATE card_static_abilities SET mana = '{X}' WHERE card_id = 507", "extra mana of X"},
        {"UPDATE card_static_abilities SET object_filter = NULL WHERE card_id = 507", "extra mana for tapping nothing"},
        {"UPDATE card_static_abilities SET object_filter = 'Mountain you_control' WHERE card_id = 507",
         "extra mana with a controller term"},
        {"INSERT INTO card_static_abilities (card_id, position, effect, affects, mana) VALUES "
         "(507, 2, 'doesnt_untap', 'self', '{R}')",
         "mana on another static effect"},
        {"UPDATE card_effects SET target_filter = 'artifact creature' WHERE card_id = 508", "an emblem of two types"},
        {"UPDATE card_effects SET target_filter = 'artifact you_control' WHERE card_id = 508",
         "an emblem with a controller term"},
        {"UPDATE card_effects SET target_filter = NULL WHERE card_id = 508", "an emblem with no type"},
        {"UPDATE card_effects SET continuous_operation = 'set_stats', continuous_argument = NULL, "
         "continuous_power = 1, continuous_toughness = 1 WHERE card_id = 508",
         "an emblem that isn't a keyword or a stat change"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 508", "an emblem for an opponent"},
        {"UPDATE card_types SET type = 'Artifact' WHERE card_id = 508", "an emblem from a non-planeswalker"},
    };
    expect_rejected_rows(rows, "lane P rows");
}
}

void run_planeswalker_extra_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_exchange_control(deck, all);
    test_creature_types(deck, all);
    test_filter_terms(deck, all);
    test_search_into_exile(deck, all);
    test_sacrifice_reflexive(deck, all);
    test_mana_trigger_and_emblem(deck, all);
    test_rejected_rows();
}
