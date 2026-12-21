#pragma once

#include <memory>

struct card;

// create_token (lane W, Hullbreacher): "If an opponent would draw a card ..., instead you create a
// Treasure token": the source's controller creates `amount` of `token`.
enum class draw_rule_kind { skip, gain_life, draw_two, mill_and_return, win_with_empty_library, create_token };

struct draw_rule {
    draw_rule_kind kind;
    int amount = 0;
    bool opponent = false;
    bool only_empty_hand = false;
    // Lane W: "except the first one they draw in each of their draw steps": not a draw that would be
    // the first card the player draws in their own draw step.
    bool except_first_draw_step = false;
    int token_card_id = 0;                       // create_token: the token's definition
    std::shared_ptr<const card> token{};         // filled in once every card has loaded
};
