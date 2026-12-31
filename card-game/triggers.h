#pragma once

#include "effects.h"
#include "trigger_condition.h"

namespace engine_detail {
struct game_event {
    trigger_event kind;
    int object_id = 0;
    int player = -1;
    std::optional<trigger_zone> from{};
    std::optional<trigger_zone> to{};
    std::optional<trigger_step> step{};
    std::optional<filter_subject> object{};
    int nth_this_turn = 0;
    int nth_noncreature_this_turn = 0;
    int stack_object_id = 0;
    int batch = 0;
    int targeted_player = -1;
    int amount = 0;
    int amount_before = 0;
    bool copy = false;
    bool first_draw_step_draw = false;
    int recipient_id = 0;
    bool arrived = false;
};

// Every triggered ability that can see the event and whose condition matches it triggers: it
// waits in b.priority.pending until a player would next receive priority (rule 603.3).
// Abilities of permanents on the battlefield see every event. A card's own ability also sees an
// event about itself elsewhere: "when you cast this spell" on the stack, "put into a graveyard
// from anywhere" in the graveyard. Leaves-the-battlefield events must be raised before the
// object moves, so abilities look back in time (rule 603.10).
void raise_event(Battle& b, const game_event& event);
void raise_event_for(Battle& b, const card_ref& source, int controller, int source_id, const game_event& event);

trigger_zone trigger_zone_of(zone area);

bool oath_applies(const Battle& b, int player);

bool sticker_goblin_applies(const Battle& b, int player, int source_id);

void tap_permanent(Battle& b, int object_id);
void raise_becomes_tapped(Battle& b, int object_id);

void player_gains_life(Battle& b, int player, int amount);

void fire_delayed_triggers(Battle& b, trigger_step step);
}
