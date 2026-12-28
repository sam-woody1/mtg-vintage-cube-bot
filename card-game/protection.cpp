#include "protection.h"
#include "battle.h"
#include "continuous_effects.h"
#include "static_abilities.h"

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
        // Its source has left: the colors it last had (rule 608.2h).
        if (const auto left = b.last_known_colors.find(entry.source_object_id);
            entry.kind != stack_entry_kind::spell && left != b.last_known_colors.end())
            return source_qualities{left->second, b.last_known_copiable.count(entry.source_object_id)
                                                      ? b.last_known_copiable.at(entry.source_object_id).controller
                                                      : entry.controller};
        return source_qualities{static_cast<color_mask>(printed_colors(entry.source) | painted_colors(b)), entry.controller,
                                entry.kind == stack_entry_kind::spell,
                                entry.kind == stack_entry_kind::spell && entry.source->has_type(card_type::instant)};
    }
    // A permanent that has left deals damage as it last existed (rule 608.2h).
    const auto known = b.last_known_copiable.find(object_id);
    const auto colors = b.last_known_colors.find(object_id);
    if (known != b.last_known_copiable.end() && colors != b.last_known_colors.end())
        return source_qualities{colors->second, known->second.controller};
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
