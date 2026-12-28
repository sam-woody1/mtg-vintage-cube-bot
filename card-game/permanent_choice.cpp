#include "permanent_choice.h"
#include "battle.h"
#include "continuous_effects.h"
#include "effects.h"

#include <algorithm>
#include <set>

namespace {
// A keep category's name: its card types ("artifact"), for display.
std::string category_name(const target_alternative& alternative) {
    std::string name;
    for (card_type type : alternative.types) {
        if (!name.empty()) name += ' ';
        switch (type) {
            case card_type::artifact: name += "artifact"; break;
            case card_type::creature: name += "creature"; break;
            case card_type::enchantment: name += "enchantment"; break;
            case card_type::planeswalker: name += "planeswalker"; break;
            case card_type::land: name += "land"; break;
            default: name += "card"; break;
        }
    }
    return name.empty() ? "permanent" : name;
}

const permanent_choice_request* pending_choice(const Battle& b) {
    return engine_detail::pending_resolution_choice<permanent_choice_request>(b);
}

// The permanents the chooser controls that fit. Untapping an untapped permanent does nothing, so
// only tapped ones are offered for an untap.
std::vector<const permanent*> eligible(const Battle& b, int chooser, permanent_choice_purpose purpose,
                                       const target_filter& filter, int excluded_id = 0, int vote_controller = -1) {
    std::vector<const permanent*> found;
    if (purpose == permanent_choice_purpose::vote) {   // lane O: a permanent the spell's controller doesn't control
        for (const auto& player : b.players)
            for (const auto& object : player.battlefield)
                if (object.controller != vote_controller &&
                    matches_filter(filter, permanent_filter_subject(b, object), chooser))
                    found.push_back(&object);
        return found;
    }
    if (purpose == permanent_choice_purpose::opponent_permanent) {   // lane X: `chooser` is whose permanents
        for (const auto& object : b.players[chooser].battlefield)
            if (object.controller == chooser && matches_filter(filter, permanent_filter_subject(b, object), chooser))
                found.push_back(&object);
        return found;
    }
    if (purpose == permanent_choice_purpose::proliferate) {   // lane V: anything with a counter on it
        for (const auto& player : b.players)
            for (const auto& object : player.battlefield)
                if (std::any_of(object.counters.begin(), object.counters.end(),
                                [](const auto& kind) { return kind.second > 0; }))
                    found.push_back(&object);
        return found;
    }
    if (purpose == permanent_choice_purpose::untap) {   // "untap up to three lands": anyone's
        for (const int seat : {chooser, 1 - chooser})
            for (const auto& object : b.players[seat].battlefield)
                if (object.tapped && (filter.empty() || matches_filter(filter, permanent_filter_subject(b, object), chooser)))
                    found.push_back(&object);
        return found;
    }
    for (const auto& object : b.players[chooser].battlefield) {
        if (purpose == permanent_choice_purpose::pile) {   // every permanent of that player
            found.push_back(&object);
            continue;
        }
        if (excluded_id != 0 && object.id == excluded_id) {
            // "Another creature or an artifact": the source can still be the artifact.
            target_filter others;
            for (const auto& alternative : filter.alternatives)
                if (!alternative.another) others.alternatives.push_back(alternative);
            if (others.empty() || !matches_filter(others, permanent_filter_subject(b, object), chooser)) continue;
        }
        if (purpose == permanent_choice_purpose::keep) {   // every nonland permanent; the filter names categories
            if (!current_has_type(b, object, card_type::land)) found.push_back(&object);
            continue;
        }
        if (!filter.empty() && !matches_filter(filter, permanent_filter_subject(b, object), chooser)) continue;
        if (purpose == permanent_choice_purpose::tap && object.tapped) continue;
        found.push_back(&object);
    }
    return found;
}

// Keep: whether `object` can be kept as the filter's `category`th alternative.
bool fits(const Battle& b, int chooser, const target_filter& filter, std::size_t category, const permanent& object) {
    target_filter one;
    one.alternatives.push_back(filter.alternatives[category]);
    return matches_filter(one, permanent_filter_subject(b, object), chooser);
}

// Keep: the largest set of permanents among `pool` that can each be kept for a different
// category (a matching; categories are few, so it searches them all).
std::vector<int> best_keep(const Battle& b, int chooser, const target_filter& filter,
                           const std::vector<const permanent*>& pool, std::size_t category = 0,
                           std::vector<int> kept = {}) {
    if (category == filter.alternatives.size()) return kept;
    std::vector<int> best = best_keep(b, chooser, filter, pool, category + 1, kept);   // none for this one
    for (const auto* object : pool) {
        if (std::find(kept.begin(), kept.end(), object->id) != kept.end() ||
            !fits(b, chooser, filter, category, *object))
            continue;
        auto with = kept;
        with.push_back(object->id);
        auto found = best_keep(b, chooser, filter, pool, category + 1, std::move(with));
        if (found.size() > best.size()) best = std::move(found);
    }
    return best;
}

// Keep: one permanent may be chosen for several categories (an artifact creature as both), so what is kept is
// valid if each permanent has a category of its own and every category that `pool` can fill has one.
bool keeps_enough(const Battle& b, int chooser, const target_filter& filter, const std::vector<const permanent*>& pool,
                  const std::vector<const permanent*>& kept) {
    if (best_keep(b, chooser, filter, kept).size() != kept.size()) return false;
    for (std::size_t category = 0; category < filter.alternatives.size(); ++category) {
        const auto fitting = [&](const permanent* each) { return fits(b, chooser, filter, category, *each); };
        if (std::any_of(pool.begin(), pool.end(), fitting) && std::none_of(kept.begin(), kept.end(), fitting)) return false;
    }
    return true;
}

// Keep: how few permanents can be enough.
int fewest_kept(const Battle& b, int chooser, const target_filter& filter, const std::vector<const permanent*>& pool) {
    std::set<unsigned> kinds;   // the categories each permanent fits, as bits
    unsigned all = 0;
    for (const auto* each : pool) {
        unsigned bits = 0;
        for (std::size_t category = 0; category < filter.alternatives.size(); ++category)
            if (fits(b, chooser, filter, category, *each)) bits |= 1u << category;
        kinds.insert(bits);
        all |= bits;
    }
    std::set<unsigned> covered{0};
    for (int count = 0;; ++count) {
        if (covered.count(all)) return count;
        std::set<unsigned> more;
        for (unsigned done : covered)
            for (unsigned bits : kinds) more.insert(done | bits);
        covered = std::move(more);
    }
}

// Whose permanents the request chooses from.
int pool_owner(const permanent_choice_request& request) {
    return request.owner >= 0 ? request.owner : request.chooser;
}

int minimum(const Battle& b, const permanent_choice_request& request) {
    switch (request.purpose) {
        case permanent_choice_purpose::sacrifice:
        case permanent_choice_purpose::counters:
        case permanent_choice_purpose::opponent_permanent:   // lane X
        case permanent_choice_purpose::vote: return request.count;
        case permanent_choice_purpose::untap:
        case permanent_choice_purpose::tap: return 0;
        case permanent_choice_purpose::pile:
        case permanent_choice_purpose::proliferate: return 0;
        case permanent_choice_purpose::keep:
            return fewest_kept(b, request.chooser, request.filter,
                               eligible(b, request.chooser, request.purpose, request.filter, request.excluded_id));
    }
    return 0;
}

void hold(Battle& b, const std::vector<int>& ids) {
    auto& held = b.priority.resolving->held_objects;
    held.insert(held.end(), ids.begin(), ids.end());
}
}

bool engine_detail::start_permanent_choice(Battle& b, int chooser, permanent_choice_purpose purpose, int count,
                                           const target_filter& filter, int excluded_id, int vote_controller,
                                           int owner) {
    const auto found = eligible(b, owner >= 0 ? owner : chooser, purpose, filter, excluded_id, vote_controller);
    if (purpose == permanent_choice_purpose::keep) {
        // Nothing to choose if every nonland permanent must be kept.
        if (fewest_kept(b, chooser, filter, found) == static_cast<int>(found.size())) return false;
        b.priority.resolving->choice = permanent_choice_request{b.priority.next_search_id++, chooser, purpose,
                                                                static_cast<int>(filter.alternatives.size()), filter};
        return true;
    }
    const int picks = std::min(static_cast<int>(found.size()), std::max(count, 0));
    if (picks == 0) return false;
    // Lane V: proliferate is "any number" and an untap "up to" one: even all of them is a choice.
    if (picks == static_cast<int>(found.size()) && purpose != permanent_choice_purpose::proliferate &&
        purpose != permanent_choice_purpose::untap && purpose != permanent_choice_purpose::tap) {   // no choice to make
        std::vector<int> ids;
        for (const auto* object : found) ids.push_back(object->id);
        hold(b, ids);
        return false;
    }
    b.priority.resolving->choice =
        permanent_choice_request{b.priority.next_search_id++, chooser, purpose, picks, filter, excluded_id, owner,
                                vote_controller};
    return true;
}

int permanent_choice_player(const Battle& b) {
    const auto* request = pending_choice(b);
    return request ? request->chooser : -1;
}

std::optional<permanent_choice_view> permanent_choice_for(const Battle& b, int viewer) {
    const auto* request = pending_choice(b);
    if (!request || request->chooser != viewer) return std::nullopt;
    permanent_choice_view view{request->id, request->purpose, request->count, minimum(b, *request), {}};
    const auto found = eligible(b, pool_owner(*request), request->purpose, request->filter, request->excluded_id,
                                request->vote_controller);
    for (const auto* object : found) view.options.push_back({object->id, object->source->card_name});
    if (request->purpose == permanent_choice_purpose::keep) {
        for (const auto& alternative : request->filter.alternatives)
            view.categories.push_back(category_name(alternative));
        view.suggested = best_keep(b, request->chooser, request->filter, found);
    }
    return view;
}

bool choose_permanents(Battle& b, int player, int request_id, const std::vector<int>& object_ids) {
    const auto* request = pending_choice(b);
    if (!request || request->chooser != player || request->id != request_id ||
        object_ids.size() > static_cast<std::size_t>(request->count) ||
        object_ids.size() < static_cast<std::size_t>(minimum(b, *request)) ||
        std::set<int>(object_ids.begin(), object_ids.end()).size() != object_ids.size())
        return false;
    const auto allowed = eligible(b, pool_owner(*request), request->purpose, request->filter, request->excluded_id,
                                  request->vote_controller);
    for (int id : object_ids)
        if (std::none_of(allowed.begin(), allowed.end(), [id](const permanent* each) { return each->id == id; }))
            return false;
    if (request->purpose == permanent_choice_purpose::pile) {   // the first pile; the rest is the second
        b.priority.resolving->pile = object_ids;
        engine_detail::finish_resolution_choice(b);
        return true;
    }
    if (request->purpose == permanent_choice_purpose::keep) {
        // What isn't kept is sacrificed.
        std::vector<const permanent*> picked;
        for (const auto* each : allowed)
            if (std::find(object_ids.begin(), object_ids.end(), each->id) != object_ids.end()) picked.push_back(each);
        if (!keeps_enough(b, player, request->filter, allowed, picked)) return false;
        std::vector<int> rest;
        for (const auto* each : allowed)
            if (std::find(object_ids.begin(), object_ids.end(), each->id) == object_ids.end()) rest.push_back(each->id);
        hold(b, rest);
        engine_detail::finish_resolution_choice(b);
        return true;
    }
    hold(b, object_ids);
    engine_detail::finish_resolution_choice(b);
    return true;
}

std::vector<int> default_permanent_choice(const permanent_choice_view& view) {
    if (view.purpose == permanent_choice_purpose::keep) return view.suggested;
    std::vector<int> ids;
    for (const auto& option : view.options)
        if (ids.size() < static_cast<std::size_t>(view.count)) ids.push_back(option.object_id);
    return ids;
}
