#include "test_support.h"
#include "continuous_effects.h"
#include "game_actions.h"

namespace {
void optional_entry(const std::vector<card>& deck, const card& ford, const card& bell) {
    for (int mode = 0; mode < 6; ++mode) {
        auto b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const bool forced = mode == 2 || mode == 3;
        if (forced) put_on_battlefield(b, 1, bell);
        if (mode == 4) b.players[0].life = 1;
        if (mode == 5) b.players[0].life = 2;
        const int before = b.players[0].life;
        const int index = put_in_hand(b, 0, ford);
        const int id = b.players[0].hand[index].id;
        CHECK(apply_game_action(b, {0, play_action{id}}));
        CHECK(b.players[0].lands_played_this_turn == 1);
        auto choice = zone_choice_for(b, 0);
        if (mode == 4) {
            CHECK(!choice && priority_player(b) == 0);
        } else {
            CHECK(choice && !zone_choice_for(b, 1));
            CHECK(engine_detail::locate_card(b, id).has_value());
            CHECK(b.players[0].battlefield.empty() && b.players[0].life == before);
            CHECK(priority_player(b) == -1 && current_decision(b).kind == decision_kind::replacement);
            CHECK(!pass_priority(b, 0));
            if (!choice) continue;
            CHECK(!apply_game_action(b, {0, replacement_action{choice->id + 1, 0}}));
            CHECK(!apply_game_action(b, {1, replacement_action{choice->id, 0}}));
            if (forced) {
                CHECK(choice->kind == zone_choice_kind::order && choice->options.size() == 2);
                const int select = mode == 2 ? 0 : 1;
                CHECK(apply_game_action(b, {0, replacement_action{choice->id, select}}));
                CHECK(!apply_game_action(b, {0, replacement_action{choice->id, 0}}));
                choice = zone_choice_for(b, 0);
            }
            CHECK(choice && choice->kind == zone_choice_kind::pay_life && choice->life_cost == 2);
            if (!choice) continue;
            CHECK(!is_legal_game_action(b, {0, replacement_action{choice->id, 2}}));
            CHECK(is_legal_game_action(b, {0, replacement_action{choice->id, mode == 1 ? 0 : 1}}));
            CHECK(b.players[0].life == before);
            CHECK(apply_game_action(b, {0, replacement_action{choice->id, mode == 1 ? 0 : 1}}));
        }
        CHECK(!engine_detail::locate_card(b, id));
        CHECK(b.players[0].battlefield.size() == 1);
        if (b.players[0].battlefield.empty()) continue;
        CHECK(b.players[0].battlefield.back().tapped == (forced || mode == 1 || mode == 4));
        CHECK(b.players[0].life == before - (mode == 1 || mode == 4 ? 0 : 2));
        CHECK(mode == 5 ? b.winner == 1 : priority_player(b) == 0);
    }
}

void prospective_entry(const std::vector<card>& deck, const card& ford, const card& bell,
                       const card& gatekeeper, const card& bear) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    b.players[0].mana.green = 3;
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, bell)));
    CHECK(b.players[0].battlefield.size() == 1 && !b.players[0].battlefield.front().tapped);
    put_on_battlefield(b, 1, gatekeeper);
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, bear)));
    CHECK(b.players[0].battlefield.size() == 2 && b.players[0].battlefield.back().tapped);
    continuous_effect turn_off{0, {}, {continuous_operation::remove_abilities}};
    CHECK(add_continuous_effect(b, turn_off));
    CHECK(play_card(b, 0, put_in_hand(b, 0, ford)));
    CHECK(zone_choice_player(b) == -1 && b.players[0].life == 20);
    CHECK(!b.players[0].battlefield.back().tapped);

    auto projection = started_battle(deck);
    put_on_battlefield(projection, 1, gatekeeper);
    continuous_effect animate{0, {}, {continuous_operation::add_type}};
    animate.filter.type = card_type::artifact;
    animate.change.type = card_type::creature;
    CHECK(add_continuous_effect(projection, animate));
    const int slot = put_in_hand(projection, 0, bell);
    const int object_id = projection.players[0].hand[slot].id;
    CHECK(engine_detail::request_card_move(projection, object_id, {zone::battlefield}));
    CHECK(projection.players[0].battlefield.empty() && projection.exile.size() == 1);
}

void simultaneous_life_budget(const std::vector<card>& deck, const card& ford) {
    auto b = started_battle(deck);
    b.players[0].life = 3;
    auto& hand = b.players[0].hand;
    const int first = hand[put_in_hand(b, 0, ford)].id;
    const int second = hand[put_in_hand(b, 0, ford)].id;
    engine_detail::move_cards_simultaneously(b, {{first, {zone::battlefield}}, {second, {zone::battlefield}}});
    const auto choice = zone_choice_for(b, 0);
    CHECK(choice && choose_zone_replacement(b, 0, choice->id, 1));
    CHECK(zone_choice_player(b) == -1 && b.players[0].life == 1);
    auto& field = b.players[0].battlefield;
    CHECK(field.size() == 2 && !field[0].tapped && field[1].tapped);
}

void replay_with_pending_choice(const card& ford) {
    const std::vector<card> lands(8, ford);
    const game_setup setup{{lands, lands}, 55, 1};
    std::vector<game_action> prefix{
        {1, keep_action{}}, {0, keep_action{}}, {-1, advance_action{}},
        {1, pass_action{}}, {0, pass_action{}}
    };
    Battle b;
    CHECK(!replay_game(b, setup, prefix) && !b.players[1].hand.empty());
    // Actions name cards by object ID: the same setup always gives the same IDs.
    const int land = b.players[1].hand.front().id;
    CHECK(!apply_game_action(b, {1, play_action{land + 1000}}));   // no such card
    prefix.push_back({1, play_action{land}});
    CHECK(!replay_game(b, setup, prefix));
    const auto choice = zone_choice_for(b, 1);
    CHECK(choice && choice->kind == zone_choice_kind::pay_life);
    if (!choice) return;
    prefix.push_back({1, replacement_action{choice->id + 1, 1}});
    CHECK(replay_game(b, setup, prefix) == prefix.size() - 1);
    CHECK(b.players[1].life == 20 && b.players[1].battlefield.empty());
    prefix.back() = {1, replacement_action{choice->id, 1}};
    CHECK(!replay_game(b, setup, prefix) && b.players[1].life == 18);
    CHECK(b.players[1].battlefield.size() == 1 && !b.players[1].battlefield.front().tapped);
}
}

void run_zone_replacement_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Zone replacements, entry projections, and player choices\n";
    const auto ford = find_card(all, "Thornwater Ford");
    const auto bell = find_card(all, "Drowsing Bell");
    optional_entry(deck, ford, bell);
    prospective_entry(deck, ford, bell, find_card(all, "Rift Gatekeeper"), find_card(all, "Grizzly Bear"));
    simultaneous_life_budget(deck, ford);
    replay_with_pending_choice(ford);
}
