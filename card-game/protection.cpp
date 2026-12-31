#include "protection.h"
#include "battle.h"
#include "continuous_effects.h"
#include "static_abilities.h"

#include <algorithm>

source_qualities permanent_qualities(const Battle& b, const permanent& object) {
    return {current_view(b, object).colors(), object.controller};
}

std::optional<source_qualities> describe_source(const Battle& b, int object_id) {
    if (object_id <= 0) return std::nullopt;
    if (const permanent* object = find_permanent(b, object_id)) return permanent_qualities(b, *object);
    for (const auto& entry : b.priority.stack) {
        if (entry.id != object_id) continue;
        if (entry.kind != stack_entry_kind::spell)
            if (const permanent* source = find_permanent(b, entry.source_object_id))
                return permanent_qualities(b, *source);
        if (const last_known* left = last_known_of(b, entry.source_object_id); left && entry.kind != stack_entry_kind::spell)
            return source_qualities{left->colors, left->controller};
        return source_qualities{static_cast<color_mask>(printed_colors(entry.source) | painted_colors(b)), entry.controller,
                                entry.kind == stack_entry_kind::spell,
                                entry.kind == stack_entry_kind::spell && entry.source->has_type(card_type::instant)};
    }
    if (const last_known* known = last_known_of(b, object_id)) return source_qualities{known->colors, known->controller};
    return std::nullopt;
}

bool protects_from(const protection& shield, const source_qualities& source) {
    return shield.everything || (shield.colors & source.colors) != 0 ||
           (shield.colorless && source.colors == 0) ||
           (shield.colored_spells && source.spell && source.colors != 0) ||
           (shield.instants && source.instant) ||
           (shield.player >= 0 && shield.player == source.controller);
}

bool has_protection_from(const Battle& b, const permanent& object, const source_qualities& source) {
    const current_view view(b, object);
    return std::any_of(view.protections().begin(), view.protections().end(),
                       [&](const protection& shield) { return protects_from(shield, source); });
}
