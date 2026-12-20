#pragma once

#include "continuous_effect_types.h"

#include <optional>

struct Battle;
struct permanent;

// What protection looks at in a source: its colors, its controller and whether it is a spell.
struct source_qualities {
    color_mask colors = 0;
    int controller = -1;
    bool spell = false;   // a spell on the stack (not a permanent, and not an ability)
    bool instant = false; // lane U: an instant spell
};

// A damage or targeting source: a permanent, a spell, or an ability (its source permanent, or
// that card as it last existed). Empty if the object can't be found.
std::optional<source_qualities> describe_source(const Battle& b, int object_id);
// A permanent on the battlefield, as it is now.
source_qualities permanent_qualities(const Battle& b, const permanent& object);
bool protects_from(const protection& shield, const source_qualities& source);
// Whether this permanent has protection from that source.
bool has_protection_from(const Battle& b, const permanent& object, const source_qualities& source);
