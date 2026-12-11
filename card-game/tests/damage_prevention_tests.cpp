#include "test_support.h"
#include "game_actions.h"

namespace {
void spells_and_life_loss(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto bolt = find_card(all, "Lightning Bolt");
    const auto screen = find_card(all, "Watchlight Screen");
    const auto lance = find_card(all, "Hardlight Lance");
    auto& player = b.players[0];
    player.mana.red = 2;
    player.mana.green = 1;
    CHECK(play_card(b, 0, put_in_hand(b, 0, bolt), {{1, -1}}));
    CHECK(pass_priority(b, 0));
    b.players[1].mana.green = 1;
    CHECK(play_card(b, 1, put_in_hand(b, 1, screen), {{1, -1}}));
    CHECK(pass_pair(b) && b.damage_prevention.size() == 1);
    CHECK(b.players[1].life == 20 && pass_pair(b));
    CHECK(b.players[1].life == 20 && b.priority.stack.empty());

    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, screen), {{0, -1}}));
    player.mana.red = 2;
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, lance), {{0, -1}}));
    CHECK(player.life == 18 && b.damage_prevention.back().remaining == 3);

    const int victim = put_on_battlefield(b, 1, find_card(all, "Grizzly Bear"));
    player.mana.black = 2;
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, find_card(all, "Infernal Grasp")), {{1, victim}}));
    CHECK(player.life == 16 && b.damage_prevention.back().remaining == 3);
    mark_damage(b, {0, -1}, 1);
    CHECK(player.life == 16 && b.damage_prevention.back().remaining == 2);
    advance_to(b, turn_step::cleanup);
    CHECK(b.damage_prevention.empty());
}

void competing_shields(const std::vector<card>& deck, const card& bolt) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    CHECK(add_damage_shield(b, {1}, 2, "Short shield"));
    CHECK(add_damage_shield(b, {1}, 4, "Long shield"));
    b.players[0].mana.red = 1;
    CHECK(play_card(b, 0, put_in_hand(b, 0, bolt), {{1, -1}}));
    CHECK(pass_pair(b));
    const auto choice = event_choice_for(b, 1);
    CHECK(choice && choice->kind == event_choice_kind::damage_prevention && choice->options.size() == 2);
    CHECK(!event_choice_for(b, 0) && priority_player(b) == -1);
    CHECK(b.players[1].life == 20 && b.priority.resolving && b.damage_prevention[0].remaining == 2);
    if (!choice) return;
    CHECK(!apply_game_action(b, {0, game_event_action{choice->id, 1}}));
    CHECK(!apply_game_action(b, {1, game_event_action{choice->id + 1, 1}}));
    CHECK(!apply_game_action(b, {1, game_event_action{choice->id, 1, {1}}}));
    CHECK(is_legal_game_action(b, {1, game_event_action{choice->id, 1}}));
    CHECK(apply_game_action(b, {1, game_event_action{choice->id, 1}}));
    CHECK(b.players[1].life == 20 && priority_player(b) == 0);
    CHECK(b.damage_prevention[0].remaining == 2 && b.damage_prevention[1].remaining == 1);
}

void split_combat_prevention(const std::vector<card>& deck, const std::vector<card>& all) {
    for (int block_deathtouch = 0; block_deathtouch < 2; ++block_deathtouch) {
        auto b = started_battle(deck);
        const int attacker = put_on_battlefield(b, 0, find_card(all, "Tusked Charger"));
        const int attacker_id = b.players[0].battlefield[attacker].id;
        const int blocker = put_on_battlefield(b, 1, find_card(all, "Grizzly Bear"));
        const int poison = put_on_battlefield(b, 1, find_card(all, "Mire Adder"));
        const int blocker_id = b.players[1].battlefield[blocker].id;
        const int poison_id = b.players[1].battlefield[poison].id;
        CHECK(add_damage_shield(b, {0, attacker_id}, 1, "Attacker shield"));
        advance_to(b, turn_step::declare_attackers);
        CHECK(declare_attackers(b, {attacker}));
        CHECK(pass_pair(b) && declare_blockers(b, {{blocker, attacker_id}, {poison, attacker_id}}));
        CHECK(pass_pair(b));
        CHECK(assign_combat_damage(b, 0, {{attacker_id, {{blocker_id, 2}, {poison_id, 3}}, 0}}));
        const auto choice = event_choice_for(b, 0);
        CHECK(choice && choice->kind == event_choice_kind::damage_distribution && choice->amount_to_distribute == 1);
        CHECK(priority_player(b) == -1 && current_decision(b).kind == decision_kind::game_event);
        CHECK(b.players[1].battlefield.size() == 2 && b.players[0].battlefield.front().damage_marked == 0);
        if (!choice || choice->options.size() != 2) continue;
        CHECK(choice->options[0].source_id == blocker_id && choice->options[1].source_id == poison_id);
        CHECK(!apply_game_action(b, {0, game_event_action{choice->id, 0, {0, 0}}}));
        CHECK(!apply_game_action(b, {0, game_event_action{choice->id, 0, {0, 2}}}));
        CHECK(apply_game_action(b, {0, game_event_action{choice->id, 0, {1 - block_deathtouch, block_deathtouch}}}));
        const auto* surviving = find_permanent(b, attacker_id);
        CHECK(block_deathtouch ? surviving && surviving->damage_marked == 2 : !surviving);
        CHECK(b.players[1].battlefield.empty() && priority_player(b) == 0);
    }
}

void combat_only_and_identity(const std::vector<card>& deck, const std::vector<card>& all) {
    auto b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto bear = find_card(all, "Grizzly Bear");
    const int id = b.players[0].battlefield[put_on_battlefield(b, 0, bear)].id;
    b.players[0].mana.green = 2;
    CHECK(cast_and_resolve(b, 0, put_in_hand(b, 0, find_card(all, "Cease the March"))));
    advance_to(b, turn_step::declare_attackers);
    CHECK(declare_attackers(b, {0}));
    CHECK(pass_pair(b) && declare_blockers(b, {}));
    CHECK(pass_pair(b) && b.players[1].life == 20);
    mark_damage(b, {1, -1}, 2);
    CHECK(b.players[1].life == 18);

    CHECK(add_damage_shield(b, {0, id}, 4, "Keep shield under new control"));
    CHECK(engine_detail::change_control(b, id, 1));
    mark_damage(b, {1, 0}, 2);
    const auto* moved = find_permanent(b, id);
    CHECK(moved && moved->damage_marked == 0 && b.damage_prevention.back().remaining == 2);
    const auto exiled = engine_detail::move_card(b, id, {zone::exile});
    CHECK(exiled && engine_detail::move_card(b, *exiled, {zone::battlefield}));
    mark_damage(b, {0, 0}, 1);
    CHECK(b.players[0].battlefield.front().damage_marked == 1);
}
}

void run_damage_prevention_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Damage prevention, simultaneous distribution, and source identity\n";
    spells_and_life_loss(deck, all);
    competing_shields(deck, find_card(all, "Lightning Bolt"));
    split_combat_prevention(deck, all);
    combat_only_and_identity(deck, all);
}
