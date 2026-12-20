#pragma once

#include "cards.h"

#include <string>
#include <vector>

struct Battle;

// A paused library_look effect: the player is looking at the top cards of their library.
struct library_look_request {
    int id;
    int player;
    library_look_spec spec;
    std::vector<int> cards;   // object IDs, top card first
};

struct library_look_card {
    int object_id;
    std::string name;
    bool can_take;   // take: this card may go to hand
    std::vector<card_type> types{};   // its card types (for one_per_card_type)
};

// Only the looking player sees the cards.
struct library_look_view {
    int request_id;
    library_look_spec spec;
    std::vector<library_look_card> cards;   // top card first
    int must_take;   // take: the exact number to put in hand (the most allowed if take_optional)
};

// Where each card goes. Every looked-at card appears in exactly one list. `top` and `bottom`
// list cards from the top down: top.front() becomes the new top card and bottom.back() the
// bottom card. A random bottom order ignores the order given.
struct library_look_choice {
    std::vector<int> top{};
    std::vector<int> bottom{};
    std::vector<int> graveyard{};
    std::vector<int> hand{};
    bool shuffle = false;   // arrange with may_shuffle: shuffle the library afterwards
};

int library_look_player(const Battle& b);
std::optional<library_look_view> library_look_for(const Battle& b, int viewer);
bool choose_library_look(Battle& b, int player, int request_id, const library_look_choice& choice);
// The choice that keeps the cards where they are, taking the first cards allowed when it must.
library_look_choice default_library_look(const library_look_view& view);

namespace engine_detail {
// Starts the look for the resolving instruction. False if the library is empty.
bool start_library_look(Battle& b, int player, const library_look_spec& spec, int count);
}
