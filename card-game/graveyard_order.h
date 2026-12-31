#pragma once

#include "event_choice.h"

#include <optional>
#include <vector>

struct Battle;
struct card_instance;

struct graveyard_order_request {
    int id;
    int player;
    std::vector<int> object_ids;
};

int graveyard_order_player(const Battle& b);

namespace engine_detail {
std::optional<event_choice> graveyard_order_choice(const Battle& b);
bool answer_graveyard_order(Battle& b, int request_id, int selection);
void ask_graveyard_order(Battle& b, const std::vector<int>& object_ids);
}
