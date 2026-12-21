#include "sacrifice_costs.h"
#include "battle.h"
#include "effects.h"

#include <algorithm>

namespace {
bool fits(const Battle& b, int player, int source_id, const sacrifice_requirement& requirement, int id) {
    if (requirement.another && id == source_id) return false;
    // A player's battlefield holds exactly the permanents they control.
    const permanent* object = nullptr;
    for (const auto& each : b.players[player].battlefield)
        if (each.id == id) object = &each;
    if (!object) return false;
    return requirement.filter.empty() ||
           matches_filter(requirement.filter, permanent_filter_subject(b, *object), player);
}

// Tries every assignment of distinct permanents to the requirements, in order.
bool assign(const Battle& b, int player, int source_id, const std::vector<sacrifice_requirement>& requirements,
            std::size_t next, std::vector<int>& used) {
    if (next == requirements.size()) return true;
    // Lane Y: "Sacrifice ten nonland permanents": in battlefield order, so each set is tried once.
    bool after = !requirements[next].repeated || used.empty();
    for (const auto& each : b.players[player].battlefield) {
        if (!after) {
            after = each.id == used.back();
            continue;
        }
        if (std::find(used.begin(), used.end(), each.id) != used.end() ||
            !fits(b, player, source_id, requirements[next], each.id)) continue;
        used.push_back(each.id);
        if (assign(b, player, source_id, requirements, next + 1, used)) return true;
        used.pop_back();
    }
    return false;
}
}

std::optional<std::vector<int>> engine_detail::check_sacrifices(
    const Battle& b, int player, int source_id, const std::vector<sacrifice_requirement>& requirements,
    const std::vector<int>& picks) {
    if (player < 0 || player > 1 || picks.size() != requirements.size()) return std::nullopt;
    for (std::size_t i = 0; i < picks.size(); ++i) {
        if (std::find(picks.begin(), picks.begin() + i, picks[i]) != picks.begin() + i) return std::nullopt;
        if (!fits(b, player, source_id, requirements[i], picks[i])) return std::nullopt;
    }
    return picks;
}

bool engine_detail::can_sacrifice(const Battle& b, int player, int source_id,
                                  const std::vector<sacrifice_requirement>& requirements) {
    std::vector<int> used;
    return player >= 0 && player <= 1 && assign(b, player, source_id, requirements, 0, used);
}
