#pragma once

#include "stats.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

enum class card_type;
enum class keyword;
struct target_filter;

enum class card_color { white = 1, blue = 2, black = 4, red = 8, green = 16 };
using color_mask = unsigned;

constexpr color_mask color_bit(card_color color) {
    return static_cast<color_mask>(color);
}

struct protection {
    color_mask colors = 0;
    bool colorless = false;
    bool everything = false;
    int player = -1;
    bool choose_color = false;
    bool choice_allows_colorless = false;
    bool from_opponents = false;
    bool colored_spells = false;
    bool instants = false;
    bool from_chosen_player = false;
};

enum class continuous_operation {
    add_type, remove_type, set_type,
    set_colors,
    add_colors,
    grant_keyword, remove_keyword, remove_abilities, grant_protection,
    set_stats, adjust_stats, swap_stats,
    add_subtype,
    set_subtypes,
    set_creature_types,
    adjust_stats_per_count
};

bool is_noncreature_subtype(const std::string& subtype);

struct continuous_change {
    continuous_operation operation = continuous_operation::adjust_stats;
    card_type type{};
    keyword ability{};
    color_mask colors = 0;
    combat_stats stats{};
    protection shield{};
    std::vector<std::string> subtypes{};
    std::shared_ptr<const target_filter> per_count{};
    std::string per_source_counter{};
    std::shared_ptr<const target_filter> per_graveyard{};
    bool chosen_subtype = false;
};

enum class layer { type, color, ability, base_stats, stat_adjustments, stat_swap };

constexpr unsigned layer_bit(layer which) { return 1u << static_cast<int>(which); }

constexpr layer operation_layer(continuous_operation operation) {
    switch (operation) {
        case continuous_operation::add_type:
        case continuous_operation::remove_type:
        case continuous_operation::set_type:
        case continuous_operation::add_subtype:
        case continuous_operation::set_subtypes:
        case continuous_operation::set_creature_types: return layer::type;
        case continuous_operation::add_colors:
        case continuous_operation::set_colors: return layer::color;
        case continuous_operation::grant_keyword:
        case continuous_operation::remove_keyword:
        case continuous_operation::remove_abilities:
        case continuous_operation::grant_protection: return layer::ability;
        case continuous_operation::set_stats: return layer::base_stats;
        case continuous_operation::adjust_stats:
        case continuous_operation::adjust_stats_per_count: return layer::stat_adjustments;
        case continuous_operation::swap_stats: return layer::stat_swap;
    }
    return layer::type;
}

struct continuous_filter {
    std::optional<card_type> type;
    std::optional<card_color> color;
    std::optional<keyword> ability;
    std::optional<int> controller;
    std::string subtype{};
};

struct continuous_effect {
    int target_id = 0;
    continuous_filter filter{};
    continuous_change change{};
    bool expires_at_cleanup = true;
    int until_turn_of = -1;
    int while_source_id = 0;
    int timestamp = 0;
};
