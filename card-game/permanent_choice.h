#pragma once

#include "cards.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

enum class permanent_choice_purpose {
    sacrifice,
    untap,
    keep,
    pile,
    vote,
    counters,
    proliferate,
    opponent_permanent,
    tap
};

struct permanent_choice_request {
    int id;
    int chooser;
    permanent_choice_purpose purpose;
    int count;
    target_filter filter;
    int excluded_id = 0;
    int owner = -1;
    int vote_controller = -1;
};

struct permanent_choice_option {
    int object_id;
    std::string name;
};

struct permanent_choice_view {
    int request_id;
    permanent_choice_purpose purpose;
    int count;
    int min;
    std::vector<permanent_choice_option> options;
    std::vector<std::string> categories{};
    std::vector<int> suggested{};
};

int permanent_choice_player(const Battle& b);
std::optional<permanent_choice_view> permanent_choice_for(const Battle& b, int viewer);
bool choose_permanents(Battle& b, int player, int request_id, const std::vector<int>& object_ids);
std::vector<int> default_permanent_choice(const permanent_choice_view& view);

namespace engine_detail {
bool start_permanent_choice(Battle& b, int chooser, permanent_choice_purpose purpose, int count,
                            const target_filter& filter, int excluded_id = 0, int vote_controller = -1,
                            int owner = -1);
}
