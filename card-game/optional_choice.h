#pragma once

#include <optional>
#include <string>

struct Battle;

struct optional_choice_request {
    int id;
    int player;
    std::string source_name;
    std::string action;
    int cast_object_id = 0;
};

struct optional_choice_view {
    int request_id;
    std::string source_name;
    std::string action;
    int cast_object_id = 0;
};

int optional_choice_player(const Battle& b);
std::optional<optional_choice_view> optional_choice_for(const Battle& b, int viewer);
bool choose_optional(Battle& b, int player, int request_id, bool accept);
