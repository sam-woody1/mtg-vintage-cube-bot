#include "zone_triggers.h"
#include "battle.h"
#include "continuous_effects.h"

#include <algorithm>

namespace {
void collect_if_enabled(Battle& b, const permanent& source, effect_event event) {
    const auto listens = [event](const effect& item) { return item.event == event; };
    if (std::any_of(source.source->effects.begin(), source.source->effects.end(), listens) &&
        has_printed_abilities(b, source)) {
        engine_detail::collect_trigger(b, source.controller, source.source, event);
    }
}
}

void engine_detail::collect_death_triggers(Battle& b, zone_location object) {
    const auto& dying = b.players[object.player].battlefield[object.index];
    collect_if_enabled(b, dying, effect_event::put_into_graveyard_from_battlefield);
    if (!current_has_type(b, dying, card_type::creature)) return;
    collect_if_enabled(b, dying, effect_event::dies);
    for (const auto& player : b.players)
        for (const auto& watcher : player.battlefield)
            if (watcher.id != dying.id)
                collect_if_enabled(b, watcher, effect_event::other_creature_dies);
}

void engine_detail::collect_entry_triggers(Battle& b, const std::vector<int>& entered_ids) {
    for (int id : entered_ids) {
        const auto* entered = find_permanent(b, id);
        if (!entered) continue;
        collect_if_enabled(b, *entered, effect_event::enters);
        if (entered->tapped) collect_if_enabled(b, *entered, effect_event::enters_tapped);

        const bool land = current_has_type(b, *entered, card_type::land);
        const bool creature = current_has_type(b, *entered, card_type::creature);
        for (const auto& watcher : b.players[entered->controller].battlefield) {
            if (land) collect_if_enabled(b, watcher, effect_event::land_you_control_enters);
            if (creature && watcher.id != id)
                collect_if_enabled(b, watcher, effect_event::other_creature_you_control_enters);
        }
    }
}
