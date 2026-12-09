#pragma once

#include "card_instance.h"

#include <cstddef>

struct Battle;
struct stack_target;

enum class zone { library, hand, stack, battlefield, graveyard, exile };

struct zone_location {
    zone area;
    int player;  // -1 for shared zones
    std::size_t index;
};

struct zone_destination {
    zone area;
    int controller = -1;   // battlefield only, defaults to the owner
    bool library_bottom = false;
    bool enters_tapped = false;
};

namespace engine_detail {
card_instance make_card_instance(Battle& b, int owner, card source);
std::optional<zone_location> locate_card(const Battle& b, int object_id);
// Movement returns the new object ID. Hand, graveyard and library destinations
// always use the card's owner. The input handle expires on a successful move.
std::optional<int> move_card(Battle& b, int object_id, zone_destination destination);
bool move_spell_to_stack(Battle& b, zone_location from, std::vector<stack_target> targets,
                         bool exile_on_leave_stack = false);
bool draw_card(Battle& b, int player);
void shuffle_library(Battle& b, int player);
bool change_control(Battle& b, int permanent_id, int controller);
}
