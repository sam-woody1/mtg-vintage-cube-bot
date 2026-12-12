#include "color_choice.h"
#include "battle.h"
#include "effects.h"

int color_choice_player(const Battle& b) {
    const auto* request = engine_detail::pending_resolution_choice<color_choice_request>(b);
    return request ? request->player : -1;
}

std::optional<color_choice_view> color_choice_for(const Battle& b, int viewer) {
    const auto* request = engine_detail::pending_resolution_choice<color_choice_request>(b);
    if (!request || request->player != viewer) return std::nullopt;
    return color_choice_view{request->id, request->source_name, request->allow_colorless};
}

bool choose_color(Battle& b, int player, int request_id, color_mask color) {
    const auto* request = engine_detail::pending_resolution_choice<color_choice_request>(b);
    if (!request || request->player != player || request->id != request_id) return false;
    const bool one_color = color != 0 && (color & (color - 1)) == 0 &&
                           color <= color_bit(card_color::green);
    if (!one_color && !(color == 0 && request->allow_colorless)) return false;
    b.priority.resolving->chosen_color = color;
    engine_detail::finish_resolution_choice(b);
    return true;
}
