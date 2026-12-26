#include "combat_damage.h"
#include "battle.h"
#include "continuous_effects.h"

#include <algorithm>
#include <cstdint>
#include <utility>

namespace {
bool can_assign_damage(const Battle& b) {
    return b.step == turn_step::combat_damage && !b.combat_damage_dealt && !engine_detail::pending_game_event(b);
}

bool needs_choice(const combat_damage_choice& route) {
    return route.blockers.size() > 1 || (route.blockers.size() == 1 && route.can_damage_defender);
}

// The combat damage a creature assigns: its power, or (lane X, Plagon) its toughness this turn.
int assigned_amount(const Battle& b, const permanent& creature) {
    if (std::find(b.damage_by_toughness.begin(), b.damage_by_toughness.end(), creature.id) !=
        b.damage_by_toughness.end())
        return current_toughness(b, creature);
    return current_power(b, creature);
}

std::vector<combat_damage_choice> damage_routes(const Battle& b) {
    std::vector<combat_damage_choice> routes;
    for (const permanent& attacker : b.players[b.active_player].battlefield) {
        if (!attacker.attacking || !current_has_type(b, attacker, card_type::creature) ||
            !engine_detail::deals_combat_damage_now(b, attacker)) continue;
        const int power = assigned_amount(b, attacker);
        if (power <= 0) continue;
        combat_damage_choice route{attacker.id, power, {}, !attacker.blocked};
        if (attacker.blocked) {
            const bool deathtouch = current_has_keyword(b, attacker, keyword::deathtouch);
            std::int64_t total_lethal = 0;
            for (const permanent& blocker : b.players[1 - b.active_player].battlefield) {
                if (blocker.blocking_id != attacker.id || !current_has_type(b, blocker, card_type::creature)) continue;
                const int toughness = current_toughness(b, blocker);
                int lethal = toughness > blocker.damage_marked ? toughness - blocker.damage_marked : 0;
                if (deathtouch) lethal = std::min(lethal, 1);
                total_lethal += lethal;
                route.blockers.push_back({blocker.id, lethal});
            }
            // Once the planeswalker it attacks has left, it attacks nothing it could trample over to (rule 506.4c).
            const permanent* walker = attacker.attacking_planeswalker != 0 ? find_permanent(b, attacker.attacking_planeswalker) : nullptr;
            const bool defended = attacker.attacking_planeswalker == 0 || (walker && walker->controller != b.active_player &&
                                                                          current_has_type(b, *walker, card_type::planeswalker));
            route.can_damage_defender = defended && current_has_keyword(b, attacker, keyword::trample) && total_lethal < power;
        }
        routes.push_back(std::move(route));
    }
    return routes;
}

bool is_valid(const combat_damage_choice& route, const combat_damage_assignment& assignment) {
    if (assignment.to_defender < 0 || assignment.to_defender > route.damage) return false;
    if (assignment.to_defender > 0 && !route.can_damage_defender) return false;

    std::vector<int> amounts(route.blockers.size(), -1);
    int remaining = route.damage - assignment.to_defender;
    for (const auto& item : assignment.blockers) {
        const auto found = std::find_if(route.blockers.begin(), route.blockers.end(),
                                       [&](const combat_blocker& blocker) { return blocker.id == item.blocker_id; });
        if (found == route.blockers.end() || item.damage < 0 || item.damage > remaining) return false;
        const auto index = static_cast<std::size_t>(found - route.blockers.begin());
        if (amounts[index] != -1) return false;
        amounts[index] = item.damage;
        remaining -= item.damage;
    }
    if (remaining != 0) return false;
    if (assignment.to_defender > 0) {
        for (std::size_t i = 0; i < amounts.size(); ++i)
            if (std::max(0, amounts[i]) < route.blockers[i].lethal_damage) return false;
    }
    return true;
}

combat_damage_assignment forced_assignment(const combat_damage_choice& route) {
    combat_damage_assignment assignment{route.attacker_id, {}};
    if (route.can_damage_defender) assignment.to_defender = route.damage;
    else if (!route.blockers.empty()) assignment.blockers.push_back({route.blockers.front().id, route.damage});
    return assignment;
}

int battlefield_index(const Player& player, int id) {
    for (std::size_t i = 0; i < player.battlefield.size(); ++i)
        if (player.battlefield[i].id == id) return static_cast<int>(i);
    return -1;
}

void deal_combat_damage(Battle& b, const std::vector<combat_damage_assignment>& assignments) {
    const int attacker_side = b.active_player;
    const int defender_side = 1 - attacker_side;
    const auto& attacking = b.players[attacker_side];
    const auto& defending = b.players[defender_side];
    std::vector<damage_hit> hits;

    for (const auto& assignment : assignments) {
        const permanent* attacker = find_permanent(b, assignment.attacker_id);
        const bool deathtouch = current_has_keyword(b, *attacker, keyword::deathtouch);
        for (const auto& item : assignment.blockers) {
            const int slot = battlefield_index(defending, item.blocker_id);
            if (slot >= 0) hits.push_back({{defender_side, item.blocker_id}, item.damage,
                                          attacker->id, attacker->source->card_name, deathtouch, true});
        }
        // To the planeswalker it attacks, if that is still a planeswalker the defender controls;
        // otherwise nothing (rule 506.4c). Or to the defending player.
        damage_recipient attacked{defender_side};
        if (const int walker = attacker->attacking_planeswalker; walker != 0) {
            const permanent* target = find_permanent(b, walker);
            if (!target || target->controller != defender_side ||
                !current_has_type(b, *target, card_type::planeswalker))
                continue;
            attacked.permanent_id = walker;
        }
        hits.push_back({attacked, assignment.to_defender, attacker->id,
                        attacker->source->card_name, deathtouch, true});
    }
    for (const permanent& blocker : defending.battlefield) {
        if (blocker.blocking_id <= 0 || !current_has_type(b, blocker, card_type::creature) ||
            !engine_detail::deals_combat_damage_now(b, blocker)) continue;
        const int slot = battlefield_index(attacking, blocker.blocking_id);
        if (slot >= 0 && attacking.battlefield[slot].attacking &&
            current_has_type(b, attacking.battlefield[slot], card_type::creature)) {
            hits.push_back({{attacker_side, blocker.blocking_id}, assigned_amount(b, blocker),
                blocker.id, blocker.source->card_name, current_has_keyword(b, blocker, keyword::deathtouch), true});
        }
    }
    b.combat_damage_dealt = true;
    engine_detail::deal_damage(b, std::move(hits));
    engine_detail::grant_priority(b, b.active_player);
}
}

std::vector<combat_damage_choice> pending_combat_damage(const Battle& b) {
    if (!can_assign_damage(b)) return {};
    auto choices = damage_routes(b);
    choices.erase(std::remove_if(choices.begin(), choices.end(), [](const combat_damage_choice& route) {
        return !needs_choice(route);
    }), choices.end());
    return choices;
}

bool assign_combat_damage(Battle& b, int player, const std::vector<combat_damage_assignment>& assignments) {
    if (!can_assign_damage(b) || player != b.active_player) return false;
    std::vector<combat_damage_assignment> plan;
    std::size_t matched = 0;
    for (const auto& route : damage_routes(b)) {
        if (!needs_choice(route)) {
            plan.push_back(forced_assignment(route));
            continue;
        }
        const auto found = std::find_if(assignments.begin(), assignments.end(),
                                        [&](const combat_damage_assignment& assignment) {
            return assignment.attacker_id == route.attacker_id;
        });
        if (found == assignments.end() || !is_valid(route, *found)) return false;
        plan.push_back(*found);
        ++matched;
    }
    if (matched != assignments.size()) return false;
    deal_combat_damage(b, plan);
    return true;
}

void engine_detail::begin_combat_damage_step(Battle& b) {
    if (b.combat_damage_step == Battle::damage_step::regular) return;   // the second step
    const auto strikes_first = [&](const permanent& object) {
        return current_has_keyword(b, object, keyword::first_strike) ||
               current_has_keyword(b, object, keyword::double_strike);
    };
    b.first_strikers.clear();
    for (const Player& player : b.players)
        for (const permanent& object : player.battlefield)
            if ((object.attacking || object.blocking_id > 0) && current_has_type(b, object, card_type::creature) &&
                strikes_first(object))
                b.first_strikers.push_back(object.id);
    b.combat_damage_step = b.first_strikers.empty() ? Battle::damage_step::only : Battle::damage_step::first_strike;
}

bool engine_detail::deals_combat_damage_now(const Battle& b, const permanent& creature) {
    const bool struck_first = std::find(b.first_strikers.begin(), b.first_strikers.end(), creature.id) !=
                              b.first_strikers.end();
    switch (b.combat_damage_step) {
        case Battle::damage_step::only: return true;
        case Battle::damage_step::first_strike: return struck_first;
        case Battle::damage_step::regular:
            return !struck_first || current_has_keyword(b, creature, keyword::double_strike);
    }
    return false;
}

void engine_detail::begin_combat_damage(Battle& b) {
    // An empty submission works when every assignment has a single legal result.
    assign_combat_damage(b, b.active_player, {});
}
