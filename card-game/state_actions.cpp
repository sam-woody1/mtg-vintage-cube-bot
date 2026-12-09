#include "battle.h"
#include "zones.h"

namespace {
void finish_game(Battle& b, int winner) {
    b.winner = winner;
    b.step = turn_step::game_over;
    b.priority.holder = -1;
    b.priority.recipient = -1;
    b.priority.one_pass = false;
    b.priority.pending.clear();
    b.priority.resolving.reset();
}
}

void lose_game(Battle& b, int loser) {
    if (b.step == turn_step::game_over || loser < 0 || loser > 1) return;
    finish_game(b, 1 - loser);
}

bool check_state_based_actions(Battle& b) {
    if (b.step == turn_step::game_over) return false;
    const bool p0_out = b.players[0].life <= 0 || b.players[0].drew_from_empty;
    const bool p1_out = b.players[1].life <= 0 || b.players[1].drew_from_empty;
    if (p0_out && p1_out) {
        finish_game(b, draw_result);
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
                const bool lethal = object.source.has_type(card_type::creature) &&
                    (object.damage_marked >= current_toughness(b, object) || object.hit_by_deathtouch);
                if (lethal || object.destroyed) deaths.push_back(object.id);
            }
        }
        if (deaths.empty()) return changed;

        changed = true;
        for (int object_id : deaths)
            engine_detail::move_card(b, object_id, {zone::graveyard});
    }
}
