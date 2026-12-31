#pragma once

#include <memory>

struct card;

enum class draw_rule_kind { skip, gain_life, draw_two, mill_and_return, win_with_empty_library, create_token };

struct draw_rule {
    draw_rule_kind kind;
    int amount = 0;
    bool opponent = false;
    bool only_empty_hand = false;
    bool except_first_draw_step = false;
    int token_card_id = 0;
    std::shared_ptr<const card> token{};
};
