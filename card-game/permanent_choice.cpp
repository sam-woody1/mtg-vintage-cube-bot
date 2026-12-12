#include "permanent_choice.h"
#include "battle.h"
#include "effects.h"

#include <algorithm>
#include <set>

namespace {
const permanent_choice_request* pending_choice(const Battle& b) {
    return engine_detail::pending_resolution_choice<permanent_choice_request>(b);
}

// The permanents the chooser controls that fit. Untapping an untapped permanent does nothing, so
// only tapped ones are offered for an untap.
std::vector<const permanent*> eligible(const Battle& b, int chooser, permanent_choice_purpose purpose,
                                       const target_filter& filter) {
    std::vector<const permanent*> found;
    for (const auto& object : b.players[chooser].battlefield) {
        if (purpose == permanent_choice_purpose::untap && !object.tapped) continue;
        if (!filter.empty() && !matches_filter(filter, permanent_filter_subject(b, object), chooser)) continue;
        found.push_back(&object);
    }
    return found;
}

int minimum(const permanent_choice_request& request) {
    return request.purpose == permanent_choice_purpose::sacrifice ? request.count : 0;
}

void hold(Battle& b, const std::vector<int>& ids) {
    auto& held = b.priority.resolving->held_objects;
    held.insert(held.end(), ids.begin(), ids.end());
}
}

bool engine_detail::start_permanent_choice(Battle& b, int chooser, permanent_choice_purpose purpose, int count,
                                           const target_filter& filter) {
    const auto found = eligible(b, chooser, purpose, filter);
    const int picks = std::min(static_cast<int>(found.size()), std::max(count, 0));
    if (picks == 0) return false;
    if (picks == static_cast<int>(found.size())) {   // no choice to make
        std::vector<int> ids;
        for (const auto* object : found) ids.push_back(object->id);
        hold(b, ids);
        return false;
    }
    b.priority.resolving->choice = permanent_choice_request{b.priority.next_search_id++, chooser, purpose, picks, filter};
    return true;
}

int permanent_choice_player(const Battle& b) {
    const auto* request = pending_choice(b);
    return request ? request->chooser : -1;
}

std::optional<permanent_choice_view> permanent_choice_for(const Battle& b, int viewer) {
    const auto* request = pending_choice(b);
    if (!request || request->chooser != viewer) return std::nullopt;
    permanent_choice_view view{request->id, request->purpose, request->count, minimum(*request), {}};
    for (const auto* object : eligible(b, request->chooser, request->purpose, request->filter))
        view.options.push_back({object->id, object->source->card_name});
    return view;
}

bool choose_permanents(Battle& b, int player, int request_id, const std::vector<int>& object_ids) {
    const auto* request = pending_choice(b);
    if (!request || request->chooser != player || request->id != request_id ||
        object_ids.size() > static_cast<std::size_t>(request->count) ||
        object_ids.size() < static_cast<std::size_t>(minimum(*request)) ||
        std::set<int>(object_ids.begin(), object_ids.end()).size() != object_ids.size())
        return false;
    const auto allowed = eligible(b, request->chooser, request->purpose, request->filter);
    for (int id : object_ids)
        if (std::none_of(allowed.begin(), allowed.end(), [id](const permanent* each) { return each->id == id; }))
            return false;
    hold(b, object_ids);
    engine_detail::finish_resolution_choice(b);
    return true;
}

std::vector<int> default_permanent_choice(const permanent_choice_view& view) {
    std::vector<int> ids;
    for (const auto& option : view.options)
        if (ids.size() < static_cast<std::size_t>(view.count)) ids.push_back(option.object_id);
    return ids;
}
