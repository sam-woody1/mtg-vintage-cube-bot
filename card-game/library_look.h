#pragma once

#include "cards.h"

#include <string>
#include <vector>

struct Battle;

struct library_look_request {
    int id;
    int player;
    library_look_spec spec;
    std::vector<int> cards;
};

struct library_look_card {
    int object_id;
    std::string name;
    bool can_take;
    std::vector<card_type> types{};
};

struct library_look_view {
    int request_id;
    library_look_spec spec;
    std::vector<library_look_card> cards;
    int must_take;
};

struct library_look_choice {
    std::vector<int> top{};
    std::vector<int> bottom{};
    std::vector<int> graveyard{};
    std::vector<int> hand{};
    bool shuffle = false;
};

int library_look_player(const Battle& b);
std::optional<library_look_view> library_look_for(const Battle& b, int viewer);
bool choose_library_look(Battle& b, int player, int request_id, const library_look_choice& choice);
library_look_choice default_library_look(const library_look_view& view);

namespace engine_detail {
bool start_library_look(Battle& b, int player, const library_look_spec& spec, int count);
}
