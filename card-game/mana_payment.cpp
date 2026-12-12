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
    if (pay && !::pay(b.players[player].mana, request->cost)) return false;
    b.priority.resolving->payment_answer = pay;
    engine_detail::finish_resolution_choice(b);
    return true;
}
