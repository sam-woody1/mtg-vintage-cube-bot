#include "battle.h"

void lose_game(Battle& b, int loser) {
    if (b.step == turn_step::game_over || loser < 0 || loser > 1) return;
    b.winner = 1 - loser;
    b.step = turn_step::game_over;
    b.priority = {};
}

bool check_state_based_actions(Battle& b) {
    if (b.step == turn_step::game_over) return false;
    const bool p0_out = b.players[0].life <= 0 || b.players[0].drew_from_empty;
    const bool p1_out = b.players[1].life <= 0 || b.players[1].drew_from_empty;
    if (p0_out && p1_out) {
        b.winner = draw_result;
        b.step = turn_step::game_over;
        b.priority = {};
        return true;
    }
    if (p0_out || p1_out) {
        lose_game(b, p0_out ? 0 : 1);
        return true;
    }

    bool changed = false;
    for (;;) {
        // Evaluate both battlefields before applying this batch.
        std::vector<std::size_t> deaths[2];
        for (int controller = 0; controller < 2; ++controller) {
            const auto& field = b.players[controller].battlefield;
            for (std::size_t i = 0; i < field.size(); ++i) {
                const auto& object = field[i];
                const bool lethal = object.source.has_type(card_type::creature) &&
                    (object.damage_marked >= current_toughness(b, object) || object.hit_by_deathtouch);
                if (lethal || object.destroyed) deaths[controller].push_back(i);
            }
        }
        if (deaths[0].empty() && deaths[1].empty()) return changed;

        changed = true;
        for (int controller = 0; controller < 2; ++controller) {
            auto& player = b.players[controller];
            for (std::size_t index : deaths[controller]) {
                const auto& object = player.battlefield[index];
                if (object.source.has_type(card_type::creature))
                    engine_detail::collect_trigger(b, controller, object.source, effect_event::dies);
                player.graveyard.push_back(object.source);
            }
            for (auto it = deaths[controller].rbegin(); it != deaths[controller].rend(); ++it)
                player.battlefield.erase(player.battlefield.begin() + *it);
        }
    }
}
