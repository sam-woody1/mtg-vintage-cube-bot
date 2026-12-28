#pragma once

#include "cards.h"

#include <optional>
#include <string>
#include <vector>

struct Battle;

// legend_rule: options are the permanents sharing a name; the selected one stays (rule 704.5j).
// mana: options are the mana an effect can add; the selected one is added.
// exiled_card (lane W): options are cards in exile (source_id: the card's object ID); the resolving
// spell or ability acts on the selected one ("Put a card exiled with this artifact into ...").
// graveyard_order: options are creature cards just put into the player's graveyard together, the top one first; the
// selected one goes on top of the others. The last option (source_id 0) leaves them as they are (graveyard_order.h).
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
// Distribution uses one amount per displayed source and selection 0. Other
// choices use a zero-based selection and no distribution.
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
    int more = 0;   // how many more times the player picks after this one ("for each counter removed")
};

// Lane W: a card in exile the resolving spell or ability chooses (resolution_progress::exiled_choice).
struct exiled_card_choice {
    int player;
    std::vector<int> object_ids;
};

bool pending_game_event(const Battle& b);
// Starts the legend rule choice for the first player (active player first) who controls two or
// more legendary permanents with the same name. Returns false if nobody does.
bool start_legend_rule_choice(Battle& b);
// Pauses resolution while `player` picks one of `options` to add to their mana pool.
// `times`: the player picks that many times, one mana each ("one mana of any color for each").
void start_mana_choice(Battle& b, int player, const std::vector<mana_cost>& options, int times = 1);
// Lane W: pauses resolution while `player` picks one of these exiled cards (two or more).
// `purpose`: added to each option's description ("into your hand"), if the choice alone doesn't say what for.
void start_exiled_card_choice(Battle& b, int player, const std::vector<int>& object_ids, const std::string& purpose = {});
void continue_after_game_event(Battle& b);
}
