#include "graveyard_effects.h"
#include "battle.h"
#include "rng.h"
#include "zones.h"

namespace {
bool valid_player(int player) {
    return player == 0 || player == 1;
}

void exile_graveyard(Battle& b, int player) {
    std::vector<zone_move> moves;   // all at once: "one or more cards" triggers see them together
    for (const auto& each : b.players[player].graveyard) moves.push_back({each.id, {zone::exile}});
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
}

// Every card in the graveyard goes to the bottom of its owner's library, in a random order.
void graveyard_to_bottom(Battle& b, int player) {
    std::vector<int> ids;
    for (const auto& each : b.players[player].graveyard) ids.push_back(each.id);
    engine_rng::shuffle(ids, b.rng);
    zone_destination bottom{zone::library, -1, true};
    bottom.library_random = ids.size() > 1;
    for (int id : ids) engine_detail::move_card(b, id, bottom);
}
}

void engine_detail::apply_graveyard_effect(Battle& b, int controller, const effect& instruction,
                                           const target& selection) {
    if (instruction.action == effect_action::exile_graveyard) {
        if (valid_player(selection.player_index)) exile_graveyard(b, selection.player_index);
        return;
    }
    if (instruction.action == effect_action::graveyard_to_bottom) {
        if (valid_player(selection.player_index)) graveyard_to_bottom(b, selection.player_index);
        return;
    }

    const auto location = locate_card(b, selection.graveyard_id);
    if (!location || location->area != zone::graveyard) return;

    const bool tapped = instruction.amount == 1;
    switch (instruction.action) {
        case effect_action::return_graveyard_to_battlefield:
            if (valid_player(controller))
            {
                zone_destination to{zone::battlefield, controller, false, tapped};
                if (!instruction.counter_kind.empty()) {   // lane U: "with a lifelink counter on it"
                    to.counters = 1;
                    to.counter_kind = instruction.counter_kind;
                }
                move_card(b, selection.graveyard_id, to);
            }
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
