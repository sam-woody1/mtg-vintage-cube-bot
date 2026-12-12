#pragma once

#include "continuous_effect_types.h"

#include <optional>
#include <string>

struct Battle;

// "The color of your choice": the instruction's controller names a color as it resolves.
struct color_choice_request {
    int id;
    int player;
    std::string source_name;
    bool allow_colorless = false;   // "colorless or the color of your choice"
};

struct color_choice_view {
    int request_id;
    std::string source_name;
    bool allow_colorless;
};

int color_choice_player(const Battle& b);
std::optional<color_choice_view> color_choice_for(const Battle& b, int viewer);
// `color` is one color's bit (color_bit), or 0 for colorless when that is allowed.
bool choose_color(Battle& b, int player, int request_id, color_mask color);
