#pragma once

#include "cards.h"

struct Battle;
struct permanent;
struct stack_entry;
struct stack_target;

const effect* enchant_row(const card& c);
bool is_aura(const Battle& b, const permanent& object);
bool can_enchant(const Battle& b, const permanent& aura, const permanent& object);
bool aura_legally_attached(const Battle& b, const permanent& aura);

namespace engine_detail {
void attach(Battle& b, permanent& object, int host_id);
void attach_resolved_aura(Battle& b, int aura_id, const stack_target& target);
void return_and_attach(Battle& b, const stack_entry& entry, int graveyard_id);
void attach_returned(Battle& b, int aura_id, int card);
void sacrifice_returned(Battle& b, const stack_entry& entry);
void create_token_attach(Battle& b, const stack_entry& entry, const effect& instruction, int host_id = 0);
}
