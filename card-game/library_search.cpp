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

bool matches(const Battle& b, const card& source, const library_search_spec& spec, int player) {
    return (!spec.type || source.has_type(*spec.type)) &&
        (!spec.mana_value || source.mana_value() == *spec.mana_value) &&   // lane Y
        (spec.filter.empty() || matches_filter(spec.filter, painted_subject(b, source, player), player)) &&
        (!spec.supertype || source.has_supertype(*spec.supertype)) &&
        (spec.subtype.empty() || has_any_subtype(source, spec.subtype));
}

// Whether the search is for a card with some quality rather than for any card.
bool restricted(const library_search_spec& spec) {
    return spec.type || spec.mana_value || !spec.filter.empty() || spec.supertype || !spec.subtype.empty();
}

zone_destination search_move(const library_search_spec& spec, int player) {
    switch (spec.destination) {
        case search_destination::hand: {
            zone_destination hand{zone::hand};
            hand.revealed = restricted(spec);   // a card with a quality is revealed; "a card" isn't
            return hand;
        }
        case search_destination::graveyard: return {zone::graveyard};
        case search_destination::exile: {
            zone_destination exile{zone::exile};
            exile.face_down = spec.face_down;
            return exile;
        }
        case search_destination::battlefield:
        case search_destination::library_top: break;
    }
    return {zone::battlefield, player, false, spec.enters_tapped};
}

}

namespace {
// "Exile them. ... you may cast those cards": the resolving instruction follows the cards it moves
// once they have moved (resume_resolution applies the follow-ups). Only a search into exile has one.
void follow(Battle& b, const std::vector<int>& object_ids) {
    auto& progress = *b.priority.resolving;
    const auto& request = std::get<library_search_request>(*progress.choice);
    if (request.spec.destination != search_destination::exile || progress.next_effect == 0) return;
    progress.follow_up_effect = progress.next_effect - 1;
    for (int id : object_ids)
        if (const auto location = engine_detail::locate_card(b, id))
{
            progress.follow_up_cards.push_back(engine_detail::identity_at(b, *location).id);
            progress.searched_card = progress.follow_up_cards.back();
        }
}

// The end of a search for up to N cards: the picked cards move together, then the library is shuffled.
bool finish_multiple(Battle& b, int player) {
    const auto& request = std::get<library_search_request>(*b.priority.resolving->choice);
    std::vector<zone_move> moves;
    for (int id : request.chosen) moves.push_back({id, search_move(request.spec, player)});
    follow(b, request.chosen);
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    engine_detail::after_zone_moves(b, {engine_detail::zone_move_followup::kind::shuffle_library, player});
    engine_detail::finish_resolution_choice(b);
    return true;
}
}

namespace {
// Lane Y (Doomsday): the cards not chosen are exiled while the chosen ones from the graveyard join
// those left in the library, all at once; then the library is put in the order chosen.
bool finish_keep_exile_rest(Battle& b, int player) {
    const auto chosen = std::get<library_search_request>(*b.priority.resolving->choice).chosen;
    std::vector<int> cards;   // physical cards: a graveyard card is a new object in the library
    for (int id : chosen) cards.push_back(engine_detail::identity_at(b, *engine_detail::locate_card(b, id)).id);
    const auto picked = [&](int id) { return std::find(chosen.begin(), chosen.end(), id) != chosen.end(); };
    std::vector<zone_move> moves;
    for (const auto& object : b.players[player].library)
        if (!picked(object.id)) moves.push_back({object.id, {zone::exile}});
    for (const auto& object : b.players[player].graveyard)
        moves.push_back({object.id, {picked(object.id) ? zone::library : zone::exile}});
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    auto& library = b.players[player].library;
    for (auto card = cards.rbegin(); card != cards.rend(); ++card) {
        const auto found = std::find_if(library.begin(), library.end(),
                                        [&](const card_instance& each) { return each.identity.id == *card; });
        if (found == library.end()) continue;
        b.players[player].library_seen_by[player].push_back(found->id);   // they know the order
        std::rotate(found, found + 1, library.end());
    }
    if (library.size() > 1) b.players[player].library_seen_by[1 - player].clear();   // the order isn't revealed (401.4)
    engine_detail::finish_resolution_choice(b);
    return true;
}

bool choose_kept_card(Battle& b, int player, std::optional<int> object_id) {
    if (!object_id) return false;   // "for five cards": it can't fail to find while there are more
    const auto location = engine_detail::locate_card(b, *object_id);
    if (!location || location->player != player || (location->area != zone::library && location->area != zone::graveyard))
        return false;
    auto& request = std::get<library_search_request>(*b.priority.resolving->choice);
    if (std::find(request.chosen.begin(), request.chosen.end(), *object_id) != request.chosen.end()) return false;
    request.chosen.push_back(*object_id);
    const auto cards = b.players[player].library.size() + b.players[player].graveyard.size();
    if (request.chosen.size() < std::min(cards, static_cast<std::size_t>(request.spec.count))) return true;
    return finish_keep_exile_rest(b, player);
}
}

int library_search_player(const Battle& b) {
    const auto* request = pending_search(b);
    return request ? request->player : -1;
}

// "Search your library for a card": with no quality to match, the player must find one while there
// is one (rule 701.23d). A search for a kind of card may find nothing (701.23b).
bool library_search_may_fail(const Battle& b) {
    const auto* request = pending_search(b);
    if (!request) return false;
    const auto& spec = request->spec;
    if (spec.keep_exile_rest) return false;
    return spec.count > 1 || restricted(spec) || b.players[request->player].library.empty();
}

std::optional<library_search_view> library_search_for(const Battle& b, int viewer) {
    const auto* request = pending_search(b);
    if (!request || request->player != viewer) return std::nullopt;

    library_search_view view{request->id, {}, {}};
    for (const auto& object : b.players[viewer].library) {
        view.inspected_names.push_back(object.source->card_name);
        const bool picked = std::find(request->chosen.begin(), request->chosen.end(), object.id) != request->chosen.end();
        if (!picked && matches(b, object.source, request->spec, viewer))
            view.options.push_back({object.id, object.source->card_name});
    }
    if (request->spec.keep_exile_rest)   // lane Y: the graveyard is searched too
        for (const auto& object : b.players[viewer].graveyard)
            if (std::find(request->chosen.begin(), request->chosen.end(), object.id) == request->chosen.end())
                view.options.push_back({object.id, object.source->card_name});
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
    if (request->spec.keep_exile_rest) return choose_kept_card(b, player, object_id);   // lane Y
    if (!object_id && !library_search_may_fail(b)) return false;
    if (!object_id && request->spec.count > 1) return finish_multiple(b, player);
    if (object_id) {
        const auto location = engine_detail::locate_card(b, *object_id);
        if (!location || location->area != zone::library || location->player != player) return false;
        const auto& object = b.players[player].library[location->index];
        if (!matches(b, object.source, request->spec, player)) return false;
        if (request->spec.count > 1) {   // "up to N": pick on, then move them together
            auto& chosen = std::get<library_search_request>(*b.priority.resolving->choice).chosen;
            if (std::find(chosen.begin(), chosen.end(), *object_id) != chosen.end()) return false;
            chosen.push_back(*object_id);
            if (static_cast<int>(chosen.size()) < request->spec.count) return true;
            return finish_multiple(b, player);
        }
        if (request->spec.destination == search_destination::library_top) {
            // Shuffle, then put the chosen card on top. It never leaves the library, but the shuffle
            // deals out the object IDs again, so it is found by its physical card.
            const int card = object.identity.id;
            engine_detail::shuffle_library(b, player);
            auto& library = b.players[player].library;
            const auto chosen = std::find_if(library.begin(), library.end(), [&](const card_instance& each) {
                return each.identity.id == card;
            });
            std::rotate(chosen, chosen + 1, library.end());
            b.players[player].library_seen_by[player].push_back(library.back().id);
            if (restricted(request->spec))   // it was revealed
                b.players[player].library_seen_by[1 - player].push_back(library.back().id);
            engine_detail::finish_resolution_choice(b);
            return true;
        }
        follow(b, {*object_id});
        if (request->spec.destination == search_destination::battlefield)   // MTGO cube (untap_put): "that land"
            b.priority.resolving->put_card = object.identity.id;
        if (!engine_detail::request_card_move(b, *object_id, search_move(request->spec, player))) return false;
    }
    // "Then shuffle" waits for the card to finish moving (a replacement may need a choice).
    engine_detail::after_zone_moves(b, {engine_detail::zone_move_followup::kind::shuffle_library, player});
    engine_detail::finish_resolution_choice(b);
    return true;
}
