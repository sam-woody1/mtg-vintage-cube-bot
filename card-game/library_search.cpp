#include "library_search.h"
#include "battle.h"
#include "effects.h"
#include "zones.h"

#include <algorithm>

namespace {
const library_search_request* pending_search(const Battle& b) {
    return engine_detail::pending_resolution_choice<library_search_request>(b);
}

// `spec.subtype` lists alternatives separated by '|'; any one of them matches.
bool has_any_subtype(const card& source, const std::string& alternatives) {
    std::size_t start = 0;
    while (true) {
        const auto end = alternatives.find('|', start);
        if (source.has_subtype(alternatives.substr(start, end - start))) return true;
        if (end == std::string::npos) return false;
        start = end + 1;
    }
}

bool matches(const card& source, const library_search_spec& spec, int player) {
    return (!spec.type || source.has_type(*spec.type)) &&
        (spec.filter.empty() || matches_filter(spec.filter, card_filter_subject(source, player), player)) &&
        (!spec.supertype || source.has_supertype(*spec.supertype)) &&
        (spec.subtype.empty() || has_any_subtype(source, spec.subtype));
}

zone_destination search_move(const library_search_spec& spec, int player) {
    switch (spec.destination) {
        case search_destination::hand: return {zone::hand};
        case search_destination::graveyard: return {zone::graveyard};
        case search_destination::battlefield:
        case search_destination::library_top: break;
    }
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
        view.inspected_names.push_back(object.source->card_name);
        if (matches(object.source, request->spec, viewer))
            view.options.push_back({object.id, object.source->card_name});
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
        if (!matches(object.source, request->spec, player)) return false;
        if (request->spec.destination == search_destination::library_top) {
            // Shuffle, then put the chosen card on top. It never leaves the library.
            engine_detail::shuffle_library(b, player);
            auto& library = b.players[player].library;
            const auto chosen = std::find_if(library.begin(), library.end(), [&](const card_instance& each) {
                return each.id == *object_id;
            });
            std::rotate(chosen, chosen + 1, library.end());
            engine_detail::finish_resolution_choice(b);
            return true;
        }
        if (!engine_detail::request_card_move(b, *object_id, search_move(request->spec, player))) return false;
    }
    // "Then shuffle" waits for the card to finish moving (a replacement may need a choice).
    engine_detail::after_zone_moves(b, {engine_detail::zone_move_followup::kind::shuffle_library, player});
    engine_detail::finish_resolution_choice(b);
    return true;
}
