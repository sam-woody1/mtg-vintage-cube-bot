#include "hand_choice.h"
#include "battle.h"
#include "effects.h"
#include "zones.h"
#include "static_abilities.h"

#include <algorithm>
#include <set>

namespace {
const hand_choice_request* pending_choice(const Battle& b) {
    return engine_detail::pending_resolution_choice<hand_choice_request>(b);
}

bool eligible(const Battle& b, const target_filter& filter, const card_instance& object, int owner) {
    return filter.empty() || matches_filter(filter, painted_subject(b, object.source, owner), owner);
}

std::vector<int> eligible_ids(const Battle& b, int owner, const target_filter& filter) {
    std::vector<int> ids;
    for (const auto& object : b.players[owner].hand)
        if (eligible(b, filter, object, owner)) ids.push_back(object.id);
    return ids;
}

int minimum(const hand_choice_request& request) {
    return request.put_onto_battlefield || request.up_to ? 0 : request.count;
}

void hold(Battle& b, const std::vector<int>& ids) {
    auto& held = b.priority.resolving->held_objects;
    held.insert(held.end(), ids.begin(), ids.end());
}
}

void engine_detail::discard_cards(Battle& b, const std::vector<int>& object_ids) {
    std::vector<zone_move> moves;
    for (int id : object_ids) moves.push_back({id, {zone::graveyard}, true});
    if (!moves.empty()) move_cards_simultaneously(b, moves);
}

int hand_choice_player(const Battle& b) {
    const auto* request = pending_choice(b);
    return request ? request->chooser : -1;
}

std::optional<hand_choice_view> hand_choice_for(const Battle& b, int viewer) {
    const auto* request = pending_choice(b);
    if (!request || request->chooser != viewer) return std::nullopt;
    hand_choice_view view{request->id, request->owner, request->count, {}, minimum(*request),
                          request->put_onto_battlefield};
    view.to_library_top = request->to_library_top;
    for (const auto& object : b.players[request->owner].hand)
        view.cards.push_back({object.id, object.source->card_name, eligible(b, request->filter, object, request->owner)});
    return view;
}

bool choose_hand_cards(Battle& b, int player, int request_id, const std::vector<int>& object_ids) {
    const auto* request = pending_choice(b);
    if (!request || request->chooser != player || request->id != request_id ||
        object_ids.size() > static_cast<std::size_t>(request->count) ||
        object_ids.size() < static_cast<std::size_t>(minimum(*request)) ||
        std::set<int>(object_ids.begin(), object_ids.end()).size() != object_ids.size())
        return false;
    const auto allowed = eligible_ids(b, request->owner, request->filter);
    for (int id : object_ids)
        if (std::find(allowed.begin(), allowed.end(), id) == allowed.end()) return false;
    hold(b, object_ids);
    engine_detail::finish_resolution_choice(b);
    return true;
}

std::vector<int> default_hand_choice(const hand_choice_view& view) {
    std::vector<int> ids;
    for (const auto& each : view.cards)
        if (each.eligible && ids.size() < static_cast<std::size_t>(view.count)) ids.push_back(each.object_id);
    return ids;
}

std::vector<int> known_hand_cards(const Battle& b, int viewer) {
    const auto& opponent = b.players[1 - viewer];
    std::vector<int> ids;
    for (const auto& object : opponent.hand)
        if (std::find(opponent.hand_seen_by_opponent.begin(), opponent.hand_seen_by_opponent.end(), object.id) !=
            opponent.hand_seen_by_opponent.end())
            ids.push_back(object.id);
    return ids;
}

std::vector<int> known_library_cards(const Battle& b, int viewer, int owner) {
    const auto& library = b.players[owner].library;
    const auto& seen = b.players[owner].library_seen_by[viewer];
    std::vector<int> ids;
    // Lane Y (Bolas's Citadel): "You may look at the top card of your library any time."
    const bool top = viewer == owner && !library.empty() && may_look_at_library_top(b, viewer);
    for (auto it = library.rbegin(); it != library.rend(); ++it)
        if ((top && it == library.rbegin()) || std::find(seen.begin(), seen.end(), it->id) != seen.end())
            ids.push_back(it->id);
    return ids;
}

void engine_detail::reveal_hand(Battle& b, int viewer, int owner) {
    if (viewer == owner) return;
    auto& seen = b.players[owner].hand_seen_by_opponent;
    seen.clear();   // cards that left the hand are new objects; the whole hand is known now
    for (const auto& object : b.players[owner].hand) seen.push_back(object.id);
}

bool engine_detail::start_hand_discard(Battle& b, int chooser, int owner, int count, const target_filter& filter,
                                      bool up_to) {
    reveal_hand(b, chooser, owner);
    const auto ids = eligible_ids(b, owner, filter);
    const auto picks = std::min(ids.size(), static_cast<std::size_t>(std::max(count, 0)));
    if (picks == 0) return false;
    if (up_to) {
        hand_choice_request request{b.priority.next_search_id++, chooser, owner, static_cast<int>(picks), filter};
        request.up_to = true;
        b.priority.resolving->choice = request;
        return true;
    }
    if (picks == ids.size()) {   // no choice to make
        hold(b, ids);
        return false;
    }
    b.priority.resolving->choice =
        hand_choice_request{b.priority.next_search_id++, chooser, owner, static_cast<int>(picks), filter};
    return true;
}

bool engine_detail::start_hand_put(Battle& b, int owner, int count, const target_filter& filter) {
    const auto ids = eligible_ids(b, owner, filter);
    if (ids.empty() || count <= 0) return false;
    // "May": even with few eligible cards, putting none is a choice.
    b.priority.resolving->choice = hand_choice_request{
        b.priority.next_search_id++, owner, owner, std::min(count, static_cast<int>(ids.size())), filter, true};
    return true;
}

bool engine_detail::start_hand_to_library(Battle& b, int owner, int count) {
    const auto ids = eligible_ids(b, owner, {});
    const auto picks = std::min(ids.size(), static_cast<std::size_t>(std::max(count, 0)));
    if (picks == 0) return false;
    if (ids.size() == 1) {   // one card, one order
        hold(b, ids);
        return false;
    }
    hand_choice_request request{b.priority.next_search_id++, owner, owner, static_cast<int>(picks), {}};
    request.to_library_top = true;
    b.priority.resolving->choice = request;
    return true;
}
