#include "graveyard_order.h"
#include "battle.h"

#include <algorithm>

namespace {
// It has, or its other face has, an effect about the top creature card of a graveyard.
bool looks_at_order(const card& each) {
    const auto does = [](const card& face) {
        return std::any_of(face.effects.begin(), face.effects.end(), [](const effect& one) {
            return one.action == effect_action::return_top_graveyard_creature;
        });
    };
    return does(each) || (each.face_card && does(*each.face_card));
}

// Whether `player` has a card that looks at the order, or has seen one. Never found by way of what they don't know.
bool order_matters_to(const Battle& b, int player) {
    const auto any = [](const std::vector<card_instance>& cards, const auto& known) {
        return std::any_of(cards.begin(), cards.end(), [&](const card_instance& each) { return known(each) && looks_at_order(each.source); });
    };
    const auto listed = [](const std::vector<int>& ids) {
        return [&ids](const card_instance& each) { return std::find(ids.begin(), ids.end(), each.id) != ids.end(); };
    };
    const auto open = [](const card_instance&) { return true; };
    const Player &me = b.players[player], &other = b.players[1 - player];
    if (any(me.library, open) || any(me.hand, open) || any(me.graveyard, open) || any(other.graveyard, open) ||
        any(other.hand, listed(other.hand_seen_by_opponent)) || any(other.library, listed(other.library_seen_by[player])) ||
        any(b.exile, [&](const card_instance& each) {
            return each.identity.owner == player || !each.face_down || each.looked_at_by[player] || each.remembered_by[player];
        }))
        return true;
    if (std::any_of(b.priority.stack.begin(), b.priority.stack.end(), [](const stack_entry& each) { return looks_at_order(each.source); }))
        return true;
    // A manifested card is known to its controller, and to its owner, who misses it from the deck.
    for (const auto& side : b.players)
        for (const auto& object : side.battlefield)
            if (object.manifested && (object.controller == player || object.identity.owner == player) && looks_at_order(object.whole_card))
                return true;
    return false;
}

const card_instance* in_graveyard(const Battle& b, int player, int id) {
    const auto& cards = b.players[player].graveyard;
    const auto found = std::find_if(cards.begin(), cards.end(), [&](const card_instance& each) { return each.id == id; });
    return found == cards.end() ? nullptr : &*found;
}

// Those of its cards that are still there, or none if their order can't matter.
std::vector<int> to_place(const Battle& b, const graveyard_order_request& request) {
    std::vector<int> ids;
    bool different = false;
    for (int id : request.object_ids)
        if (const auto* each = in_graveyard(b, request.player, id)) {
            different = different || (!ids.empty() && each->source->card_name != in_graveyard(b, request.player, ids.front())->source->card_name);
            ids.push_back(id);
        }
    return different ? ids : std::vector<int>{};
}

const graveyard_order_request* current(const Battle& b) {
    if (b.step == turn_step::game_over) return nullptr;
    for (const auto& each : b.graveyard_orders)
        if (!to_place(b, each).empty()) return &each;
    return nullptr;
}
}

int graveyard_order_player(const Battle& b) {
    if (b.graveyard_orders.empty() || b.zone_moves) return -1;
    const auto* request = current(b);
    return request ? request->player : -1;
}

std::optional<event_choice> engine_detail::graveyard_order_choice(const Battle& b) {
    const auto* request = current(b);
    if (!request) return std::nullopt;
    event_choice choice{request->id, request->player, event_choice_kind::graveyard_order, {}};
    for (int id : to_place(b, *request))
        choice.options.push_back({id, in_graveyard(b, request->player, id)->source->card_name + " (ID " + std::to_string(id) +
                                          "): the highest of these in your graveyard"});
    choice.options.push_back({0, "leave them in this order, the first on top"});
    return choice;
}

bool engine_detail::answer_graveyard_order(Battle& b, int request_id, int selection) {
    const auto* found = current(b);
    if (!found || found->id != request_id || selection < 0) return false;
    auto ids = to_place(b, *found);
    const auto at = static_cast<std::size_t>(selection);
    if (at > ids.size()) return false;
    auto& requests = b.graveyard_orders;
    const auto request = requests.begin() + (found - requests.data());
    if (at == ids.size()) {
        requests.erase(requests.begin(), request + 1);   // those before it have nothing to ask any more
        return true;
    }
    std::rotate(ids.begin(), ids.begin() + selection, ids.begin() + selection + 1);
    // They change places among themselves; where the others are makes no difference.
    auto& cards = b.players[request->player].graveyard;
    std::vector<std::size_t> places;
    std::vector<card_instance> placed;
    for (std::size_t i = cards.size(); i-- > 0;)
        if (std::find(ids.begin(), ids.end(), cards[i].id) != ids.end()) places.push_back(i);
    for (int id : ids) placed.push_back(*in_graveyard(b, request->player, id));
    for (std::size_t i = 0; i < places.size(); ++i) cards[places[i]] = std::move(placed[i]);
    ids.erase(ids.begin());
    request->object_ids = std::move(ids);
    request->id = b.next_graveyard_order_id++;
    if (to_place(b, *request).empty()) requests.erase(requests.begin(), request + 1);
    return true;
}

void engine_detail::ask_graveyard_order(Battle& b, const std::vector<int>& object_ids) {
    for (int player : {b.active_player, 1 - b.active_player}) {
        graveyard_order_request request{0, player, {}};
        for (auto id = object_ids.rbegin(); id != object_ids.rend(); ++id)
            if (const auto* each = in_graveyard(b, player, *id); each && !each->source->token && each->source->has_type(card_type::creature))
                request.object_ids.push_back(*id);
        if (request.object_ids.size() < 2 || to_place(b, request).empty() || !order_matters_to(b, player)) continue;
        request.id = b.next_graveyard_order_id++;
        b.graveyard_orders.push_back(std::move(request));
    }
}
