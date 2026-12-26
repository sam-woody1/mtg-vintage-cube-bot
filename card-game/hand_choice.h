#pragma once

#include "cards.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

// A paused choice of cards in a hand. For a discard, `chooser` picks exactly `count` cards from
// `owner`'s hand, which `owner` discards: the chooser is the owner for "discard N cards" and the
// spell's controller for "reveals their hand. You choose a card from it" (the hand is then
// revealed to the chooser). For "you may put a card from your hand onto the battlefield", the
// owner picks up to `count` (min 0).
struct hand_choice_request {
    int id;
    int chooser;
    int owner;
    int count;
    target_filter filter;   // which cards may be picked; empty means any
    bool put_onto_battlefield = false;   // up to `count` go onto the battlefield instead of a discard
    bool up_to = false;                  // "you may choose": up to `count` (none is allowed)
    // "Put N cards from your hand on top of your library in any order": exactly `count` cards,
    // listed top card first.
    bool to_library_top = false;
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
    int count;   // at most this many eligible cards may be picked
    std::vector<hand_choice_card> cards;   // the owner's hand, in hand order
    int min;     // and at least this many (equal to count for a discard, 0 to put onto the battlefield)
    bool put_onto_battlefield;
    bool to_library_top = false;   // the picks go on top of the library, the first listed on top
};

int hand_choice_player(const Battle& b);
std::optional<hand_choice_view> hand_choice_for(const Battle& b, int viewer);
// `object_ids` are cards in the owner's hand: between `min` and `count` distinct eligible ones.
bool choose_hand_cards(Battle& b, int player, int request_id, const std::vector<int>& object_ids);
// The first eligible cards in hand order.
std::vector<int> default_hand_choice(const hand_choice_view& view);

// Cards in the opponent's hand that `viewer` has seen there (by looking or a reveal).
// A card drawn while `viewer` knew it was on top of the library is known too. A card that leaves the hand and
// returns is a new object and unknown again.
std::vector<int> known_hand_cards(const Battle& b, int viewer);
// Object IDs of cards in `owner`'s library that `viewer` has looked at and that are still there,
// top first ("look at the top card of target player's library").
std::vector<int> known_library_cards(const Battle& b, int viewer, int owner);

namespace engine_detail {
// `viewer` sees `owner`'s whole hand.
void reveal_hand(Battle& b, int viewer, int owner);
// Starts one player's part of the resolving discard. The cards (forced ones at once, chosen ones
// after the choice) are held in resolution_progress::held_objects, so that every player's cards
// are discarded together. True only if it paused for the choice.
// `up_to`: "you may choose" a card, so the chooser is asked even when there's no other pick.
bool start_hand_discard(Battle& b, int chooser, int owner, int count, const target_filter& filter,
                        bool up_to = false);
// Starts one player's "you may put up to `count` cards from your hand onto the battlefield". The
// picks are held like discards. True only if it paused for the choice.
bool start_hand_put(Battle& b, int owner, int count, const target_filter& filter);
// Starts `owner`'s "put `count` cards from your hand on top of your library in any order". With a
// single card in hand there is nothing to choose: it is held at once. True only if it paused.
bool start_hand_to_library(Battle& b, int owner, int count);
// Puts these hand cards into their owners' graveyards at the same time.
void discard_cards(Battle& b, const std::vector<int>& object_ids);
}
