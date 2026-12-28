#include "damage.h"
#include "battle.h"
#include "continuous_effects.h"
#include "effects.h"
#include "protection.h"
#include "static_abilities.h"
#include "triggers.h"
#include "monarch.h"

#include <algorithm>
#include <cstdint>
#include <limits>
#include <utility>

namespace {
using engine_detail::damage_batch;
using engine_detail::prevention_effect;

bool valid_player(int player) {
    return player >= 0 && player < 2;
}

} // namespace

bool last_had_keyword(const Battle& b, int object_id, keyword ability) {
    const auto known = b.last_known_keywords.find(object_id);
    return known != b.last_known_keywords.end() &&
           std::find(known->second.begin(), known->second.end(), ability) != known->second.end();
}

namespace {
bool applies(const prevention_effect& effect, const damage_hit& hit) {
    if (hit.amount <= 0 || !hit.preventable) return false;
    return effect.recipient ? effect.remaining > 0 && *effect.recipient == hit.recipient : hit.combat;
}

std::vector<std::size_t> matching_hits(const damage_batch& batch, const prevention_effect& effect) {
    const auto recipient = batch.recipients[batch.next_recipient];
    std::vector<std::size_t> hits;
    for (std::size_t i = 0; i < batch.hits.size(); ++i)
        if (batch.hits[i].recipient == recipient && applies(effect, batch.hits[i])) hits.push_back(i);
    return hits;
}

// Who gains life for damage from this source, if it has lifelink (rule 702.15b). A permanent
// deals combat damage itself. A spell's damage comes from the spell; an ability's from its
// source, as it last existed on the battlefield if it has left.
// The controller of a damage source that has `ability`, or -1 if it doesn't have it.
int keyword_source_controller(const Battle& b, int source_id, keyword ability) {
    if (source_id <= 0) return -1;
    const auto last_had = [&](int id) { return last_had_keyword(b, id, ability); };
    for (const auto& player : b.players)
        for (const auto& object : player.battlefield)
            if (object.id == source_id)
                return current_has_keyword(b, object, ability) ? object.controller : -1;
    for (const auto& entry : b.priority.stack) {
        if (entry.id != source_id) continue;
        for (const auto& player : b.players)
            for (const auto& object : player.battlefield)
                if (object.id == entry.source_object_id)
                    return current_has_keyword(b, object, ability) ? object.controller : -1;
        // A permanent that has left: as it last existed. Anything else: the spell or card itself.
        const bool has = b.last_known_power.count(entry.source_object_id) != 0 ? last_had(entry.source_object_id)
                                                                               : entry.source->has_keyword(ability);
        const auto left = b.last_known_copiable.find(entry.source_object_id);   // whoever controlled it last
        return !has ? -1 : left != b.last_known_copiable.end() ? left->second.controller : entry.controller;
    }
    // A permanent that has left deals the damage itself ("that creature deals damage").
    const auto known = b.last_known_copiable.find(source_id);
    return known != b.last_known_copiable.end() && last_had(source_id) ? known->second.controller : -1;
}

int lifelink_player(const Battle& b, int source_id) {
    return keyword_source_controller(b, source_id, keyword::lifelink);
}

void apply_damage_results(Battle& b, std::vector<damage_hit> hits) {
    // MTGO cube (Soul-Scar Mage): counters instead, so no damage is dealt: no lifelink, no deathtouch, no trigger.
    for (auto& hit : hits) {
        if (hit.amount <= 0 || hit.combat || hit.recipient.permanent_id == 0) continue;
        permanent* object = find_permanent(b, hit.recipient.permanent_id);
        if (!object || !current_has_type(b, *object, card_type::creature)) continue;
        const auto source = describe_source(b, hit.source_id);
        if (!source || source->controller != 1 - object->controller || !noncombat_damage_as_counters(b, source->controller))
            continue;
        object->counters["-1/-1"] += std::exchange(hit.amount, 0);
    }
    std::vector<int> combat_dealers;   // each creature that deals combat damage here, once
    std::vector<std::pair<int, int>> dealers;   // each source, and how much it deals in all
    // Lane T: each permanent dealt damage here, and how much in all ("whenever this is dealt damage").
    std::vector<std::pair<int, int>> damaged;
    const auto note_damaged = [&damaged](int id, int amount) {
        const auto found = std::find_if(damaged.begin(), damaged.end(), [id](const auto& each) { return each.first == id; });
        if (found == damaged.end()) damaged.push_back({id, amount});
        else found->second = static_cast<int>(std::min<std::int64_t>(std::numeric_limits<int>::max(),
                                                                       std::int64_t{found->second} + amount));
    };
    struct life_gain { int source_id, player, amount; };
    std::vector<life_gain> gains;
    int combat_batch = 0;   // combat damage dealt to players at the same time ("one or more creatures")
    // Lane W (Wolverine): "instead that damage is dealt, but all other damage already dealt to him is
    // healed": the damage dealt at the same time replaces what was marked before it.
    for (const auto& hit : hits) {
        if (hit.amount <= 0 || hit.recipient.permanent_id == 0) continue;
        if (auto* object = find_permanent(b, hit.recipient.permanent_id); object && damage_heals(b, *object)) {
            object->damage_marked = 0;
            object->hit_by_deathtouch = false;
        }
    }
    for (const auto& hit : hits) {
        if (hit.amount <= 0) continue;
        const bool dealt = hit.recipient.permanent_id == 0 ? valid_player(hit.recipient.player)
                                                           : find_permanent(b, hit.recipient.permanent_id) != nullptr;
        if (dealt) {   // MTGO cube: "whenever this deals damage"
            const auto same = std::find_if(dealers.begin(), dealers.end(), [&](const auto& each) { return each.first == hit.source_id; });
            if (same == dealers.end()) dealers.push_back({hit.source_id, hit.amount});
            else same->second = static_cast<int>(std::min<std::int64_t>(std::numeric_limits<int>::max(),
                                                                         std::int64_t{same->second} + hit.amount));
        }
        if (dealt && hit.combat &&
            std::find(combat_dealers.begin(), combat_dealers.end(), hit.source_id) == combat_dealers.end())
            combat_dealers.push_back(hit.source_id);
        // Lifelink: one life gain for each source, however many it damages at once (rule 119.9).
        if (const int gainer = lifelink_player(b, hit.source_id); valid_player(gainer)) {
            const auto found = std::find_if(gains.begin(), gains.end(),
                                            [&](const life_gain& each) { return each.source_id == hit.source_id; });
            if (found == gains.end()) gains.push_back({hit.source_id, gainer, hit.amount});
            else found->amount += hit.amount;
        }
        // Infect (rule 702.90): damage to a player gives that many poison counters instead of losing
        // life, and damage to a creature puts that many -1/-1 counters on it instead of being marked.
        const bool infect = valid_player(keyword_source_controller(b, hit.source_id, keyword::infect));
        if (hit.recipient.permanent_id == 0) {
            if (!valid_player(hit.recipient.player)) continue;
            if (infect) b.players[hit.recipient.player].poison += hit.amount;
            else lose_life(b.players[hit.recipient.player], hit.amount);
            if (const permanent* source = hit.combat ? find_permanent(b, hit.source_id) : nullptr) {
                engine_detail::game_event event{trigger_event::deals_combat_damage, source->id, hit.recipient.player};
                event.object = permanent_filter_subject(b, *source);
                event.amount = hit.amount;
                if (combat_batch == 0) combat_batch = b.next_event_batch++;
                event.batch = combat_batch;
                engine_detail::raise_event(b, event);
                // Rule 724.2: combat damage to the monarch makes the creature's controller the monarch.
                engine_detail::monarch_dealt_combat_damage(b, hit.recipient.player, source->controller, source->id);
            }
        } else if (auto* object = find_permanent(b, hit.recipient.permanent_id)) {
            // Damage to a planeswalker removes that many loyalty counters (rule 120.3c); one that
            // is also a creature is dealt damage as a creature too.
            note_damaged(object->id, hit.amount);
            if (current_has_type(b, *object, card_type::planeswalker)) {
                if (const permanent* source = hit.combat ? find_permanent(b, hit.source_id) : nullptr) {
                    engine_detail::game_event event{trigger_event::deals_combat_damage, source->id, object->controller};
                    event.object = permanent_filter_subject(b, *source);
                    event.amount = hit.amount;
                    if (combat_batch == 0) combat_batch = b.next_event_batch++;
                    event.batch = combat_batch;
                    event.recipient_id = object->id;
                    engine_detail::raise_event(b, event);
                }
                const int removed = std::min(object->counter_count("loyalty"), hit.amount);
                if (removed > 0 && (object->counters["loyalty"] -= removed) == 0) object->counters.erase("loyalty");
                if (!current_has_type(b, *object, card_type::creature)) continue;
            }
            if (infect)
                object->counters["-1/-1"] += hit.amount;
            else
                object->damage_marked = static_cast<int>(std::min<std::int64_t>(std::numeric_limits<int>::max(),
                                                                std::int64_t{object->damage_marked} + hit.amount));
            object->hit_by_deathtouch = object->hit_by_deathtouch || hit.deathtouch;
            // Lane R: "Whenever this creature deals combat damage to a creature".
            if (const permanent* source = hit.combat ? find_permanent(b, hit.source_id) : nullptr) {
                engine_detail::game_event event{trigger_event::deals_combat_damage_to_creature, source->id,
                                                source->controller};
                event.object = permanent_filter_subject(b, *source);
                event.amount = hit.amount;
                event.recipient_id = object->id;
                engine_detail::raise_event(b, event);
            }
        }
    }
    for (const auto& gain : gains) engine_detail::player_gains_life(b, gain.player, gain.amount);
    for (const auto& [id, amount] : damaged) {
        const permanent* object = find_permanent(b, id);
        if (!object) continue;
        engine_detail::game_event event{trigger_event::dealt_damage, id, object->controller};
        event.object = permanent_filter_subject(b, *object);
        event.amount = amount;
        engine_detail::raise_event(b, event);
    }
    for (const auto& [id, amount] : dealers) {
        // An ability's damage is dealt by its source, a permanent (rule 113.7).
        const stack_entry* ability = engine_detail::find_stack_entry(b, id);
        const permanent* source = find_permanent(b, ability && ability->kind != stack_entry_kind::spell ? ability->source_object_id : id);
        if (!source) continue;
        engine_detail::game_event event{trigger_event::deals_damage, source->id, source->controller};
        event.object = permanent_filter_subject(b, *source);
        event.amount = amount;
        engine_detail::raise_event(b, event);
    }
    // "Whenever equipped creature deals combat damage": once, to however many it dealt damage.
    for (int id : combat_dealers) {
        const permanent* source = find_permanent(b, id);
        if (!source) continue;
        engine_detail::game_event event{trigger_event::deals_any_combat_damage, source->id, source->controller};
        event.object = permanent_filter_subject(b, *source);
        engine_detail::raise_event(b, event);
    }
}

void commit_damage(Battle& b) {
    apply_damage_results(b, b.pending_damage->hits);
    b.pending_damage.reset();
}

void apply_prevention(Battle& b, std::size_t effect_index) {
    auto& batch = *b.pending_damage;
    auto& effect = b.damage_prevention[effect_index];
    const auto hits = matching_hits(batch, effect);
    if (!effect.recipient) {
        for (const auto index : hits) batch.hits[index].amount = 0;
        return;
    }
    std::int64_t total = 0;
    for (const auto index : hits) total += batch.hits[index].amount;
    if (hits.size() > 1 && total > effect.remaining) {
        const int player = batch.recipients[batch.next_recipient].player;
        event_choice choice{b.next_event_choice_id++, player, event_choice_kind::damage_distribution,
                            {}, effect.remaining};
        for (const auto index : hits) {
            const auto& hit = batch.hits[index];
            choice.options.push_back({hit.source_id, hit.source_name, hit.amount});
        }
        batch.eligible_hits = hits;
        batch.eligible_effects = {effect_index};
        b.pending_event_choice = std::move(choice);
        return;
    }
    for (const auto index : hits) {
        auto& hit = batch.hits[index];
        const int prevented = std::min(hit.amount, effect.remaining);
        effect.remaining -= prevented;
        hit.amount -= prevented;
    }
}

void plan_damage(Battle& b) {
    auto& batch = *b.pending_damage;
    while (!b.pending_event_choice && batch.next_recipient < batch.recipients.size()) {
        std::vector<std::size_t> effects;
        for (std::size_t i = 0; i < b.damage_prevention.size(); ++i)
            if (!matching_hits(batch, b.damage_prevention[i]).empty()) effects.push_back(i);
        if (effects.empty()) {
            ++batch.next_recipient;
        } else if (effects.size() == 1) {
            apply_prevention(b, effects.front());
        } else {
            const int player = batch.recipients[batch.next_recipient].player;
            event_choice choice{b.next_event_choice_id++, player, event_choice_kind::damage_prevention, {}};
            for (const auto index : effects) {
                const auto& effect = b.damage_prevention[index];
                choice.options.push_back({effect.id, effect.source, effect.remaining});
            }
            batch.eligible_effects = std::move(effects);
            b.pending_event_choice = std::move(choice);
        }
    }
    if (!b.pending_event_choice) commit_damage(b);
}
}

std::optional<damage_recipient> engine_detail::capture_damage_recipient(const Battle& b, const target& t) {
    if (!valid_player(t.player_index) || t.stack_id != 0 || t.graveyard_id != 0 || t.exile_id != 0)
        return std::nullopt;
    if (t.permanent_index == -1) return damage_recipient{t.player_index};
    const auto& field = b.players[t.player_index].battlefield;
    if (t.permanent_index < 0 || static_cast<std::size_t>(t.permanent_index) >= field.size())
        return std::nullopt;
    return damage_recipient{t.player_index, field[t.permanent_index].id};
}

bool add_damage_shield(Battle& b, damage_recipient recipient, int amount, std::string source) {
    if (b.step == turn_step::game_over || engine_detail::pending_game_event(b) || !valid_player(recipient.player) ||
        amount <= 0 || recipient.permanent_id < 0 ||
        (recipient.permanent_id > 0 && !find_permanent(b, recipient.permanent_id))) return false;
    b.damage_prevention.push_back({b.next_rules_effect_id++, std::move(source), recipient, amount});
    return true;
}

bool prevent_combat_damage_this_turn(Battle& b, std::string source) {
    if (b.step == turn_step::game_over || engine_detail::pending_game_event(b)) return false;
    b.damage_prevention.push_back({b.next_rules_effect_id++, std::move(source), std::nullopt, 0});
    return true;
}

void engine_detail::deal_damage(Battle& b, std::vector<damage_hit> hits) {
    if (b.step == turn_step::game_over || pending_game_event(b)) return;
    // Lane X: "Damage can't be prevented this turn."
    if (b.damage_unpreventable_turn == b.turn_number)
        for (auto& hit : hits) hit.preventable = false;
    // "Combat damage that would be dealt by creatures you control can't be prevented."
    for (auto& hit : hits)
        if (hit.combat)
            if (const permanent* source = find_permanent(b, hit.source_id);
                source && combat_damage_unpreventable(b, *source))
                hit.preventable = false;
    // Protection prevents damage from sources with its quality (rule 702.16e).
    for (auto& hit : hits) {
        // A player with protection from everything: all damage to them is prevented.
        if (hit.preventable && hit.recipient.permanent_id == 0 && valid_player(hit.recipient.player) &&
            b.players[hit.recipient.player].protection_from_everything)
            hit.amount = 0;
        if (hit.amount <= 0 || !hit.preventable || hit.recipient.permanent_id <= 0) continue;
        const permanent* object = find_permanent(b, hit.recipient.permanent_id);
        const auto source = describe_source(b, hit.source_id);
        if (object && source && has_protection_from(b, *object, *source)) hit.amount = 0;
        if (object && prevents_damage_to_self(b, *object)) hit.amount = 0;
    }
    if (b.damage_prevention.empty()) {
        apply_damage_results(b, hits);
        return;
    }
    damage_batch batch{std::move(hits), {}, 0, {}, {}};
    for (auto& hit : batch.hits) {
        const auto* object = hit.recipient.permanent_id > 0 ? find_permanent(b, hit.recipient.permanent_id) : nullptr;
        if (object) hit.recipient.player = object->controller;
        if (!valid_player(hit.recipient.player) || (hit.recipient.permanent_id != 0 && !object))
            hit.amount = 0;
        if (hit.amount > 0 && std::find(batch.recipients.begin(), batch.recipients.end(), hit.recipient) ==
                                 batch.recipients.end()) batch.recipients.push_back(hit.recipient);
    }
    std::stable_partition(batch.recipients.begin(), batch.recipients.end(), [&](const auto& recipient) {
        return recipient.player == b.active_player;
    });
    b.pending_damage = std::move(batch);
    plan_damage(b);
}

bool engine_detail::answer_damage_choice(Battle& b, int selection, const std::vector<int>& distribution) {
    auto& batch = *b.pending_damage;
    if (b.pending_event_choice->kind == event_choice_kind::damage_distribution) {
        if (selection != 0 || distribution.size() != batch.eligible_hits.size()) return false;
        std::int64_t total = 0;
        for (std::size_t i = 0; i < distribution.size(); ++i) {
            if (distribution[i] < 0 || distribution[i] > batch.hits[batch.eligible_hits[i]].amount) return false;
            total += distribution[i];
        }
        auto& shield = b.damage_prevention[batch.eligible_effects.front()];
        if (total != shield.remaining) return false;
        shield.remaining = 0;
        for (std::size_t i = 0; i < distribution.size(); ++i)
            batch.hits[batch.eligible_hits[i]].amount -= distribution[i];
        b.pending_event_choice.reset();
    } else {
        if (!distribution.empty() || static_cast<std::size_t>(selection) >= batch.eligible_effects.size())
            return false;
        const auto effect = batch.eligible_effects[selection];
        b.pending_event_choice.reset();
        apply_prevention(b, effect);
    }
    plan_damage(b);
    return true;
}
