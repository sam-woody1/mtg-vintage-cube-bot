#pragma once

struct permanent;

struct combat_stats {
    int power = 0;
    int toughness = 0;
};

enum class stat_operation { set, adjust, swap };

struct stat_modifier {
    stat_operation operation;
    combat_stats value;
    bool expires_at_cleanup = true;
    int timestamp = 0;   // set: Battle::next_timestamp when it was created
};

combat_stats current_stats(const permanent& object);
void expire_stat_modifiers(permanent& object);
