#include "continuous_effects.h"
#include "battle.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>

namespace {
enum class layer { type, color, ability, base_stats, stat_adjustments, stat_swap };

struct projection {
    const permanent* object;
    permanent_characteristics view;
    std::int64_t power;
    std::int64_t toughness;
};

projection printed(const permanent& object) {
    return {&object, {object.source->types, printed_colors(object.source), object.source->keywords, {}},
            object.source->power.value_or(0), object.source->toughness.value_or(0)};
}

layer operation_layer(continuous_operation operation) {
    switch (operation) {
        case continuous_operation::add_type:
        case continuous_operation::remove_type:
        case continuous_operation::set_type: return layer::type;
        case continuous_operation::set_colors: return layer::color;
        case continuous_operation::grant_keyword:
        case continuous_operation::remove_keyword:
        case continuous_operation::remove_abilities:
        case continuous_operation::grant_protection: return layer::ability;
        case continuous_operation::set_stats: return layer::base_stats;
        case continuous_operation::adjust_stats: return layer::stat_adjustments;
        case continuous_operation::swap_stats: return layer::stat_swap;
    }
    return layer::type;
}

bool matches(const continuous_effect& effect, const projection& object) {
    const auto& filter = effect.filter;
    return (effect.target_id == 0 || effect.target_id == object.object->id) &&
        (!filter.controller || *filter.controller == object.object->controller) &&
        (!filter.type || object.view.has_type(*filter.type)) &&
        (!filter.color || (object.view.colors & color_bit(*filter.color)) != 0) &&
        (!filter.ability || object.view.has_keyword(*filter.ability));
}

template<class T>
void remove_value(std::vector<T>& values, T value) {
    values.erase(std::remove(values.begin(), values.end(), value), values.end());
}

void apply(const continuous_change& change, projection& object) {
    auto& view = object.view;
    switch (change.operation) {
        case continuous_operation::add_type:
            if (!view.has_type(change.type)) view.types.push_back(change.type);
            break;
        case continuous_operation::remove_type: remove_value(view.types, change.type); break;
        case continuous_operation::set_type: view.types.assign(1, change.type); break;
        case continuous_operation::set_colors: view.colors = change.colors; break;
        case continuous_operation::grant_keyword:
            if (!view.has_keyword(change.ability)) view.keywords.push_back(change.ability);
            break;
        case continuous_operation::remove_keyword: remove_value(view.keywords, change.ability); break;
        case continuous_operation::remove_abilities:
            view.keywords.clear();
            view.protections.clear();
            view.printed_abilities = false;
            break;
        case continuous_operation::grant_protection: view.protections.push_back(change.shield); break;
        case continuous_operation::set_stats:
            object.power = change.stats.power;
            object.toughness = change.stats.toughness;
            break;
        case continuous_operation::adjust_stats:
            object.power += change.stats.power;
            object.toughness += change.stats.toughness;
            break;
        case continuous_operation::swap_stats: std::swap(object.power, object.toughness); break;
    }
}

bool reads_layer(const continuous_filter& filter, layer current) {
    return (current == layer::type && filter.type) || (current == layer::color && filter.color) ||
        (current == layer::ability && filter.ability);
}

bool depends_on(const continuous_effect& waiting, const continuous_effect& other,
                const std::vector<projection>& board) {
    for (const auto& object : board) {
        if (!matches(other, object)) continue;
        auto changed = object;
        apply(other.change, changed);
        if (matches(waiting, object) != matches(waiting, changed)) return true;
    }
    return false;
}

std::size_t next_effect(const std::vector<const continuous_effect*>& pending, layer current,
                        const std::vector<projection>& board) {
    if (pending.size() < 2 || std::none_of(pending.begin(), pending.end(), [&](const auto* effect) {
        return reads_layer(effect->filter, current);
    })) return 0;

    const auto size = pending.size();
    std::vector<std::vector<bool>> reaches(size, std::vector<bool>(size));
    for (std::size_t i = 0; i < size; ++i) {
        if (!reads_layer(pending[i]->filter, current)) continue;
        for (std::size_t j = 0; j < size; ++j)
            if (i != j) reaches[i][j] = depends_on(*pending[i], *pending[j], board);
    }
    // A cycle uses timestamp order internally. Each member still waits for
    // effects outside its cycle that it depends on.
    for (std::size_t via = 0; via < size; ++via)
        for (std::size_t i = 0; i < size; ++i)
            if (reaches[i][via])
                for (std::size_t j = 0; j < size; ++j)
                    reaches[i][j] = reaches[i][j] || reaches[via][j];
    for (std::size_t i = 0; i < size; ++i) {
        bool waiting = false;
        for (std::size_t j = 0; j < size && !waiting; ++j)
            waiting = reaches[i][j] && !reaches[j][i];
        if (!waiting) return i;
    }
    return 0;
}

void apply_layer(const Battle& b, layer current, std::vector<projection>& board) {
    std::vector<const continuous_effect*> pending;
    for (const auto& effect : b.continuous_effects)
        if (operation_layer(effect.change.operation) == current) pending.push_back(&effect);

    const auto apply_to_board = [&](const continuous_effect& effect) {
        for (auto& object : board)
            if (matches(effect, object)) apply(effect.change, object);
    };
    if (std::none_of(pending.begin(), pending.end(), [&](const auto* effect) {
        return reads_layer(effect->filter, current);
    })) {
        for (const auto* effect : pending) apply_to_board(*effect);
        return;
    }
    while (!pending.empty()) {
        const auto next = next_effect(pending, current, board);
        apply_to_board(*pending[next]);
        pending.erase(pending.begin() + next);
    }
}

void apply_local_stats(std::vector<projection>& board, stat_operation operation,
                       continuous_operation change) {
    for (auto& item : board)
        for (const auto& modifier : item.object->stat_modifiers)
            if (modifier.operation == operation)
                apply({change, {}, {}, 0, modifier.value}, item);
}

permanent_characteristics result(projection& object) {
    const auto limit = [](std::int64_t value) {
        return static_cast<int>(std::clamp<std::int64_t>(value, std::numeric_limits<int>::min(),
                                                      std::numeric_limits<int>::max()));
    };
    object.view.stats = {limit(object.power), limit(object.toughness)};
    return std::move(object.view);
}

void remove_noncreatures_from_combat(Battle& b) {
    for (auto& player : b.players)
        for (auto& object : player.battlefield)
            if ((object.attacking || object.blocking_id >= 0) &&
                !current_has_type(b, object, card_type::creature)) {
                object.attacking = false;
                object.blocked = false;
                object.blocking_id = -1;
            }
}
}

bool permanent_characteristics::has_type(card_type type) const {
    return std::find(types.begin(), types.end(), type) != types.end();
}

bool permanent_characteristics::has_keyword(keyword ability) const {
    return std::find(keywords.begin(), keywords.end(), ability) != keywords.end();
}

bool add_continuous_effect(Battle& b, const continuous_effect& effect) {
    if (b.step == turn_step::game_over || effect.target_id < 0 ||
        (effect.target_id != 0 && !find_permanent(b, effect.target_id))) return false;
    if (effect.filter.controller && (*effect.filter.controller < 0 || *effect.filter.controller > 1))
        return false;
    b.continuous_effects.push_back(effect);
    if (operation_layer(effect.change.operation) == layer::type) remove_noncreatures_from_combat(b);
    return true;
}

void expire_continuous_effects(Battle& b) {
    auto& effects = b.continuous_effects;
    const auto expired = [&](const continuous_effect& effect) {
        return effect.expires_at_cleanup || (effect.target_id != 0 && !find_permanent(b, effect.target_id));
    };
    effects.erase(std::remove_if(effects.begin(), effects.end(), expired), effects.end());
}

static permanent_characteristics characteristics(const Battle& b, const permanent& object,
                                                bool entering) {
    if (b.continuous_effects.empty()) {
        auto base = printed(object);
        base.view.stats = current_stats(object);
        return std::move(base.view);
    }

    // Dependency order can depend on other permanents. When none of the
    // selectors reads its own layer, only the requested permanent is needed.
    const bool needs_board = std::any_of(b.continuous_effects.begin(), b.continuous_effects.end(),
        [](const continuous_effect& effect) {
            return reads_layer(effect.filter, operation_layer(effect.change.operation));
        });
    std::vector<projection> board;
    board.reserve(needs_board ? b.players[0].battlefield.size() + b.players[1].battlefield.size() : 1);
    std::size_t index = 0;
    bool present = false;
    for (const auto& player : b.players)
        for (const auto& member : player.battlefield) {
            if (&member == &object || (object.id > 0 && member.id == object.id)) {
                index = board.size();
                present = true;
                board.push_back(printed(member));
            } else if (needs_board) {
                board.push_back(printed(member));
            }
        }
    if (entering) {
        index = board.size();
        board.push_back(printed(object));
    } else if (!present) {
        auto base = printed(object);
        base.view.stats = current_stats(object);
        return std::move(base.view);
    }
    apply_layer(b, layer::type, board);
    apply_layer(b, layer::color, board);
    apply_layer(b, layer::ability, board);
    apply_local_stats(board, stat_operation::set, continuous_operation::set_stats);
    apply_layer(b, layer::base_stats, board);
    apply_local_stats(board, stat_operation::adjust, continuous_operation::adjust_stats);
    for (auto& item : board) {   // +1/+1 and -1/-1 counters (rule 613.4c)
        const int net = item.object->counter_count("+1/+1") - item.object->counter_count("-1/-1");
        item.power += net;
        item.toughness += net;
    }
    apply_layer(b, layer::stat_adjustments, board);
    apply_local_stats(board, stat_operation::swap, continuous_operation::swap_stats);
    apply_layer(b, layer::stat_swap, board);
    return result(board[index]);
}

permanent_characteristics current_characteristics(const Battle& b, const permanent& object) {
    return characteristics(b, object, false);
}

permanent_characteristics entering_characteristics(const Battle& b, const permanent& object) {
    return characteristics(b, object, true);
}

bool current_has_type(const Battle& b, const permanent& object, card_type type) {
    return b.continuous_effects.empty() ? object.source->has_type(type) :
        current_characteristics(b, object).has_type(type);
}

bool current_has_keyword(const Battle& b, const permanent& object, keyword ability) {
    return b.continuous_effects.empty() ? object.source->has_keyword(ability) :
        current_characteristics(b, object).has_keyword(ability);
}

bool has_printed_abilities(const Battle& b, const permanent& object) {
    return b.continuous_effects.empty() || current_characteristics(b, object).printed_abilities;
}

color_mask cost_colors(const mana_cost& cost) {
    static constexpr card_color by_index[] = {card_color::white, card_color::blue, card_color::black,
                                              card_color::red, card_color::green};
    const auto bit = [](mana_color color) { return color_bit(by_index[static_cast<int>(color)]); };
    color_mask colors = 0;
    if (cost.w_cost > 0) colors |= color_bit(card_color::white);
    if (cost.u_cost > 0) colors |= color_bit(card_color::blue);
    if (cost.b_cost > 0) colors |= color_bit(card_color::black);
    if (cost.r_cost > 0) colors |= color_bit(card_color::red);
    if (cost.g_cost > 0) colors |= color_bit(card_color::green);
    for (const auto& symbol : cost.hybrid) colors |= bit(symbol.first) | bit(symbol.second);
    for (int i = 0; i < 5; ++i)
        if (cost.phyrexian[i] > 0) colors |= color_bit(by_index[i]);
    return colors;
}
