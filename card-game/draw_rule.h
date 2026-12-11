#pragma once

enum class draw_rule_kind { skip, gain_life, draw_two, mill_and_return, win_with_empty_library };

struct draw_rule {
    draw_rule_kind kind;
    int amount = 0;
    bool opponent = false;
    bool only_empty_hand = false;
};
