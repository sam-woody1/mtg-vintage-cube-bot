#include "mana_payment.h"
#include "battle.h"
#include "effects.h"
#include "mana.h"

int mana_payment_player(const Battle& b) {
    const auto* request = engine_detail::pending_resolution_choice<mana_payment_request>(b);
    return request ? request->player : -1;
}

std::optional<mana_payment_view> mana_payment_for(const Battle& b, int viewer) {
    const auto* request = engine_detail::pending_resolution_choice<mana_payment_request>(b);
    if (!request || request->player != viewer) return std::nullopt;
    return mana_payment_view{request->id, request->source_name, request->spell_name, request->cost};
}

bool choose_mana_payment(Battle& b, int player, int request_id, bool pay) {
    const auto* request = engine_detail::pending_resolution_choice<mana_payment_request>(b);
    if (!request || request->player != player || request->id != request_id) return false;
    if (pay) {
        // Not a spell's cost: mana that only can't be spent on spells may pay it.
        auto& state = b.players[player];
        // A Phyrexian symbol is paid with life when there isn't the mana for it (rule 107.4f).
        std::optional<engine_detail::cost_payment> planned;
        const int symbols = request->cost.phyrexian_count();
        for (int lives = 0; lives <= symbols && !planned; ++lives)
            for (unsigned picks = 0; picks < (1u << symbols) && !planned; ++picks) {
                cost_choice choice;
                int chosen = 0;
                for (int i = 0; i < symbols; ++i) {
                    choice.phyrexian_life.push_back((picks >> i) & 1u);
                    chosen += (picks >> i) & 1u;
                }
                if (chosen == lives) planned = engine_detail::plan_cost_payment(state, state.life, request->cost, choice);
            }
        if (!planned) return false;
        state.mana = planned->mana;
        spend_combat_mana(state);
        state.restricted_mana = planned->restricted;
        if (planned->life > 0) lose_life(state, planned->life);
    }
    b.priority.resolving->payment_answer = pay;
    engine_detail::finish_resolution_choice(b);
    return true;
}
