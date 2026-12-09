#include "library_search.h"
#include "battle.h"
#include "zones.h"

#include <algorithm>

namespace {
const library_search_request* pending_search(const Battle& b) {
    if (b.step == turn_step::game_over || !b.priority.resolving || !b.priority.resolving->search)
        return nullptr;
    return &*b.priority.resolving->search;
}

bool matches(const card& source, const library_search_spec& spec) {
    return source.has_type(spec.type) &&
        (!spec.supertype || source.has_supertype(*spec.supertype)) &&
        (spec.subtype.empty() || source.has_subtype(spec.subtype));
}

zone_destination search_move(const library_search_spec& spec, int player) {
    if (spec.destination == search_destination::hand) return {zone::hand};
    return {zone::battlefield, player, false, spec.enters_tapped};
}
}

int library_search_player(const Battle& b) {
    const auto* request = pending_search(b);
    return request ? request->player : -1;
}

std::optional<library_search_view> library_search_for(const Battle& b, int viewer) {
    const auto* request = pending_search(b);
    if (!request || request->player != viewer) return std::nullopt;

    library_search_view view{request->id, {}, {}};
    for (const auto& object : b.players[viewer].library) {
        view.inspected_names.push_back(object.source.card_name);
        if (matches(object.source, request->spec))
            view.options.push_back({object.id, object.source.card_name});
    }
    std::sort(view.inspected_names.begin(), view.inspected_names.end());
    std::sort(view.options.begin(), view.options.end(), [](const auto& left, const auto& right) {
        if (left.name != right.name) return left.name < right.name;
        return left.object_id < right.object_id;
    });
    return view;
}

bool choose_library_card(Battle& b, int player, int request_id, std::optional<int> object_id) {
    const auto* request = pending_search(b);
    if (!request || request->player != player || request->id != request_id) return false;
    if (object_id) {
        const auto location = engine_detail::locate_card(b, *object_id);
        if (!location || location->area != zone::library || location->player != player) return false;
        const auto& object = b.players[player].library[location->index];
        if (!matches(object.source, request->spec)) return false;
        if (!engine_detail::move_card(b, *object_id, search_move(request->spec, player))) return false;
    }
    engine_detail::shuffle_library(b, player);
    b.priority.resolving->search.reset();
    engine_detail::resume_resolution(b);
    return true;
}
