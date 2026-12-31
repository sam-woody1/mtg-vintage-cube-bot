#pragma once

#include "cards.h"

struct Battle;

struct library_search_request {
    int id;
    int player;
    library_search_spec spec;
    std::vector<int> chosen{};
};

struct library_search_option {
    int object_id;
    std::string name;
};

struct library_search_view {
    int request_id;
    std::vector<std::string> inspected_names;
    std::vector<library_search_option> options;
};

int library_search_player(const Battle& b);
std::optional<library_search_view> library_search_for(const Battle& b, int viewer);
bool library_search_may_fail(const Battle& b);
bool choose_library_card(Battle& b, int player, int request_id, std::optional<int> object_id);
