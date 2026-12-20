#include "protection.h"
#include "battle.h"
#include "continuous_effects.h"

source_qualities permanent_qualities(const Battle& b, const permanent& object) {
    return {current_characteristics(b, object).colors, object.controller};
}

std::optional<source_qualities> describe_source(const Battle& b, int object_id) {
    if (object_id <= 0) return std::nullopt;
    if (const permanent* object = find_permanent(b, object_id)) return permanent_qualities(b, *object);
    for (const auto& entry : b.priority.stack) {
        if (entry.id != object_id) continue;
        if (entry.kind != stack_entry_kind::spell)
            if (const permanent* source = find_permanent(b, entry.source_object_id))
                return permanent_qualities(b, *source);
        return source_qualities{printed_colors(entry.source), entry.controller,
                                entry.kind == stack_entry_kind::spell,
                                entry.kind == stack_entry_kind::spell && entry.source->has_type(card_type::instant)};
    }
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
    const auto protections = current_characteristics(b, object).protections;
    for (const auto& shield : protections)
        if (protects_from(shield, source)) return true;
    return false;
}
