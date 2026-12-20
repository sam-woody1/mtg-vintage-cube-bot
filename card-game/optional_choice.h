#pragma once

#include <optional>
#include <string>

struct Battle;

// A paused "you may" instruction (card_effects.optional = 1): its controller chooses, as it
// resolves, whether to do it (rule 603.5 for triggered abilities, 608.2d for spells).
struct optional_choice_request {
    int id;
    int player;
    std::string source_name;   // the card or ability's name
    std::string action;        // what saying yes does, in the card_effects action's words
    // "You may cast that card" as the ability resolves: the card (its ID in exile). Yes is then
    // casting it (cast_during_resolution, a permitted_cast_action); only no is an answer here.
    int cast_object_id = 0;
};

struct optional_choice_view {
    int request_id;
    std::string source_name;
    std::string action;
    int cast_object_id = 0;   // not 0: say no, or cast this card (see optional_choice_request)
};

int optional_choice_player(const Battle& b);
std::optional<optional_choice_view> optional_choice_for(const Battle& b, int viewer);
// `accept` true does the instruction; false skips it.
bool choose_optional(Battle& b, int player, int request_id, bool accept);
