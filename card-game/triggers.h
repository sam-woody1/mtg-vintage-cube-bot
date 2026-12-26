#pragma once

#include "effects.h"
#include "trigger_condition.h"

namespace engine_detail {
// Something that happened in the game, as triggered abilities see it.
struct game_event {
    trigger_event kind;
    int object_id = 0;    // the object it happened to (its ID in the zone it is in when raised)
    int player = -1;      // who acted, or whose turn it is (step_begins)
    std::optional<trigger_zone> from{};
    std::optional<trigger_zone> to{};
    std::optional<trigger_step> step{};
    std::optional<filter_subject> object{};   // the object's characteristics when it happened
    int nth_this_turn = 0;                    // cast and draws: how many this turn, this one included
    int nth_noncreature_this_turn = 0;        // lane R, cast: the same, counting only noncreature spells
    int stack_object_id = 0;                  // becomes_target: the spell or ability that targets it
    int batch = 0;                            // leaves_battlefield: the same for objects leaving together
    int targeted_player = -1;                 // you_become_target: the player who became a target
    int amount = 0;                           // deals_combat_damage: how much damage was dealt; cast: the
                                              // spell's mana value; gains_life: how much; becomes_level: the level;
                                              // lore_counters: how many lore counters it has now
    int amount_before = 0;                    // lore_counters: how many it had before
    bool copy = false;   // cast: a spell was copied, not cast; only "cast or copy" abilities see it
    // Lane Q, draws: the first card the player drew in their own draw step this turn.
    bool first_draw_step_draw = false;
    // Lane R, deals_combat_damage_to_creature: the creature dealt damage (the trigger's "that creature").
    // deals_combat_damage: the planeswalker dealt damage (0: a player).
    int recipient_id = 0;
    // put_into_graveyard, from the battlefield: raised once more after the move, for the card's own "from anywhere"
    // abilities, which don't look back in time (rule 603.6c).
    bool arrived = false;
};

// Every triggered ability that can see the event and whose condition matches it triggers: it
// waits in b.priority.pending until a player would next receive priority (rule 603.3).
// Abilities of permanents on the battlefield see every event. A card's own ability also sees an
// event about itself elsewhere: "when you cast this spell" on the stack, "put into a graveyard
// from anywhere" in the graveyard. Leaves-the-battlefield events must be raised before the
// object moves, so abilities look back in time (rule 603.10).
void raise_event(Battle& b, const game_event& event);
// Only the abilities of one source that has left the battlefield but still sees the event (rule 603.10a).
void raise_event_for(Battle& b, const card_ref& source, int controller, int source_id, const game_event& event);

trigger_zone trigger_zone_of(zone area);

// Lane Y (Oath of Druids): the player controls fewer creatures than their opponent, who can be
// targeted (rule 702.16b: not one with protection from everything).
bool oath_applies(const Battle& b, int player);

// Lane Y ("Name Sticker" Goblin): the permanent is on the battlefield and the player controls 9 or fewer creatures
// with its name.
bool sticker_goblin_applies(const Battle& b, int player, int source_id);

// Lane Y: taps the permanent, raising becomes_tapped if it was untapped.
void tap_permanent(Battle& b, int object_id);
void raise_becomes_tapped(Battle& b, int object_id);   // it has just been tapped

// The player gains life (nothing for 0 or less) and a gains_life event is raised.
void player_gains_life(Battle& b, int player, int amount);

// A step has begun: every delayed trigger waiting for it triggers.
void fire_delayed_triggers(Battle& b, trigger_step step);
}
