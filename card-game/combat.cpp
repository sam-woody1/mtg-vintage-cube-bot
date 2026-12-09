#include "combat.h"
#include <algorithm>

bool can_attack(const permanent& perm){
    if(!perm.source.has_type(card_type::creature)) return false;
    if(perm.tapped) return false; 
    if(perm.summoning_sick && !perm.source.has_keyword(keyword::haste)) return false;
    return true;
}
bool declare_attackers (Battle& b, const std::vector<int>& attacker_indexes){
    if (b.step != turn_step::declare_attackers || b.combat_declared) return false;
    Player& p = b.players[b.active_player];

    for(std::size_t i = 0; i < attacker_indexes.size(); i++){
        const int index = attacker_indexes[i];
        if (index < 0 || static_cast<std::size_t>(index)>= p.battlefield.size()) return false;
        if (!can_attack(p.battlefield[index])) return false;
        for (std::size_t j = 0; j < i; ++j)
            if(attacker_indexes[j] ==index) return false; 
    }

    for (const int index : attacker_indexes){
        permanent& perm = p.battlefield[index];
        perm.attacking = true; 
        if(!perm.source.has_keyword(keyword::vigilance)) perm.tapped = true;
    }

    for (const int index : attacker_indexes)
        engine_detail::collect_trigger(b, b.active_player, p.battlefield[index].source,
                                       effect_event::attacks);
    b.combat_declared = true;
    b.had_attackers = !attacker_indexes.empty();
    engine_detail::grant_priority(b, b.active_player);
    return true;
}

static bool can_block(const permanent& blocker, const permanent& attacker){
    if(!blocker.source.has_type(card_type::creature)) return false;
    if (blocker.tapped) return false;
    if (attacker.source.has_keyword(keyword::flying) &&
        !blocker.source.has_keyword(keyword::flying)) return false;
    return true;
}
bool declare_blockers(Battle& b, const std::vector<block>& blocks){
    if (b.step != turn_step::declare_blockers || b.combat_declared) return false;
    Player& defender = b.players[1 - b.active_player];

    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const block& b1 = blocks[i];

        if (b1.blocker_index < 0 || 
            static_cast<std::size_t>(b1.blocker_index) >= defender.battlefield.size()) return false;

        const permanent* attacker = find_permanent(b, b1.attacker_id);
        if(attacker == nullptr || !attacker-> attacking) return false;

        if(!can_block(defender.battlefield[b1.blocker_index], * attacker)) return false;

        for(std::size_t j = 0; j < i; ++j){
            if(blocks[j].blocker_index == b1.blocker_index) return false;
            if(blocks[j].attacker_id == b1.attacker_id) return false;
        }
    }

    for (const block& b1 : blocks){
        defender.battlefield[b1.blocker_index].blocking_id = b1.attacker_id;
        find_permanent(b, b1.attacker_id)->blocked = true;
    }

    b.combat_declared = true;
    engine_detail::grant_priority(b, b.active_player);
    return true;
}

static int index_of(const Player& p, int id){
    for(std::size_t i = 0; i < p.battlefield.size(); ++i)
        if (p.battlefield[i].id == id) return static_cast<int>(i);
    
    return -1;
}
void combat_damage_step(Battle& b){
    const int attacker_side = b.active_player;
    const int defender_side = 1 - b.active_player;
    const Player& attacking_player = b.players[attacker_side];
    const Player& defending_player = b.players[defender_side];

    for (const permanent& attacker : attacking_player.battlefield){
        if (!attacker.attacking) continue;
        const int power = current_power(b, attacker);
        const bool trample    = attacker.source.has_keyword(keyword::trample);
        const bool deathtouch = attacker.source.has_keyword(keyword::deathtouch);

        if(!attacker.blocked){
            mark_damage(b, target{defender_side, -1}, power);
            continue;
        }

        // Blocked: give damage to the blockers. Without trample, it all goes to them.
        // With trample, each blocker only gets lethal damage and the rest goes on.
        int remaining = power;
        for(std::size_t j = 0; j < defending_player.battlefield.size(); ++j){
            const permanent& blocker = defending_player.battlefield[j];
            if (blocker.blocking_id != attacker.id) continue;

            int assign = remaining;
            if (trample) {
                // damage_marked here is only from before combat: attackers are dealt with first
                int lethal = std::max(0, current_toughness(b, blocker) - blocker.damage_marked);
                if (deathtouch) lethal = std::min(lethal, 1);   // with deathtouch, 1 is enough
                assign = std::min(remaining, lethal);
            }
            mark_damage(b, target{defender_side, static_cast<int>(j)}, assign, deathtouch);
            remaining -= assign;
        }
        // Whatever is left tramples over to the player. This is also everything
        // if the blocker was removed before damage.
        if (trample && remaining > 0)
            mark_damage(b, target{defender_side, -1}, remaining);
    }

    for (const permanent& blocker : defending_player.battlefield){
            if(blocker.blocking_id == -1) continue;
            const int slot = index_of(attacking_player, blocker.blocking_id);
            if(slot != -1)
                mark_damage(b, target{attacker_side, slot}, current_power(b, blocker),
                            blocker.source.has_keyword(keyword::deathtouch));

        }

}
void end_combat_step(Battle& b){
    for (Player& p : b.players)
        for (permanent& perm : p.battlefield){
            perm.attacking = false; 
            perm.blocked = false;
            perm.blocking_id = -1;
        }
}
