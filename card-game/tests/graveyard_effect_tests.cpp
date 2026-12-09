#include "zone_test_support.h"

namespace {
card_instance put_in_graveyard(Battle& b, int owner, const card& definition) {
    const int index = put_in_hand(b, owner, definition);
    const int id = b.players[owner].hand[index].id;
    if (!engine_detail::move_card(b, id, {zone::graveyard}))
        throw std::runtime_error("Could not prepare a graveyard test card");
    return b.players[owner].graveyard.back();
}

target graveyard_target(int object_id) {
    return {-1, -1, 0, object_id};
}

card graveyard_test_spell(effect_action action, target_kind target, int amount = 0) {
    card definition;
    definition.types = {card_type::instant};
    definition.effects = {{effect_event::cast, action, amount, target}};
    return definition;
}

void test_catalog_return(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto land = put_in_graveyard(b, 1, find_card(deck, "Forest"));
    const auto creature = put_in_graveyard(b, 1, find_card(all, "Hearth Warden"));
    const int call = put_in_hand(b, 0, find_card(all, "Cairnkeeper's Call"));
    const auto initial = cards_by_owner(b);
    b.players[0].mana.black = 2;
    CHECK(!play_card(b, 0, call, {graveyard_target(land.id)}));
    CHECK(b.players[0].mana.black == 2 && b.priority.stack.empty());
    CHECK(play_card(b, 0, call, {graveyard_target(creature.id)}));
    CHECK(b.players[0].mana.black == 0);
    CHECK(b.players[0].battlefield.empty() && b.players[1].graveyard.size() == 2);
    CHECK(pass_pair(b));
    CHECK(b.players[0].battlefield.size() == 1 && b.players[1].battlefield.empty());
    if (b.players[0].battlefield.empty()) return;
    const auto& returned = b.players[0].battlefield.front();
    const int new_id = returned.id;
    CHECK(returned.identity.id == creature.identity.id && returned.identity.owner == 1);
    CHECK(returned.controller == 0 && returned.id != creature.id && !returned.tapped);
    CHECK(!engine_detail::locate_card(b, creature.id));
    CHECK(b.players[0].life == 20 && b.players[1].life == 20);
    CHECK(b.priority.stack.size() == 1 && b.priority.stack.back().kind == stack_entry_kind::trigger);
    CHECK(pass_pair(b));
    CHECK(b.players[0].life == 23 && b.players[1].life == 20);

    mark_damage(b, {0, 0}, 3);
    CHECK(check_state_based_actions(b));
    CHECK(!engine_detail::locate_card(b, new_id));
    CHECK(b.players[1].graveyard.size() == 2 &&
          b.players[1].graveyard.back().identity.id == creature.identity.id);
    CHECK(cards_by_owner(b) == initial);
}

void test_catalog_exile_response(const std::vector<card>& deck, const std::vector<card>& all, bool put_back) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto creature = put_in_graveyard(b, 1, find_card(all, "Hearth Warden"));
    const auto neighbor = put_in_graveyard(b, 1, find_card(deck, "Grizzly Bear"));
    const int call = put_in_hand(b, 0, find_card(all, "Cairnkeeper's Call"));
    const int seal = put_in_hand(b, 1, find_card(all, "Ashvault Seal"));
    const auto initial = cards_by_owner(b);
    b.players[0].mana.black = 2;
    b.players[1].mana.red = 1;
    CHECK(play_card(b, 0, call, {graveyard_target(creature.id)}));
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, seal, {graveyard_target(creature.id)}));
    CHECK(pass_pair(b));
    CHECK(b.priority.stack.size() == 1 && b.exile.size() == 1);
    if (b.exile.empty()) return;
    CHECK(b.exile.front().identity.id == creature.identity.id && b.exile.front().id != creature.id);
    if (put_back) {
        const auto graveyard_id = engine_detail::move_card(b, b.exile.front().id, {zone::graveyard});
        CHECK(graveyard_id && *graveyard_id != creature.id);
    }
    CHECK(pass_pair(b));
    CHECK(b.priority.stack.empty() && b.players[0].battlefield.empty());
    CHECK(b.players[0].life == 20 && b.players[1].life == 20);
    CHECK(!engine_detail::locate_card(b, creature.id));
    const auto neighbor_location = engine_detail::locate_card(b, neighbor.id);
    CHECK(neighbor_location && neighbor_location->area == zone::graveyard);
    if (put_back) {
        CHECK(b.exile.empty() && b.players[1].graveyard.size() == 3 &&
              b.players[1].graveyard.back().identity.id == creature.identity.id);
    } else {
        CHECK(b.exile.size() == 1 && b.players[1].graveyard.size() == 2);
    }
    CHECK(cards_by_owner(b) == initial);
}

void test_graveyard_destinations(const std::vector<card>& deck) {
    struct destination_case {
        effect_action action;
        zone destination;
        bool bottom = false;
    };
    const destination_case cases[] = {
        {effect_action::return_graveyard_to_battlefield, zone::battlefield},
        {effect_action::return_graveyard_to_owner_battlefield, zone::battlefield},
        {effect_action::return_graveyard_to_hand, zone::hand},
        {effect_action::exile_graveyard_card, zone::exile},
        {effect_action::graveyard_to_library_top, zone::library},
        {effect_action::graveyard_to_library_bottom, zone::library, true},
    };
    for (const auto& item : cases) {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const bool return_land = item.action == effect_action::return_graveyard_to_owner_battlefield;
        const auto object = put_in_graveyard(b, 1, find_card(deck, return_land ? "Forest" : "Grizzly Bear"));
        const auto filter = return_land ? target_kind::graveyard_permanent : target_kind::graveyard_creature;
        const auto spell = graveyard_test_spell(item.action, filter,
                                               item.destination == zone::battlefield ? 1 : 0);
        const int index = put_in_hand(b, 0, spell);
        const auto initial = cards_by_owner(b);
        CHECK(play_card(b, 0, index, {graveyard_target(object.id)}));
        CHECK(pass_pair(b));
        CHECK(!engine_detail::locate_card(b, object.id) && b.players[1].graveyard.empty());

        const auto& owner = b.players[1];
        const card_instance* result = nullptr;
        switch (item.destination) {
            case zone::battlefield: {
                const int controller = item.action == effect_action::return_graveyard_to_battlefield ? 0 : 1;
                const auto& field = b.players[controller].battlefield;
                CHECK(field.size() == 1 && field.front().tapped && field.front().controller == controller);
                if (!field.empty()) result = &field.front();
                break;
            }
            case zone::hand: result = &owner.hand.back(); break;
            case zone::exile:
                if (!b.exile.empty()) result = &b.exile.back();
                break;
            case zone::library: result = item.bottom ? &owner.library.front() : &owner.library.back(); break;
            default: break;
        }
        CHECK(result && result->identity.id == object.identity.id && result->identity.owner == 1 &&
              result->id != object.id);
        CHECK(cards_by_owner(b) == initial);
    }
}

void test_partially_illegal_graveyard_targets(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto bear = find_card(deck, "Grizzly Bear");
    const auto first = put_in_graveyard(b, 0, bear);
    const auto second = put_in_graveyard(b, 0, bear);
    auto spell = graveyard_test_spell(effect_action::return_graveyard_to_hand, target_kind::graveyard_card);
    spell.effects.push_back(spell.effects.front());
    const int return_spell = put_in_hand(b, 0, spell);
    const int seal = put_in_hand(b, 1, find_card(all, "Ashvault Seal"));
    const auto initial = cards_by_owner(b);
    b.players[1].mana.red = 1;
    CHECK(play_card(b, 0, return_spell, {graveyard_target(first.id), graveyard_target(second.id)}));
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, seal, {graveyard_target(first.id)}));
    CHECK(pass_pair(b));
    CHECK(pass_pair(b));
    CHECK(b.exile.size() == 1 && b.exile.back().identity.id == first.identity.id);
    CHECK(b.players[0].hand.back().identity.id == second.identity.id);
    CHECK(b.players[0].graveyard.size() == 1);
    CHECK(cards_by_owner(b) == initial);
}

void test_own_graveyard_rule_uses_controller(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto creature = find_card(deck, "Grizzly Bear");
    const auto other = put_in_graveyard(b, 0, creature);
    const auto yours = put_in_graveyard(b, 1, creature);
    const auto land = put_in_graveyard(b, 1, find_card(deck, "Forest"));
    const auto spell = graveyard_test_spell(effect_action::return_graveyard_to_hand,
                                           target_kind::own_graveyard_creature);
    const int index = put_in_hand(b, 1, spell);
    CHECK(pass_priority(b, 0));
    CHECK(!play_card(b, 1, index, {graveyard_target(other.id)}));
    CHECK(!play_card(b, 1, index, {graveyard_target(land.id)}));
    CHECK(play_card(b, 1, index, {graveyard_target(yours.id)}));
    CHECK(pass_pair(b));
    CHECK(b.players[1].hand.back().identity.id == yours.identity.id);
    CHECK(b.players[0].graveyard.size() == 1 && b.players[0].graveyard.front().id == other.id);

    const int second = put_in_hand(b, 1, graveyard_test_spell(effect_action::return_graveyard_to_hand,
                                                           target_kind::own_graveyard_card));
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, second, {graveyard_target(land.id)}));
    CHECK(pass_pair(b));
    CHECK(b.players[1].hand.back().identity.id == land.identity.id);
}

void test_mill_and_exile_graveyard(const std::vector<card>& deck) {
    const std::vector<card> short_deck(9, find_card(deck, "Forest"));
    Battle b = started_battle(short_deck);
    advance_to(b, turn_step::main1);
    const auto mill = graveyard_test_spell(effect_action::mill, target_kind::player, 5);
    const auto clear = graveyard_test_spell(effect_action::exile_graveyard, target_kind::opponent);
    const int mill_index = put_in_hand(b, 0, mill);
    put_in_hand(b, 0, clear);
    const auto initial = cards_by_owner(b);
    const auto before = b.players[1].library;
    CHECK(before.size() == 2);
    if (before.size() != 2) return;
    const auto rng = b.rng;
    CHECK(play_card(b, 0, mill_index, {{1, -1}}));
    CHECK(pass_pair(b));
    const auto& opponent = b.players[1];
    CHECK(opponent.library.empty() && !opponent.drew_from_empty && opponent.hand.size() == 7);
    CHECK(opponent.graveyard.size() == 2 && b.step == turn_step::main1 && b.rng == rng);
    if (opponent.graveyard.size() != 2) return;
    CHECK(opponent.graveyard[0].identity.id == before.back().identity.id);
    CHECK(opponent.graveyard[1].identity.id == before.front().identity.id);
    CHECK(opponent.graveyard[0].id != before.back().id && opponent.graveyard[1].id != before.front().id);
    CHECK(play_card(b, 0, mill_index));
    CHECK(pass_pair(b));
    CHECK(opponent.graveyard.empty() && b.players[0].graveyard.size() == 2 && b.exile.size() == 2);
    CHECK(cards_by_owner(b) == initial);
}
}

void run_graveyard_effect_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Graveyard moves, targets, and responses\n";
    test_catalog_return(deck, all);
    test_catalog_exile_response(deck, all, false);
    test_catalog_exile_response(deck, all, true);
    test_graveyard_destinations(deck);
    test_partially_illegal_graveyard_targets(deck, all);
    test_own_graveyard_rule_uses_controller(deck);
    test_mill_and_exile_graveyard(deck);
}
