#pragma once

#include "cards.h"

struct Battle;

struct library_search_request {
    int id;
    int player;
    library_search_spec spec;
};

struct library_search_option {
    int object_id;
    std::string name;
};

struct library_search_view {
    int request_id;
    std::vector<std::string> inspected_names;
    std::vector<library_search_option> options;
    bool may_decline = false;   // "you may search": decline_library_search is legal
};

int library_search_player(const Battle& b);
// Choices are visible only to the searching player and do not expose deck order.
std::optional<library_search_view> library_search_for(const Battle& b, int viewer);
// No selection is legal for this type-restricted search. It still shuffles.
bool choose_library_card(Battle& b, int player, int request_id, std::optional<int> object_id);
// Declines an optional search ("you may search"). Nothing moves and the library isn't shuffled.
bool decline_library_search(Battle& b, int player, int request_id);
