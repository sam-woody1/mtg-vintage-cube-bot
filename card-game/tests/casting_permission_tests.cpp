#include "zone_test_support.h"

namespace {
int put_in_zone(Battle& b, int owner, const card& definition, zone destination) {
    const int index = put_in_hand(b, owner, definition);
    const auto object = engine_detail::move_card(b, b.players[owner].hand[index].id, {destination});
    if (!object) throw std::runtime_error("test setup: could not move card into the permission source");
    return *object;
}

void test_foreign_graveyard(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int grave = put_in_zone(b, 1, find_card(deck, "Lightning Bolt"), zone::graveyard);
    const int identity = b.players[1].graveyard.back().identity.id;
    const auto initial = cards_by_owner(b);

    CHECK(!cast_with_permission(b, 0, grave, {{1, -1}}));
    CHECK(grant_temporary_cast_permission(b, 0, grave));
    CHECK(!cast_from_graveyard(b, 0, grave, {{1, -1}}));
    CHECK(!cast_with_permission(b, 0, grave, {{1, -1}})); // Printed cost requires red mana.
    const auto options = temporary_cast_options(b, 0, grave);
    CHECK(options.size() == 1 && options.front().source_zone == zone::graveyard &&
          !options.front().alternate_cost);
    CHECK(temporary_cast_options(b, 1, grave).empty());
    CHECK(pass_priority(b, 0));
    b.players[1].mana.red = 1;
    CHECK(!cast_with_permission(b, 1, grave, {{0, -1}})); // Has mana and priority, but no grant.
    CHECK(b.players[1].mana.red == 1);
    CHECK(pass_priority(b, 1));
    b.players[0].mana.red = 1;
    CHECK(cast_with_permission(b, 0, grave, {{1, -1}}));
    if (b.priority.stack.empty()) return;
    const auto& spell = b.priority.stack.back();
    CHECK(spell.controller == 0 && spell.physical_card && spell.physical_card->owner == 1 &&
          spell.physical_card->id == identity && spell.id != grave);
    CHECK(b.players[0].mana.red == 0 && b.cast_permissions.empty());
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 17 && b.players[0].graveyard.empty());
    CHECK(b.players[1].graveyard.size() == 1 && b.players[1].graveyard.back().identity.id == identity &&
          b.players[1].graveyard.back().id != grave);
    CHECK(cards_by_owner(b) == initial);
}

void test_competing_exile_grants(const std::vector<card>& deck) {
    for (bool choose_explicitly : {false, true}) {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int exiled = put_in_zone(b, 1, find_card(deck, "Lightning Bolt"), zone::exile);
        const int identity = b.exile.back().identity.id;
        const auto initial = cards_by_owner(b);
        mana_cost alternate;
        alternate.generic_cost = 1;
        CHECK(grant_temporary_cast_permission(b, 0, exiled));
        CHECK(grant_temporary_cast_permission(b, 0, exiled, alternate, true));
        CHECK(grant_temporary_cast_permission(b, 1, exiled, alternate));
        const auto options = temporary_cast_options(b, 0, exiled);
        CHECK(options.size() == 2 && options[0].id != options[1].id && options[1].exile_on_leave_stack);
        if (options.size() != 2) continue;

        mana_pool exact;
        exact.colorless = 1;
        b.players[0].mana.colorless = 1;
        const int selected = choose_explicitly ? options[1].id : 0;
        CHECK(!cast_with_permission(b, 0, exiled, {{1, -1}}, exact, options[0].id));
        CHECK(!cast_with_permission(b, 0, exiled, {}, exact, selected));
        CHECK(b.players[0].mana.colorless == 1 && b.priority.stack.empty());
        CHECK(temporary_cast_options(b, 0, exiled).size() == 2);
        CHECK(cast_with_permission(b, 0, exiled, {{1, -1}}, exact, selected));
        CHECK(b.cast_permissions.empty() && b.players[0].mana.colorless == 0);
        CHECK(pass_pair(b));
        CHECK(b.players[1].life == 17 && b.players[1].graveyard.empty());
        CHECK(b.exile.size() == 1 && b.exile.back().identity.id == identity && b.exile.back().id != exiled);
        CHECK(cards_by_owner(b) == initial);
    }
}

void test_expiration_and_movement(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_step(b);
    const auto sorcery = [] {
        card definition;
        definition.types = {card_type::sorcery};
        definition.effects = {{effect_event::cast, effect_action::gain_life, 1, target_kind::you}};
        return definition;
    }();
    const int grave = put_in_zone(b, 0, sorcery, zone::graveyard);
    const int exiled = put_in_zone(b, 1, sorcery, zone::exile);
    const int land = put_in_zone(b, 0, find_card(deck, "Forest"), zone::graveyard);
    CHECK(!grant_temporary_cast_permission(b, 0, land));
    CHECK(!grant_temporary_cast_permission(b, 2, grave));
    CHECK(grant_temporary_cast_permission(b, 0, grave));
    CHECK(!cast_with_permission(b, 0, grave)); // Ordinary sorcery timing applies during upkeep.
    advance_to(b, turn_step::main1);
    CHECK(grant_temporary_cast_permission(b, 1, exiled));
    CHECK(pass_priority(b, 0));
    CHECK(!cast_with_permission(b, 1, exiled)); // Another player's main phase.
    CHECK(temporary_cast_options(b, 0, grave).size() == 1);

    const auto moved = engine_detail::move_card(b, grave, {zone::exile});
    CHECK(moved && temporary_cast_options(b, 0, grave).empty());
    if (!moved) return;
    const auto returned = engine_detail::move_card(b, *moved, {zone::graveyard});
    CHECK(returned && temporary_cast_options(b, 0, *returned).empty());
    CHECK(b.cast_permissions.size() == 1);
    advance_to(b, turn_step::cleanup);
    CHECK(b.step == turn_step::cleanup && b.cast_permissions.empty());
    CHECK(temporary_cast_options(b, 1, exiled).empty());
    advance_to(b, turn_step::main1);
    CHECK(b.active_player == 1 && !cast_with_permission(b, 1, exiled));
}

void test_printed_permission_is_separate(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int grave = put_in_zone(b, 0, find_card(all, "Emberline Echo"), zone::graveyard);
    CHECK(grant_temporary_cast_permission(b, 0, grave, mana_cost{}));
    CHECK(!cast_from_graveyard(b, 0, grave, {{1, -1}})); // Printed permission costs mana.
    CHECK(cast_with_permission(b, 0, grave, {{1, -1}}));
    CHECK(pass_pair(b));
    CHECK(b.players[0].graveyard.size() == 1 && b.exile.empty());
    if (b.players[0].graveyard.empty()) return;
    const int returned = b.players[0].graveyard.back().id;
    CHECK(!cast_with_permission(b, 0, returned, {{1, -1}})); // Fresh object lost the grant.
    b.players[0].mana.red = b.players[0].mana.colorless = 1;
    CHECK(cast_from_graveyard(b, 0, returned, {{1, -1}}));
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 16 && b.players[0].graveyard.empty() && b.exile.size() == 1);
}

void test_exiled_source_cannot_target_itself(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    card dispatch;
    dispatch.types = {card_type::instant};
    effect grant{effect_event::cast, effect_action::grant_temporary_cast, 0, target_kind::exile_card};
    grant.temporary_cast = temporary_cast_spec{mana_cost{}, false};
    dispatch.effects = {grant};
    const int source = put_in_zone(b, 0, dispatch, zone::exile);
    const int other = put_in_zone(b, 1, find_card(deck, "Lightning Bolt"), zone::exile);
    CHECK(grant_temporary_cast_permission(b, 0, source));
    CHECK(!cast_with_permission(b, 0, source, {{-1, -1, 0, 0, source}}));
    CHECK(b.priority.stack.empty() && b.exile.size() == 2 && b.cast_permissions.size() == 1);
    CHECK(cast_with_permission(b, 0, source, {{-1, -1, 0, 0, other}}));
    CHECK(pass_pair(b));
    CHECK(b.players[0].graveyard.size() == 1 && temporary_cast_options(b, 0, other).size() == 1);
    CHECK(cast_with_permission(b, 0, other, {{1, -1}}));
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 17 && b.exile.empty() && b.players[1].graveyard.size() == 1);
}
}

void run_casting_permission_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Temporary casting permissions, costs, and expiry\n";
    test_foreign_graveyard(deck);
    test_competing_exile_grants(deck);
    test_expiration_and_movement(deck);
    test_printed_permission_is_separate(deck, all);
    test_exiled_source_cannot_target_itself(deck);
}
