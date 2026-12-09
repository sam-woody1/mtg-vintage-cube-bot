#pragma once

#include "cards.h"

struct card_identity {
    int id = 0;                // persists for the whole game
    int owner = -1;
};

struct card_instance {
    card source;               // card definition, independent of identity
    int id = 0;                // identifies this incarnation in its current zone
    card_identity identity;
};
