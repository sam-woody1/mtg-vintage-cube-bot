#pragma once

#include "event_choice.h"

struct target;

struct damage_recipient {
    int player;
    int permanent_id = 0;
    bool operator==(const damage_recipient& other) const {
        return permanent_id == other.permanent_id && (permanent_id > 0 || player == other.player);
    }
};

struct damage_hit {
    damage_recipient recipient;
    int amount;
    int source_id = 0;
    std::string source_name{};
    bool deathtouch = false;
    bool combat = false;
    bool preventable = true;
};

// Whether a permanent that has left the battlefield had this keyword (lifelink, deathtouch or infect) then.
bool last_had_keyword(const Battle& b, int object_id, keyword ability);
bool add_damage_shield(Battle& b, damage_recipient recipient, int amount, std::string source);
bool prevent_combat_damage_this_turn(Battle& b, std::string source);

namespace engine_detail {
struct prevention_effect {
    int id;
    std::string source;
    std::optional<damage_recipient> recipient;
    int remaining;
};

struct damage_batch {
    std::vector<damage_hit> hits;
    std::vector<damage_recipient> recipients;
    std::size_t next_recipient = 0;
    std::vector<std::size_t> eligible_hits;
    std::vector<std::size_t> eligible_effects;
};

std::optional<damage_recipient> capture_damage_recipient(const Battle& b, const target& selection);
void deal_damage(Battle& b, std::vector<damage_hit> hits);
bool answer_damage_choice(Battle& b, int selection, const std::vector<int>& distribution);
}
