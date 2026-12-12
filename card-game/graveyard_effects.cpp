#include "graveyard_effects.h"
#include "battle.h"
#include "zones.h"

namespace {
bool valid_player(int player) {
    return player == 0 || player == 1;
}

void exile_graveyard(Battle& b, int player) {
    auto& graveyard = b.players[player].graveyard;
    while (!graveyard.empty())
        if (!engine_detail::move_card(b, graveyard.back().id, {zone::exile})) break;
}
}

void engine_detail::apply_graveyard_effect(Battle& b, int controller, const effect& instruction,
                                           const target& selection) {
    if (instruction.action == effect_action::exile_graveyard) {
        if (valid_player(selection.player_index)) exile_graveyard(b, selection.player_index);
        return;
    }

    const auto location = locate_card(b, selection.graveyard_id);
    if (!location || location->area != zone::graveyard) return;

    const bool tapped = instruction.amount == 1;
    switch (instruction.action) {
        case effect_action::return_graveyard_to_battlefield:
            if (valid_player(controller))
                move_card(b, selection.graveyard_id, {zone::battlefield, controller, false, tapped});
            break;
        case effect_action::return_graveyard_to_owner_battlefield:
            move_card(b, selection.graveyard_id, {zone::battlefield, -1, false, tapped});
            break;
        case effect_action::return_graveyard_to_hand:
            move_card(b, selection.graveyard_id, {zone::hand});
            break;
        case effect_action::exile_graveyard_card:
            move_card(b, selection.graveyard_id, {zone::exile});
            break;
        case effect_action::graveyard_to_library_top:
            move_card(b, selection.graveyard_id, {zone::library});
            break;
        case effect_action::graveyard_to_library_bottom:
            move_card(b, selection.graveyard_id, {zone::library, -1, true});
            break;
        default:
            break;
    }
}
