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
    bool instants = false;         // lane U: from instants (instant spells; Hexdrinker)
    // Lane V: a static's "protection from the chosen player": the layers fill in `player` from the
    // source's choice as it entered (permanent::chosen_player).
    bool from_chosen_player = false;
};

enum class continuous_operation {
    add_type, remove_type, set_type,
    set_colors,
    add_colors,   // MTGO cube: in addition to its other colors (Painter's Servant)
    grant_keyword, remove_keyword, remove_abilities, grant_protection,
    set_stats, adjust_stats, swap_stats,
    add_subtype,    // layer 4: has `subtypes` in addition to its others ("It's a Phyrexian in addition")
    set_subtypes,   // layer 4: its subtypes become exactly `subtypes` ("becomes a Kithkin Spirit")
    // Lane P, layer 4: its creature types become exactly `subtypes`; artifact, enchantment, land and
    // planeswalker types stay ("becomes a green Elk creature": a Food becomes a Food Elk, rule 205.1b).
    set_creature_types,
    // Lane R, layer 7c: +power/+toughness (`stats`) for each permanent matching `per_count`, counted
    // with the earlier layers applied ("you" is a static ability's source's controller, otherwise
    // the affected permanent's), or for each `per_source_counter` counter on a static ability's
    // source: "+1/+1 for each artifact you control", "+1/+1 for each +1/+1 counter on this Equipment".
    adjust_stats_per_count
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
    // adjust_stats_per_count (lane R): what is counted, or the kind of counter on the source.
    std::shared_ptr<const target_filter> per_count{};
    std::string per_source_counter{};
    // MTGO cube: a static's "for each creature card in your graveyard": which cards of its controller's graveyard
    // are counted instead ('adjust_stats_per_graveyard_card').
    std::shared_ptr<const target_filter> per_graveyard{};
    // Lane V: a static add_subtype of "the chosen type" (Multiversal Passage): the layers fill in
    // `subtypes` from the source's choice as it entered (permanent::chosen_name).
    bool chosen_subtype = false;
};

struct continuous_filter {
    std::optional<card_type> type;
    std::optional<card_color> color;
    std::optional<keyword> ability;
    std::optional<int> controller;
    std::string subtype{};   // lane Y: "Ninjas you control"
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
    int timestamp = 0;   // Battle::next_timestamp when it was created (rule 613.7b)
};
