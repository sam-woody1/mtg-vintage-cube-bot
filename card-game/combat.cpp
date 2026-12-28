#include "combat.h"
#include "continuous_effects.h"
#include "triggers.h"
#include "protection.h"
#include "static_abilities.h"

#include <algorithm>

std::vector<int> required_attackers(const Battle& b, int player) {
    std::vector<int> required;
    const auto& field = b.players[player].battlefield;
    for (std::size_t i = 0; i < field.size(); ++i)
        if (can_attack(b, field[i]) &&
            (must_attack(b, field[i]) ||   // lane X: "attacks that player this combat if able"
             std::find(b.must_attack_player.begin(), b.must_attack_player.end(), field[i].id) != b.must_attack_player.end()))
            required.push_back(static_cast<int>(i));
    return required;
}

bool can_attack(const Battle& b, const permanent& perm){
    if(!current_has_type(b, perm, card_type::creature)) return false;
    if(perm.tapped) return false; 
    if(perm.summoning_sick && !current_has_keyword(b, perm, keyword::haste)) return false;
    if (current_has_keyword(b, perm, keyword::defender)) return false;
    return true;
}
bool declare_attackers(Battle& b, const std::vector<int>& attacker_indexes, const std::vector<int>& planeswalker_ids){
    if (engine_detail::pending_game_event(b) || b.step != turn_step::declare_attackers || b.combat_declared) return false;
    Player& p = b.players[b.active_player];
    // What each attacks: the defending player or a planeswalker that player controls (rule 508.1b).
    if (!planeswalker_ids.empty() && planeswalker_ids.size() != attacker_indexes.size()) return false;
    for (const int id : planeswalker_ids) {
        if (id == 0) continue;
        const permanent* attacked = find_permanent(b, id);
        if (!attacked || attacked->controller != 1 - b.active_player ||
            !current_has_type(b, *attacked, card_type::planeswalker))
            return false;
    }

    for(std::size_t i = 0; i < attacker_indexes.size(); i++){
        const int index = attacker_indexes[i];
        if (index < 0 || static_cast<std::size_t>(index)>= p.battlefield.size()) return false;
        if (!can_attack(b, p.battlefield[index])) return false;
        for (std::size_t j = 0; j < i; ++j)
            if(attacker_indexes[j] ==index) return false; 
        // Lane X: one that must attack the player can't attack a planeswalker instead.
        if (!planeswalker_ids.empty() && planeswalker_ids[i] != 0 &&
            std::find(b.must_attack_player.begin(), b.must_attack_player.end(), p.battlefield[index].id) !=
                b.must_attack_player.end())
            return false;
    }

    // Requirements (rule 508.1d): each creature that must attack and can, does. No restriction
    // here limits how many may attack, so obeying every requirement is always possible.
    for (const int required : required_attackers(b, b.active_player))
        if (std::find(attacker_indexes.begin(), attacker_indexes.end(), required) == attacker_indexes.end())
            return false;

    std::vector<int> tapped;   // lane Y: raised once every attacker is declared
    for (std::size_t i = 0; i < attacker_indexes.size(); ++i) {
        permanent& perm = p.battlefield[attacker_indexes[i]];
        perm.attacking = true;
        perm.attack_count = perm.attacked_turn == b.turn_number ? perm.attack_count + 1 : 1;   // lane Y
        perm.attacked_turn = b.turn_number;   // lane T (boast)
        perm.attacking_planeswalker = planeswalker_ids.empty() ? 0 : planeswalker_ids[i];
        if(!current_has_keyword(b, perm, keyword::vigilance)) {
            perm.tapped = true;
            tapped.push_back(perm.id);
        }
    }
    for (const int id : tapped) engine_detail::raise_becomes_tapped(b, id);

    for (const int index : attacker_indexes) {
        const auto& attacker = p.battlefield[index];
        engine_detail::game_event event{trigger_event::attacks, attacker.id, b.active_player};
        event.object = permanent_filter_subject(b, attacker);
        event.amount = attacker.attacking_planeswalker;   // what it attacks, for "the player or planeswalker it's attacking"
        engine_detail::raise_event(b, event);
    }
    if (attacker_indexes.size() == 1) {   // "attacks alone" (rule 506.5)
        const auto& attacker = p.battlefield[attacker_indexes.front()];
        engine_detail::game_event event{trigger_event::attacks_alone, attacker.id, b.active_player};
        event.object = permanent_filter_subject(b, attacker);
        engine_detail::raise_event(b, event);
    }
    if (!attacker_indexes.empty())   // "whenever you attack": once for the combat (rule 508.3d)
        engine_detail::raise_event(b, {trigger_event::player_attacks, 0, b.active_player});
    b.combat_declared = true;
    b.had_attackers = !attacker_indexes.empty();
    engine_detail::grant_priority(b, b.active_player);
    return true;
}

// A "this turn" restriction on it: can't block (`cant_block`) or can't be blocked.
static bool restricted(const Battle& b, const permanent& object, bool cant_block) {
    return std::any_of(b.combat_restrictions.begin(), b.combat_restrictions.end(), [&](const combat_restriction& each) {
        return each.cant_block == cant_block &&
               (each.object_id != 0 ? each.object_id == object.id : each.controller == object.controller);
    });
}

// Lane Y: "This token can't block or be blocked by non-Spirit creatures."
static bool only_with_spirits(const Battle& b, const permanent& object) {
    return std::any_of(object.source->statics.begin(), object.source->statics.end(), [](const static_ability& ability) {
               return ability.effect == static_effect::blocks_with_spirits;
           }) && has_printed_abilities(b, object);
}

static bool can_block(const Battle& b, const permanent& blocker, const permanent& attacker){
    if(!current_has_type(b, blocker, card_type::creature)) return false;
    if (restricted(b, blocker, true) || restricted(b, attacker, false)) return false;
    if (blocker.tapped) return false;
    if (current_has_keyword(b, attacker, keyword::unblockable)) return false;
    // Protection: it can't be blocked by creatures with the quality (rule 702.16f).
    if (has_protection_from(b, attacker, permanent_qualities(b, blocker))) return false;
    if (current_has_keyword(b, attacker, keyword::flying) && !current_has_keyword(b, blocker, keyword::flying) &&
        !current_has_keyword(b, blocker, keyword::reach)) return false;
    if (blocks_only_flying(b, blocker) && !current_has_keyword(b, attacker, keyword::flying)) return false;
    // Shadow: blocks and is blocked only by creatures with shadow (rule 702.28b).
    if (current_has_keyword(b, attacker, keyword::shadow) != current_has_keyword(b, blocker, keyword::shadow))
        return false;
    if (cant_be_blocked_by(b, attacker, blocker)) return false;
    if ((only_with_spirits(b, attacker) && !current_has_subtype(b, blocker, "Spirit")) ||
        (only_with_spirits(b, blocker) && !current_has_subtype(b, attacker, "Spirit")))
        return false;
    return true;
}
bool engine_detail::may_block(const Battle& b, const permanent& blocker, const permanent& attacker) { return can_block(b, blocker, attacker); }

bool declare_blockers(Battle& b, const std::vector<block>& blocks){
    if (engine_detail::pending_game_event(b) || b.step != turn_step::declare_blockers || b.combat_declared) return false;
    Player& defender = b.players[1 - b.active_player];

    for (std::size_t i = 0; i < blocks.size(); ++i) {
        const block& b1 = blocks[i];

        if (b1.blocker_index < 0 || 
            static_cast<std::size_t>(b1.blocker_index) >= defender.battlefield.size()) return false;

        const permanent* attacker = find_permanent(b, b1.attacker_id);
        if(attacker == nullptr || !attacker->attacking || !current_has_type(b, *attacker, card_type::creature))
            return false;

        if(!can_block(b, defender.battlefield[b1.blocker_index], *attacker)) return false;

        for(std::size_t j = 0; j < i; ++j){
            if(blocks[j].blocker_index == b1.blocker_index) return false;
        }
    }

    // Menace: blocked by two or more creatures, or not at all (rule 702.111b); "can't be blocked
    // except by N or more creatures" likewise (rule 509.1b).
    for (const block& b1 : blocks) {
        const auto blockers = std::count_if(blocks.begin(), blocks.end(),
                                            [&](const block& other) { return other.attacker_id == b1.attacker_id; });
        const permanent& attacker = *find_permanent(b, b1.attacker_id);
        const int needed = std::max(current_has_keyword(b, attacker, keyword::menace) ? 2 : 1,
                                    min_blockers(b, attacker));
        if (blockers < needed) return false;
    }

    for (const block& b1 : blocks){
        defender.battlefield[b1.blocker_index].blocking_id = b1.attacker_id;
        find_permanent(b, b1.attacker_id)->blocked = true;
    }
    std::vector<int> blockers;
    for (const block& b1 : blocks) blockers.push_back(defender.battlefield[b1.blocker_index].id);
    for (const int id : blockers)
        if (const permanent* blocker = find_permanent(b, id)) {
            engine_detail::game_event event{trigger_event::blocks, id, 1 - b.active_player};
            event.object = permanent_filter_subject(b, *blocker);
            engine_detail::raise_event(b, event);
        }
    // "Whenever one or more creatures ... attack you and aren't blocked": once, for those attacking
    // the player rather than a planeswalker (rule 509.1h).
    const auto& attacking_side = b.players[b.active_player].battlefield;
    if (std::any_of(attacking_side.begin(), attacking_side.end(), [](const permanent& each) {
            return each.attacking && !each.blocked && each.attacking_planeswalker == 0;
        }))
        engine_detail::raise_event(b, {trigger_event::attackers_unblocked, 0, b.active_player});

    b.combat_declared = true;
    engine_detail::grant_priority(b, b.active_player);
    return true;
}

void end_combat_step(Battle& b){
    b.must_attack_player.clear();   // lane X: "this combat"
    for (Player& p : b.players)
        for (permanent& perm : p.battlefield){
            perm.attacking = false; 
            perm.attacking_planeswalker = 0;
            perm.blocked = false;
            perm.blocking_id = -1;
        }
}
