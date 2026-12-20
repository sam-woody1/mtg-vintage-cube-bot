#include "optional_choice.h"
#include "battle.h"
#include "effects.h"

int optional_choice_player(const Battle& b) {
    const auto* request = engine_detail::pending_resolution_choice<optional_choice_request>(b);
    return request ? request->player : -1;
}

std::optional<optional_choice_view> optional_choice_for(const Battle& b, int viewer) {
    const auto* request = engine_detail::pending_resolution_choice<optional_choice_request>(b);
    if (!request || request->player != viewer) return std::nullopt;
    return optional_choice_view{request->id, request->source_name, request->action, request->cast_object_id};
}

bool choose_optional(Battle& b, int player, int request_id, bool accept) {
    const auto* request = engine_detail::pending_resolution_choice<optional_choice_request>(b);
    if (!request || request->player != player || request->id != request_id) return false;
    // "You may cast that card": yes is casting it (cast_during_resolution), not an answer here.
    if (accept && request->cast_object_id != 0) return false;
    b.priority.resolving->optional_answer = accept;
    engine_detail::finish_resolution_choice(b);
    return true;
}
