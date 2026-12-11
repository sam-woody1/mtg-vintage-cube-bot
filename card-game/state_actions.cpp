#include "battle.h"
#include "continuous_effects.h"
#include "zones.h"

void engine_detail::finish_game(Battle& b, int winner) {
    b.winner = winner;
    b.step = turn_step::game_over;
    b.priority.holder = -1;
    b.priority.recipient = -1;
    b.priority.one_pass = false;
    b.priority.pending.clear();
    b.priority.resolving.reset();
    b.zone_moves.reset();
    b.pending_damage.reset();
    b.pending_draws.reset();
    b.pending_event_choice.reset();
    b.pending_legend_rule.reset();
    b.pending_mana_choice.reset();
    b.shuffle_after_zone_move = -1;
    b.cleanup_after_zone_move = false;
}

void lose_game(Battle& b, int loser) {
    if (b.step == turn_step::game_over || loser < 0 || loser > 1) return;
    engine_detail::finish_game(b, 1 - loser);
}

bool check_state_based_actions(Battle& b) {
    if (b.step == turn_step::game_over || engine_detail::pending_game_event(b)) return false;
    const bool p0_out = b.players[0].life <= 0 || b.players[0].drew_from_empty;
    const bool p1_out = b.players[1].life <= 0 || b.players[1].drew_from_empty;
    if (p0_out && p1_out) {
        engine_detail::finish_game(b, draw_result);
        return true;
    }
    if (p0_out || p1_out) {
        lose_game(b, p0_out ? 0 : 1);
        return true;
    }

    bool changed = false;
    for (;;) {
        // Evaluate both battlefields before applying this batch.
        std::vector<int> deaths;
        for (int controller = 0; controller < 2; ++controller) {
            const auto& field = b.players[controller].battlefield;
            for (const auto& object : field) {
                const bool lethal = current_has_type(b, object, card_type::creature) &&
                    (object.damage_marked >= current_toughness(b, object) || object.hit_by_deathtouch);
                if (lethal || object.destroyed) deaths.push_back(object.id);
            }
        }
        // The legend rule (704.5j) needs its controller's choice; it pauses the game.
        if (deaths.empty()) return engine_detail::start_legend_rule_choice(b) || changed;

        changed = true;
        engine_detail::move_battlefield_to_graveyard(b, deaths);
        if (b.zone_moves) return changed;
    }
}
