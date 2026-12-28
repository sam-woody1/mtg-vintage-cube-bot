#pragma once

#include "cards.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

// What a chosen permanent is for.
enum class permanent_choice_purpose {
    sacrifice,   // "sacrifices a creature": exactly `count`
    untap,       // "untap up to three lands": at most `count`
    // "Chooses an artifact, a creature, an enchantment, and a planeswalker from among the nonland
    // permanents they control, then sacrifices the rest": one kept permanent for each of the
    // filter's alternatives, each kept for a different one, as many as possible; every other
    // nonland permanent is sacrificed.
    keep,
    // "Separate all permanents target player controls into two piles": the chooser picks any
    // number of `owner`'s permanents for the first pile; the rest are the second.
    pile,
    // Lane O, will of the council: one vote (exactly one pick) for a permanent matching the filter that
    // the spell's controller (vote_controller) doesn't control, on either battlefield.
    vote,
    // Lane Q, amass: exactly `count` (one) Army creature the chooser controls, to put counters on.
    counters,
    // Lane V, proliferate: any number of permanents with counters, on either battlefield.
    proliferate,
    // Lane X (Chaos Defiler): exactly one permanent matching the filter that `owner` controls, chosen by
    // another player ("for each opponent, choose a nonland permanent that player controls").
    opponent_permanent,
    tap   // MTGO cube: "you may tap X untapped Myr you control": any number of them
};

// A paused choice of permanents the chooser controls, while a spell or ability resolves.
struct permanent_choice_request {
    int id;
    int chooser;
    permanent_choice_purpose purpose;
    int count;
    target_filter filter;   // empty: any permanent
    int excluded_id = 0;    // "another": the resolving ability's source, which can't be chosen
    int owner = -1;         // pile: whose permanents are chosen from (-1: the chooser's)
    int vote_controller = -1;   // vote: the player whose permanents can't be voted for
};

struct permanent_choice_option {
    int object_id;
    std::string name;
};

// Only the chooser sees the request.
struct permanent_choice_view {
    int request_id;
    permanent_choice_purpose purpose;
    int count;   // at most this many may be picked
    int min;     // and at least this many (equal to count for a sacrifice, 0 for an untap; for a
                 // keep, the fewest that fill every category that can be filled)
    std::vector<permanent_choice_option> options;   // the eligible permanents, in battlefield order
    std::vector<std::string> categories{};          // keep: what one permanent each is kept as
    std::vector<int> suggested{};                   // keep: one valid set to keep
};

int permanent_choice_player(const Battle& b);
std::optional<permanent_choice_view> permanent_choice_for(const Battle& b, int viewer);
// `object_ids` are distinct eligible permanents, between `min` and `count` of them.
bool choose_permanents(Battle& b, int player, int request_id, const std::vector<int>& object_ids);
// The first `count` options; for a keep, the suggested set.
std::vector<int> default_permanent_choice(const permanent_choice_view& view);

namespace engine_detail {
// Starts one player's part of the resolving sacrifice or untap. The permanents (all of them at
// once when there is nothing to choose, otherwise after the choice) are held in
// resolution_progress::held_objects. True only if it paused for the choice.
// `excluded_id`: a permanent that can't be chosen ("sacrifice another creature": the source).
// `owner` (lane X, opponent_permanent): whose permanents are chosen from (-1: the chooser's).
bool start_permanent_choice(Battle& b, int chooser, permanent_choice_purpose purpose, int count,
                            const target_filter& filter, int excluded_id = 0, int vote_controller = -1,
                            int owner = -1);
}
