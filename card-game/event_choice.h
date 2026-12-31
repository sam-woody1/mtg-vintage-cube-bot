#pragma once

#include "cards.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

enum class event_choice_kind { damage_prevention, damage_distribution, draw_replacement, legend_rule, mana, exiled_card,
                               graveyard_order };

struct event_choice_option {
    int source_id;
    std::string description;
    int limit = 0;
};

struct event_choice {
    int id;
    int player;
    event_choice_kind kind;
    std::vector<event_choice_option> options;
    int amount_to_distribute = 0;
};

int event_choice_player(const Battle& b);
std::optional<event_choice> event_choice_for(const Battle& b, int viewer);
bool choose_game_event(Battle& b, int player, int request_id, int selection,
                       const std::vector<int>& distribution = {});

namespace engine_detail {
struct legend_rule_choice {
    int player;
    std::vector<int> object_ids;
};

struct mana_choice {
    int player;
    std::vector<mana_cost> options;
    int more = 0;
};

struct exiled_card_choice {
    int player;
    std::vector<int> object_ids;
};

bool pending_game_event(const Battle& b);
bool start_legend_rule_choice(Battle& b);
void start_mana_choice(Battle& b, int player, const std::vector<mana_cost>& options, int times = 1);
void start_exiled_card_choice(Battle& b, int player, const std::vector<int>& object_ids, const std::string& purpose = {});
void continue_after_game_event(Battle& b);
}
