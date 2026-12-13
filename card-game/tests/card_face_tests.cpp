// Engine tests for card faces: adventures (rule 715) and prepare spells, plus blocks_only_flying
// and an intervening "if you control" trigger. Fixture cards 174-181.
#include "casting_permissions.h"
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "mana_payment.h"
#include "test_support.h"
#include "sqlite3.h"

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

cost_choice as_adventure() {
    cost_choice choice;
    choice.adventure = true;
    return choice;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Puts the card in `player`'s hand and casts it as its adventure; returns the stack item's ID.
    int adventure(int player_index, const std::string& name, const mana_pool& pool, std::vector<target> targets) {
        const int index = put_in_hand(b, player_index, get(name));
        b.players[player_index].mana = pool;
        const int id = b.players[player_index].hand[index].id;
        if (!apply_game_action(b, {player_index, play_action{id, std::move(targets), as_adventure()}})) return 0;
        return b.priority.stack.back().id;
    }
    bool prepared_cast(int player_index, int source, const mana_pool& pool, std::vector<target> targets = {}) {
        b.players[player_index].mana = pool;
        return apply_game_action(b, {player_index, prepared_cast_action{source, std::move(targets)}});
    }
    bool prepared(int id) const {
        const auto* object = find_permanent(b, id);
        return object && object->prepared;
    }
    int exiled(const std::string& name) const {
        for (const auto& each : b.exile)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    bool in_graveyard(int player_index, const std::string& name) const {
        const auto& cards = b.players[player_index].graveyard;
        return std::any_of(cards.begin(), cards.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    bool in_hand(int player_index, const std::string& name) const {
        const auto& cards = b.players[player_index].hand;
        return std::any_of(cards.begin(), cards.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // Casts a prepare card from hand and resolves it; returns the permanent's ID.
    int cast_creature(const std::string& name, const mana_pool& pool) {
        if (!cast(name, pool)) return 0;
        return first(0, name);
    }
};

void test_adventure(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    // Not an adventurer card: no adventure to cast.
    const int plain = put_in_hand(f.b, 0, f.get("Grizzly Bear"));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
    CHECK(!apply_game_action(f.b, {0, play_action{f.b.players[0].hand[plain].id, {}, as_adventure()}}));
    // The adventure's cost: {G}, not the creature's {1}{G}.
    CHECK(f.adventure(0, "Thornwick Courier", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) == 0);
    f.b.players[0].hand.clear();
    const int before = f.b.players[0].spells_cast_this_turn;
    const int spell = f.adventure(0, "Thornwick Courier", pool_of(0, 0, 0, 0, 1, 0), {at(bear)});
    CHECK(spell > 0);
    // On the stack it is only its adventure: an instant named Quick Errand, and it was cast.
    const auto& entry = f.b.priority.stack.back();
    CHECK(entry.source->card_name == "Quick Errand" && entry.source->has_type(card_type::instant));
    CHECK(!entry.source->has_type(card_type::creature) && entry.adventure);
    CHECK(f.b.players[0].spells_cast_this_turn == before + 1);
    CHECK(f.b.players[0].mana.total() == 0);
    resolve_pending(f.b);
    // It resolved: 2 damage killed the bear, and the card is exiled, not in the graveyard.
    CHECK(!find_permanent(f.b, bear));
    const int exiled = f.exiled("Thornwick Courier");
    CHECK(exiled > 0 && !f.in_graveyard(0, "Thornwick Courier") && !f.in_graveyard(0, "Quick Errand"));
    // Its owner may cast the creature from exile later (not this turn only), but not the adventure,
    // and the opponent may not.
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    const auto options = temporary_cast_options(f.b, 0, exiled);
    CHECK(options.size() == 1);
    CHECK(temporary_cast_options(f.b, 1, exiled).empty());
    if (options.empty()) return;
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);   // enough for either
    CHECK(!apply_game_action(f.b, {0, permitted_cast_action{exiled, options.front().id, {}, std::nullopt,
                                                            as_adventure()}}));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
    CHECK(apply_game_action(f.b, {0, permitted_cast_action{exiled, options.front().id, {}, std::nullopt, {}}}));
    resolve_pending(f.b);
    const int courier = f.first(0, "Thornwick Courier");
    CHECK(courier > 0 && f.exiled("Thornwick Courier") == 0);
    CHECK(current_has_keyword(f.b, *find_permanent(f.b, courier), keyword::flying));
    // Once cast, the permission is gone: it doesn't come back with the card.
    CHECK(f.b.cast_permissions.empty());
}

void test_adventure_creature_from_hand(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    // Cast as the creature it is a 2/2 flier and never exiled.
    CHECK(f.cast("Thornwick Courier", pool_of(0, 0, 0, 0, 2, 0)));
    const int courier = f.first(0, "Thornwick Courier");
    CHECK(courier > 0 && current_power(f.b, *find_permanent(f.b, courier)) == 2);
    CHECK(f.b.exile.empty() && f.b.cast_permissions.empty());
}

void test_adventure_that_doesnt_resolve(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Countered: to the graveyard, not exile (rule 715.4).
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int spell = f.adventure(0, "Thornwick Courier", pool_of(0, 0, 0, 0, 1, 0), {at(bear)});
        CHECK(spell > 0);
        CHECK(pass_priority(f.b, 0));
        target t;
        t.stack_id = spell;
        CHECK(f.start(1, "Toll Ward", pool_of(0, 2, 0, 0, 0, 0), {t}) > 0);
        resolve_pending(f.b);
        const auto request = mana_payment_for(f.b, 0);   // its controller doesn't pay {2}
        CHECK(request.has_value());
        if (request) CHECK(apply_game_action(f.b, {0, payment_action{request->request_id, false}}));
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, bear) != nullptr);
        CHECK(f.in_graveyard(0, "Thornwick Courier") && f.exiled("Thornwick Courier") == 0);
        CHECK(f.b.cast_permissions.empty());
    }
    {   // Its only target is gone: it doesn't resolve, so it goes to the graveyard.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.adventure(0, "Thornwick Courier", pool_of(0, 0, 0, 0, 1, 0), {at(bear)}) > 0);
        CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, bear));
        CHECK(f.in_graveyard(0, "Thornwick Courier") && f.exiled("Thornwick Courier") == 0);
        CHECK(f.b.cast_permissions.empty());
    }
    {   // Returned to hand: the whole card comes back.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int spell = f.adventure(0, "Thornwick Courier", pool_of(0, 0, 0, 0, 1, 0), {at(bear)});
        target t;
        t.stack_id = spell;
        CHECK(f.start(0, "Wayward Gust", pool_of(0, 1, 0, 0, 0, 0), {t}) > 0);
        resolve_pending(f.b);
        CHECK(f.in_hand(0, "Thornwick Courier") && !f.in_hand(0, "Quick Errand"));
        CHECK(find_permanent(f.b, bear) != nullptr && f.b.exile.empty());
    }
}

void test_prepare(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    // A card's spell face can't be cast from hand: the card is only its creature.
    const int index = put_in_hand(f.b, 0, f.get("Vigil Scholar"));
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    CHECK(!apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {player(1)}, as_adventure()}}));
    f.b.players[0].hand.clear();
    const int scholar = f.cast_creature("Vigil Scholar", pool_of(0, 0, 0, 2, 0, 0));
    CHECK(scholar > 0 && f.prepared(scholar));   // "This creature enters prepared."
    // Only its controller may cast the copy, for the spell's own cost.
    engine_detail::grant_priority(f.b, 1);   // with priority, but not its controller
    CHECK(!f.prepared_cast(1, scholar, pool_of(0, 0, 0, 1, 0, 0), {player(0)}));
    engine_detail::grant_priority(f.b, 0);
    CHECK(!f.prepared_cast(0, scholar, pool_of(0, 0, 0, 0, 1, 0), {player(1)}));
    const int graveyard = static_cast<int>(f.b.players[0].graveyard.size());
    const int before = f.b.players[0].spells_cast_this_turn;
    CHECK(f.prepared_cast(0, scholar, pool_of(0, 0, 0, 1, 0, 0), {player(1)}));
    // Casting it makes the creature unprepared at once; the copy is a cast spell with no card.
    CHECK(!f.prepared(scholar));
    CHECK(f.b.players[0].spells_cast_this_turn == before + 1);
    const auto& entry = f.b.priority.stack.back();
    CHECK(entry.copy && !entry.physical_card && entry.source->card_name == "Spark Lesson");
    CHECK(!f.prepared_cast(0, scholar, pool_of(0, 0, 0, 1, 0, 0), {player(1)}));
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 18);
    // The copy ceased to exist: no card went anywhere.
    CHECK(f.b.priority.stack.empty() && static_cast<int>(f.b.players[0].graveyard.size()) == graveyard);
    CHECK(f.b.exile.empty() && !f.in_graveyard(0, "Spark Lesson") && !f.in_hand(0, "Spark Lesson"));
    // "{3}: This creature becomes prepared." Becoming prepared again while prepared changes nothing.
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, activate_action{scholar, 1, {}, {}}}));
    resolve_pending(f.b);
    CHECK(f.prepared(scholar));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 3);
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, activate_action{scholar, 1, {}, {}}}));
    resolve_pending(f.b);
    CHECK(f.prepared_cast(0, scholar, pool_of(0, 0, 0, 1, 0, 0), {player(1)}));
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 16 && !f.prepared(scholar));
    CHECK(!f.prepared_cast(0, scholar, pool_of(0, 0, 0, 1, 0, 0), {player(1)}));
}

void test_prepared_copy_leaves_stack(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Countered: the copy ceases to exist.
        fixture f(deck, all);
        const int scholar = f.cast_creature("Vigil Scholar", pool_of(0, 0, 0, 2, 0, 0));
        CHECK(f.prepared_cast(0, scholar, pool_of(0, 0, 0, 1, 0, 0), {player(1)}));
        const int copy = f.b.priority.stack.back().id;
        CHECK(pass_priority(f.b, 0));
        target t;
        t.stack_id = copy;
        CHECK(f.start(1, "Toll Ward", pool_of(0, 2, 0, 0, 0, 0), {t}) > 0);
        resolve_pending(f.b);
        const auto request = mana_payment_for(f.b, 0);
        CHECK(request.has_value());
        if (request) CHECK(apply_game_action(f.b, {0, payment_action{request->request_id, false}}));
        resolve_pending(f.b);
        CHECK(f.b.priority.stack.empty() && f.b.players[1].life == 20);
        CHECK(f.b.players[0].graveyard.empty() && f.b.exile.empty());
        CHECK(!f.prepared(scholar));   // still unprepared
    }
    {   // Returned to hand: nothing goes to the hand.
        fixture f(deck, all);
        const int scholar = f.cast_creature("Vigil Scholar", pool_of(0, 0, 0, 2, 0, 0));
        CHECK(f.prepared_cast(0, scholar, pool_of(0, 0, 0, 1, 0, 0), {player(1)}));
        target t;
        t.stack_id = f.b.priority.stack.back().id;
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.start(0, "Wayward Gust", pool_of(0, 1, 0, 0, 0, 0), {t}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == hand && f.b.priority.stack.empty() && f.b.players[1].life == 20);
    }
}

void test_prepared_leaves_battlefield(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int scholar = f.cast_creature("Vigil Scholar", pool_of(0, 0, 0, 2, 0, 0));
    CHECK(f.prepared(scholar));
    // Returned to hand: the old object is gone, and with it the prepared spell.
    CHECK(f.cast("Driftback", pool_of(0, 1, 0, 0, 0, 1), {at(scholar)}));
    CHECK(!find_permanent(f.b, scholar) && f.in_hand(0, "Vigil Scholar"));
    CHECK(!f.prepared_cast(0, scholar, pool_of(0, 0, 0, 1, 0, 0), {player(1)}));
    // Put onto the battlefield without being cast (not through its own entering): not prepared.
    const int other = f.field(0, "Vigil Scholar");
    CHECK(!f.prepared(other));
    CHECK(!f.prepared_cast(0, other, pool_of(0, 0, 0, 1, 0, 0), {player(1)}));
}

void test_prepared_sorcery_timing(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int tutor = f.cast_creature("Field Tutor", pool_of(0, 0, 0, 0, 3, 0));
    CHECK(tutor > 0 && f.prepared(tutor));
    // A sorcery: not while the stack is busy, and not in the opponent's turn.
    CHECK(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0);
    CHECK(!f.prepared_cast(0, tutor, pool_of(0, 0, 0, 0, 2, 0)));
    resolve_pending(f.b);
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::main1);
    engine_detail::grant_priority(f.b, 0);
    CHECK(!f.prepared_cast(0, tutor, pool_of(0, 0, 0, 0, 2, 0)));
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    CHECK(f.prepared(tutor));
    const int life = f.b.players[0].life;
    CHECK(f.prepared_cast(0, tutor, pool_of(0, 0, 0, 0, 2, 0)));
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == life + 3 && !f.prepared(tutor));
}

void test_blocks_only_flying(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    const int courier = f.field(0, "Thornwick Courier");
    const int heron = f.field(1, "Cloudwatch Heron");
    const int other = f.field(1, "Grizzly Bear");
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(apply_game_action(f.b, {0, attack_action{{bear, courier}}}));
    advance_to(f.b, turn_step::declare_blockers);
    CHECK(!is_legal_game_action(f.b, {1, block_action{{{heron, bear}}}}));
    CHECK(is_legal_game_action(f.b, {1, block_action{{{other, bear}}}}));   // others block as usual
    CHECK(apply_game_action(f.b, {1, block_action{{{heron, courier}}}}));
}

void test_intervening_if(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Two lands: it doesn't trigger at all.
        fixture f(deck, all);
        const int sentinel = f.field(0, "Terrace Sentinel");
        f.field(0, "Mountain");
        f.field(0, "Mountain");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(apply_game_action(f.b, {0, attack_action{{sentinel}}}));
        CHECK(f.b.priority.pending.empty() && f.b.priority.stack.empty());
        resolve_pending(f.b);
        CHECK(f.counters(sentinel, "+1/+1") == 0);
    }
    {   // Three lands: it triggers and resolves.
        fixture f(deck, all);
        const int sentinel = f.field(0, "Terrace Sentinel");
        for (int i = 0; i < 3; ++i) f.field(0, "Mountain");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(apply_game_action(f.b, {0, attack_action{{sentinel}}}));
        resolve_pending(f.b);
        CHECK(f.counters(sentinel, "+1/+1") == 1);
    }
    {   // Only the controller's lands count.
        fixture f(deck, all);
        const int sentinel = f.field(0, "Terrace Sentinel");
        f.field(0, "Mountain");
        f.field(0, "Mountain");
        f.field(1, "Mountain");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(apply_game_action(f.b, {0, attack_action{{sentinel}}}));
        resolve_pending(f.b);
        CHECK(f.counters(sentinel, "+1/+1") == 0);
    }
    {   // Checked again as it resolves: a land gone by then means no counter.
        fixture f(deck, all);
        const int sentinel = f.field(0, "Terrace Sentinel");
        for (int i = 0; i < 3; ++i) f.field(0, "Mountain");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(apply_game_action(f.b, {0, attack_action{{sentinel}}}));
        CHECK(!f.b.priority.pending.empty() || !f.b.priority.stack.empty());
        engine_detail::move_card(f.b, f.first(0, "Mountain"), {zone::graveyard});
        resolve_pending(f.b);
        CHECK(f.counters(sentinel, "+1/+1") == 0);
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE cards SET is_face = 0 WHERE id = 175", "a face row without is_face"},
        {"UPDATE cards SET is_face = 1 WHERE id = 178", "is_face without a card_faces row"},
        {"UPDATE card_types SET type = 'Artifact' WHERE card_id = 174", "an adventurer that isn't a creature"},
        {"UPDATE card_types SET type = 'Creature' WHERE card_id = 175", "a creature face"},
        {"INSERT INTO card_types VALUES (177, 'Land')", "a face with a second type"},
        {"DELETE FROM card_subtypes WHERE card_id = 175", "an adventure without the subtype Adventure"},
        {"INSERT INTO card_subtypes VALUES (177, 'Adventure')", "a prepare face with the subtype Adventure"},
        {"UPDATE card_faces SET enters_prepared = 1 WHERE card_id = 174", "enters_prepared on an adventurer"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (177, 1, 'alternative', '{0}')",
         "a face with an alternative cost"},
        {"UPDATE cards SET name = 'Spark Lesson' WHERE id = 181", "two faces with one name"},
        {"UPDATE card_effects SET action = 'prepare', counter_kind = NULL WHERE card_id = 143",
         "prepare without a prepare face"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 176", "prepare with a chosen target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 176", "prepare with an amount"},
        {"UPDATE card_effects SET condition_filter = NULL WHERE card_id = 179", "controls_at_least without a filter"},
        {"UPDATE card_effects SET condition_count = 0 WHERE card_id = 179", "controls_at_least without a count"},
        {"UPDATE card_effects SET condition_count = 2 WHERE card_id = 177", "a count without controls_at_least"},
        {"UPDATE card_effects SET condition_filter = 'another land' WHERE card_id = 179",
         "controls_at_least with 'another'"},
        {"UPDATE card_triggers SET if_controls_filter = NULL WHERE card_id = 179", "if_controls without a filter"},
        {"UPDATE card_triggers SET if_controls_count = 0 WHERE card_id = 179", "if_controls without a count"},
        {"UPDATE card_triggers SET if_controls_filter = 'another land' WHERE card_id = 179",
         "if_controls with 'another'"},
        {"UPDATE card_effects SET condition = NULL, condition_filter = NULL, condition_count = 0 WHERE card_id = 179",
         "an intervening if not checked on resolution"},
        {"UPDATE card_effects SET condition_count = 2 WHERE card_id = 179", "an intervening if checked differently"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 178",
         "blocks_only_flying on others"},
    };
    expect_rejected_rows(cases, "card face rows");
}

// A face isn't a card, so a deck can't list one.
void test_deck_listing_a_face() {
    const std::string copy = scratch_database("face-deck");
    CHECK(!copy.empty());
    if (copy.empty()) return;
    sqlite3* db = nullptr;
    const bool edited = sqlite3_open(copy.c_str(), &db) == SQLITE_OK &&
                        sqlite3_exec(db, "INSERT INTO decks_cards VALUES (1, 177, 1)", nullptr, nullptr, nullptr) ==
                            SQLITE_OK && sqlite3_changes(db) == 1;
    sqlite3_close(db);
    bool rejected = false;
    try {
        load_deck(copy, "Red Green Starter");
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    CHECK(edited && rejected);
    remove_scratch_database(copy);
}
}

void run_card_face_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Card faces\n";
    test_adventure(deck, all);
    test_adventure_creature_from_hand(deck, all);
    test_adventure_that_doesnt_resolve(deck, all);
    test_prepare(deck, all);
    test_prepared_copy_leaves_stack(deck, all);
    test_prepared_leaves_battlefield(deck, all);
    test_prepared_sorcery_timing(deck, all);
    test_blocks_only_flying(deck, all);
    test_intervening_if(deck, all);
    test_rejected_rows();
    test_deck_listing_a_face();
}
