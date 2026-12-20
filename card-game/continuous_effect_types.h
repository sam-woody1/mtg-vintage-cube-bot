#pragma once

#include "stats.h"

#include <optional>
#include <string>
#include <vector>

enum class card_type;
enum class keyword;

enum class card_color { white = 1, blue = 2, black = 4, red = 8, green = 16 };
using color_mask = unsigned;

constexpr color_mask color_bit(card_color color) {
    return static_cast<color_mask>(color);
}

// Protection (rule 702.16) from sources with a quality: its damage is prevented, and it can't
// block or target the protected permanent (or enchant or equip it).
struct protection {
    color_mask colors = 0;     // from each of these colors
    bool colorless = false;    // from colorless sources
    bool everything = false;   // from everything
    int player = -1;           // from sources this player controls
    // "the color of your choice": resolution asks, then fills in `colors` (or `colorless`).
    bool choose_color = false;
    bool choice_allows_colorless = false;   // "from colorless or from the color of your choice"
    // "protection from each of your opponents": resolution fills in `player` with the opponent of
    // the instruction's controller.
    bool from_opponents = false;
    bool colored_spells = false;   // from spells that are one or more colors (not permanents or abilities)
};

enum class continuous_operation {
    add_type, remove_type, set_type,
    set_colors,
    grant_keyword, remove_keyword, remove_abilities, grant_protection,
    set_stats, adjust_stats, swap_stats,
    add_subtype,    // layer 4: has `subtypes` in addition to its others ("It's a Phyrexian in addition")
    set_subtypes,   // layer 4: its subtypes become exactly `subtypes` ("becomes a Kithkin Spirit")
    // Lane P, layer 4: its creature types become exactly `subtypes`; artifact, enchantment, land and
    // planeswalker types stay ("becomes a green Elk creature": a Food becomes a Food Elk, rule 205.1b).
    set_creature_types
};

// Whether a subtype is one of the artifact, enchantment or land types (rule 205.3), so not a
// creature type.
bool is_noncreature_subtype(const std::string& subtype);

struct continuous_change {
    continuous_operation operation = continuous_operation::adjust_stats;
    card_type type{};
    keyword ability{};
    color_mask colors = 0;
    combat_stats stats{};
    protection shield{};   // grant_protection
    std::vector<std::string> subtypes{};   // add_subtype, set_subtypes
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
    int until_turn_of = -1;   // "until your next turn": ends as this player's next turn begins
    // "for as long as <this permanent> remains on the battlefield": the effect applies only while
    // this object is on the battlefield (0: no such limit).
    int while_source_id = 0;
};
