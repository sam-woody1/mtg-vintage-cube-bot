#pragma once

#include "game_actions.h"

#include <functional>

// Between legal_actions.cpp, which knows every way a card or ability can be used, and move_builder.cpp, which asks for
// the rest of the move.
struct spell_start {
    card_ref definition;
    int spell_id;
    bool alternatives;                // alternative costs may be paid
    cost_choice base;                 // the face cast, and the permission used
    std::function<action_payload(const std::vector<target>&, const cost_choice&)> make;
    std::optional<mana_cost> paid;    // instead of its mana cost
    bool own_graveyard_cost;          // ... its own flashback or escape cost
    int escape;                       // other graveyard cards exiled
    bool retrace;
    int increase;
};
struct activation_start {
    card_ref definition;
    activated_ability ability;
    int source_id;
    bool permanent;                   // not from a hand, a graveyard or exile
    int named;                        // the index actions name it by, if not its own
};
struct move_starts {
    std::vector<game_action> whole;   // moves with nothing more to ask
    std::vector<spell_start> spells;
    std::vector<activation_start> activations;
};
struct move_target { target probe; target chosen; };   // as the engine checks it, and as an action names it

namespace engine_detail {
move_starts starts_of_moves(const Battle& b);
std::vector<move_target> everything_to_target(const Battle& b, int chooser);
}
