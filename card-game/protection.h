#pragma once

#include "continuous_effect_types.h"

#include <optional>

struct Battle;
struct permanent;

struct source_qualities {
    color_mask colors = 0;
    int controller = -1;
    bool spell = false;
    bool instant = false;
};

std::optional<source_qualities> describe_source(const Battle& b, int object_id);
source_qualities permanent_qualities(const Battle& b, const permanent& object);
bool protects_from(const protection& shield, const source_qualities& source);
bool has_protection_from(const Battle& b, const permanent& object, const source_qualities& source);
