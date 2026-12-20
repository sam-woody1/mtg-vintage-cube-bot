// Engine tests for lane S (Stage 7 part 6): copy effects (rule 707). "Enter as a copy of"
// (card_copy_entries, a zone replacement choice), "becomes a copy of ... until end of turn"
// (become_copy), token copies of what has left the battlefield, and "enters tapped unless you
// control a <subtype>". Fixture cards 560-565 in cards.sql.
#include "continuous_effects.h"
#include "game_actions.h"
#include "test_support.h"
#include "zone_replacements.h"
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
    std::string name_of(int id) const { return object(id) ? object(id)->source->card_name : std::string{}; }
    bool is(int id, card_type type) const { return object(id) && current_has_type(b, *object(id), type); }
    bool in_graveyard(int player, const std::string& name) const {
        const auto& zone = b.players[player].graveyard;
        return std::any_of(zone.begin(), zone.end(), [&](const card_instance& each) {
            return each.source->card_name == name;
        });
    }
    // Answers the pending copy choice with object `id` (0: as itself). False if none is asked.
    bool answer_copy(int id) {
        const auto choice = zone_choice_for(b, 0);
        if (!choice || choice->kind != zone_choice_kind::copy) return false;
        int selection = 0;
        for (std::size_t i = 0; i < choice->options.size(); ++i)
            if (choice->options[i].source_id == id) selection = static_cast<int>(i) + 1;
        return choose_zone_replacement(b, 0, choice->id, selection);
    }
    // The battlefield ID of player 0's permanent that entered last.
    int newest() const { return b.players[0].battlefield.empty() ? 0 : b.players[0].battlefield.back().id; }
};

void test_enter_as_copy(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Put onto the battlefield (not cast): still asked. The copy has no counters or effects.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        find_permanent(f.b, bear)->counters["+1/+1"] = 2;
        const int card = add_to_graveyard(f.b, 0, f.get("Mirror Mimic"));
        CHECK(engine_detail::request_card_move(f.b, card, {zone::battlefield}));
        const auto choice = zone_choice_for(f.b, 0);
        CHECK(choice && choice->kind == zone_choice_kind::copy && choice->options.size() == 1 &&
              choice->options.front().source_id == bear && choice->moving_card_name == "Mirror Mimic");
        CHECK(f.answer_copy(bear));
        const int mimic = f.newest();
        CHECK(f.name_of(mimic) == "Grizzly Bear" && f.power(mimic) == 2 && f.object(mimic)->copied);
        CHECK(f.object(mimic)->counters.empty());
        // A copy of the copy is a Grizzly Bear too (copy effects are copiable, rule 707.3).
        const int second = add_to_graveyard(f.b, 0, f.get("Mirror Mimic"));
        CHECK(engine_detail::request_card_move(f.b, second, {zone::battlefield}));
        CHECK(f.answer_copy(mimic));
        CHECK(f.name_of(f.newest()) == "Grizzly Bear");
        // Leaving, each is its own card again.
        engine_detail::move_battlefield_to_graveyard(f.b, {mimic});
        engine_detail::grant_priority(f.b, 0);
        CHECK(f.in_graveyard(0, "Mirror Mimic") && !f.in_graveyard(0, "Grizzly Bear"));
    }
    {   // Declined: it enters as itself (a 0/0, which dies).
        fixture f(deck, all);
        f.field(1, "Grizzly Bear");
        const int card = add_to_graveyard(f.b, 0, f.get("Mirror Mimic"));
        CHECK(engine_detail::request_card_move(f.b, card, {zone::battlefield}));
        CHECK(f.answer_copy(0));
        CHECK(f.name_of(f.newest()) == "Mirror Mimic" && !f.object(f.newest())->copied);
        check_state_based_actions(f.b);
        CHECK(f.in_graveyard(0, "Mirror Mimic"));
    }
    {   // A stale request ID and an out-of-range selection are refused.
        fixture f(deck, all);
        f.field(1, "Grizzly Bear");
        const int card = add_to_graveyard(f.b, 0, f.get("Mirror Mimic"));
        CHECK(engine_detail::request_card_move(f.b, card, {zone::battlefield}));
        const auto choice = zone_choice_for(f.b, 0);
        CHECK(choice && !choose_zone_replacement(f.b, 0, choice->id + 1, 1));
        CHECK(!choose_zone_replacement(f.b, 0, choice->id, 2));
        CHECK(!choose_zone_replacement(f.b, 1, choice->id, 1));
        CHECK(choose_zone_replacement(f.b, 0, choice->id, 1));
    }
}

void test_graveyard_copy(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));   // not in your graveyard
    const int card = put_in_hand(f.b, 0, f.get("Grave Mimic"));
    f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 3);
    CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[card].id, {}, {}}}));
    for (int i = 0; i < 4 && !zone_choice_for(f.b, 0); ++i) pass_pair(f.b);
    const auto choice = zone_choice_for(f.b, 0);
    CHECK(choice && choice->options.size() == 1 && choice->options.front().source_id == bear);
    CHECK(f.answer_copy(bear));
    const int mimic = f.first(0, "Grave Mimic");
    CHECK(mimic && f.power(mimic) == 3 && f.object(mimic)->source->has_subtype("Zombie") &&
          f.object(mimic)->copied && f.object(mimic)->source->rules_text == f.get("Grizzly Bear").rules_text);
    resolve_pending(f.b);   // the reflexive "exile that card"
    CHECK(f.b.players[0].graveyard.empty() && f.b.players[1].graveyard.size() == 1);
    CHECK(std::any_of(f.b.exile.begin(), f.b.exile.end(),
                      [](const card_instance& each) { return each.source->card_name == "Grizzly Bear"; }));
}

void test_become_copy(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Until end of turn, then itself again; something that copies it meanwhile keeps the copy.
        fixture f(deck, all);
        const int lantern = f.field(0, "Copy Lantern");
        const int bear = f.field(1, "Grizzly Bear");
        engine_detail::grant_priority(f.b, 0);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(apply_game_action(f.b, {0, activate_action{lantern, 1, {at(bear)}, {}}}));
        resolve_pending(f.b);
        CHECK(f.name_of(lantern) == "Grizzly Bear" && f.is(lantern, card_type::creature) &&
              !f.is(lantern, card_type::artifact));
        const int card = add_to_graveyard(f.b, 0, f.get("Mirror Mimic"));
        CHECK(engine_detail::request_card_move(f.b, card, {zone::battlefield}));
        CHECK(f.answer_copy(lantern));
        const int mimic = f.newest();
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        CHECK(f.name_of(lantern) == "Copy Lantern" && !f.object(lantern)->copied);
        CHECK(f.name_of(mimic) == "Grizzly Bear");
    }
    {   // Two targets: the first becomes a copy of the second; leaving ends it at once.
        fixture f(deck, all);
        const int beast = f.field(0, "Echo Beast");
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(!f.start(0, "Swap Image", pool_of(0, 1, 0, 0, 0, 1), {at(bear), at(beast)}));
        f.b.players[0].hand.clear();
        CHECK(f.cast("Swap Image", pool_of(0, 1, 0, 0, 0, 1), {at(beast), at(bear)}));
        CHECK(f.name_of(beast) == "Grizzly Bear" && f.power(beast) == 2 && f.name_of(bear) == "Grizzly Bear");
        engine_detail::move_battlefield_to_graveyard(f.b, {beast});
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        // As a Grizzly Bear it had no dies trigger: no token; the card is Echo Beast.
        CHECK(f.in_graveyard(0, "Echo Beast") && f.count(0, "Echo Beast") == 0);
    }
}

void test_token_copy_of_what_left(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int beast = f.field(0, "Echo Beast");
    engine_detail::move_battlefield_to_graveyard(f.b, {beast});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    const int token = f.first(0, "Echo Beast");
    CHECK(token && f.object(token)->source->token && f.is(token, card_type::artifact) && f.power(token) == 3);
    engine_detail::move_battlefield_to_graveyard(f.b, {token});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    CHECK(f.count(0, "Echo Beast") == 0);   // "if it's not a token"
}

void test_enters_tapped_unless_subtype(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    CHECK(f.start(0, "Glade Gate", {}) != 0);
    const int gate = f.first(0, "Glade Gate");
    CHECK(f.object(gate) && f.object(gate)->tapped);
    fixture g(deck, all);
    g.field(0, "Forest");
    CHECK(g.start(0, "Glade Gate", {}) != 0);
    const int other = g.first(0, "Glade Gate");
    CHECK(g.object(other) && !g.object(other)->tapped);
    // A token made with it isn't asked anything.
    CHECK(!engine_detail::token_enters_tapped(g.b, card_ref{g.get("Glade Gate")}, 0));
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_copy_entries SET filter = 'another creature' WHERE card_id = 560", "a copy filter with 'another'"},
        {"UPDATE card_copy_entries SET exile_copied = 1 WHERE card_id = 560", "exile_copied from the battlefield"},
        {"UPDATE card_copy_entries SET add_type = 'Elf' WHERE card_id = 560", "an unknown added type"},
        {"INSERT INTO card_copy_entries (card_id, copy_from, filter) VALUES (563, 'battlefield', 'creature')",
         "an instant entering as a copy"},
        {"INSERT INTO card_copy_entries (card_id, copy_from, filter, keep_stats) VALUES (562, 'battlefield', "
         "'creature', 1)",
         "keep_stats without printed stats"},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_copy_entries SET copy_from = 'exile' WHERE card_id = 560",
         "an unknown copy_from", true},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 562", "a one-row become_copy with amount 1"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 563 AND position = 1", "two rows, the first amount 0"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES "
         "(563, 3, 'cast', 'become_copy', 0, 'creature', 1)",
         "three become_copy rows"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 562", "an optional become_copy"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 562", "become_copy of a player"},
        {"UPDATE card_effects SET target = 'own_graveyard_permanent' WHERE card_id = 563 AND position = 1",
         "a graveyard card becoming a copy"},
        {"UPDATE card_effects SET copy_add_type = 'Artifact' WHERE card_id = 563 AND position = 1",
         "copy_add_type on the first of two rows"},
        {"UPDATE card_effects SET copy_add_type = 'Artifact' WHERE card_id = 544",
         "copy_add_type on another action"},
        {"UPDATE card_effects SET copy_for_others = 1 WHERE card_id = 562", "copy_for_others on become_copy"},
        {"UPDATE card_effects SET target = 'event_object' WHERE card_id = 564", "event_object in a dies trigger"},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_zone_replacements SET subtype = NULL WHERE card_id = 565",
         "enter_tapped_unless_control_subtype without a subtype", true},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_zone_replacements SET subtype = 'Forest||Island' "
         "WHERE card_id = 565",
         "an empty subtype alternative", true},
        {"PRAGMA ignore_check_constraints = 1; UPDATE card_zone_replacements SET kind = 'enter_tapped' "
         "WHERE card_id = 565",
         "a subtype on another replacement", true},
        {"UPDATE card_activated_abilities SET condition = 'delirium', condition_argument = '4' WHERE card_id = 562",
         "the delirium condition with an argument"},
    };
    expect_rejected_rows(rows, "lane S rows");
}
}   // namespace

void run_copy_token_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_enter_as_copy(deck, all);
    test_graveyard_copy(deck, all);
    test_become_copy(deck, all);
    test_token_copy_of_what_left(deck, all);
    test_enters_tapped_unless_subtype(deck, all);
    test_rejected_rows();
}
