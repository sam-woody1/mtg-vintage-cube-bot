#pragma once

#include "cards.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

struct hand_choice_request {
    int id;
    int chooser;
    int owner;
    int count;
    target_filter filter;
    bool put_onto_battlefield = false;
    bool up_to = false;
    bool to_library_top = false;
};

struct hand_choice_card {
    int object_id;
    std::string name;
    bool eligible;
};

struct hand_choice_view {
    int request_id;
    int owner;
    int count;
    std::vector<hand_choice_card> cards;
    int min;
    bool put_onto_battlefield;
    bool to_library_top = false;
};

int hand_choice_player(const Battle& b);
std::optional<hand_choice_view> hand_choice_for(const Battle& b, int viewer);
bool choose_hand_cards(Battle& b, int player, int request_id, const std::vector<int>& object_ids);
std::vector<int> default_hand_choice(const hand_choice_view& view);

std::vector<int> known_hand_cards(const Battle& b, int viewer);
std::vector<int> known_library_cards(const Battle& b, int viewer, int owner);

namespace engine_detail {
void reveal_hand(Battle& b, int viewer, int owner);
bool start_hand_discard(Battle& b, int chooser, int owner, int count, const target_filter& filter,
                        bool up_to = false);
bool start_hand_put(Battle& b, int owner, int count, const target_filter& filter);
bool start_hand_to_library(Battle& b, int owner, int count);
void discard_cards(Battle& b, const std::vector<int>& object_ids);
}
