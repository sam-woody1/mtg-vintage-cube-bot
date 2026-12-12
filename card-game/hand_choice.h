#pragma once

#include "cards.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

// A paused discard: `chooser` picks `count` cards from `owner`'s hand, which `owner` discards.
// The chooser is the owner for "discard N cards" and the spell's controller for "reveals their
// hand. You choose a card from it" (the hand is then revealed to the chooser).
struct hand_choice_request {
    int id;
    int chooser;
    int owner;
    int count;
    target_filter filter;   // which cards may be picked; empty means any
};

struct hand_choice_card {
    int object_id;
    std::string name;
    bool eligible;   // may be picked
};

// Only the chooser sees the request.
struct hand_choice_view {
    int request_id;
    int owner;
    int count;   // exactly this many eligible cards must be picked
    std::vector<hand_choice_card> cards;   // the owner's hand, in hand order
};

int hand_choice_player(const Battle& b);
std::optional<hand_choice_view> hand_choice_for(const Battle& b, int viewer);
// `object_ids` are cards in the owner's hand: exactly `count` distinct eligible ones.
bool choose_hand_cards(Battle& b, int player, int request_id, const std::vector<int>& object_ids);
// The first eligible cards in hand order.
std::vector<int> default_hand_choice(const hand_choice_view& view);

// Cards in the opponent's hand that `viewer` has seen there (by looking or a reveal).
// A card that leaves the hand and returns is a new object and unknown again.
std::vector<int> known_hand_cards(const Battle& b, int viewer);

namespace engine_detail {
// `viewer` sees `owner`'s whole hand.
void reveal_hand(Battle& b, int viewer, int owner);
// Starts one player's part of the resolving discard. The cards (forced ones at once, chosen ones
// after the choice) are held in resolution_progress::held_discards, so that every player's cards
// are discarded together. True only if it paused for the choice.
bool start_hand_discard(Battle& b, int chooser, int owner, int count, const target_filter& filter);
// Puts these hand cards into their owners' graveyards at the same time.
void discard_cards(Battle& b, const std::vector<int>& object_ids);
}
