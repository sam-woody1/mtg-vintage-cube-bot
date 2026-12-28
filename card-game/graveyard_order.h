#pragma once

#include "event_choice.h"

#include <optional>
#include <vector>

struct Battle;
struct card_instance;

// The order of cards put into a graveyard together, which is their owner's choice (rule 404.3).
//
// Only "the top creature card of your graveyard" (Corpse Dance, Shallow Grave) looks at that order, so a player is asked
// only about two or more different creature cards, and only if they have such a card themselves or know of one: they own
// it, wherever it is, or have seen it. It is an event_choice (graveyard_order): the card on top, then the next, until
// they leave the rest as it is.
//
// Being asked would tell the opponent about the card. So the question stands in front of whatever else the game waits
// for, and changes nothing about it: view_for shows the opponent what they would see without it, and no counter they
// could see goes up. Show the opponent a new view only when they decide something, or once the question is answered.
struct graveyard_order_request {
    int id;
    int player;
    std::vector<int> object_ids;   // the creature cards still to be placed, the top one first
};

// Whose order is being asked for, or -1. It comes before every other choice except zone_choice_player's.
int graveyard_order_player(const Battle& b);

namespace engine_detail {
std::optional<event_choice> graveyard_order_choice(const Battle& b);
bool answer_graveyard_order(Battle& b, int request_id, int selection);
// These cards were just put into graveyards together.
void ask_graveyard_order(Battle& b, const std::vector<int>& object_ids);
}
