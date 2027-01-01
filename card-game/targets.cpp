#include "effects.h"
#include "battle.h"
#include "continuous_effects.h"
#include "protection.h"
#include "static_abilities.h"
#include "zones.h"

#include <algorithm>
#include <functional>

bool engine_detail::no_target(const target& selection) {
    return selection.player_index < 0 && selection.permanent_index < 0 && selection.permanent_id == 0 &&
           selection.stack_id == 0 && selection.graveyard_id == 0 && selection.exile_id == 0;
}

bool engine_detail::no_target(const stack_target& stored) {
    return stored.player_index < 0 && stored.permanent_id == 0 && stored.stack_id == 0 && stored.graveyard_id == 0 &&
           stored.exile_id == 0;
}

bool engine_detail::is_chosen_target(target_kind kind) {
    return kind == target_kind::any || kind == target_kind::creature ||
           kind == target_kind::player || kind == target_kind::spell || kind == target_kind::permanent ||
           kind == target_kind::exile_card || kind == target_kind::target_opponent || is_graveyard_card_target(kind) ||
           kind == target_kind::ability || kind == target_kind::spell_or_ability ||
           kind == target_kind::spell_or_permanent;
}

std::vector<std::size_t> instruction_order(const card& c, effect_event event, int ability_index,
                                           const std::vector<int>& modes) {
    std::vector<std::size_t> order;
    const auto belongs = [&](const effect& e) { return e.event == event && e.ability_index == ability_index; };
    for (std::size_t i = 0; i < c.effects.size(); ++i)
        if (belongs(c.effects[i]) && c.effects[i].mode == 0) order.push_back(i);
    for (int mode : modes)
        for (std::size_t i = 0; i < c.effects.size(); ++i)
            if (belongs(c.effects[i]) && c.effects[i].mode == mode) order.push_back(i);
    return order;
}

const card::mode_rule* mode_rule_of(const card& c, effect_event event, int ability_index) {
    if (event == effect_event::cast) return c.modes ? &*c.modes : nullptr;
    for (const auto& modal : c.ability_modes)
        if (modal.event == event && modal.ability_index == ability_index) return &modal.rule;
    return nullptr;
}

std::optional<std::vector<int>> sorted_modes(const card::mode_rule* rule, std::vector<int> modes, int x) {
    if (!rule) return modes.empty() ? std::optional<std::vector<int>>{std::vector<int>{}} : std::nullopt;
    const int chosen = static_cast<int>(modes.size());
    if (chosen < rule->choose_min || chosen > rule->choose_max) return std::nullopt;
    if (rule->max_is_x && chosen > std::max(x, 0)) return std::nullopt;
    std::sort(modes.begin(), modes.end());
    for (std::size_t i = 0; i < modes.size(); ++i) {
        if (modes[i] < 1 || modes[i] > rule->count) return std::nullopt;
        if (!rule->repeatable && i > 0 && modes[i] == modes[i - 1]) return std::nullopt;
    }
    return modes;
}

std::vector<std::vector<int>> mode_choices(const card::mode_rule* rule, std::size_t limit, int x) {
    if (!rule) return {{}};
    std::vector<std::vector<int>> result;
    const int most = rule->max_is_x ? std::min(rule->choose_max, std::max(x, 0)) : rule->choose_max;
    for (int k = std::max(rule->choose_min, 0); k <= most && result.size() < limit; ++k) {
        std::vector<int> pick;
        const std::function<void(int)> extend = [&](int from) {
            if (result.size() >= limit) return;
            if (static_cast<int>(pick.size()) == k) {
                result.push_back(pick);
                return;
            }
            const int remaining = k - static_cast<int>(pick.size()) - 1;
            const int last = rule->repeatable ? rule->count : rule->count - remaining;
            for (int mode = from; mode <= last && result.size() < limit; ++mode) {
                pick.push_back(mode);
                extend(rule->repeatable ? mode : mode + 1);
                pick.pop_back();
            }
        };
        extend(1);
    }
    return result;
}

std::vector<target_spec> targets_needed(const card& c, effect_event when, int ability_index, int source_object_id,
                                        const std::vector<int>& modes, std::size_t divided_targets) {
    std::vector<target_spec> specs;
    for (std::size_t i : instruction_order(c, when, ability_index, modes)) {
        const effect& e = c.effects[i];
        if (!engine_detail::is_chosen_target(e.target)) continue;
        target_spec spec{e.target, e.filter, e.filter.another ? source_object_id : 0, source_object_id,
                         printed_colors(c), when == effect_event::cast, e.target_optional, e.target_group};
        spec.source_instant = when == effect_event::cast && c.has_type(card_type::instant);
        spec.group_mana_value = e.group_mana_value;
        spec.own_trigger = e.action == effect_action::copy_trigger;
        spec.graveyard_this_turn = e.graveyard_this_turn;
        spec.owner_controls_previous = e.action == effect_action::weld && is_graveyard_card_target(e.target);
        if (e.targets_x) {
            spec.group = divided_target_group;
            for (std::size_t n = 0; n < divided_targets; ++n) specs.push_back(spec);
            continue;
        }
        if (e.divided) {
            spec.group = divided_target_group;
            spec.optional = divided_targets == 0;
            for (std::size_t n = 0; n < std::max<std::size_t>(divided_targets, 1); ++n) specs.push_back(spec);
            continue;
        }
        specs.push_back(spec);
    }
    return specs;
}

std::size_t counted_target_slots(const card& c, effect_event event, int ability_index, int x, std::size_t division) {
    for (const effect& e : c.effects)
        if (e.targets_x && e.event == event && e.ability_index == ability_index)
            return static_cast<std::size_t>(std::max(x, 0));
    return division;
}

std::size_t engine_detail::counted_targets(const stack_entry& entry) {
    return counted_target_slots(entry.source, entry.event, entry.ability_index, entry.x, entry.division.size());
}

const effect* divided_instruction(const card& c, effect_event when, int ability_index, const std::vector<int>& modes) {
    for (std::size_t i : instruction_order(c, when, ability_index, modes))
        if (c.effects[i].divided) return &c.effects[i];
    return nullptr;
}

bool division_fits(const card& c, effect_event when, int ability_index, const std::vector<int>& modes, int x,
                   const std::vector<int>& division, const std::vector<stack_target>& captured) {
    const effect* divided = divided_instruction(c, when, ability_index, modes);
    if (!divided) return division.empty();
    const int total = divided->amount_is_x ? x : divided->amount;
    if (division.empty()) {
        std::size_t at = 0;
        for (std::size_t i : instruction_order(c, when, ability_index, modes)) {
            const effect& e = c.effects[i];
            if (!engine_detail::is_chosen_target(e.target)) continue;
            if (&e == divided) return at < captured.size() && (engine_detail::no_target(captured[at]) || total >= 1);
            ++at;
        }
        return false;
    }
    int sum = 0;
    for (int amount : division) {
        if (amount < 1) return false;
        sum += amount;
    }
    return sum == total;
}

namespace {
template <typename T>
bool contains(const std::vector<T>& items, T item) {
    return std::find(items.begin(), items.end(), item) != items.end();
}

struct described_subject {
    const filter_subject& subject;
    bool has_type(card_type type) const { return contains(subject.types, type); }
    bool has_subtype(const std::string& subtype) const {
        return subject.subtypes ? contains(*subject.subtypes, subtype) : subject.printed && subject.printed->has_subtype(subtype);
    }
    bool has_keyword(keyword ability) const {
        return subject.keywords ? contains(*subject.keywords, ability) : subject.printed && subject.printed->has_keyword(ability);
    }
    color_mask colors() const { return subject.colors; }
    int mana_value() const { return subject.mana_value; }
    std::optional<int> power() const { return subject.power; }
    std::optional<int> toughness() const { return subject.toughness; }
    const card* printed() const { return subject.printed; }
    int controller() const { return subject.controller; }
    std::optional<bool> tapped() const { return subject.tapped; }
    std::optional<bool> attacking() const { return subject.attacking; }
    int plus_one_counters() const { return subject.plus_one_counters; }
};

struct battlefield_subject {
    current_view view;
    const permanent& object;
    bool has_type(card_type type) const { return view.has_type(type); }
    bool has_subtype(const std::string& subtype) const { return view.has_subtype(subtype); }
    bool has_keyword(keyword ability) const { return view.has_keyword(ability); }
    color_mask colors() const { return view.colors(); }
    int mana_value() const { return object.source->mana_value(); }
    std::optional<int> power() const {
        return has_type(card_type::creature) ? std::optional<int>(view.stats().power) : std::nullopt;
    }
    std::optional<int> toughness() const {
        return has_type(card_type::creature) ? std::optional<int>(view.stats().toughness) : std::nullopt;
    }
    const card* printed() const { return &object.source.get(); }
    int controller() const { return object.controller; }
    std::optional<bool> tapped() const { return object.tapped; }
    std::optional<bool> attacking() const { return object.attacking; }
    int plus_one_counters() const { return object.counter_count("+1/+1"); }
};

template <class Subject>
std::optional<int> stat_value(const Subject& subject, filter_stat stat) {
    switch (stat) {
        case filter_stat::mana_value: return subject.mana_value();
        case filter_stat::power: return subject.power();
        case filter_stat::toughness: return subject.toughness();
        case filter_stat::power_plus_toughness: {
            const auto power = subject.power(), toughness = subject.toughness();
            if (!power || !toughness) return std::nullopt;
            return *power + *toughness;
        }
    }
    return std::nullopt;
}

template <class Subject>
bool matches_alternative(const target_alternative& alternative, const Subject& subject, int chooser) {
    const auto all = [](const auto& wanted, const auto& has) { return std::all_of(wanted.begin(), wanted.end(), has); };
    const auto none = [](const auto& unwanted, const auto& has) { return std::none_of(unwanted.begin(), unwanted.end(), has); };
    if (alternative.controller == filter_controller::you && subject.controller() != chooser) return false;
    if (alternative.controller == filter_controller::opponent && (chooser < 0 || subject.controller() != 1 - chooser))
        return false;
    if (alternative.tapped && subject.tapped() != alternative.tapped) return false;
    if (alternative.attacking && subject.attacking() != alternative.attacking) return false;
    const card* printed = subject.printed();
    if (alternative.token && (!printed || printed->token != *alternative.token)) return false;
    const auto has_supertype = [&](card_supertype supertype) { return printed && printed->has_supertype(supertype); };
    if (!all(alternative.supertypes, has_supertype) || !none(alternative.excluded_supertypes, has_supertype)) return false;
    if (alternative.exact_cost && (!printed || !(printed->cost == *alternative.exact_cost))) return false;
    if (alternative.plus_one_counter && subject.plus_one_counters() <= 0) return false;
    const auto has_type = [&](card_type type) { return subject.has_type(type); };
    if (!all(alternative.types, has_type) || !none(alternative.excluded_types, has_type)) return false;
    const auto has_subtype = [&](const std::string& subtype) { return subject.has_subtype(subtype); };
    if (!all(alternative.subtypes, has_subtype) || !none(alternative.excluded_subtypes, has_subtype)) return false;
    if (alternative.colors != 0 || alternative.excluded_colors != 0 || alternative.colored) {
        const color_mask colors = subject.colors();
        if ((colors & alternative.colors) != alternative.colors || (colors & alternative.excluded_colors) != 0 ||
            (alternative.colored && (colors != 0) != *alternative.colored))
            return false;
    }
    if (!all(alternative.keywords, [&](keyword ability) { return subject.has_keyword(ability); })) return false;
    if (alternative.toughness_over_power) {
        const auto power = subject.power(), toughness = subject.toughness();
        if (!power || !toughness || *toughness <= *power) return false;
    }
    return all(alternative.bounds, [&](const stat_bound& bound) {
        const auto value = stat_value(subject, bound.stat);
        return value && (bound.at_most ? *value <= bound.limit : *value >= bound.limit);
    });
}

template <class Subject>
bool matches_any(const target_filter& filter, const Subject& subject, int chooser) {
    return std::any_of(filter.alternatives.begin(), filter.alternatives.end(), [&](const auto& alternative) {
        return matches_alternative(alternative, subject, chooser);
    });
}
}

filter_subject card_filter_subject(const card& source, int controller, int x) {
    filter_subject subject;
    subject.types = source.types;
    subject.printed = &source;
    subject.colors = printed_colors(source);
    subject.mana_value = source.mana_value() + x * source.cost.x_count;
    if (source.has_type(card_type::creature)) {
        subject.power = source.power;
        subject.toughness = source.toughness;
    }
    subject.controller = controller;
    return subject;
}

filter_subject painted_subject(const Battle& b, const card& source, int controller, int x) {
    auto subject = card_filter_subject(source, controller, x);
    subject.colors |= painted_colors(b);
    return subject;
}

filter_subject card_filter_subject(const Battle& b, const card& source, int controller, int x) {
    auto subject = painted_subject(b, source, controller, x);
    for (const auto& ability : source.statics) {
        if (ability.effect == static_effect::power_equals_count) {
            subject.power = controlled_matching(b, controller, ability.object_filter, 0);
        } else if (ability.effect == static_effect::stats_equal_domain) {
            int domain = 0;
            for (const char* type : {"Plains", "Island", "Swamp", "Mountain", "Forest"}) {
                const auto& field = b.players[controller].battlefield;
                domain += std::any_of(field.begin(), field.end(), [&](const permanent& each) {
                    return current_has_type(b, each, card_type::land) && current_has_subtype(b, each, type);
                });
            }
            subject.power = subject.toughness = domain;
        } else if (ability.effect == static_effect::stats_equal_graveyard_types) {
            subject.power = ability.own_graveyard ? graveyard_card_types(b, controller) : graveyard_card_types(b);
            subject.toughness = *subject.power + ability.amount;
        }
    }
    return subject;
}

filter_subject permanent_filter_subject(const Battle& b, const permanent& object) {
    const auto current = current_characteristics(b, object);
    filter_subject subject;
    subject.types = current.types;
    subject.printed = &object.source.get();
    subject.subtypes = current.subtypes;
    subject.keywords = current.keywords;
    subject.colors = current.colors;
    subject.mana_value = object.source->mana_value();
    if (current.has_type(card_type::creature)) {
        subject.power = current.stats.power;
        subject.toughness = current.stats.toughness;
    }
    subject.controller = object.controller;
    subject.tapped = object.tapped;
    subject.attacking = object.attacking;
    subject.plus_one_counters = object.counter_count("+1/+1");
    return subject;
}

int controlled_matching(const Battle& b, int player, const target_filter& filter, int source_id) {
    int count = 0;
    for (const auto& object : b.players[player].battlefield)
        if ((!filter.another || object.id != source_id) &&
            matches_filter(filter, b, object, player))
            ++count;
    return count;
}

namespace {
bool passes(const target_filter& filter, const filter_subject& subject, int chooser) {
    return filter.empty() || matches_filter(filter, subject, chooser);
}

bool passes(const target_filter& filter, const Battle& b, const permanent& object, int chooser) {
    return filter.empty() || matches_filter(filter, b, object, chooser);
}

bool is_creature(const Battle& b, const permanent& object) {
    return object.id > 0 && current_has_type(b, object, card_type::creature);
}

bool finds_graveyard_card(const Battle& b, const target_spec& spec, int controller, int required_id = 0) {
    const target_kind kind = spec.kind;
    const bool own_only = kind == target_kind::own_graveyard_card ||
                          kind == target_kind::own_graveyard_creature ||
                          kind == target_kind::own_graveyard_permanent;
    const bool creature_only = kind == target_kind::graveyard_creature ||
                               kind == target_kind::own_graveyard_creature;
    const bool permanent_only = kind == target_kind::graveyard_permanent ||
                                kind == target_kind::own_graveyard_permanent;
    for (int owner = 0; owner < 2; ++owner) {
        if (own_only && owner != controller) continue;
        const auto matches = [&](const card_instance& object) {
            return object.id > 0 && (required_id == 0 || object.id == required_id) &&
                   (!spec.graveyard_this_turn || contains(b.graveyard_arrivals, object.id)) &&
                   (!creature_only || object.source->has_type(card_type::creature)) &&
                   (!permanent_only || std::any_of(object.source->types.begin(), object.source->types.end(),
                                                   is_battlefield_type)) &&
                   passes(spec.filter, card_filter_subject(b, object.source, owner), controller);
        };
        const auto& graveyard = b.players[owner].graveyard;
        if (std::any_of(graveyard.begin(), graveyard.end(), matches)) return true;
    }
    return false;
}

bool finds_spell(const Battle& b, const target_spec& spec, int controller, int required_id = 0) {
    return std::any_of(b.priority.stack.begin(), b.priority.stack.end(), [&](const stack_entry& entry) {
        return entry.id > 0 && entry.kind == stack_entry_kind::spell &&
               (required_id == 0 || entry.id == required_id) &&
               passes(spec.filter, card_filter_subject(b, entry.source, entry.controller, entry.x), controller);
    });
}

bool finds_ability(const Battle& b, int required_id = 0, int trigger_of = -1) {
    return std::any_of(b.priority.stack.begin(), b.priority.stack.end(), [&](const stack_entry& entry) {
        return entry.id > 0 && entry.kind != stack_entry_kind::spell &&
               (trigger_of < 0 || (entry.kind == stack_entry_kind::trigger && entry.controller == trigger_of)) && (required_id == 0 || entry.id == required_id);
    });
}

bool finds_exiled_card(const Battle& b, const target_spec& spec, int controller, int required_id = 0) {
    return std::any_of(b.exile.begin(), b.exile.end(), [&](const card_instance& object) {
        return object.id > 0 && (required_id == 0 || object.id == required_id) &&
               passes(spec.filter, card_filter_subject(b, object.source, object.identity.owner), controller);
    });
}

bool refuses_target(const Battle& b, const target_spec& spec, const permanent& object, int controller) {
    if (current_has_keyword(b, object, keyword::shroud)) return true;
    if (controller >= 0 && controller != object.controller && current_has_keyword(b, object, keyword::hexproof))
        return true;
    source_qualities quality{static_cast<color_mask>(spec.source_colors | painted_colors(b)), controller, spec.source_is_spell, spec.source_instant};
    if (spec.source_object_id > 0 && !spec.source_is_spell) {
        if (const permanent* source = find_permanent(b, spec.source_object_id)) quality = permanent_qualities(b, *source);
        else if (const last_known* left = last_known_of(b, spec.source_object_id)) quality.colors = left->colors;
    }
    if (has_protection_from(b, object, quality)) return true;
    const current_view view(b, object);
    return std::any_of(view.protections().begin(), view.protections().end(),
                       [&](const protection& shield) { return shield.player >= 0 && shield.player == controller; });
}

bool permanent_qualifies(const Battle& b, const target_spec& spec, const permanent& object, int controller) {
    const bool kind_allows = ((spec.kind == target_kind::permanent || spec.kind == target_kind::spell_or_permanent) && object.id > 0) ||
                             ((spec.kind == target_kind::any || spec.kind == target_kind::creature) &&
                              is_creature(b, object)) ||
                             (spec.kind == target_kind::any && current_has_type(b, object, card_type::planeswalker));
    if (spec.excluded_id != 0 && object.id == spec.excluded_id) return false;
    if (!spec.settled && refuses_target(b, spec, object, controller)) return false;
    if (spec.filter.uses_x() && spec.source_object_id > 0) {
        const permanent* x_source = find_permanent(b, spec.source_object_id);
        const last_known* known = last_known_of(b, spec.source_object_id);
        const int x = x_source ? x_source->x : known ? known->x : 0;
        return kind_allows && passes(spec.filter.with_x(x), b, object, controller);
    }
    return kind_allows && passes(spec.filter, b, object, controller);
}
}

bool matches_filter(const target_filter& filter, const filter_subject& subject, int chooser) {
    return matches_any(filter, described_subject{subject}, chooser);
}

bool matches_filter(const target_filter& filter, const Battle& b, const permanent& object, int chooser) {
    return !filter.empty() && matches_any(filter, battlefield_subject{current_view(b, object), object}, chooser);
}

bool is_valid_target(const Battle& b, const target_spec& spec, const target& t, int controller) {
    const target_kind kind = spec.kind;
    if (is_graveyard_card_target(kind)) {
        return t.graveyard_id > 0 && t.exile_id == 0 && t.stack_id == 0 && t.player_index == -1 &&
               t.permanent_index == -1 && finds_graveyard_card(b, spec, controller, t.graveyard_id);
    }
    if (t.graveyard_id != 0) return false;
    if (kind == target_kind::exile_card) {
        return t.exile_id > 0 && t.stack_id == 0 && t.player_index == -1 &&
               t.permanent_index == -1 && finds_exiled_card(b, spec, controller, t.exile_id);
    }
    if (t.exile_id != 0) return false;
    if (kind == target_kind::ability)
        return t.stack_id > 0 && t.player_index == -1 && t.permanent_index == -1 &&
               finds_ability(b, t.stack_id, spec.own_trigger ? controller : -1);
    if (kind == target_kind::spell_or_ability)
        return t.stack_id > 0 && t.player_index == -1 && t.permanent_index == -1 &&
               (finds_ability(b, t.stack_id) || finds_spell(b, spec, controller, t.stack_id));
    if (kind == target_kind::spell || (kind == target_kind::spell_or_permanent && t.stack_id > 0)) {
        return t.stack_id > 0 && t.player_index == -1 && t.permanent_index == -1 &&
               finds_spell(b, spec, controller, t.stack_id);
    }
    if (t.stack_id != 0 || t.player_index < 0 || t.player_index > 1) return false;
    if (!spec.settled && t.permanent_index == -1 && b.players[t.player_index].protection_from_everything) return false;
    if (t.permanent_index == -1)
        return kind == target_kind::any || kind == target_kind::player ||
               (kind == target_kind::target_opponent && controller >= 0 && t.player_index == 1 - controller);
    const auto& field = b.players[t.player_index].battlefield;
    if (t.permanent_index < 0 || static_cast<std::size_t>(t.permanent_index) >= field.size()) return false;
    return permanent_qualifies(b, spec, field[t.permanent_index], controller);
}

std::optional<std::vector<stack_target>> capture_targets(
    const Battle& b, const std::vector<target_spec>& specs, const std::vector<target>& selections,
    int controller) {
    if (specs.size() != selections.size()) return std::nullopt;
    std::vector<stack_target> captured;
    captured.reserve(selections.size());
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const auto& selection = selections[i];
        if (specs[i].optional && engine_detail::no_target(selection)) {
            captured.push_back({});
            continue;
        }
        if (!is_valid_target(b, specs[i], selection, controller)) return std::nullopt;
        if (selection.graveyard_id > 0) {
            captured.push_back({-1, 0, 0, selection.graveyard_id});
        } else if (selection.exile_id > 0) {
            captured.push_back({-1, 0, 0, 0, selection.exile_id});
        } else if (selection.stack_id > 0) {
            captured.push_back({-1, 0, selection.stack_id});
        } else if (selection.permanent_index == -1) {
            captured.push_back({selection.player_index, 0});
        } else {
            const auto& object = b.players[selection.player_index].battlefield[selection.permanent_index];
            captured.push_back({-1, object.id});
        }
        if (specs[i].owner_controls_previous) {
            const permanent* previous = i > 0 ? find_permanent(b, captured[i - 1].permanent_id) : nullptr;
            const auto location = engine_detail::locate_card(b, captured[i].graveyard_id);
            if (!previous || !location || location->player != previous->controller) return std::nullopt;
        }
        if (specs[i].group_mana_value >= 0) {
            int total = 0;
            for (std::size_t j = 0; j <= i; ++j)
                if (specs[j].group == specs[i].group)
                    if (const permanent* each = find_permanent(b, captured[j].permanent_id)) total += each->source->mana_value();
            if (total > specs[i].group_mana_value) return std::nullopt;
        }
        for (std::size_t j = 0; j < i; ++j)
            if (specs[j].group != 0 && specs[j].group == specs[i].group && !engine_detail::no_target(captured[j]) &&
                captured[j].player_index == captured[i].player_index && captured[j].permanent_id == captured[i].permanent_id &&
                captured[j].stack_id == captured[i].stack_id && captured[j].graveyard_id == captured[i].graveyard_id &&
                captured[j].exile_id == captured[i].exile_id)
                return std::nullopt;
    }
    return captured;
}

bool has_legal_targets(const Battle& b, const std::vector<target_spec>& specs, int controller) {
    for (std::size_t i = 1; i < specs.size(); ++i) {
        if (!specs[i].owner_controls_previous) continue;
        const bool found = std::any_of(std::begin(b.players), std::end(b.players), [&](const Player& player) {
            return std::any_of(player.battlefield.begin(), player.battlefield.end(), [&](const permanent& object) {
                       return permanent_qualifies(b, specs[i - 1], object, controller);
                   }) &&
                   std::any_of(player.graveyard.begin(), player.graveyard.end(), [&](const card_instance& object) {
                       return finds_graveyard_card(b, specs[i], controller, object.id);
                   });
        });
        if (!found) return false;
    }
    return std::all_of(specs.begin(), specs.end(), [&](const target_spec& spec) {
        if (spec.optional) return true;
        const target_kind kind = spec.kind;
        if (is_graveyard_card_target(kind)) return finds_graveyard_card(b, spec, controller);
        if (kind == target_kind::exile_card) return finds_exiled_card(b, spec, controller);
        if (kind == target_kind::spell) return finds_spell(b, spec, controller);
        if (kind == target_kind::spell_or_permanent && finds_spell(b, spec, controller)) return true;
        if (kind == target_kind::ability) return finds_ability(b, 0, spec.own_trigger ? controller : -1);
        if (kind == target_kind::spell_or_ability) return finds_ability(b) || finds_spell(b, spec, controller);
        const auto player_qualifies = [&](int player) {
            return !b.players[player].protection_from_everything &&
                   (kind == target_kind::any || kind == target_kind::player ||
                    (kind == target_kind::target_opponent && controller >= 0 && player == 1 - controller));
        };
        if (kind == target_kind::player || kind == target_kind::target_opponent)
            return player_qualifies(0) || player_qualifies(1);
        if (kind == target_kind::any && (player_qualifies(0) || player_qualifies(1))) return true;
        if (kind != target_kind::creature && kind != target_kind::permanent && kind != target_kind::any &&
            kind != target_kind::spell_or_permanent) return true;
        const auto matches = [&](const permanent& object) { return permanent_qualifies(b, spec, object, controller); };
        return std::any_of(b.players[0].battlefield.begin(), b.players[0].battlefield.end(), matches) ||
               std::any_of(b.players[1].battlefield.begin(), b.players[1].battlefield.end(), matches);
    });
}

target engine_detail::locate_target(const Battle& b, const stack_target& stored) {
    if (stored.graveyard_id > 0) return {-1, -1, 0, stored.graveyard_id};
    if (stored.exile_id > 0) return {-1, -1, 0, 0, stored.exile_id};
    if (stored.stack_id > 0) return {-1, -1, stored.stack_id};
    if (stored.permanent_id == 0) return {stored.player_index, -1};
    for (int player = 0; player < 2; ++player) {
        const auto& field = b.players[player].battlefield;
        for (std::size_t i = 0; i < field.size(); ++i)
            if (field[i].id == stored.permanent_id) return {player, static_cast<int>(i)};
    }
    return {};
}
