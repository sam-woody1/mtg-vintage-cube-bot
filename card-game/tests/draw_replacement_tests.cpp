#include "test_support.h"
#include "game_actions.h"

namespace {
void before_an_empty_draw(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    auto& player = b.players[0];
    while (!player.library.empty())
        engine_detail::move_card(b, player.library.back().id, {zone::exile});
    player.mana.green = 3;
    player.mana.red = 1;
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, find_card(all, "Tonic Ration"))));
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, find_card(all, "Stillwater Edict")), {{0, -1}}));
    const auto draw = find_card(all, "Branched Memorandum");
    CHECK(play_card(b, 0, put_in_hand(b, 0, draw)));
    CHECK(pass_pair(b));
    const auto choice = event_choice_for(b, 0);
    CHECK(choice && choice->kind == event_choice_kind::draw_replacement && choice->options.size() == 2);
    CHECK(!event_choice_for(b, 1) && priority_player(b) == -1);
    CHECK(!player.drew_from_empty && player.life == 20 && b.priority.resolving);
    if (!choice) return;
    CHECK(!apply_game_action(b, {0, game_event_action{choice->id, 2}}));
    CHECK(!apply_game_action(b, {0, game_event_action{choice->id, 0, {1}}}));
    CHECK(apply_game_action(b, {0, game_event_action{choice->id, 0}}));
    CHECK(!player.drew_from_empty && player.life == 24 && b.timed_draw_rules.empty() && priority_player(b) == 0);
    player.mana.green = 2;
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, draw)));
    CHECK(player.drew_from_empty && b.winner == 1 && b.step == turn_step::game_over && player.life == 25);
}

void draw_step_and_cleanup(const std::vector<card>& deck) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::cleanup);
    advance_step(b);
    advance_to(b, turn_step::upkeep);
    CHECK(b.active_player == 1 && b.turn_number == 2);
    CHECK(replace_next_draw(b, 1, {draw_rule_kind::skip}, "Skip"));
    CHECK(replace_next_draw(b, 1, {draw_rule_kind::gain_life, 2}, "Vigor"));
    const auto library_size = b.players[1].library.size();
    CHECK(pass_pair(b) && b.step == turn_step::draw);
    const auto choice = event_choice_for(b, 1);
    CHECK(choice && !b.priority.resolving && !pass_priority(b, 1));
    CHECK(choice && choose_game_event(b, 1, choice->id, 1));
    CHECK(priority_player(b) == 1 && b.players[1].library.size() == library_size && b.players[1].life == 22);
    CHECK(b.timed_draw_rules.size() == 1);
    advance_to(b, turn_step::cleanup);
    CHECK(b.timed_draw_rules.empty());
}

void replacement_history(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto echo = find_card(all, "Echo Reservoir");
    put_on_battlefield(b, 0, echo);
    put_on_battlefield(b, 0, echo);
    const auto count = b.players[0].library.size();
    b.players[0].mana.green = 2;
    CHECK(play_card(b, 0, put_in_hand(b, 0, find_card(all, "Branched Memorandum"))));
    CHECK(pass_pair(b));
    for (int draw = 0; draw < 2; ++draw) {
        const auto choice = event_choice_for(b, 0);
        CHECK(choice && choice->options.size() == 2 && b.players[0].library.size() == count - 4 * draw);
        CHECK(choice && choose_game_event(b, 0, choice->id, draw));
    }
    CHECK(b.players[0].library.size() == count - 8 && b.players[0].life == 21 && !b.pending_draws);

    auto conditional = echo;
    conditional.draw_replacements.front().only_empty_hand = true;
    auto projected = started_battle(deck);
    auto& drawing = projected.players[0];
    while (!drawing.hand.empty())
        engine_detail::move_card(projected, drawing.hand.back().id, {zone::library});
    put_on_battlefield(projected, 0, conditional);
    put_on_battlefield(projected, 0, conditional);
    engine_detail::draw_cards(projected, 0, 1);
    const auto choice = event_choice_for(projected, 0);
    CHECK(choice && choose_game_event(projected, 0, choice->id, 0));
    CHECK(drawing.hand.size() == 3 && !projected.pending_draws);
}

void optional_graveyard_replacement(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto compass = find_card(all, "Silt Compass");
    auto& player = b.players[0];
    const int object = player.hand[put_in_hand(b, 0, compass)].id;
    const auto grave = engine_detail::move_card(b, object, {zone::graveyard});
    CHECK(grave);
    if (!grave) return;
    const int physical = player.graveyard.back().identity.id;
    const auto keeper = find_card(all, "Soot Vault Keeper");
    put_on_battlefield(b, 1, keeper);
    put_on_battlefield(b, 1, keeper);
    b.players[0].mana.green = 2;
    const auto library = player.library.size();
    CHECK(play_card(b, 0, put_in_hand(b, 0, find_card(all, "Branched Memorandum"))));
    CHECK(pass_pair(b));
    auto event = event_choice_for(b, 0);
    CHECK(event && event->options.size() == 2 && event->options.front().source_id == *grave);
    CHECK(event && choose_game_event(b, 0, event->id, 0));
    for (int i = 0; i < 2; ++i) {
        auto zone = zone_choice_for(b, 0);
        CHECK(zone && !event_choice_for(b, 0) && b.pending_draws && b.priority.resolving);
        CHECK(player.library.size() == library && player.life == 20);
        CHECK(zone && choose_zone_replacement(b, 0, zone->id, 0));
    }
    CHECK(!b.pending_draws && !b.priority.resolving && priority_player(b) == -1);
    CHECK(player.library.size() == library - 3 && b.exile.size() == 2 && player.life == 21);
    const auto spell_exit = zone_choice_for(b, 0);
    CHECK(spell_exit && spell_exit->moving_card_name == "Branched Memorandum");
    CHECK(spell_exit && choose_zone_replacement(b, 0, spell_exit->id, 0));
    CHECK(priority_player(b) == 0 && b.exile.size() == 3 && player.graveyard.empty());
    CHECK(!engine_detail::locate_card(b, *grave));

    const auto returned = std::find_if(player.hand.begin(), player.hand.end(), [physical](const auto& card) {
        return card.identity.id == physical;
    });
    CHECK(returned != player.hand.end() && player.hand.size() >= 2 && returned == player.hand.end() - 2);
    if (returned == player.hand.end()) return;
    CHECK(engine_detail::request_card_move(b, returned->id, {zone::graveyard}));
    const auto departure = zone_choice_for(b, 0);
    CHECK(departure && choose_zone_replacement(b, 0, departure->id, 0));
    CHECK(b.exile.size() == 4);
}

void declining_or_ineligible(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    auto& p = b.players[0];
    const int compass = p.hand[put_in_hand(b, 0, find_card(all, "Silt Compass"))].id;
    const auto grave = engine_detail::move_card(b, compass, {zone::graveyard});
    CHECK(grave);
    engine_detail::draw_cards(b, 0, 2);
    auto choice = event_choice_for(b, 0);
    CHECK(choice && choose_game_event(b, 0, choice->id, 1));
    auto next = event_choice_for(b, 0);
    CHECK(next && choice && next->id != choice->id && next->options.front().source_id == grave);
    CHECK(next && choose_game_event(b, 0, next->id, 1));
    CHECK(!event_choice_for(b, 0) && p.hand.size() == 9);
    while (p.library.size() > 1)
        engine_detail::move_card(b, p.library.back().id, {zone::exile});
    engine_detail::draw_cards(b, 0, 2);
    CHECK(!event_choice_for(b, 0) && p.drew_from_empty && p.hand.size() == 10);
}

void replacing_a_draw_exposes_the_next_choice(const std::vector<card>& deck,
                                              const std::vector<card>& all) {
    auto b = started_battle(deck);
    auto& player = b.players[0];
    const auto compass = find_card(all, "Silt Compass");
    const int in_hand = player.hand[put_in_hand(b, 0, compass)].id;
    CHECK(engine_detail::move_card(b, in_hand, {zone::graveyard}));
    const int oldest = player.graveyard.back().id;
    player.library.push_back(engine_detail::make_card_instance(b, 0, compass));
    const int milled = player.library.back().identity.id;
    const auto library_size = player.library.size();
    engine_detail::draw_cards(b, 0, 2);
    auto choice = event_choice_for(b, 0);
    CHECK(choice && choice->options.front().source_id == oldest && choose_game_event(b, 0, choice->id, 0));
    choice = event_choice_for(b, 0);
    CHECK(choice && choice->options.front().source_id != oldest);
    CHECK(choice && choose_game_event(b, 0, choice->id, 0));
    CHECK(!b.pending_draws && player.hand.back().identity.id == milled && player.library.size() == library_size - 4);
}

void empty_library_win_stops_resolution(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    put_on_battlefield(b, 0, find_card(all, "Final Index"));
    auto& player = b.players[0];
    while (player.library.size() > 1)
        engine_detail::move_card(b, player.library.back().id, {zone::exile});
    player.mana.green = 2;
    const int slot = put_in_hand(b, 0, find_card(all, "Branched Memorandum"));
    CHECK(play_card(b, 0, slot) && pass_pair(b));
    CHECK(b.winner == 0 && b.step == turn_step::game_over && !player.drew_from_empty);
    CHECK(player.life == 20 && b.priority.stack.size() == 1 && b.priority.recipient == -1);
    CHECK(!b.pending_draws && !b.priority.resolving && player.library.empty());
}
}

void run_draw_replacement_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Draw replacement choices, ancestry, and nested zone movement\n";
    before_an_empty_draw(deck, all);
    draw_step_and_cleanup(deck);
    replacement_history(deck, all);
    optional_graveyard_replacement(deck, all);
    declining_or_ineligible(deck, all);
    replacing_a_draw_exposes_the_next_choice(deck, all);
    empty_library_win_stops_resolution(deck, all);
}
