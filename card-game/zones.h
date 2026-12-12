#pragma once

#include "card_instance.h"

#include <cstddef>
#include <vector>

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

struct zone_move {
    int object_id;
    zone_destination destination;
    bool discard = false;   // a hand card discarded: raises a discards event once it moves
};

namespace engine_detail {
card_instance make_card_instance(Battle& b, int owner, card source);
std::optional<zone_location> locate_card(const Battle& b, int object_id);
// Movement returns the new object ID. Hand, graveyard and library destinations
// always use the card's owner. The input handle expires on a successful move.
std::optional<int> move_card(Battle& b, int object_id, zone_destination destination);
// An accepted request may pause for a replacement choice before moving.
bool request_card_move(Battle& b, int object_id, zone_destination destination);
void move_cards_simultaneously(Battle& b, const std::vector<zone_move>& moves);
void move_battlefield_to_graveyard(Battle& b, const std::vector<int>& object_ids);
const card& definition_at(const Battle& b, zone_location location);
card_identity identity_at(const Battle& b, zone_location location);
const card_instance* spell_cast_card_at(const Battle& b, zone_location from);
bool move_spell_to_stack(Battle& b, zone_location from, int caster, std::vector<stack_target> targets,
                         bool exile_on_leave_stack = false);
bool draw_card(Battle& b, int player);
void shuffle_library(Battle& b, int player);
bool change_control(Battle& b, int permanent_id, int controller);
// `controller` creates `count` tokens of `definition` (rule 111.2): they enter from no zone, at
// once, and each raises an enters event. Returns their object IDs.
std::vector<int> create_tokens(Battle& b, int controller, const card_ref& definition, int count,
                               bool tapped = false, bool attacking = false);
}
