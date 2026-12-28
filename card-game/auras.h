#pragma once

#include "cards.h"

struct Battle;
struct permanent;
struct stack_entry;
struct stack_target;

// Auras (rule 303.4; docs/aura-design.md). An Aura spell targets what its 'enchant' row allows and
// enters attached to it. On the battlefield it is attached to a permanent (permanent::attached_to)
// or, for "enchant creature card in a graveyard", enchants a card there (permanent::enchanted_card).

// The Aura's 'enchant' row ("Enchant creature"), which is also its spell's target; null if it has none.
const effect* enchant_row(const card& c);
// An Aura: it has the Aura subtype, or became one on the battlefield (Necromancy).
bool is_aura(const Battle& b, const permanent& object);
// Whether this Aura could be attached to this permanent: a creature (matching the Aura's enchant
// filter, if any) without protection from the Aura (rule 702.16c).
bool can_enchant(const Battle& b, const permanent& aura, const permanent& object);
// Whether the Aura is attached to (or enchants) an object it may legally enchant. If not, it is put
// into its owner's graveyard as a state-based action (rule 704.5m).
bool aura_legally_attached(const Battle& b, const permanent& aura);

namespace engine_detail {
// An Aura spell has resolved into this permanent: it enters attached to its target (rule 303.4a).
// Attaches an Aura or Equipment to a permanent, with a new timestamp (rule 701.3c).
void attach(Battle& b, permanent& object, int host_id);
void attach_resolved_aura(Battle& b, int aura_id, const stack_target& target);
// return_and_attach, for the ability `entry` of the source permanent. `graveyard_id`: its chosen
// creature card, or 0 for the card the source enchants. Nothing happens once the source has left
// the battlefield ("if it's on the battlefield").
void return_and_attach(Battle& b, const stack_entry& entry, int graveyard_id);
// Its last step, once the physical card `card` has entered.
void attach_returned(Battle& b, int aura_id, int card);
// sacrifice_returned: that creature's controller sacrifices it, if it is still on the battlefield.
void sacrifice_returned(Battle& b, const stack_entry& entry);
// create_token_attach: `controller` creates `count` tokens and the source Equipment, if it is still
// on the battlefield, is attached to the last one (rules 702.92a, 702.163a).
// MTGO cube: an Aura token (a Role) is attached to the permanent `host_id` instead.
void create_token_attach(Battle& b, const stack_entry& entry, const effect& instruction, int host_id = 0);
}
