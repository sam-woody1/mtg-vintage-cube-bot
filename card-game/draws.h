#pragma once

#include "draw_rule.h"
#include "event_choice.h"

bool replace_next_draw(Battle& b, int player, draw_rule rule, std::string source);

namespace engine_detail {
struct timed_draw_rule {
    int id;
    int player;
    draw_rule rule;
    std::string source;
};

enum class draw_rule_location { timed, battlefield, graveyard };

struct draw_rule_id {
    draw_rule_location location;
    int source_id;
    std::size_t index = 0;
    bool operator==(const draw_rule_id& other) const {
        return location == other.location && source_id == other.source_id && index == other.index;
    }
};

struct draw_candidate {
    draw_rule_id key;
    draw_rule rule;
    std::string source;
};

struct draw_batch {
    int player;
    int remaining;
    std::vector<std::vector<draw_rule_id>> derived_draws{};
    int return_after_mill = 0;
    std::vector<draw_candidate> options{};
};

void draw_cards(Battle& b, int player, int count);
void resume_draws(Battle& b);
bool answer_draw_choice(Battle& b, int selection);
}
