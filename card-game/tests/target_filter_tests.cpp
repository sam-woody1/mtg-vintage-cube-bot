// Engine tests for target filters ("target nonbasic land", "creature spell with power or
// toughness 2 or less"), using original fixture cards from cards.sql.
#include "continuous_effects.h"
#include "effects.h"
#include "sqlite3.h"
#include "test_support.h"

#include <filesystem>

namespace {
struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    target field(int player, const std::string& name) {
        return {player, put_on_battlefield(b, player, get(name))};
    }
    int hand(int player, const std::string& name) { return put_in_hand(b, player, get(name)); }
    int graveyard(int player, const std::string& name) {
        const int index = put_in_hand(b, player, get(name));
        const auto id = engine_detail::move_card(b, b.players[player].hand[index].id, {zone::graveyard});
        if (!id) throw std::runtime_error("test setup: could not put a card in a graveyard");
        return *id;
    }
    int id_at(const target& t) const { return b.players[t.player_index].battlefield[t.permanent_index].id; }
    std::vector<target_spec> needs(const std::string& name) const { return targets_needed(get(name)); }
};

void test_nonbasic_land(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto specs = f.needs("Quarry Breaker");
    CHECK(specs.size() == 1 && specs.front().kind == target_kind::permanent && specs.front().filter.alternatives.size() == 1);
    const target basic = f.field(1, "Mountain");
    const target bear = f.field(1, "Grizzly Bear");
    CHECK(!has_legal_targets(f.b, specs, 0));
    const target nonbasic = f.field(1, "Cinderbank Road");
    CHECK(has_legal_targets(f.b, specs, 0));
    CHECK(!is_valid_target(f.b, specs.front(), basic, 0));
    CHECK(!is_valid_target(f.b, specs.front(), bear, 0));      // a creature, not a land
    CHECK(!is_valid_target(f.b, specs.front(), {1, -1}, 0));  // a player
    CHECK(is_valid_target(f.b, specs.front(), nonbasic, 0));

    const int road = f.id_at(nonbasic);
    const int spell = f.hand(0, "Quarry Breaker");
    f.b.players[0].mana.red = 2;
    CHECK(!play_card(f.b, 0, spell, {basic}));
    CHECK(cast_and_resolve(f.b, 0, spell, {nonbasic}));
    CHECK(!find_permanent(f.b, road) && f.b.players[1].battlefield.size() == 2);
}

void test_spell_filter(const std::vector<card>& deck, const std::vector<card>& all) {
    // Each creature spell is cast by player 0 and then targeted by player 1's Measured Rebuke.
    struct cast_case { const char* creature; bool legal; };
    for (const auto& [creature, legal] : {cast_case{"Grizzly Bear", true}, cast_case{"Silt Compass", true},
                                          cast_case{"Raging Boar", true}, cast_case{"Tusked Charger", false}}) {
        fixture f(deck, all);
        const int index = f.hand(0, creature);
        f.b.players[0].mana.colorless = 10;
        f.b.players[0].mana.green = f.b.players[0].mana.red = 2;
        CHECK(play_card(f.b, 0, index));
        const int stack_id = f.b.priority.stack.back().id;
        CHECK(pass_priority(f.b, 0));
        const int rebuke = f.hand(1, "Measured Rebuke");
        f.b.players[1].mana.blue = 1;
        const bool cast = play_card(f.b, 1, rebuke, {{-1, -1, stack_id}});
        if (cast != legal) std::cout << "  Measured Rebuke on " << creature << "\n";
        CHECK(cast == legal);
        if (!cast) continue;
        resolve_pending(f.b);
        CHECK(f.b.priority.stack.empty() && f.b.players[0].graveyard.back().source.card_name == creature);
    }
    // A noncreature spell never qualifies, even with no power to compare.
    fixture f(deck, all);
    const int divination = f.hand(0, "Divination");
    f.b.players[0].mana.blue = 3;
    CHECK(play_card(f.b, 0, divination));
    CHECK(!has_legal_targets(f.b, f.needs("Measured Rebuke"), 1));
}

void test_creature_filter(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto spec = f.needs("Hollow Verdict").front();
    const target theirs = f.field(1, "Grizzly Bear");        // 2 + 2
    const target mine = f.field(0, "Grizzly Bear");
    const target large = f.field(1, "Tusked Charger");       // 5 + 4
    const target black = f.field(1, "Cinderhex Imp");        // {B/R} makes it black and red
    const target boar = f.field(1, "Raging Boar");           // 3 + 2: exactly 5
    CHECK(is_valid_target(f.b, spec, theirs, 0));
    CHECK(!is_valid_target(f.b, spec, mine, 0));
    CHECK(is_valid_target(f.b, spec, mine, 1));              // "an opponent" is relative to the chooser
    CHECK(!is_valid_target(f.b, spec, large, 0));
    CHECK(!is_valid_target(f.b, spec, black, 0));
    CHECK(is_valid_target(f.b, spec, boar, 0));

    // The filter is checked again on resolution against current characteristics.
    const int boar_id = f.id_at(boar);
    const int verdict = f.hand(0, "Hollow Verdict");
    f.b.players[0].mana.black = 1;
    f.b.players[0].mana.colorless = 1;
    CHECK(play_card(f.b, 0, verdict, {boar}));
    continuous_change pump{continuous_operation::adjust_stats};
    pump.stats = {1, 1};
    CHECK(add_continuous_effect(f.b, {boar_id, {}, pump}));
    CHECK(!is_valid_target(f.b, spec, boar, 0));
    resolve_pending(f.b);
    CHECK(f.b.priority.stack.empty() && find_permanent(f.b, boar_id) != nullptr);
    CHECK(f.b.players[0].graveyard.back().source.card_name == "Hollow Verdict");
}

void test_graveyard_and_tapped_filters(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto spec = f.needs("Relic Sifter").front();
    const int cheap = f.graveyard(0, "Ruin Ledger");          // {1}
    const int costly = f.graveyard(0, "Echo Reservoir");      // {3}
    const int theirs = f.graveyard(1, "Ruin Ledger");
    const int creature = f.graveyard(0, "Mire Adder");
    CHECK(is_valid_target(f.b, spec, {-1, -1, 0, cheap}, 0));
    CHECK(!is_valid_target(f.b, spec, {-1, -1, 0, costly}, 0));
    CHECK(!is_valid_target(f.b, spec, {-1, -1, 0, theirs}, 0));
    CHECK(!is_valid_target(f.b, spec, {-1, -1, 0, creature}, 0));
    const int sifter = f.hand(0, "Relic Sifter");
    f.b.players[0].mana.white = 1;
    CHECK(cast_and_resolve(f.b, 0, sifter, {{-1, -1, 0, cheap}}));
    CHECK(f.b.players[0].hand.back().source.card_name == "Ruin Ledger");

    const auto snare = f.needs("Tether Snare").front();
    const target bear = f.field(1, "Grizzly Bear");
    CHECK(!is_valid_target(f.b, snare, bear, 0));
    CHECK(!has_legal_targets(f.b, {snare}, 0));
    f.b.players[1].battlefield[bear.permanent_index].tapped = true;
    CHECK(is_valid_target(f.b, snare, bear, 0));
    const int bear_id = f.id_at(bear);
    const int index = f.hand(0, "Tether Snare");
    f.b.players[0].mana.white = 1;
    CHECK(cast_and_resolve(f.b, 0, index, {bear}));
    CHECK(!find_permanent(f.b, bear_id) && f.b.exile.back().source.card_name == "Grizzly Bear");
}

void test_filter_matching() {
    const auto alternative = [](std::vector<stat_bound> bounds) {
        target_alternative result;
        result.bounds = std::move(bounds);
        return target_filter{{result}};
    };
    filter_subject artifact;
    artifact.types = {card_type::artifact};
    artifact.mana_value = 4;
    CHECK(!matches_filter(alternative({{filter_stat::power, true, 10}}), artifact, 0));
    CHECK(!matches_filter(alternative({{filter_stat::power_plus_toughness, true, 10}}), artifact, 0));
    CHECK(matches_filter(alternative({{filter_stat::mana_value, false, 4}}), artifact, 0));
    CHECK(!matches_filter(alternative({{filter_stat::mana_value, true, 3}}), artifact, 0));
    CHECK(!matches_filter(target_filter{}, artifact, 0));   // no alternatives: callers skip empty filters

    mana_cost hybrid;
    hybrid.hybrid = {{mana_color::black, mana_color::red}};
    hybrid.phyrexian[1] = 1;
    CHECK(cost_colors(hybrid) == (color_bit(card_color::black) | color_bit(card_color::red) |
                                  color_bit(card_color::blue)));
}

// Each bad filter must stop the database from loading.
void test_loader_rejects_bad_filters() {
    struct bad_row { const char* sql; const char* reason; };
    const bad_row cases[] = {
        {"UPDATE card_effects SET target_filter = 'nonbasic  land' WHERE card_id = 45", "double space"},
        {"UPDATE card_effects SET target_filter = 'land|' WHERE card_id = 45", "empty alternative"},
        {"UPDATE card_effects SET target_filter = 'creature noncreature' WHERE card_id = 45", "contradiction"},
        {"UPDATE card_effects SET target_filter = 'land land' WHERE card_id = 45", "repeated term"},
        {"UPDATE card_effects SET target_filter = 'planeswalker' WHERE card_id = 45", "unknown type"},
        {"UPDATE card_effects SET target_filter = 'mv<3' WHERE card_id = 45", "bad comparison"},
        {"UPDATE card_effects SET target_filter = 'power>=x' WHERE card_id = 45", "bad number"},
        {"UPDATE card_effects SET target_filter = 'tapped' WHERE card_id = 46", "tapped on a spell"},
        {"UPDATE card_effects SET target_filter = 'you_control' WHERE card_id = 48", "controller on a card"},
        {"UPDATE card_effects SET target_filter = 'land' WHERE card_id = 43 AND position = 1", "on 'you'"},
    };
    const std::filesystem::path copy = std::filesystem::temp_directory_path() / "card_game_filter_test.db";
    for (const auto& [sql, reason] : cases) {
        std::filesystem::remove(copy);   // MinGW's copy_file can't overwrite
        std::filesystem::copy_file("cards.db", copy);
        sqlite3* db = nullptr;
        bool edited = sqlite3_open(copy.string().c_str(), &db) == SQLITE_OK &&
                      sqlite3_exec(db, sql, nullptr, nullptr, nullptr) == SQLITE_OK && sqlite3_changes(db) == 1;
        sqlite3_close(db);
        bool rejected = false;
        try {
            load_all_cards(copy.string());
        } catch (const std::runtime_error&) {
            rejected = true;
        }
        if (!edited || !rejected) std::cout << "  bad target_filter accepted: " << reason << "\n";
        CHECK(edited && rejected);
    }
    std::filesystem::remove(copy);
}
}

void run_target_filter_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Target filters\n";
    test_nonbasic_land(deck, all);
    test_spell_filter(deck, all);
    test_creature_filter(deck, all);
    test_graveyard_and_tapped_filters(deck, all);
    test_filter_matching();
    test_loader_rejects_bad_filters();
}
