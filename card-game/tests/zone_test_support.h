#pragma once

#include "test_support.h"

#include <map>
#include <set>

// The physical cards, bottom first (a shuffle gives them other object IDs).
inline std::vector<int> library_order(const Player& player) {
    std::vector<int> order;
    for (const auto& object : player.library) order.push_back(object.identity.id);
    return order;
}

inline std::map<int, int> cards_by_owner(const Battle& b) {
    std::map<int, int> physical_cards;
    std::set<int> object_ids;
    bool valid = true;
    const auto record = [&](int id, const card_identity& identity) {
        const bool new_object = object_ids.insert(id).second;
        const bool new_card = physical_cards.emplace(identity.id, identity.owner).second;
        valid = valid && new_object && new_card && id > 0 && identity.id > 0 &&
            identity.owner >= 0 && identity.owner < 2;
    };
    const auto record_zone = [&](const auto& objects, int owner) {
        for (const auto& object : objects) {
            valid = valid && (owner < 0 || object.identity.owner == owner);
            record(object.id, object.identity);
        }
    };
    for (int player = 0; player < 2; ++player) {
        const auto& state = b.players[player];
        record_zone(state.library, player);
        record_zone(state.hand, player);
        record_zone(state.graveyard, player);
        record_zone(state.battlefield, -1);
        for (const auto& object : state.battlefield) valid = valid && object.controller == player;
    }
    record_zone(b.exile, -1);
    for (const auto& entry : b.priority.stack) {
        if (entry.kind == stack_entry_kind::spell) {
            valid = valid && entry.physical_card.has_value();
            if (entry.physical_card) record(entry.id, *entry.physical_card);
        } else {
            const bool new_object = object_ids.insert(entry.id).second;
            valid = valid && !entry.physical_card && entry.id > 0 && new_object;
        }
    }
    CHECK(valid);
    return physical_cards;
}
