#include "test_support.h"
#include "continuous_effects.h"
#include "game_actions.h"

namespace {
void moved_but_did_not_die(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    const auto keeper = find_card(all, "Soot Vault Keeper");
    const auto fire = find_card(all, "Funeral Ember");
    const auto hound = find_card(all, "Ashen Hound");
    const int first = b.players[1].battlefield[put_on_battlefield(b, 1, keeper)].id;
    const int second = b.players[1].battlefield[put_on_battlefield(b, 1, keeper)].id;
    const int watcher = b.players[1].battlefield[put_on_battlefield(b, 1, fire)].id;
    const int victim = b.players[0].battlefield[put_on_battlefield(b, 0, hound)].id;
    const auto identity = find_permanent(b, victim)->identity;

    for (int id : {first, second, watcher, victim}) find_permanent(b, id)->damage_marked = 4;
    engine_detail::grant_priority(b, 0);
    auto choice = zone_choice_for(b, 0);
    CHECK(choice && choice->kind == zone_choice_kind::order && choice->options.size() == 2);
    CHECK(!zone_choice_for(b, 1));
    CHECK(b.players[1].battlefield.size() == 3 && b.players[0].battlefield.size() == 1);
    CHECK(b.priority.pending.empty() && b.exile.empty());
    CHECK(choice && choose_zone_replacement(b, 0, choice->id, 1));
    CHECK(b.players[0].graveyard.empty() && b.exile.size() == 1);
    CHECK(b.exile.size() == 1 && b.exile.front().identity.id == identity.id &&
          b.exile.front().identity.owner == identity.owner && b.exile.front().id != victim);
    CHECK(!engine_detail::locate_card(b, victim) && b.players[1].graveyard.size() == 3);
    CHECK(trigger_choice_player(b) == 1 && b.priority.pending.size() == 2);
    CHECK(std::all_of(b.priority.pending.begin(), b.priority.pending.end(), [](const auto& entry) {
        return entry.event == effect_event::other_creature_dies;
    }));
    resolve_pending(b);
    CHECK(b.players[0].life == 18 && b.players[1].life == 20 && priority_player(b) == 0);
}

void observers_see_entries(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    const auto watcher = find_card(all, "Meadow Cartographer");
    const auto bear = find_card(all, "Grizzly Bear");
    const auto forest = find_card(all, "Forest");
    const int first = b.players[0].hand[put_in_hand(b, 0, watcher)].id;
    const int second = b.players[0].hand[put_in_hand(b, 0, bear)].id;
    const int third = b.players[0].hand[put_in_hand(b, 0, forest)].id;
    const int fourth = b.players[1].hand[put_in_hand(b, 1, forest)].id;
    engine_detail::move_cards_simultaneously(b, {{second, {zone::battlefield}}, {third, {zone::battlefield}},
                                                  {first, {zone::battlefield}}, {fourth, {zone::battlefield}}});
    CHECK(b.priority.pending.size() == 2);
    engine_detail::grant_priority(b, 0);
    resolve_pending(b);
    CHECK(b.players[0].life == 22 && b.players[1].life == 20);
    const int listener = b.players[0].battlefield.back().id;
    CHECK(add_continuous_effect(b, {listener, {}, {continuous_operation::remove_abilities}}));
    const int next = b.players[0].hand[put_in_hand(b, 0, forest)].id;
    CHECK(engine_detail::request_card_move(b, next, {zone::battlefield}));
    CHECK(b.priority.pending.empty());
}

void paused_return_and_stale_permission(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    auto spell = find_card(all, "Cairnkeeper's Call");
    spell.effects.push_back({effect_event::cast, effect_action::gain_life, 4, target_kind::you});
    const auto gatekeeper = find_card(all, "Rift Gatekeeper");
    put_on_battlefield(b, 1, gatekeeper);
    put_on_battlefield(b, 1, gatekeeper);
    const auto bear = find_card(all, "Grizzly Bear");
    const int hand = b.players[1].hand[put_in_hand(b, 1, bear)].id;
    const auto grave = engine_detail::move_card(b, hand, {zone::graveyard});
    CHECK(grave);
    if (!grave) return;
    CHECK(grant_temporary_cast_permission(b, 0, *grave));
    b.players[0].mana.black = 2;
    CHECK(play_card(b, 0, put_in_hand(b, 0, spell), {{-1, -1, 0, *grave}}));
    CHECK(pass_pair(b));
    const auto choice = zone_choice_for(b, 1);
    CHECK(choice && b.priority.resolving && b.players[0].life == 20);
    CHECK(choice && engine_detail::locate_card(b, *grave) && !temporary_cast_options(b, 0, *grave).empty());
    CHECK(!pass_priority(b, 0) && !pass_priority(b, 1));
    CHECK(choice && choose_zone_replacement(b, 1, choice->id, 0));
    CHECK(!b.priority.resolving && priority_player(b) == 0 && b.players[0].life == 24);
    CHECK(!engine_detail::locate_card(b, *grave) && temporary_cast_options(b, 0, *grave).empty());
    CHECK(b.exile.size() == 1 && b.exile.front().identity.owner == 1);
}

void pause_inside_search(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    auto land = find_card(all, "Thornwater Ford");
    land.supertypes = {card_supertype::basic};
    land.subtypes = {"Forest"};
    auto& library = b.players[0].library;
    library.push_back(engine_detail::make_card_instance(b, 0, land));
    const int moved = library.back().id;
    b.players[0].mana.green = 2;
    CHECK(play_card(b, 0, put_in_hand(b, 0, find_card(all, "Mossline Survey"))));
    CHECK(pass_pair(b));
    const auto search = library_search_for(b, 0);
    const auto before = b.rng;
    CHECK(search && choose_library_card(b, 0, search->request_id, moved));
    const auto replacement = zone_choice_for(b, 0);
    CHECK(replacement && !library_search_for(b, 0) && b.rng == before && library.back().id == moved);
    CHECK(replacement && choose_zone_replacement(b, 0, replacement->id, 0));
    CHECK(b.rng != before && !engine_detail::locate_card(b, moved));
    CHECK(b.players[0].life == 22 && priority_player(b) == 0);
    CHECK(b.players[0].battlefield.size() == 1 && b.players[0].battlefield.front().tapped);
}

void choice_order_across_players(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    const auto keeper = find_card(all, "Soot Vault Keeper");
    for (int player : {0, 1}) {
        put_on_battlefield(b, player, keeper);
        put_on_battlefield(b, player, keeper);
    }
    const int p0 = b.players[0].hand.front().id;
    const int p1 = b.players[1].hand.front().id;
    engine_detail::move_cards_simultaneously(b, {{p1, {zone::graveyard}}, {p0, {zone::graveyard}}});
    auto choice = zone_choice_for(b, 0);
    CHECK(choice && choice->options.size() == 2 && choose_zone_replacement(b, 0, choice->id, 0));
    choice = zone_choice_for(b, 1);
    CHECK(choice && choice->options.size() == 2 && b.exile.empty());
    CHECK(choice && choose_zone_replacement(b, 1, choice->id, 0));
    CHECK(b.exile.size() == 2 && b.players[0].graveyard.empty() && b.players[1].graveyard.empty());
}

void pause_mill_then_cleanup(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto keeper = find_card(all, "Soot Vault Keeper");
    put_on_battlefield(b, 1, keeper);
    put_on_battlefield(b, 1, keeper);
    auto ledger = find_card(all, "Ruin Ledger");
    ledger.effects.push_back({effect_event::activated, effect_action::gain_life, 1, target_kind::you});
    auto& player = b.players[0];
    const int id = player.battlefield[put_on_battlefield(b, 0, ledger)].id;
    const auto library_size = player.library.size();
    player.mana.green = 1;
    CHECK(activate_ability(b, 0, id, 1));
    CHECK(pass_pair(b));
    for (int i = 0; i < 2; ++i) {
        CHECK(player.library.size() == library_size && b.exile.empty() && player.life == 20);
        auto choice = zone_choice_for(b, 0);
        CHECK(choice && choose_zone_replacement(b, 0, choice->id, i));
    }
    CHECK(player.library.size() == library_size - 2 && b.exile.size() == 2 && player.life == 21);
    CHECK(priority_player(b) == 0 && b.priority.stack.empty());
    const int index = put_in_hand(b, 0, find_card(all, "Cinderbank Road"));
    advance_to(b, turn_step::cleanup);
    CHECK(discard_to_hand_size(b, {index}));
    const auto choice = zone_choice_for(b, 0);
    CHECK(choice && current_decision(b).kind == decision_kind::replacement && player.hand.size() == 8);
    CHECK(!apply_game_action(b, {-1, advance_action{}}));
    CHECK(choice && choose_zone_replacement(b, 0, choice->id, 0));
    CHECK(player.hand.size() == 7 && b.exile.size() == 3);
    CHECK(apply_game_action(b, {-1, advance_action{}}) && b.active_player == 1);
}
}

void run_zone_event_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Committed zone events, last known information, and resumed resolution\n";
    moved_but_did_not_die(deck, all);
    observers_see_entries(deck, all);
    paused_return_and_stale_permission(deck, all);
    pause_inside_search(deck, all);
    choice_order_across_players(deck, all);
    pause_mill_then_cleanup(deck, all);
}
