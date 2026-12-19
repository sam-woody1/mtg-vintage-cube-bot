// Engine tests for tokens (Stage 3 part 3): token definitions, color indicators, creating
// tokens, tokens ceasing to exist off the battlefield, the token / nontoken filter terms, and
// the entering replacements tokens meet.
// Fixture cards 109 (Squire, a token) and 110 (Call the Squires).
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "sqlite3.h"
#include "zones.h"
#include "test_support.h"

#include <filesystem>

namespace {
std::vector<int> squires(const Battle& b, int player) {
    std::vector<int> ids;
    for (const auto& object : b.players[player].battlefield)
        if (object.source->card_name == "Squire") ids.push_back(object.id);
    return ids;
}

void test_definitions(const std::vector<card>& all) {
    const card squire = find_card(all, "Squire");
    CHECK(squire.token && squire.color_indicator == static_cast<color_mask>(card_color::white));
    CHECK(printed_colors(squire) == static_cast<color_mask>(card_color::white));
    const card call = find_card(all, "Call the Squires");
    CHECK(!call.token && call.effects.size() == 1 && call.effects[0].token &&
          call.effects[0].token->card_name == "Squire" && call.effects[0].token->token);
}

void test_casting(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto before = b.players[0].battlefield.size();
    const int index = put_in_hand(b, 0, find_card(all, "Call the Squires"));
    b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
    CHECK(play_card(b, 0, index, {}) && pass_pair(b));
    const auto made = squires(b, 0);
    CHECK(made.size() == 2 && b.players[0].battlefield.size() == before + 2 && squires(b, 1).empty());
    for (int id : made) {
        const permanent* token = find_permanent(b, id);
        CHECK(token && token->controller == 0 && token->identity.owner == 0 && token->summoning_sick &&
              !token->tapped && token->entered_turn == b.turn_number);
        CHECK(token && current_characteristics(b, *token).colors == static_cast<color_mask>(card_color::white) &&
              current_power(b, *token) == 1 && current_toughness(b, *token) == 1);
    }
    CHECK(made.size() == 2 && made[0] != made[1]);
    // Tokens enter the battlefield: each one raises an enters event.
    Battle c = started_battle(deck);
    advance_to(c, turn_step::main1);
    put_on_battlefield(c, 0, find_card(all, "Meadow Cartographer"));
    const int life = c.players[0].life;
    engine_detail::create_tokens(c, 0, card_ref(find_card(all, "Squire")), 2);
    engine_detail::grant_priority(c, 0);
    resolve_pending(c);
    CHECK(c.players[0].life == life + 2);
    // A token whose definition enters with counters gets them.
    card counted = find_card(all, "Squire");
    counted.entering_counters = {{"+1/+1", 2}};
    const int big = engine_detail::create_tokens(c, 0, card_ref(counted), 1).front();
    CHECK(find_permanent(c, big)->counter_count("+1/+1") == 2 && current_power(c, *find_permanent(c, big)) == 3);
    // The spell went to the graveyard; the tokens didn't.
    CHECK(b.players[0].graveyard.size() == 1 && b.players[0].graveyard[0].source->card_name == "Call the Squires");
}

void test_ceasing_to_exist(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const card_ref squire(find_card(all, "Squire"));
    auto made = engine_detail::create_tokens(b, 1, squire, 4);
    CHECK(made.size() == 4 && squires(b, 1).size() == 4);
    // A token that dies goes to the graveyard, then ceases to exist (rule 704.5d)...
    engine_detail::move_battlefield_to_graveyard(b, {made[0]});
    CHECK(b.players[1].graveyard.size() == 1);
    engine_detail::grant_priority(b, 0);
    CHECK(b.players[1].graveyard.empty() && squires(b, 1).size() == 3);
    // ... as does one returned to hand, exiled or put into a library.
    const auto hand = b.players[1].hand.size();
    const auto library = b.players[1].library.size();
    engine_detail::move_card(b, made[1], {zone::hand});
    engine_detail::move_card(b, made[2], {zone::exile});
    engine_detail::move_card(b, made[3], {zone::library});
    CHECK(b.players[1].hand.size() == hand + 1 && b.exile.size() == 1);
    engine_detail::grant_priority(b, 0);
    CHECK(b.players[1].hand.size() == hand && b.exile.empty() && b.players[1].library.size() == library &&
          squires(b, 1).empty());
    // Ordinary cards stay where they went.
    const int bear = b.players[0].battlefield[put_on_battlefield(b, 0, find_card(all, "Grizzly Bear"))].id;
    engine_detail::move_battlefield_to_graveyard(b, {bear});
    engine_detail::grant_priority(b, 0);
    CHECK(b.players[0].graveyard.size() == 1);
    // Only a token definition makes tokens.
    CHECK(engine_detail::create_tokens(b, 0, card_ref(find_card(all, "Grizzly Bear")), 1).empty());
    CHECK(engine_detail::create_tokens(b, 2, squire, 1).empty() && engine_detail::create_tokens(b, 0, squire, 0).empty());
}

void test_filters(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int token = engine_detail::create_tokens(b, 0, card_ref(find_card(all, "Squire")), 1).front();
    const int bear = b.players[0].battlefield[put_on_battlefield(b, 0, find_card(all, "Grizzly Bear"))].id;
    target_filter tokens;
    tokens.alternatives.push_back({});
    tokens.alternatives.back().token = true;
    target_filter nontokens = tokens;
    nontokens.alternatives.back().token = false;
    const auto subject = [&](int id) { return permanent_filter_subject(b, *find_permanent(b, id)); };
    CHECK(matches_filter(tokens, subject(token), 0) && !matches_filter(tokens, subject(bear), 0));
    CHECK(!matches_filter(nontokens, subject(token), 0) && matches_filter(nontokens, subject(bear), 0));
    // A token's color indicator counts for color filters.
    target_filter white;
    white.alternatives.push_back({});
    white.alternatives.back().colors = static_cast<color_mask>(card_color::white);
    CHECK(matches_filter(white, subject(token), 0) && !matches_filter(white, subject(bear), 0));
}

// Replacement effects that modify how a permanent enters apply to tokens too (rules 614.1c,
// 614.12): a token is created onto the battlefield, so "permanents enter tapped" and its own
// "enters tapped" clauses apply. Fixtures 31 (Drowsing Bell), 32 (Rift Gatekeeper), Forest.
bool token_tapped(Battle& b, int controller, const card& definition) {
    const auto made = engine_detail::create_tokens(b, controller, card_ref(definition), 1);
    const permanent* token = made.size() == 1 ? find_permanent(b, made.front()) : nullptr;
    CHECK(token != nullptr);
    return token && token->tapped;
}

Battle empty_main_phase(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    b.players[0].battlefield.clear();
    b.players[1].battlefield.clear();
    return b;
}

void test_entering_replacements(const std::vector<card>& deck, const std::vector<card>& all) {
    const card squire = find_card(all, "Squire");
    const card bell = find_card(all, "Drowsing Bell");
    // "Permanents enter tapped", from either player's battlefield.
    for (int holder = 0; holder < 2; ++holder) {
        Battle b = empty_main_phase(deck);
        CHECK(!token_tapped(b, 0, squire));
        put_on_battlefield(b, holder, bell);
        CHECK(token_tapped(b, 0, squire) && token_tapped(b, 1, squire));
        // Without its abilities, the Bell taps nothing.
        CHECK(add_continuous_effect(b, {0, {}, {continuous_operation::remove_abilities}}));
        CHECK(!token_tapped(b, 0, squire));
    }
    {   // Tokens created at once don't see each other's statics; later ones do (rule 614.12).
        Battle b = empty_main_phase(deck);
        card chiming = squire;
        chiming.zone_replacements = {{zone_replacement_kind::permanents_enter_tapped}};
        const auto made = engine_detail::create_tokens(b, 0, card_ref(chiming), 2);
        CHECK(made.size() == 2 && !b.players[0].battlefield[0].tapped && !b.players[0].battlefield[1].tapped);
        CHECK(token_tapped(b, 1, squire));
        // An effect that already says "enters tapped" still does.
        b.players[1].battlefield.clear();
        b.players[0].battlefield.clear();
        CHECK(engine_detail::create_tokens(b, 0, card_ref(squire), 1, true).size() == 1 &&
              b.players[0].battlefield.back().tapped);
    }
    {   // The token's own "this enters tapped", unless it would enter without its abilities.
        Battle b = empty_main_phase(deck);
        card sleepy = squire;
        sleepy.zone_replacements = {{zone_replacement_kind::enter_tapped}};
        CHECK(token_tapped(b, 0, sleepy) && !token_tapped(b, 0, squire));
        CHECK(add_continuous_effect(b, {0, {}, {continuous_operation::remove_abilities}}));
        CHECK(!token_tapped(b, 0, sleepy));
    }
    {   // Its own conditional clauses, judged for the token's controller.
        Battle b = empty_main_phase(deck);
        const card forest = find_card(all, "Forest");
        card basic_check = squire;
        basic_check.zone_replacements = {{zone_replacement_kind::enter_tapped_unless_control_basic}};
        card fast = squire;
        fast.zone_replacements = {{zone_replacement_kind::enter_tapped_unless_two_or_fewer_other_lands}};
        card early = squire;
        early.zone_replacements = {{zone_replacement_kind::enter_tapped_unless_first_three_turns}};
        CHECK(token_tapped(b, 0, basic_check));
        put_on_battlefield(b, 1, forest);
        CHECK(token_tapped(b, 0, basic_check) && !token_tapped(b, 1, basic_check));
        put_on_battlefield(b, 0, forest);
        put_on_battlefield(b, 0, forest);
        CHECK(!token_tapped(b, 0, basic_check) && !token_tapped(b, 0, fast));
        put_on_battlefield(b, 0, forest);
        CHECK(token_tapped(b, 0, fast) && !token_tapped(b, 1, fast));
        b.players[0].turns_started = 3;
        b.players[1].turns_started = 1;
        CHECK(b.active_player == 0 && !token_tapped(b, 0, early) && token_tapped(b, 1, early));
        b.players[0].turns_started = 4;
        CHECK(token_tapped(b, 0, early));
    }
    {   // "A nontoken creature put onto the battlefield without being cast": tokens still enter.
        Battle b = empty_main_phase(deck);
        put_on_battlefield(b, 1, find_card(all, "Rift Gatekeeper"));
        const auto made = engine_detail::create_tokens(b, 0, card_ref(squire), 1);
        CHECK(made.size() == 1 && find_permanent(b, made.front()) && !find_permanent(b, made.front())->tapped &&
              b.exile.empty());
    }
}

void test_deck_rejects_tokens() {
    const std::string copy = scratch_database("token-deck-test");
    CHECK(!copy.empty());
    sqlite3* db = nullptr;
    const bool edited = !copy.empty() && sqlite3_open(copy.c_str(), &db) == SQLITE_OK &&
                        sqlite3_exec(db, "INSERT INTO decks_cards VALUES (1, 109, 1)", nullptr, nullptr, nullptr) == SQLITE_OK;
    sqlite3_close(db);
    bool rejected = false;
    try {
        load_deck(copy, "Red Green Starter");
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    remove_scratch_database(copy);
    CHECK(edited && rejected);
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET token_card_id = NULL WHERE card_id = 110", "create_token without a token"},
        {"UPDATE card_effects SET token_card_id = 1 WHERE card_id = 110", "a token_card_id that isn't a token"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 110", "no tokens"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 110", "a creature creating tokens"},
        {"UPDATE card_effects SET token_card_id = 109 WHERE card_id = 5", "token_card_id on gain_life"},
        {"UPDATE cards SET mana_cost = '{W}' WHERE id = 109", "a token with a mana cost"},
        {"UPDATE card_types SET type = 'Sorcery' WHERE card_id = 109", "a sorcery token"},
        {"UPDATE token_cards SET colors = 'X' WHERE card_id = 109", "a bad color letter"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, token_card_id) "
         "VALUES (109, 1, 'enters', 'create_token', 1, 'you', 109)", "a token creating itself"},
        {"INSERT INTO card_zone_replacements (card_id, position, kind, life) "
         "VALUES (109, 1, 'pay_life_or_enter_tapped', 2)", "a token paying life as it enters"},
    };
    expect_rejected_rows(cases, "token rows");
}
}

void run_token_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Tokens\n";
    test_definitions(all);
    test_casting(deck, all);
    test_ceasing_to_exist(deck, all);
    test_filters(deck, all);
    test_entering_replacements(deck, all);
    test_deck_rejects_tokens();
    test_rejected_rows();
}
