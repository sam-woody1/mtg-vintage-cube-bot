#include "static_abilities.h"
#include "battle.h"
#include "continuous_effects.h"
#include "effects.h"
#include "monarch.h"

#include <algorithm>
#include <climits>
#include <utility>

namespace {
constexpr card_type every_card_type[] = {card_type::creature, card_type::instant, card_type::sorcery,
                                         card_type::land, card_type::artifact, card_type::enchantment,
                                         card_type::planeswalker, card_type::kindred};

bool lost_abilities(const Battle& b, const permanent& source, int since = 0) {
    return std::any_of(b.continuous_effects.begin(), b.continuous_effects.end(), [&](const continuous_effect& effect) {
        if (effect.change.operation != continuous_operation::remove_abilities || effect.timestamp < since) return false;
        if (effect.while_source_id != 0 && !find_permanent(b, effect.while_source_id)) return false;
        if (effect.target_id != 0) return effect.target_id == source.id;
        const auto& filter = effect.filter;
        return (!filter.controller || *filter.controller == source.controller) &&
               (!filter.type || source.source->has_type(*filter.type)) &&
               (!filter.color || (printed_colors(source.source) & color_bit(*filter.color)) != 0) &&
               (!filter.ability || source.source->has_keyword(*filter.ability));
    });
}

static thread_local int being_cast = 0;
bool condition_holds(const Battle& b, const static_ability& ability, const permanent& source) {
    switch (ability.condition) {
        case static_condition::none: return true;
        case static_condition::delirium: return has_delirium(b, source.controller);
        case static_condition::entered_this_turn: return source.entered_turn == b.turn_number;
        // Current characteristics. Computing them reads statics, this one included: asked again from
        // inside that, the printed ones answer (no condition in the cube depends on another's).
        case static_condition::control: {
            static thread_local bool computing = false;
            const bool nested = computing;
            computing = true;
            const auto& field = b.players[source.controller].battlefield;
            const bool found = std::any_of(field.begin(), field.end(), [&](const permanent& each) {
                return nested ? matches_filter(ability.condition_filter, card_filter_subject(each.source, each.controller),
                                               source.controller)
                              : matches_filter(ability.condition_filter, b, each, source.controller);
            });
            computing = nested;
            return found;
        }
        case static_condition::hand_at_most:
        {
            const auto& hand = b.players[source.controller].hand;
            return std::count_if(hand.begin(), hand.end(), [](const card_instance& each) {
                       return each.id != being_cast;
                   }) <= ability.condition_count;
        }
        case static_condition::your_turn: return b.active_player == source.controller;
        case static_condition::your_turn_with_loyalty:
            return b.active_player == source.controller && source.counter_count("loyalty") > 0;
        case static_condition::level: {
            const int level = source.counter_count("level");
            return level >= ability.condition_count && (ability.condition_max < 0 || level <= ability.condition_max);
        }
        case static_condition::gained: return has_ability_now(b, source, ability.condition_count);
        case static_condition::graveyard_matching:
            return graveyard_matching(b, source.controller, ability.condition_filter) >= ability.condition_count;
        case static_condition::linked_card_types: {
            int found = 0;
            for (const auto kind : every_card_type) {
                const bool among = std::any_of(b.linked_exiles.begin(), b.linked_exiles.end(), [&](const linked_exile& link) {
                    if (link.source_object_id != source.id) return false;
                    return std::any_of(b.exile.begin(), b.exile.end(), [&](const card_instance& each) {
                        return each.identity.id == link.card && each.source->has_type(kind);
                    });
                });
                if (among) ++found;
            }
            return found >= ability.condition_count;
        }
    }
    return false;
}

bool caster_matches(trigger_player player, int controller, int caster) {
    switch (player) {
        case trigger_player::any: return true;
        case trigger_player::you: return caster == controller;
        case trigger_player::opponent: return caster != controller;
    }
    return false;
}
}

bool has_city_blessing(const Battle& b, int player) {
    const Player& state = b.players[player];
    return state.city_blessing ||
           (state.battlefield.size() >= 10 &&
            std::any_of(state.battlefield.begin(), state.battlefield.end(),
                        [&](const permanent& each) { return current_has_keyword(b, each, keyword::ascend); }));
}

std::vector<active_static> characteristic_statics(const Battle& b, unsigned layers) {
    std::vector<active_static> result;
    for (const auto& player : b.players)
        for (const auto& source : player.battlefield) {
            if ((source.source.static_layers() & layers) == 0) continue;
            const bool lost = lost_abilities(b, source);
            for (const auto& ability : source.source->statics) {
                if ((static_layers(ability) & layers) == 0) continue;
                const bool starts_before_layer_6 = ability.effect == static_effect::add_subtype ||
                                                   ability.effect == static_effect::paint_everything ||
                                                   ability.effect == static_effect::become_creature;
                if ((!lost || starts_before_layer_6) && condition_holds(b, ability, source)) result.push_back({&source, &ability});
            }
        }
    return result;
}

static bool static_affects(const Battle& b, const active_static& active, const permanent& object) {
    if (active.ability->affects_self) return object.id == active.source->id;
    if (active.ability->affects_attached)
        return active.source->attached_to != 0 && object.id == active.source->attached_to;
    if (active.ability->filter.another && object.id == active.source->id) return false;
    return matches_filter(active.ability->filter, b, object, active.source->controller);
}

namespace {
template <class Use>
bool any_static(const Battle& b, static_effect effect, Use use) {
    for (const auto& player : b.players)
        for (const auto& source : player.battlefield)
            for (const auto& ability : source.source->statics)
                if (ability.effect == effect && !lost_abilities(b, source) && condition_holds(b, ability, source) &&
                    use(active_static{&source, &ability}))
                    return true;
    return false;
}

template <class Amount>
int total_static(const Battle& b, static_effect effect, Amount amount) {
    int total = 0;
    any_static(b, effect, [&](const active_static& active) {
        total += amount(active);
        return false;
    });
    return total;
}

bool player_has(const Battle& b, int player, static_effect effect) {
    return any_static(b, effect, [&](const active_static& active) { return active.source->controller == player; });
}

int player_total(const Battle& b, int player, static_effect effect) {
    return total_static(b, effect, [&](const active_static& active) {
        return active.source->controller == player ? active.ability->amount : 0;
    });
}

bool permanent_has(const Battle& b, const permanent& object, static_effect effect) {
    return any_static(b, effect, [&](const active_static& active) { return static_affects(b, active, object); });
}

bool restricts(const Battle& b, int player, static_effect effect) {
    return any_static(b, effect, [&](const active_static& active) {
        return caster_matches(active.ability->player, active.source->controller, player);
    });
}

bool names(const active_static& active, const std::string& name) {
    return !active.source->chosen_name.empty() && active.source->chosen_name == name;
}

bool graveyard_has_type(const Battle& b, int player, card_type kind) {
    const auto& graveyard = b.players[player].graveyard;
    return std::any_of(graveyard.begin(), graveyard.end(),
                       [kind](const card_instance& each) { return each.id != being_cast && each.source->has_type(kind); });
}
}

std::vector<card_ref> lending_cards(const Battle& b, const permanent& object) {
    std::vector<card_ref> cards;
    if (object.counter_count("+1/+1") <= 0 || object.controller < 0) return cards;
    for (const auto& cauldron : b.players[object.controller].battlefield)
        for (const auto& ability : cauldron.source->statics) {
            if (ability.effect != static_effect::lend_exiled_abilities || lost_abilities(b, cauldron) ||
                lost_abilities(b, object, cauldron.timestamp) || !current_has_type(b, object, card_type::creature))
                continue;
            for (const auto& link : b.linked_exiles) {
                if (link.source_object_id != cauldron.id) continue;
                for (const auto& each : b.exile)
                    if (each.identity.id == link.card && !each.face_down && each.source->has_type(card_type::creature) &&
                        std::none_of(cards.begin(), cards.end(), [&](const card_ref& other) { return other->id == each.source->id; }))
                        cards.push_back(each.source);
            }
        }
    return cards;
}

std::vector<lent_ability> lent_abilities(const Battle& b, const permanent& object) {
    std::vector<lent_ability> result;
    for (const auto& source : lending_cards(b, object))
        for (const auto& ability : source->activated_abilities)
            if (!ability.from_hand && !ability.from_graveyard && !ability.from_exile && ability.gained == 0)
                result.push_back({lent_index(source, ability.index), source, ability.index});
    return result;
}

bool any_color_activates(const Battle& b, const permanent& object) {
    if (object.controller < 0) return false;
    const auto& field = b.players[object.controller].battlefield;
    return std::any_of(field.begin(), field.end(), [&](const permanent& each) {
        return std::any_of(each.source->statics.begin(), each.source->statics.end(), [](const static_ability& ability) {
                   return ability.effect == static_effect::lend_exiled_abilities;
               }) && !lost_abilities(b, each) && current_has_type(b, object, card_type::creature);
    });
}

color_mask color_named(const std::string& name) {
    static const char* const names[] = {"white", "blue", "black", "red", "green"};
    for (int i = 0; i < 5; ++i)
        if (name == names[i]) return static_cast<color_mask>(1u << i);
    return 0;
}

color_mask painted_colors(const Battle& b) {
    color_mask colors = 0;
    for (const auto& player : b.players)
        for (const auto& source : player.battlefield)
            for (const auto& ability : source.source->statics)
                if (ability.effect == static_effect::paint_everything) colors |= color_named(source.chosen_name);
    return colors;
}

int graveyard_matching(const Battle& b, int player, const target_filter& filter) {
    const auto& graveyard = b.players[player].graveyard;
    return static_cast<int>(std::count_if(graveyard.begin(), graveyard.end(), [&](const card_instance& each) {
        return each.id != being_cast && matches_filter(filter, painted_subject(b, each.source, player), player);
    }));
}

bool ignores_legend_rule(const Battle& b, const permanent& object) {
    return permanent_has(b, object, static_effect::no_legend_rule);
}

bool has_delirium(const Battle& b, int player) {
    int found = 0;
    for (const auto kind : every_card_type)
        if (graveyard_has_type(b, player, kind)) ++found;
    return found >= 4;
}

unsigned card_type_bits(const card& c) {
    unsigned bits = 0, bit = 1;
    for (const auto kind : every_card_type) {
        if (c.has_type(kind)) bits |= bit;
        bit <<= 1;
    }
    return bits;
}

int count_bits(unsigned bits) {
    int found = 0;
    for (; bits != 0; bits &= bits - 1) ++found;
    return found;
}

int graveyard_card_types(const Battle& b, int player) {
    int found = 0;
    for (const auto kind : every_card_type)
        if (graveyard_has_type(b, player, kind)) ++found;
    return found;
}

int graveyard_card_types(const Battle& b) {
    int found = 0;
    for (const auto kind : every_card_type)
        if (graveyard_has_type(b, 0, kind) || graveyard_has_type(b, 1, kind)) ++found;
    return found;
}

bool static_condition_holds(const Battle& b, const static_ability& ability, const permanent& source) {
    return condition_holds(b, ability, source);
}

casting_card::casting_card(int object_id) : before(std::exchange(being_cast, object_id)) {}
casting_card::~casting_card() { being_cast = before; }

int land_plays_allowed(const Battle& b, int player) {
    const auto extra = [&](const active_static& active) { return active.source->controller == player ? active.ability->amount : 0; };
    if (any_static(b, static_effect::extra_land_plays, [&](const active_static& active) { return extra(active) < 0; }))
        return INT_MAX;
    return 1 + b.players[player].extra_lands_this_turn + total_static(b, static_effect::extra_land_plays, extra);
}

const Battle* locked_battle(const Battle& b, int player) {
    return b.before_mana && b.before_mana_player == player ? b.before_mana.get() : nullptr;
}

namespace {
int reduction_now(const Battle& b, int caster, const card& spell, bool from_hand) {
    const auto applies = [&](const active_static& active) {
        const auto& ability = *active.ability;
        return caster_matches(ability.player, active.source->controller, caster) &&
                       (ability.spell_filter.empty() ||
                        matches_filter(ability.spell_filter, painted_subject(b, spell, caster), active.source->controller))
                   ? ability.amount : 0;
    };
    int total = total_static(b, static_effect::cost_reduction, applies);
    if (!from_hand) total += total_static(b, static_effect::cost_reduction_not_from_hand, applies);
    for (const auto& ability : spell.statics)
        if (ability.effect == static_effect::domain_cost_reduction) total += engine_detail::domain_count(b, caster);
        else if (ability.effect == static_effect::affinity) total += controlled_matching(b, caster, ability.object_filter);
    return total;
}

mana_cost cost_now(const Battle& b, int caster, const card& spell, mana_cost cost, bool from_hand) {
    cost.generic_cost += total_static(b, static_effect::cost_increase, [&](const active_static& active) {
        const auto& ability = *active.ability;
        const bool applies =
            caster_matches(ability.player, active.source->controller, caster) &&
            (!ability.chosen_name || names(active, spell.card_name)) &&
            (ability.spell_filter.empty() ||
             matches_filter(ability.spell_filter, painted_subject(b, spell, caster), active.source->controller));
        return applies ? ability.amount : 0;
    });
    cost.generic_cost = std::max(0, cost.generic_cost - reduction_now(b, caster, spell, from_hand));
    return cost;
}
}

int spell_cost_reduction(const Battle& b, int caster, const card& spell, bool from_hand) {
    const int now = reduction_now(b, caster, spell, from_hand);
    const Battle* before = locked_battle(b, caster);
    return before ? std::max(now, reduction_now(*before, caster, spell, from_hand)) : now;
}

mana_cost adjusted_spell_cost(const Battle& b, int caster, const card& spell, const mana_cost& cost, bool from_hand) {
    const mana_cost now = cost_now(b, caster, spell, cost, from_hand);
    const Battle* before = locked_battle(b, caster);
    if (!before) return now;
    const mana_cost then = cost_now(*before, caster, spell, cost, from_hand);
    return then.generic_cost < now.generic_cost ? then : now;
}

bool must_attack(const Battle& b, const permanent& object) {
    return permanent_has(b, object, static_effect::attacks_each_combat);
}

int crew_power(const Battle& b, const permanent& object) {
    return current_power(b, object) + total_static(b, static_effect::crew_bonus, [&](const active_static& active) {
        return static_affects(b, active, object) ? active.ability->amount : 0;
    });
}

bool loyalty_at_instant_speed(const Battle& b, const permanent& object) {
    return permanent_has(b, object, static_effect::instant_speed_loyalty);
}

bool blocks_only_flying(const Battle& b, const permanent& object) {
    return permanent_has(b, object, static_effect::blocks_only_flying);
}

bool prevents_damage_to_self(const Battle& b, const permanent& object) {
    return permanent_has(b, object, static_effect::prevent_damage_to_self);
}

bool untaps_during_untap(const Battle& b, const permanent& object) {
    return !permanent_has(b, object, static_effect::doesnt_untap);
}

bool may_play_lands_from_graveyard(const Battle& b, int player) {
    return player_has(b, player, static_effect::play_lands_from_graveyard);
}

bool may_play_from_library_top(const Battle& b, int player) {
    return player_has(b, player, static_effect::play_from_library_top);
}

bool may_look_at_library_top(const Battle& b, int player) {
    return player_has(b, player, static_effect::play_from_library_top) ||
           player_has(b, player, static_effect::cast_from_library_top);
}

bool may_cast_from_library_top(const Battle& b, int player, const card& spell) {
    return !spell.has_type(card_type::land) &&
           any_static(b, static_effect::cast_from_library_top, [&](const active_static& active) {
               return active.source->controller == player &&
                      (active.ability->spell_filter.empty() ||
                       matches_filter(active.ability->spell_filter, painted_subject(b, spell, player), player));
           });
}

bool noncombat_damage_as_counters(const Battle& b, int player) {
    return player_has(b, player, static_effect::noncombat_damage_as_counters);
}

bool no_maximum_hand_size(const Battle& b, int player) {
    return b.players[player].no_max_hand_size || player_has(b, player, static_effect::no_max_hand_size);
}

bool lost_abilities_since(const Battle& b, const permanent& object, int timestamp) {
    return lost_abilities(b, object, timestamp);
}

bool has_ability_now(const Battle& b, const permanent& object, int gained) {
    if (gained == 0) return has_printed_abilities(b, object);
    if (std::find(object.gained_abilities.begin(), object.gained_abilities.end(), gained) == object.gained_abilities.end())
        return false;
    const auto when = object.gained_at.find(gained);
    return !lost_abilities(b, object, when == object.gained_at.end() ? 0 : when->second);
}

int draws_allowed_per_turn(const Battle& b, int player) {
    int allowed = INT_MAX;
    any_static(b, static_effect::draw_limit, [&](const active_static& active) {
        if (caster_matches(active.ability->player, active.source->controller, player))
            allowed = std::min(allowed, active.ability->amount);
        return false;
    });
    return allowed;
}

bool casts_only_at_sorcery_speed(const Battle& b, int player) {
    return restricts(b, player, static_effect::sorcery_speed_casting);
}

int min_blockers(const Battle& b, const permanent& attacker) {
    int most = 0;
    any_static(b, static_effect::min_blockers, [&](const active_static& active) {
        if (static_affects(b, active, attacker)) most = std::max(most, active.ability->amount);
        return false;
    });
    return most;
}

bool cant_be_blocked_by(const Battle& b, const permanent& attacker, const permanent& blocker) {
    return any_static(b, static_effect::cant_be_blocked_by, [&](const active_static& active) {
        return static_affects(b, active, attacker) &&
               matches_filter(active.ability->object_filter, b, blocker, active.source->controller);
    });
}

int token_doublings(const Battle& b, int player) {
    return total_static(b, static_effect::double_tokens, [&](const active_static& active) {
        return active.source->controller == player ? 1 : 0;
    });
}

int extra_draws(const Battle& b, int player) {
    return player_total(b, player, static_effect::extra_draws);
}

int connive_extra_draws(const Battle& b, int player) {
    return total_static(b, static_effect::connive_extra_draw, [&](const active_static& active) {
        return active.source->controller == player ? 1 : 0;
    });
}

bool damage_heals(const Battle& b, const permanent& object) {
    return permanent_has(b, object, static_effect::damage_heals);
}

bool combat_damage_unpreventable(const Battle& b, const permanent& source) {
    return permanent_has(b, source, static_effect::combat_damage_unpreventable);
}

int extra_produced_mana(const Battle& b, int player, const permanent& tapped) {
    return total_static(b, static_effect::extra_produced_mana_when_tapped, [&](const active_static& active) {
        return active.source->controller == player && matches_filter(active.ability->object_filter, b, tapped, player) ? 1 : 0;
    });
}

mana_cost extra_mana_when_tapped(const Battle& b, int player, const permanent& tapped) {
    mana_cost total;
    any_static(b, static_effect::extra_mana_when_tapped, [&](const active_static& active) {
        if (active.source->controller == player && matches_filter(active.ability->object_filter, b, tapped, player))
            total += active.ability->mana;
        return false;
    });
    return total;
}

bool has_granted_retrace(const Battle& b, int player, const card& c) {
    if (c.has_type(card_type::land)) return false;
    if (b.players[player].graveyard_retrace && (c.has_type(card_type::instant) || c.has_type(card_type::sorcery)))
        return true;
    return any_static(b, static_effect::grant_retrace, [&](const active_static& active) {
        return active.source->controller == player &&
               matches_filter(active.ability->spell_filter, painted_subject(b, c, player), player);
    });
}

int granted_escape_exiles(const Battle& b, int player, const card& c) {
    if (c.has_type(card_type::land)) return 0;
    int fewest = 0;
    any_static(b, static_effect::grant_escape, [&](const active_static& active) {
        if (active.source->controller == player &&
            matches_filter(active.ability->spell_filter, painted_subject(b, c, player), player))
            fewest = fewest == 0 ? active.ability->amount : std::min(fewest, active.ability->amount);
        return false;
    });
    return fewest;
}

bool cant_be_forced(const Battle& b, int player, int controller) {
    return player != controller && player_has(b, player, static_effect::no_forced_discard);
}

int graveyard_spell_reduction(const Battle& b, int player) {
    return player_total(b, player, static_effect::graveyard_spell_reduction);
}

bool has_mayhem(const Battle& b, int player, const card_instance& object) {
    return !object.source->has_type(card_type::land) &&
           std::count(b.discarded_this_turn.begin(), b.discarded_this_turn.end(), object.id) > 0 &&
           player_has(b, player, static_effect::grant_mayhem);
}

std::vector<int> graveyard_cast_sources(const Battle& b, int player, const card& c, int x) {
    std::vector<int> result;
    any_static(b, static_effect::grant_graveyard_cast, [&](const active_static& active) {
        if (active.source->controller == player && active.source->graveyard_cast_turn != b.turn_number &&
            matches_filter(active.ability->spell_filter, painted_subject(b, c, player, x), player))
            result.push_back(active.source->id);
        return false;
    });
    return result;
}

int graveyard_cast_source(const Battle& b, int player, const card& c, int x, int chosen) {
    for (int id : graveyard_cast_sources(b, player, c, x))
        if (chosen == 0 || id == chosen) return id;
    return 0;
}

int ability_cost_reduction(const Battle& b, int player, const permanent* source, bool no_minimum) {
    return total_static(b, static_effect::ability_cost_reduction, [&](const active_static& active) {
        const auto& ability = *active.ability;
        const bool applies = active.source->controller == player && ability.no_minimum == no_minimum &&
                             (ability.object_filter.empty() || (source && source->controller == player &&
                                                                matches_filter(ability.object_filter, b, *source, player)));
        return applies ? ability.amount : 0;
    });
}

bool activation_forbidden(const Battle& b, const std::string& source_name) {
    return any_static(b, static_effect::cant_activate_named,
                      [&](const active_static& active) { return names(active, source_name); });
}

int ability_cost_increase(const Battle& b, const std::string& source_name) {
    return total_static(b, static_effect::ability_cost_increase, [&](const active_static& active) {
        return names(active, source_name) ? active.ability->amount : 0;
    });
}

bool spells_cant_be_countered(const Battle& b, int player) {
    return restricts(b, player, static_effect::spells_cant_be_countered);
}

bool cant_cast_spells(const Battle& b, int player) {
    return restricts(b, player, static_effect::cant_cast_spells);
}
