#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "zone_test_support.h"

namespace {
int add_to_zone(Battle& b, int owner, const card& definition, zone area) {
    const int index = put_in_hand(b, owner, definition);
    const auto id = engine_detail::move_card(b, b.players[owner].hand[index].id, {area});
    if (!id) throw std::runtime_error("Could not set up effect catalog test card");
    return *id;
}

void test_catalog_permission(const std::vector<card>& deck, const card& permission_spell, zone area) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int bolt = add_to_zone(b, 1, find_card(deck, "Lightning Bolt"), area);
    const bool from_exile = area == zone::exile;
    const int physical = from_exile ? b.exile.back().identity.id : b.players[1].graveyard.back().identity.id;
    const int spell = put_in_hand(b, 0, permission_spell);
    b.players[0].mana.red = from_exile ? 0 : 2;
    b.players[0].mana.green = b.players[0].mana.colorless = from_exile ? 1 : 0;
    const auto initial = cards_by_owner(b);

    CHECK(!cast_with_permission(b, 0, bolt, {{1, -1}}));
    const target selection = from_exile ? target{-1, -1, 0, 0, bolt} : target{-1, -1, 0, bolt};
    CHECK(play_card(b, 0, spell, {selection}));
    CHECK(temporary_cast_options(b, 0, bolt).empty());
    CHECK(pass_pair(b));
    const auto grants = temporary_cast_options(b, 0, bolt);
    CHECK(grants.size() == 1);
    if (grants.size() != 1) return;
    CHECK(grants.front().alternate_cost.has_value() == from_exile);
    if (from_exile) CHECK(grants.front().alternate_cost && grants.front().alternate_cost->generic_cost == 1);
    CHECK(temporary_cast_options(b, 1, bolt).empty());
    CHECK(cast_with_permission(b, 0, bolt, {{1, -1}}));
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 17 && b.players[0].mana.total() == 0);
    const auto& final_zone = from_exile ? b.exile : b.players[1].graveyard;
    CHECK(final_zone.size() == 1 && final_zone.back().identity.id == physical && final_zone.back().id != bolt);
    if (!final_zone.empty()) CHECK(temporary_cast_options(b, 0, final_zone.back().id).empty());
    CHECK(!engine_detail::locate_card(b, bolt) && cards_by_owner(b) == initial);
}

void test_catalog_removal_response(const std::vector<card>& deck, const card& note, const card& seal) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int bolt = add_to_zone(b, 1, find_card(deck, "Lightning Bolt"), zone::graveyard);
    const int note_index = put_in_hand(b, 0, note);
    const int seal_index = put_in_hand(b, 1, seal);
    b.players[0].mana.red = b.players[1].mana.red = 1;

    CHECK(play_card(b, 0, note_index, {{-1, -1, 0, bolt}}));
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, seal_index, {{-1, -1, 0, bolt}}));
    CHECK(pass_pair(b));
    CHECK(b.exile.size() == 1);
    if (b.exile.empty()) return;
    const auto returned = engine_detail::move_card(b, b.exile.back().id, {zone::graveyard});
    CHECK(returned && *returned != bolt);
    CHECK(pass_pair(b));
    if (returned) CHECK(temporary_cast_options(b, 0, *returned).empty());
    CHECK(b.priority.stack.empty() && !engine_detail::locate_card(b, bolt));
}

void test_catalog_layers(const std::vector<card>& deck, const card& weave, const card& mandate, const card& ledger) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int object = put_on_battlefield(b, 0, ledger);
    const int id = b.players[0].battlefield[object].id;
    const int weave_index = put_in_hand(b, 0, weave);
    const int mandate_index = put_in_hand(b, 0, mandate);
    b.players[0].mana.green = 1;
    b.players[0].mana.colorless = 3;
    const target chosen{0, object};
    CHECK(play_card(b, 0, weave_index, {chosen, chosen, chosen}) && pass_pair(b));
    auto* permanent = find_permanent(b, id);
    CHECK(permanent);
    if (!permanent) return;
    const auto animated = current_characteristics(b, *permanent);
    CHECK(animated.has_type(card_type::artifact) && animated.has_type(card_type::creature));
    CHECK(animated.colors == color_bit(card_color::green));
    CHECK(animated.stats.power == 3 && animated.stats.toughness == 2);

    const int adjusted_slot = mandate_index - 1; // the earlier spell has left the hand
    CHECK(play_card(b, 0, adjusted_slot, {chosen}) && pass_pair(b));
    CHECK(!has_printed_abilities(b, *permanent) && current_has_type(b, *permanent, card_type::creature));
    CHECK(!activate_ability(b, 0, id, 1));
    CHECK(!permanent->tapped && b.players[0].mana.colorless == 1);
    advance_to(b, turn_step::untap);
    permanent = find_permanent(b, id);
    CHECK(permanent && !current_has_type(b, *permanent, card_type::creature) &&
          has_printed_abilities(b, *permanent));
}

void test_layer_change_invalidates_target(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int index = put_on_battlefield(b, 1, find_card(deck, "Grizzly Bear"));
    const int id = b.players[1].battlefield[index].id;
    card removal;
    removal.types = {card_type::instant};
    removal.effects = {{effect_event::cast, effect_action::destroy, 0, target_kind::creature},
                       {effect_event::cast, effect_action::gain_life, 2, target_kind::you}};
    card change;
    change.types = {card_type::instant};
    effect instruction{effect_event::cast, effect_action::apply_continuous, 0, target_kind::permanent};
    instruction.continuous = continuous_change{continuous_operation::set_type, card_type::artifact};
    change.effects = {instruction};
    CHECK(play_card(b, 0, put_in_hand(b, 0, removal), {{1, index}}));
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, put_in_hand(b, 1, change), {{1, index}}));
    CHECK(pass_pair(b));
    const auto* object = find_permanent(b, id);
    CHECK(object && current_has_type(b, *object, card_type::artifact) &&
          !current_has_type(b, *object, card_type::creature));
    CHECK(pass_pair(b));
    CHECK(find_permanent(b, id) && b.players[0].life == 20 && b.priority.stack.empty());
}
}

void run_effects_catalog_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "SQL zone-casting permissions and continuous effects\n";
    CHECK(load_deck("cards.db", "Effects Demonstration").size() == 40);
    const auto note = find_card(all, "Cinder Archive Note");
    test_catalog_permission(deck, note, zone::graveyard);
    test_catalog_permission(deck, find_card(all, "Vault Dispatch"), zone::exile);
    test_catalog_removal_response(deck, note, find_card(all, "Ashvault Seal"));
    test_catalog_layers(deck, find_card(all, "Tinbody Weave"), find_card(all, "Quiet Mandate"), find_card(all, "Ruin Ledger"));
    test_layer_change_invalidates_target(deck);
}
