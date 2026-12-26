#include "monarch.h"
#include "battle.h"
#include "continuous_effects.h"
#include "zones.h"

namespace {
// The monarch's own abilities: 1 draws at the monarch's end step, 2 passes the title to the
// controller of a creature that dealt combat damage to the monarch.
const card_ref& monarch_rules() {
    static const card_ref rules = [] {
        card definition;
        definition.card_name = engine_detail::monarch_rules_name;
        definition.rules_text = "At the beginning of the monarch's end step, that player draws a card. Whenever a "
                                "creature deals combat damage to the monarch, its controller becomes the monarch.";
        definition.effects.push_back(effect(effect_event::triggered, effect_action::draw, 1, target_kind::you, 1));
        definition.effects.push_back(
            effect(effect_event::triggered, effect_action::become_monarch, 0, target_kind::opponent, 2));
        return card_ref{std::move(definition)};
    }();
    return rules;
}

void trigger_monarch_ability(Battle& b, int controller, int ability_index, int creature_id = 0) {
    stack_entry entry{stack_entry_kind::trigger, controller, monarch_rules(), effect_event::triggered, {},
                      ability_index};
    entry.source_object_id = -1;   // no object: the game's own ability
    entry.event_object_id = creature_id;
    b.priority.pending.push_back(std::move(entry));
}
}

const std::string engine_detail::monarch_rules_name = "The Monarch";

void engine_detail::become_monarch(Battle& b, int player) {
    if (b.step == turn_step::game_over || player < 0 || player > 1 || b.monarch == player) return;
    b.monarch = player;
    ++b.times_monarch[player];
    // "Until an opponent becomes the monarch" (Palace Jailer): those cards return now.
    std::vector<zone_move> moves;
    auto& links = b.linked_exiles;
    for (auto it = links.begin(); it != links.end();) {
        if (it->until_monarch_opponent_of < 0 || it->until_monarch_opponent_of == player) {
            ++it;
            continue;
        }
        for (const auto& each : b.exile)
            if (each.identity.id == it->card) moves.push_back({each.id, {it->return_to}});
        it = links.erase(it);
    }
    if (!moves.empty()) move_cards_simultaneously(b, moves);
}

void engine_detail::monarch_end_step(Battle& b) {
    if (b.monarch >= 0 && b.monarch == b.active_player) trigger_monarch_ability(b, b.monarch, 1);
}

void engine_detail::monarch_dealt_combat_damage(Battle& b, int damaged, int controller, int creature_id) {
    // Controlled by the player who was the monarch as it triggered (rule 724.2).
    if (b.monarch >= 0 && damaged == b.monarch && controller != damaged) trigger_monarch_ability(b, damaged, 2, creature_id);
}

int engine_detail::domain_count(const Battle& b, int player) {
    static const char* const basic_types[] = {"Plains", "Island", "Swamp", "Mountain", "Forest"};
    if (player < 0 || player > 1) return 0;
    int count = 0;
    for (const char* type : basic_types)
        for (const auto& object : b.players[player].battlefield)
            if (current_has_type(b, object, card_type::land) && current_has_subtype(b, object, type)) {
                ++count;
                break;
            }
    return count;
}
