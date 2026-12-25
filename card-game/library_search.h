#pragma once

#include "cards.h"

struct Battle;

struct library_search_request {
    int id;
    int player;
    library_search_spec spec;
    // "Up to N cards" (spec.count above 1): the cards picked so far. They stay in the library until
    // the searcher stops or has picked N, and then move together.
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
// Choices are visible only to the searching player and do not expose deck order.
std::optional<library_search_view> library_search_for(const Battle& b, int viewer);
// Whether answering with no card is legal: not for "search for a card" while the library has one.
bool library_search_may_fail(const Battle& b);
// No selection is legal for a type-restricted search. It still shuffles. "You may search" is
// an optional instruction: the yes or no comes first (optional_choice.h). A search for up to N
// cards asks again after each pick (the same request ID; picked cards are no longer options)
// until N are picked or the searcher answers with no card.
bool choose_library_card(Battle& b, int player, int request_id, std::optional<int> object_id);
