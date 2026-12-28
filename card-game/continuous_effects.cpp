#include "continuous_effects.h"
#include "battle.h"
#include "effects.h"
#include "static_abilities.h"

#include <algorithm>
#include <cstdint>
#include <deque>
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

// Keyword counters (rule 122.1b): a flying, lifelink, hexproof or indestructible counter gives the
// permanent that keyword, in layer 6 with the counter's timestamp (rules 613.1f, 613.7c).
constexpr std::pair<const char*, keyword> keyword_counters[] = {
    {"flying", keyword::flying}, {"lifelink", keyword::lifelink}, {"hexproof", keyword::hexproof},
    {"indestructible", keyword::indestructible}};

bool has_keyword_counter(const permanent& object, keyword ability) {
    for (const auto& [kind, granted] : keyword_counters)
        if (granted == ability && object.counter_count(kind) > 0) return true;
    return false;
}

projection printed(const permanent& object) {
    projection result{&object, {object.source->types, object.source->subtypes, printed_colors(object.source),
                                object.source->keywords, object.source->protections},
                      object.source->power.value_or(0), object.source->toughness.value_or(0)};
    // Dash: "As long as this permanent's dash cost was paid, it has haste" (rule 702.109a).
    if (object.dashed && !result.view.has_keyword(keyword::haste)) result.view.keywords.push_back(keyword::haste);
    // Lane R, reconfigure: "attached to a creature, it isn't a creature and has no creature types"
    // (rule 702.151b), as part of its printed characteristics.
    // MTGO cube, impending: "it's not a creature" while it has a time counter (rule 702.176a).
    if ((object.attached_to != 0 && result.view.has_keyword(keyword::reconfigure)) ||
        (object.impending && object.counter_count("time") > 0)) {
        auto& types = result.view.types;
        types.erase(std::remove(types.begin(), types.end(), card_type::creature), types.end());
        auto& subtypes = result.view.subtypes;
        subtypes.erase(std::remove_if(subtypes.begin(), subtypes.end(),
                                      [](const std::string& subtype) { return !is_noncreature_subtype(subtype); }),
                       subtypes.end());
    }
    return result;
}

layer operation_layer(continuous_operation operation) {
    switch (operation) {
        case continuous_operation::add_type:
        case continuous_operation::remove_type:
        case continuous_operation::set_type:
        case continuous_operation::add_subtype:
        case continuous_operation::set_subtypes:
        case continuous_operation::set_creature_types: return layer::type;
        case continuous_operation::add_colors:
        case continuous_operation::set_colors: return layer::color;
        case continuous_operation::grant_keyword:
        case continuous_operation::remove_keyword:
        case continuous_operation::remove_abilities:
        case continuous_operation::grant_protection: return layer::ability;
        case continuous_operation::set_stats: return layer::base_stats;
        case continuous_operation::adjust_stats:
        case continuous_operation::adjust_stats_per_count: return layer::stat_adjustments;
        case continuous_operation::swap_stats: return layer::stat_swap;
    }
    return layer::type;
}

// One effect in the layer system: a timed effect from Battle::continuous_effects, or a
// characteristic static ability of a permanent (static_abilities.h), which picks the permanents it
// affects with a target filter seen from its source.
struct layered {
    const continuous_change* change;
    const continuous_filter* filter;   // timed effects
    int target_id = 0;                 // 0: every permanent the filter or selector allows
    const target_filter* selector = nullptr;   // statics
    int selector_controller = -1;
    int excluded_id = 0;               // 'another': not the source
    // adjust_stats_per_count (lane R): a static ability's source, whose controller is "you" in the
    // count and whose counters per_source_counter counts. Null for a timed effect.
    const permanent* count_source = nullptr;
    int timestamp = 0;
    int graveyard_count = 0;   // per_graveyard: how many there are
};

// The object as the layers have made it so far, as a target filter sees it.
filter_subject projected_subject(const projection& object) {
    filter_subject subject;
    subject.types = object.view.types;
    subject.printed = &object.object->source.get();
    subject.subtypes = object.view.subtypes;
    subject.keywords = object.view.keywords;
    subject.colors = object.view.colors;
    subject.mana_value = object.object->source->mana_value();
    if (object.view.has_type(card_type::creature)) {
        subject.power = static_cast<int>(object.power);
        subject.toughness = static_cast<int>(object.toughness);
    }
    subject.controller = object.object->controller;
    subject.tapped = object.object->tapped;
    subject.attacking = object.object->attacking;
    return subject;
}

bool matches(const layered& effect, const projection& object) {
    if (effect.target_id != 0 && effect.target_id != object.object->id) return false;
    if (effect.selector) {
        if (effect.excluded_id != 0 && effect.excluded_id == object.object->id) return false;
        return effect.selector->empty() ||
               matches_filter(*effect.selector, projected_subject(object), effect.selector_controller);
    }
    if (!effect.filter) return true;
    const auto& filter = *effect.filter;
    return (!filter.controller || *filter.controller == object.object->controller) &&
        (!filter.type || object.view.has_type(*filter.type)) &&
        (filter.subtype.empty() || object.view.has_subtype(filter.subtype)) &&   // lane Y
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
        case continuous_operation::add_colors: view.colors |= change.colors; break;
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
        case continuous_operation::adjust_stats_per_count: break;   // needs the board: apply_layer
        case continuous_operation::add_subtype:
            for (const auto& subtype : change.subtypes)
                if (!view.has_subtype(subtype)) view.subtypes.push_back(subtype);
            break;
        case continuous_operation::set_subtypes: view.subtypes = change.subtypes; break;
        case continuous_operation::set_creature_types: {
            // A planeswalker card's printed subtypes are planeswalker types, and stay too.
            const bool walker = object.object->source->has_type(card_type::planeswalker);
            std::vector<std::string> kept;
            for (const auto& subtype : view.subtypes)
                if (is_noncreature_subtype(subtype) || (walker && object.object->source->has_subtype(subtype)))
                    kept.push_back(subtype);
            for (const auto& subtype : change.subtypes)
                if (std::find(kept.begin(), kept.end(), subtype) == kept.end()) kept.push_back(subtype);
            view.subtypes = std::move(kept);
            break;
        }
    }
}

bool reads_layer(const layered& effect, layer current) {
    if (effect.selector) {
        for (const auto& alternative : effect.selector->alternatives) {
            if (current == layer::type && (!alternative.types.empty() || !alternative.excluded_types.empty() ||
                                           !alternative.subtypes.empty()))
                return true;
            if (current == layer::color &&
                (alternative.colors != 0 || alternative.excluded_colors != 0 || alternative.colored))
                return true;
            if (current == layer::ability && !alternative.keywords.empty()) return true;
        }
        return false;
    }
    if (!effect.filter) return false;
    const auto& filter = *effect.filter;
    return (current == layer::type && (filter.type || !filter.subtype.empty())) || (current == layer::color && filter.color) ||
        (current == layer::ability && filter.ability);
}

bool depends_on(const layered& waiting, const layered& other, const std::vector<projection>& board) {
    for (const auto& object : board) {
        if (!matches(other, object)) continue;
        auto changed = object;
        apply(*other.change, changed);
        if (matches(waiting, object) != matches(waiting, changed)) return true;
    }
    return false;
}

std::size_t next_effect(const std::vector<const layered*>& pending, layer current,
                        const std::vector<projection>& board) {
    if (pending.size() < 2 || std::none_of(pending.begin(), pending.end(), [&](const auto* effect) {
        return reads_layer(*effect, current);
    })) return 0;

    const auto size = pending.size();
    std::vector<std::vector<bool>> reaches(size, std::vector<bool>(size));
    for (std::size_t i = 0; i < size; ++i) {
        if (!reads_layer(*pending[i], current)) continue;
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

// adjust_stats_per_count (lane R): how many times the bonus applies to this object. Counters on a
// static ability's source, or the permanents matching the filter, "you" being the source's
// controller (a static ability) or the object's (a timed effect: "this creature gets ...").
std::int64_t per_count(const layered& effect, const projection& object, const std::vector<projection>& board) {
    const auto& change = *effect.change;
    if (!change.per_source_counter.empty())
        return effect.count_source ? effect.count_source->counter_count(change.per_source_counter) : 0;
    if (change.per_graveyard) return effect.graveyard_count;
    if (!change.per_count) return 0;
    const int you = effect.count_source ? effect.count_source->controller : object.object->controller;
    std::int64_t count = 0;
    for (const auto& other : board)
        if (matches_filter(*change.per_count, projected_subject(other), you)) ++count;
    return count;
}

// `effects` are in timestamp order (rule 613.7).
void apply_layer(const std::vector<layered>& effects, layer current, std::vector<projection>& board) {
    std::vector<const layered*> pending;
    for (const auto& effect : effects)
        if (operation_layer(effect.change->operation) == current) pending.push_back(&effect);

    const auto apply_to_board = [&](const layered& effect) {
        if (effect.change->operation == continuous_operation::adjust_stats_per_count) {
            // Every matching object is counted for before any gets its bonus: the counts read
            // types (layer 4), which this layer doesn't change.
            std::vector<std::pair<projection*, std::int64_t>> bonuses;
            // With no source, it is an ability the object gained (Iron Man Armor's "This creature gets +1/+1 for each
            // artifact you control"): gone if the object has lost its abilities since.
            const auto lost = [&](const projection& object) {
                return !effect.count_source && std::any_of(effects.begin(), effects.end(), [&](const layered& other) {
                    return other.change->operation == continuous_operation::remove_abilities &&
                           other.timestamp >= effect.timestamp && matches(other, object);
                });
            };
            for (auto& object : board)
                if (matches(effect, object) && !lost(object)) bonuses.push_back({&object, per_count(effect, object, board)});
            for (auto& [object, count] : bonuses) {
                object->power += count * effect.change->stats.power;
                object->toughness += count * effect.change->stats.toughness;
            }
            return;
        }
        for (auto& object : board)
            if (matches(effect, object)) apply(*effect.change, object);
    };
    if (std::none_of(pending.begin(), pending.end(), [&](const auto* effect) {
        return reads_layer(*effect, current);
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

}

void engine_detail::remove_noncreatures_from_combat(Battle& b) {
    for (auto& player : b.players)
        for (auto& object : player.battlefield)
            if ((object.attacking || object.blocking_id >= 0) &&
                !current_has_type(b, object, card_type::creature)) {
                object.attacking = false;
                object.blocked = false;
                object.blocking_id = -1;
            }
}

bool is_noncreature_subtype(const std::string& subtype) {
    static const char* const names[] = {
        // Artifact types (rule 205.3g).
        "Attraction", "Blood", "Bobblehead", "Clue", "Contraption", "Equipment", "Food", "Fortification", "Gold",
        "Incubator", "Infinity", "Junk", "Lander", "Map", "Mutagen", "Powerstone", "Spacecraft", "Stone",
        "Terminus", "Treasure", "Vehicle",
        // Enchantment types (205.3h).
        "Aura", "Background", "Cartouche", "Case", "Class", "Curse", "Role", "Room", "Rune", "Saga", "Shard",
        "Shrine",
        // Land types (205.3i).
        "Cave", "Cloud", "Desert", "Forest", "Gate", "Island", "Lair", "Locus", "Mine", "Mountain", "Plains",
        "Planet", "Power-Plant", "Sphere", "Swamp", "Tower", "Town", "Urza's"};
    return std::any_of(std::begin(names), std::end(names), [&](const char* name) { return subtype == name; });
}

bool permanent_characteristics::has_type(card_type type) const {
    return std::find(types.begin(), types.end(), type) != types.end();
}

bool permanent_characteristics::has_subtype(const std::string& subtype) const {
    return std::find(subtypes.begin(), subtypes.end(), subtype) != subtypes.end();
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
    b.continuous_effects.back().timestamp = b.next_timestamp++;
    // Losing its abilities can also stop a permanent from being a creature (Kaito).
    if (operation_layer(effect.change.operation) == layer::type ||
        effect.change.operation == continuous_operation::remove_abilities)
        engine_detail::remove_noncreatures_from_combat(b);
    return true;
}

void expire_until_turn_of(Battle& b, int player) {
    b.players[player].sorceries_as_flash = false;
    b.players[player].protection_from_everything = false;
    auto& effects = b.continuous_effects;
    effects.erase(std::remove_if(effects.begin(), effects.end(),
                                 [&](const continuous_effect& effect) { return effect.until_turn_of == player; }),
                  effects.end());
    auto& triggers = b.turn_triggers;
    triggers.erase(std::remove_if(triggers.begin(), triggers.end(),
                                  [&](const turn_trigger& each) { return each.until_turn_of == player; }),
                   triggers.end());
}

void expire_continuous_effects(Battle& b) {
    auto& effects = b.continuous_effects;
    const auto expired = [&](const continuous_effect& effect) {
        return effect.expires_at_cleanup || (effect.target_id != 0 && !engine_detail::still_exists(b, effect.target_id)) ||
               (effect.while_source_id != 0 && !find_permanent(b, effect.while_source_id));
    };
    effects.erase(std::remove_if(effects.begin(), effects.end(), expired), effects.end());
}

bool no_continuous_effects(const Battle& b) {
    return b.continuous_effects.empty() && !any_characteristic_statics(b);
}

static permanent_characteristics characteristics(const Battle& b, const permanent& object,
                                                bool entering) {
    if (no_continuous_effects(b)) {
        auto base = printed(object);
        base.view.stats = current_stats(object);
        return std::move(base.view);
    }
    std::vector<layered> effects;
    std::deque<continuous_change> chosen_changes;   // lane V: statics filled in with their source's choice
    std::vector<active_static> defining;   // characteristic-defining power (rule 604.3, layer 7a)
    for (const auto& active : active_statics(b, true)) {
        const auto& ability = *active.ability;
        const int when = active.source->timestamp;
        if (ability.effect == static_effect::power_equals_count ||
            ability.effect == static_effect::stats_equal_domain ||
            ability.effect == static_effect::stats_equal_graveyard_types)
            defining.push_back(active);
        if (ability.effect == static_effect::become_creature) {   // lane Y (Kaito): layers 4 and 7b
            continuous_change change;
            const auto add = [&] {
                chosen_changes.push_back(change);
                effects.push_back({&chosen_changes.back(), nullptr, active.source->id});
                effects.back().timestamp = when;
            };
            change.operation = continuous_operation::set_type;
            change.type = card_type::creature;
            add();
            change.operation = continuous_operation::set_subtypes;
            change.subtypes = ability.change.subtypes;
            add();
            change.operation = continuous_operation::set_stats;
            change.stats = ability.change.stats;
            add();
            continue;
        }
        if (ability.effect == static_effect::paint_everything) {   // MTGO cube: every permanent, in layer 5
            static const target_filter everything{};
            continuous_change change;
            change.operation = continuous_operation::add_colors;
            change.colors = color_named(active.source->chosen_name);
            chosen_changes.push_back(change);
            layered paint{&chosen_changes.back(), nullptr};
            paint.selector = &everything;
            paint.timestamp = when;
            effects.push_back(paint);
            continue;
        }
        if (ability.effect != static_effect::adjust_stats && ability.effect != static_effect::grant_keyword &&
            ability.effect != static_effect::add_subtype)
            continue;
        layered effect{&ability.change, nullptr};
        effect.timestamp = when;
        // Lane V: "protection from the chosen player" and "is the chosen type" read what the source
        // chose as it entered; with nothing chosen, there is nothing to apply.
        if (ability.change.shield.from_chosen_player || ability.change.chosen_subtype) {
            auto filled = ability.change;
            if (filled.shield.from_chosen_player) {
                if (active.source->chosen_player < 0) continue;
                filled.shield.player = active.source->chosen_player;
                filled.shield.from_chosen_player = false;
            }
            if (filled.chosen_subtype) {
                if (active.source->chosen_name.empty()) continue;
                filled.subtypes = {active.source->chosen_name};
                filled.chosen_subtype = false;
            }
            chosen_changes.push_back(std::move(filled));
            effect.change = &chosen_changes.back();
        }
        effect.count_source = active.source;
        if (ability.change.per_graveyard)
            effect.graveyard_count = graveyard_matching(b, active.source->controller, *ability.change.per_graveyard);
        if (ability.affects_self) {
            effect.target_id = active.source->id;
        } else if (ability.affects_attached) {
            if (active.source->attached_to == 0) continue;
            effect.target_id = active.source->attached_to;
        } else {
            effect.selector = &ability.filter;
            effect.selector_controller = active.source->controller;
            if (ability.filter.another) effect.excluded_id = active.source->id;
        }
        effects.push_back(effect);
    }
    for (const auto& timed : b.continuous_effects)
        if (timed.while_source_id == 0 || find_permanent(b, timed.while_source_id)) {
            effects.push_back({&timed.change, &timed.filter, timed.target_id});
            effects.back().timestamp = timed.timestamp;
        }
    // Keyword counters, and "becomes N/N until end of turn" kept on the permanent itself.
    for (const auto& player : b.players)
        for (const auto& member : player.battlefield) {
            if (member.id == 0) continue;
            const auto add = [&](continuous_change change, int when) {
                chosen_changes.push_back(std::move(change));
                effects.push_back({&chosen_changes.back(), nullptr, member.id});
                effects.back().timestamp = when;
            };
            if (!member.counters.empty())
                for (const auto& [kind, granted] : keyword_counters) {
                    if (member.counter_count(kind) == 0) continue;
                    const auto when = member.counter_timestamps.find(kind);
                    continuous_change change;
                    change.operation = continuous_operation::grant_keyword;
                    change.ability = granted;
                    add(std::move(change), when == member.counter_timestamps.end() ? member.timestamp : when->second);
                }
            for (const auto& modifier : member.stat_modifiers) {
                if (modifier.operation != stat_operation::set) continue;
                continuous_change change;
                change.operation = continuous_operation::set_stats;
                change.stats = modifier.value;
                add(std::move(change), modifier.timestamp);
            }
        }
    std::stable_sort(effects.begin(), effects.end(),
                     [](const layered& left, const layered& right) { return left.timestamp < right.timestamp; });

    // Dependency order can depend on other permanents. When none of the
    // selectors reads its own layer, only the requested permanent is needed.
    // A count reads every permanent, as the earlier layers have made it.
    const bool needs_board = !defining.empty() || std::any_of(effects.begin(), effects.end(), [](const layered& effect) {
            return reads_layer(effect, operation_layer(effect.change->operation)) ||
                   (effect.change->operation == continuous_operation::adjust_stats_per_count &&
                    effect.change->per_count);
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
    apply_layer(effects, layer::type, board);
    apply_layer(effects, layer::color, board);
    apply_layer(effects, layer::ability, board);
    // Layer 7a: "power is equal to the number of ...", counted with types and abilities applied.
    // Domain: "power and toughness are each equal to the number of basic land types among lands
    // you control", with the land types the type layer has given them.
    // Lhurgoyfs: card types among cards in all graveyards, toughness that number plus `amount`.
    struct definition { std::size_t at; std::int64_t count; bool toughness; int toughness_bonus = 0; };
    std::vector<definition> defined;
    for (const auto& active : defining)
        for (std::size_t i = 0; i < board.size(); ++i) {
            if (board[i].object->id != active.source->id) continue;
            if (active.ability->effect == static_effect::stats_equal_graveyard_types) {
                defined.push_back({i, active.ability->own_graveyard ? graveyard_card_types(b, active.source->controller)
                                                                    : graveyard_card_types(b), true, active.ability->amount});
                continue;
            }
            std::int64_t count = 0;
            if (active.ability->effect == static_effect::stats_equal_domain) {
                for (const char* type : {"Plains", "Island", "Swamp", "Mountain", "Forest"})
                    if (std::any_of(board.begin(), board.end(), [&](const projection& other) {
                            return other.object->controller == active.source->controller &&
                                   other.view.has_type(card_type::land) && other.view.has_subtype(type);
                        }))
                        ++count;
            } else {
                for (const auto& other : board)
                    if (matches_filter(active.ability->object_filter, projected_subject(other),
                                       active.source->controller))
                        ++count;
            }
            defined.push_back({i, count, active.ability->effect == static_effect::stats_equal_domain});
        }
    for (const auto& each : defined) {
        board[each.at].power = each.count;
        if (each.toughness) board[each.at].toughness = each.count + each.toughness_bonus;
    }
    apply_layer(effects, layer::base_stats, board);
    apply_local_stats(board, stat_operation::adjust, continuous_operation::adjust_stats);
    for (auto& item : board) {   // +1/+1 and -1/-1 counters (rule 613.4c)
        const int net = item.object->counter_count("+1/+1") - item.object->counter_count("-1/-1");
        item.power += net;
        item.toughness += net;
    }
    apply_layer(effects, layer::stat_adjustments, board);
    apply_local_stats(board, stat_operation::swap, continuous_operation::swap_stats);
    apply_layer(effects, layer::stat_swap, board);
    return result(board[index]);
}

permanent_characteristics current_characteristics(const Battle& b, const permanent& object) {
    return characteristics(b, object, false);
}

permanent_characteristics entering_characteristics(const Battle& b, const permanent& object) {
    return characteristics(b, object, true);
}

bool current_has_type(const Battle& b, const permanent& object, card_type type) {
    return no_continuous_effects(b) ? object.source->has_type(type) :
        current_characteristics(b, object).has_type(type);
}

bool current_has_subtype(const Battle& b, const permanent& object, const std::string& subtype) {
    return no_continuous_effects(b) ? object.source->has_subtype(subtype) :
        current_characteristics(b, object).has_subtype(subtype);
}

bool current_has_keyword(const Battle& b, const permanent& object, keyword ability) {
    // A dashed permanent's haste is its own (printed()).
    return no_continuous_effects(b) ? object.source->has_keyword(ability) || has_keyword_counter(object, ability) ||
                                          (object.dashed && ability == keyword::haste)
                                    : current_characteristics(b, object).has_keyword(ability);
}

bool has_printed_abilities(const Battle& b, const permanent& object) {
    return no_continuous_effects(b) || current_characteristics(b, object).printed_abilities;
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
