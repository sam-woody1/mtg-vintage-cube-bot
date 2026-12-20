#include "sagas.h"
#include "battle.h"
#include "continuous_effects.h"
#include "triggers.h"

#include <algorithm>

namespace {
// A Saga with chapter abilities, as it is on the battlefield now (one that has lost its abilities
// has none, rule 714.4).
bool has_chapters(const Battle& b, const permanent& object) {
    return object.source->final_chapter > 0 && has_printed_abilities(b, object);
}

// A chapter ability of `object` waits to be put on the stack or is on it (rule 714.4).
bool chapter_waiting(const Battle& b, const permanent& object) {
    const auto chapter_of = [&](const stack_entry& entry) {
        if (entry.kind != stack_entry_kind::trigger || entry.source_object_id != object.id ||
            entry.event != effect_event::triggered)
            return false;
        const auto& triggers = entry.source->triggers;
        return std::any_of(triggers.begin(), triggers.end(), [&](const triggered_ability& ability) {
            return ability.ability_index == entry.ability_index && ability.condition.chapter > 0;
        });
    };
    const auto& priority = b.priority;
    return std::any_of(priority.stack.begin(), priority.stack.end(), chapter_of) ||
           std::any_of(priority.pending.begin(), priority.pending.end(), chapter_of);
}
}

void engine_detail::raise_lore_counters(Battle& b, int object_id, int before) {
    const permanent* object = find_permanent(b, object_id);
    if (!object || object->counter_count("lore") <= before) return;
    game_event event{trigger_event::lore_counters, object->id, object->controller};
    event.object = permanent_filter_subject(b, *object);
    event.amount = object->counter_count("lore");
    event.amount_before = before;
    raise_event(b, event);
}

void engine_detail::add_saga_lore_counters(Battle& b) {
    std::vector<int> sagas;
    for (const auto& object : b.players[b.active_player].battlefield)
        if (object.controller == b.active_player && has_chapters(b, object)) sagas.push_back(object.id);
    for (int id : sagas) {
        permanent* saga = find_permanent(b, id);
        if (!saga) continue;
        const int before = saga->counter_count("lore");
        saga->counters["lore"] = before + 1;
        raise_lore_counters(b, id, before);
    }
}

std::vector<int> engine_detail::sagas_to_sacrifice(const Battle& b) {
    std::vector<int> ids;
    for (const auto& player : b.players)
        for (const auto& object : player.battlefield)
            if (has_chapters(b, object) && object.counter_count("lore") >= object.source->final_chapter &&
                !chapter_waiting(b, object))
                ids.push_back(object.id);
    return ids;
}
