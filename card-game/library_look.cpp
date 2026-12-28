#include "library_look.h"
#include "rng.h"
#include "battle.h"
#include "effects.h"
#include "zones.h"

#include <algorithm>
#include <functional>
#include <map>
#include <set>

namespace {
const library_look_request* pending_look(const Battle& b) {
    return engine_detail::pending_resolution_choice<library_look_request>(b);
}

const card_instance* library_card(const Battle& b, int player, int id) {
    const auto& library = b.players[player].library;
    const auto found = std::find_if(library.begin(), library.end(), [&](const auto& object) { return object.id == id; });
    return found == library.end() ? nullptr : &*found;
}

bool can_take(const Battle& b, const library_look_spec& spec, const card& source, int player) {
    // A milled card that is shuffled into the library instead can't be found (rule 701.17c).
    if (spec.mill_first && std::any_of(source.zone_replacements.begin(), source.zone_replacements.end(), [](const auto& rule) {
            return rule.kind == zone_replacement_kind::shuffle_into_library_instead;
        }))
        return false;
    return spec.mode == look_mode::take &&
           (spec.filter.empty() || matches_filter(spec.filter, painted_subject(b, source, player), player));
}

// Lane Q (Atraxa): the most of `cards` that can each be matched to a different card type (rule
// 205.2a), by augmenting paths.
int type_matching(const std::vector<const card*>& cards) {
    std::map<card_type, std::size_t> owner;   // a type and the card matched to it
    std::function<bool(std::size_t, std::set<card_type>&)> augment = [&](std::size_t i, std::set<card_type>& seen) {
        for (const card_type type : cards[i]->types) {
            if (!seen.insert(type).second) continue;
            const auto found = owner.find(type);
            if (found == owner.end() || augment(found->second, seen)) {
                owner[type] = i;
                return true;
            }
        }
        return false;
    };
    int matched = 0;
    for (std::size_t i = 0; i < cards.size(); ++i) {
        std::set<card_type> seen;
        if (augment(i, seen)) ++matched;
    }
    return matched;
}

std::vector<const card*> definitions(const Battle& b, int player, const std::vector<int>& ids) {
    std::vector<const card*> result;
    for (int id : ids)
        if (const auto* object = library_card(b, player, id)) result.push_back(&*object->source);
    return result;
}

int must_take(const Battle& b, const library_look_request& request) {
    if (request.spec.mode != look_mode::take) return 0;
    std::vector<int> eligible;
    for (int id : request.cards) {
        const auto* object = library_card(b, request.player, id);
        if (object && can_take(b, request.spec, object->source, request.player)) eligible.push_back(id);
    }
    const int most = request.spec.one_per_card_type ? type_matching(definitions(b, request.player, eligible))
                                                    : static_cast<int>(eligible.size());
    return std::min(request.spec.take, most);
}

bool valid_choice(const Battle& b, const library_look_request& request, const library_look_choice& choice) {
    const auto& spec = request.spec;
    std::vector<int> listed;
    for (const auto* group : {&choice.top, &choice.bottom, &choice.graveyard, &choice.hand})
        listed.insert(listed.end(), group->begin(), group->end());
    const std::set<int> unique(listed.begin(), listed.end());
    if (unique.size() != listed.size() || unique != std::set<int>(request.cards.begin(), request.cards.end()))
        return false;
    if (choice.shuffle && !(spec.mode == look_mode::arrange && spec.may_shuffle)) return false;
    switch (spec.mode) {
        case look_mode::scry: return choice.graveyard.empty() && choice.hand.empty();
        case look_mode::surveil: return choice.bottom.empty() && choice.hand.empty();
        case look_mode::arrange: return choice.bottom.empty() && choice.graveyard.empty() && choice.hand.empty();
        case look_mode::take: {
            // The rest go on the bottom, or into the graveyard with rest_to_graveyard. Lane Q: with
            // take_to_top the chosen cards stay on top instead of going to hand.
            const auto& chosen = spec.take_to_top ? choice.top : choice.hand;
            if (!(spec.take_to_top ? choice.hand : choice.top).empty() ||
                !(spec.rest_to_graveyard ? choice.bottom : choice.graveyard).empty())
                return false;
            const int limit = must_take(b, request);
            const int taken = static_cast<int>(chosen.size());
            if (spec.take_optional ? taken > limit : taken != limit) return false;
            // Lane Q (Atraxa): each card taken for a different card type.
            if (spec.one_per_card_type && type_matching(definitions(b, request.player, chosen)) != taken) return false;
            return std::all_of(chosen.begin(), chosen.end(), [&](int id) {
                return can_take(b, spec, library_card(b, request.player, id)->source, request.player);
            });
        }
    }
    return false;
}

// Pulls the listed cards out of `pool` in the listed order.
std::vector<card_instance> take_in_order(std::vector<card_instance>& pool, const std::vector<int>& ids) {
    std::vector<card_instance> result;
    for (int id : ids) {
        const auto found = std::find_if(pool.begin(), pool.end(), [&](const auto& object) { return object.id == id; });
        result.push_back(std::move(*found));
        pool.erase(found);
    }
    return result;
}
}

int library_look_player(const Battle& b) {
    const auto* request = pending_look(b);
    return request ? request->player : -1;
}

std::optional<library_look_view> library_look_for(const Battle& b, int viewer) {
    const auto* request = pending_look(b);
    if (!request || request->player != viewer) return std::nullopt;
    library_look_view view{request->id, request->spec, {}, must_take(b, *request)};
    for (int id : request->cards) {
        const auto* object = library_card(b, viewer, id);
        if (!object) continue;
        view.cards.push_back({id, object->source->card_name, can_take(b, request->spec, object->source, viewer),
                              object->source->types});
    }
    return view;
}

bool choose_library_look(Battle& b, int player, int request_id, const library_look_choice& choice) {
    const auto* request = pending_look(b);
    if (!request || request->player != player || request->id != request_id || !valid_choice(b, *request, choice))
        return false;
    const auto spec = request->spec;
    auto& library = b.players[player].library;
    const auto looked_count = request->cards.size();
    std::vector<card_instance> looked(std::make_move_iterator(library.end() - static_cast<std::ptrdiff_t>(looked_count)),
                                      std::make_move_iterator(library.end()));
    library.erase(library.end() - static_cast<std::ptrdiff_t>(looked_count), library.end());

    auto top = take_in_order(looked, choice.top);
    auto bottom = take_in_order(looked, choice.bottom);
    if (spec.bottom_random) engine_rng::shuffle(bottom, b.rng);
    // The library's front is its bottom and its back its top.
    library.insert(library.begin(), std::make_move_iterator(bottom.rbegin()), std::make_move_iterator(bottom.rend()));
    library.insert(library.end(), std::make_move_iterator(top.rbegin()), std::make_move_iterator(top.rend()));
    // Someone who had seen these cards no longer knows which is which: the opponent if there are several (the order
    // and who goes where is hidden), and nobody those put on the bottom at random.
    const auto forget = [&](int viewer, const std::vector<int>& ids) {
        auto& known = b.players[player].library_seen_by[viewer];
        known.erase(std::remove_if(known.begin(), known.end(), [&](int id) { return std::count(ids.begin(), ids.end(), id) > 0; }),
                    known.end());
    };
    forget(player, choice.top);
    forget(player, choice.bottom);
    if (looked_count > 1)
        for (const auto* ids : {&choice.top, &choice.bottom, &choice.hand}) forget(1 - player, *ids);
    // The player knows where the cards that stay are, unless they went to the bottom at random.
    auto& seen = b.players[player].library_seen_by[player];
    seen.insert(seen.end(), choice.top.begin(), choice.top.end());
    if (!spec.bottom_random || choice.bottom.size() < 2) seen.insert(seen.end(), choice.bottom.begin(), choice.bottom.end());
    // Cards leaving the library wait on top and then move together.
    library.insert(library.end(), std::make_move_iterator(looked.begin()), std::make_move_iterator(looked.end()));
    std::vector<zone_move> moves;
    // "Mill them, then put one from among them into your hand": all of them are milled first.
    // Lane V, hideaway: the card taken is exiled face down, linked to the resolving ability's source.
    if (spec.hideaway) {
        permanent* source = b.priority.stack.empty() ? nullptr : find_permanent(b, b.priority.stack.back().source_object_id);
        for (int id : choice.hand) {
            zone_destination hidden{zone::exile};
            hidden.face_down = true;
            moves.push_back({id, hidden});
            if (source) source->hidden_cards.push_back(library_card(b, player, id)->identity.id);
        }
    } else
    for (int id : choice.hand) {
        zone_destination to{spec.mill_first ? zone::graveyard : spec.take_to_battlefield ? zone::battlefield : zone::hand};
        to.enters_tapped = !spec.mill_first && spec.take_tapped;   // MTGO cube
        // "You may reveal a creature card from among them": a card with a quality is shown.
        to.revealed = !spec.mill_first && !spec.take_to_battlefield && (!spec.filter.empty() || spec.one_per_card_type);
        moves.push_back({id, to});
    }
    for (int id : choice.graveyard) moves.push_back({id, {zone::graveyard}});
    std::vector<int> chosen;   // mill_first: the physical cards picked for hand
    if (spec.mill_first)
        for (int id : choice.hand) chosen.push_back(library_card(b, player, id)->identity.id);

    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    if (!chosen.empty())   // once they have been milled, which may wait for a choice
        engine_detail::after_zone_moves(b, {engine_detail::zone_move_followup::kind::take_milled, player, 0, 0,
                                            std::move(chosen), spec.take_to_battlefield});
    if (choice.shuffle)
        engine_detail::after_zone_moves(b, {engine_detail::zone_move_followup::kind::shuffle_library, player});
    engine_detail::finish_resolution_choice(b);
    return true;
}

library_look_choice default_library_look(const library_look_view& view) {
    library_look_choice choice;
    int remaining = view.must_take;
    std::vector<card> kept;   // one_per_card_type: the types of the cards taken so far
    for (const auto& each : view.cards) {
        // Lane Q (Atraxa): take a card only if every card taken still has a type of its own
        // (greedy is enough: the sets that can be matched form a matroid).
        bool fits = true;
        if (view.spec.one_per_card_type && each.can_take && remaining > 0) {
            kept.push_back(card{});
            kept.back().types = each.types;
            std::vector<const card*> all;
            for (const auto& one : kept) all.push_back(&one);
            fits = type_matching(all) == static_cast<int>(kept.size());
            if (!fits) kept.pop_back();
        }
        if (view.spec.mode != look_mode::take) choice.top.push_back(each.object_id);
        else if (each.can_take && remaining > 0 && fits) {
            (view.spec.take_to_top ? choice.top : choice.hand).push_back(each.object_id);
            --remaining;
        } else {
            (view.spec.rest_to_graveyard ? choice.graveyard : choice.bottom).push_back(each.object_id);
        }
    }
    return choice;
}

bool engine_detail::start_library_look(Battle& b, int player, const library_look_spec& spec, int count) {
    const auto& library = b.players[player].library;
    const auto seen = std::min(library.size(), static_cast<std::size_t>(std::max(count, 0)));
    if (seen == 0) return false;
    library_look_request request{b.priority.next_search_id++, player, spec, {}};
    for (std::size_t i = 0; i < seen; ++i) request.cards.push_back(library[library.size() - 1 - i].id);
    b.priority.resolving->choice = std::move(request);
    return true;
}
