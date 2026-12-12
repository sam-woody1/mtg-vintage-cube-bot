#include "stats.h"
#include "battle.h"
#include "continuous_effects.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>

combat_stats current_stats(const permanent& object) {
    std::int64_t power = object.source->power.value_or(0);
    std::int64_t toughness = object.source->toughness.value_or(0);

    // The modifier list is in application order. Each operation class uses that
    // order independently so setting a base value cannot erase an adjustment.
    for (const auto& modifier : object.stat_modifiers) {
        if (modifier.operation == stat_operation::set) {
            power = modifier.value.power;
            toughness = modifier.value.toughness;
        }
    }
    for (const auto& modifier : object.stat_modifiers) {
        if (modifier.operation == stat_operation::adjust) {
            power += modifier.value.power;
            toughness += modifier.value.toughness;
        }
    }
    // +1/+1 and -1/-1 counters apply with the other adjustments (rule 613.4c).
    const int net = object.counter_count("+1/+1") - object.counter_count("-1/-1");
    power += net;
    toughness += net;
    for (const auto& modifier : object.stat_modifiers)
        if (modifier.operation == stat_operation::swap) std::swap(power, toughness);

    const auto to_int = [](std::int64_t value) {
        return static_cast<int>(std::clamp<std::int64_t>(value, std::numeric_limits<int>::min(),
                                                      std::numeric_limits<int>::max()));
    };
    return {to_int(power), to_int(toughness)};
}

void expire_stat_modifiers(permanent& object) {
    auto& modifiers = object.stat_modifiers;
    const auto expires = [](const stat_modifier& modifier) { return modifier.expires_at_cleanup; };
    modifiers.erase(std::remove_if(modifiers.begin(), modifiers.end(), expires), modifiers.end());
}

int current_power(const Battle& b, const permanent& object) {
    if (b.continuous_effects.empty()) return current_stats(object).power;
    return current_characteristics(b, object).stats.power;
}

int current_toughness(const Battle& b, const permanent& object) {
    if (b.continuous_effects.empty()) return current_stats(object).toughness;
    return current_characteristics(b, object).stats.toughness;
}
