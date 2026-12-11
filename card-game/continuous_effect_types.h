#pragma once

#include "stats.h"

#include <optional>

enum class card_type;
enum class keyword;

enum class card_color { white = 1, blue = 2, black = 4, red = 8, green = 16 };
using color_mask = unsigned;

constexpr color_mask color_bit(card_color color) {
    return static_cast<color_mask>(color);
}

enum class continuous_operation {
    add_type, remove_type, set_type,
    set_colors,
    grant_keyword, remove_keyword, remove_abilities,
    set_stats, adjust_stats, swap_stats
};

struct continuous_change {
    continuous_operation operation = continuous_operation::adjust_stats;
    card_type type{};
    keyword ability{};
    color_mask colors = 0;
    combat_stats stats{};
};

struct continuous_filter {
    std::optional<card_type> type;
    std::optional<card_color> color;
    std::optional<keyword> ability;
    std::optional<int> controller;
};

struct continuous_effect {
    int target_id = 0;   // 0 selects all permanents matching the filter
    continuous_filter filter{};
    continuous_change change{};
    bool expires_at_cleanup = true;
};
