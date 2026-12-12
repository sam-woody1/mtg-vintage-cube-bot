// Engine tests for tokens (Stage 3 part 3): token definitions, color indicators, creating
// tokens, tokens ceasing to exist off the battlefield, and the token / nontoken filter terms.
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

void test_deck_rejects_tokens() {
    const std::filesystem::path copy = "cards.token-deck-test.db";
    std::filesystem::remove(copy);
    std::filesystem::copy_file("cards.db", copy);
    sqlite3* db = nullptr;
    const bool edited = sqlite3_open(copy.string().c_str(), &db) == SQLITE_OK &&
                        sqlite3_exec(db, "INSERT INTO decks_cards VALUES (1, 109, 1)", nullptr, nullptr, nullptr) == SQLITE_OK;
    sqlite3_close(db);
    bool rejected = false;
    try {
        load_deck(copy.string(), "Red Green Starter");
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    std::filesystem::remove(copy);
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
    test_deck_rejects_tokens();
    test_rejected_rows();
}
