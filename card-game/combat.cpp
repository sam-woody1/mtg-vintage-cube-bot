#include "combat.h"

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

void end_combat_step(Battle& b){
    for (Player& p : b.players)
        for (permanent& perm : p.battlefield){
            perm.attacking = false; 
            perm.blocked = false;
            perm.blocking_id = -1;
        }
}
