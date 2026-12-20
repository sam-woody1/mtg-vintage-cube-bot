FILES = {
'battle.cpp': [
("""    // (A trigger may have been added to the stack's storage: look the spell up again.)
    if (const stack_entry* placed = engine_detail::find_spell(b, cast.object_id))
        engine_detail::raise_targeting_events(b, stack_entry{*placed});
""","""    engine_detail::raise_targeting_events(b, entry);
"""),
],
'battle.h': [
("""    std::vector<combat_restriction> combat_restrictions;   // this turn's; cleared at cleanup
};""","""    std::vector<combat_restriction> combat_restrictions;   // this turn's; cleared at cleanup
    // The tokens the last create_tokens call made ("attach this Equipment to it").
    std::vector<int> last_created_tokens;
};"""),
],
'zones.h': [
("""std::vector<int> create_tokens(Battle& b, int controller, const card_ref& definition, int count,
                               bool tapped = false, bool attacking = false);""",
"""// `created` false: a copy of a permanent spell becoming a token as it resolves (rule 608.3f). It
// isn't "created": nothing doubles it and no creates_tokens event is raised.
std::vector<int> create_tokens(Battle& b, int controller, const card_ref& definition, int count,
                               bool tapped = false, bool attacking = false, bool created = true);"""),
],
'zones.cpp': [
("""std::vector<int> engine_detail::create_tokens(Battle& b, int controller, const card_ref& definition, int count,
                                             bool tapped, bool attacking) {""",
"""std::vector<int> engine_detail::create_tokens(Battle& b, int controller, const card_ref& definition, int count,
                                             bool tapped, bool attacking, bool created) {"""),
("""    if (b.step == turn_step::game_over || !valid_player(controller) || !definition->token) return ids;
""","""    b.last_created_tokens.clear();
    if (b.step == turn_step::game_over || !valid_player(controller) || !definition->token) return ids;
    // "Twice that many of those tokens are created instead": once for each such replacement.
    if (created)
        for (int doubling = token_doublings(b, controller); doubling > 0 && count > 0 && count < 100000; --doubling)
            count *= 2;
"""),
("""    // "Whenever you create one or more tokens": once for the whole batch.
    if (const auto first = ids.empty() ? std::nullopt : locate_card(b, ids.front())) {""",
"""    b.last_created_tokens = ids;
    // "Whenever you create one or more tokens": once for the whole batch.
    if (const auto first = ids.empty() || !created ? std::nullopt : locate_card(b, ids.front())) {"""),
],
'static_abilities.h': [
("""// "Combat damage that would be dealt by creatures you control can't be prevented."
bool combat_damage_unpreventable(const Battle& b, const permanent& source);""",
"""// "Combat damage that would be dealt by creatures you control can't be prevented."
bool combat_damage_unpreventable(const Battle& b, const permanent& source);
// How many "if one or more tokens would be created under your control, twice that many of those
// tokens are created instead" replacements apply to tokens `player` creates.
int token_doublings(const Battle& b, int player);"""),
],
'static_abilities.cpp': [
("""bool combat_damage_unpreventable(const Battle& b, const permanent& source) {""",
"""int token_doublings(const Battle& b, int player) {
    int count = 0;
    for (const auto& active : active_statics(b))
        if (active.ability->effect == static_effect::double_tokens && active.source->controller == player) ++count;
    return count;
}

bool combat_damage_unpreventable(const Battle& b, const permanent& source) {"""),
],
'effects.cpp': [
("""                if(each.player_index >= 0 && each.permanent_index == -1)
                    gain_life(b.players[each.player_index], e.amount);""",
"""                if(each.player_index >= 0 && each.permanent_index == -1)
                    engine_detail::player_gains_life(b, each.player_index, e.amount);"""),
("""#include "zones.h"
#include <algorithm>""","""#include "zones.h"
#include "triggers.h"
#include <algorithm>"""),
("""        case effect_action::exile_library_top:   // resolution moves the cards together
        case effect_action::exile_graveyard_random:
            break;""","""        case effect_action::exile_library_top:   // resolution moves the cards together
        case effect_action::exile_library:
        case effect_action::exile_graveyard_random:
        case effect_action::cast_exiled:         // resolution asks and casts
        case effect_action::graveyard_retrace:
        case effect_action::separate_piles:
        case effect_action::gain_level:
            break;
        case effect_action::top_to_bottom:   // the same object: a library card doesn't change zones
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                auto& library = b.players[each.player_index].library;
                if (library.size() > 1) std::rotate(library.begin(), library.end() - 1, library.end());
            }
            break;
        case effect_action::shuffle_hand_into_library: {
            std::vector<zone_move> moves;
            std::vector<int> players;
            for (const auto& each : targets) {
                if (each.player_index < 0 || each.permanent_index != -1) continue;
                players.push_back(each.player_index);
                for (const auto& object : b.players[each.player_index].hand) moves.push_back({object.id, {zone::library}});
            }
            if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
            for (int player : players) engine_detail::shuffle_library(b, player);
            break;
        }"""),
("""        case target_kind::self:               // resolution finds the source, if it is still there
        case target_kind::event_object:       // resolution finds the event's object""",
"""        case target_kind::self:               // resolution finds the source, if it is still there
        case target_kind::created_token:      // resolution finds the token
        case target_kind::event_object:       // resolution finds the event's object"""),
],
'resolution.cpp': [
("""        case effect_condition::source_matches: return true;       // resolution checks the source
    }""","""        case effect_condition::source_matches: return true;       // resolution checks the source
        case effect_condition::if_you_didnt: return true;         // resolution tracks it
    }"""),
("""                        instruction.action == effect_action::exile_library_top ||
                        instruction.action == effect_action::exile_graveyard_random;
    for (int card : std::exchange(progress.follow_up_cards, {})) {""",
"""                        instruction.action == effect_action::exile_library_top ||
                        instruction.action == effect_action::exile_library ||
                        instruction.action == effect_action::exile_graveyard_random;
    for (int card : std::exchange(progress.follow_up_cards, {})) {"""),
("""        case effect_action::exile_library_top: {   // the cards move together, face up
            std::vector<zone_move> moves;
            std::vector<int> cards;
            for (int player : recipients(b, entry, instruction, chosen)) {
                const auto& library = b.players[player].library;
                int count = instruction.amount;
                for (auto it = library.rbegin(); count > 0 && it != library.rend(); ++it, --count) {
                    moves.push_back({it->id, {zone::exile}});
                    cards.push_back(it->identity.id);
                }
            }
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, cards);
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }""","""        case effect_action::exile_library:         // every card of it
        case effect_action::exile_library_top: {   // the cards move together, face up
            std::vector<zone_move> moves;
            std::vector<int> cards;
            for (int player : recipients(b, entry, instruction, chosen)) {
                const auto& library = b.players[player].library;
                int count = instruction.action == effect_action::exile_library ? static_cast<int>(library.size())
                                                                               : instruction.amount;
                for (auto it = library.rbegin(); count > 0 && it != library.rend(); ++it, --count) {
                    moves.push_back({it->id, {zone::exile}});
                    cards.push_back(it->identity.id);
                }
            }
            if (has_follow_ups(instruction)) track(progress, progress.next_effect - 1, cards);
            if (!moves.empty()) move_cards_simultaneously(b, moves);
            // "That card", for a later cast_exiled: where the move put it, if that is exile.
            progress.exiled_cards.clear();
            for (int card : cards)
                for (const auto& each : b.exile)
                    if (each.identity.id == card) progress.exiled_cards.push_back(each.id);
            apply_follow_ups(b, entry, progress);
            return must_wait();
        }
        case effect_action::graveyard_retrace:   // an emblem: it lasts the game
            b.players[entry.controller].graveyard_retrace = true;
            return false;
        case effect_action::gain_level: {
            // Rule 716.2a: only a Class at the level below becomes this level; the same object only.
            permanent* source = find_permanent(b, entry.source_object_id);
            if (!source || source->class_level != instruction.amount - 1) return false;
            source->class_level = instruction.amount;
            game_event levelled{trigger_event::becomes_level, source->id, source->controller};
            levelled.object = permanent_filter_subject(b, *source);
            levelled.amount = instruction.amount;
            raise_event(b, levelled);
            return false;
        }
        case effect_action::separate_piles:
            // The controller separates the player's permanents; continue_piles carries on from there.
            if (chosen.player_index < 0 || chosen.permanent_index != -1 ||
                b.players[chosen.player_index].battlefield.empty())
                return false;
            progress.pile_player = chosen.player_index;
            progress.pile_stage = 1;
            progress.pile.clear();
            progress.choice = permanent_choice_request{
                b.priority.next_search_id++, entry.controller, permanent_choice_purpose::pile,
                static_cast<int>(b.players[chosen.player_index].battlefield.size()), {}, 0, chosen.player_index};
            return true;
        case effect_action::change_control:
            if (instruction.target != target_kind::event_targets) break;
            // "Gain control of those permanents": the ones the spell targeted as it was cast.
            for (int id : entry.event_permanents)
                if (find_permanent(b, id)) change_control(b, id, entry.controller);
            return must_wait();"""),
("""    } else {
        apply_effect(b, entry.controller, instruction, chosen, entry.id, entry.source->card_name);
    }
    apply_follow_ups(b, entry, progress);
    return must_wait();
}""","""    } else {
        apply_effect(b, entry.controller, instruction, chosen, entry.id, entry.source->card_name);
    }
    if (instruction.action == effect_action::create_token) progress.created_tokens = b.last_created_tokens;
    apply_follow_ups(b, entry, progress);
    return must_wait();
}

// "You may cast that card": the card this ability's last exile_library_top instruction exiled, cast
// now, as part of the resolution (rule 608.2g). True if resolution has to wait for the answer.
bool resolve_cast_exiled(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    const int id = progress.exiled_cards.empty() ? 0 : progress.exiled_cards.front();
    if (progress.optional_answer) {   // cast (cast_during_resolution), or declined
        progress.did_optional = *progress.optional_answer;
        progress.optional_answer.reset();
        engine_detail::revoke_cast_permissions(b, id);
        return false;
    }
    progress.did_optional = false;
    const auto location = id > 0 ? engine_detail::locate_card(b, id) : std::nullopt;
    // A land can't be cast, and a card that didn't reach exile isn't "that card" any more.
    if (!location || location->area != zone::exile ||
        engine_detail::definition_at(b, *location).has_type(card_type::land))
        return false;
    play_permission_terms terms;
    terms.alternatives = true;
    if (!grant_temporary_cast_permission(b, entry.controller, id, std::nullopt, false, false, terms)) return false;
    optional_choice_request request{b.priority.next_search_id++, entry.controller, entry.source->card_name,
                                    "cast " + engine_detail::definition_at(b, *location).card_name};
    request.cast_object_id = id;
    progress.choice = std::move(request);
    return true;
}

// separate_piles after the controller has separated them: the player chooses a pile and sacrifices
// every permanent in it. True if resolution has to wait.
bool continue_piles(Battle& b, const stack_entry& entry, resolution_progress& progress) {
    const int player = progress.pile_player;
    const auto& field = b.players[player].battlefield;
    if (progress.pile_stage == 1) {
        std::string first;
        for (int id : progress.pile)
            if (const permanent* object = find_permanent(b, id))
                first += (first.empty() ? "" : ", ") + object->source->card_name;
        progress.pile_stage = 2;
        progress.choice = optional_choice_request{
            b.priority.next_search_id++, player, entry.source->card_name,
            "sacrifice the first pile (" + (first.empty() ? std::string("no permanents") : first) +
                ") rather than the other"};
        return true;
    }
    const bool first_pile = progress.optional_answer.value_or(true);
    progress.optional_answer.reset();
    progress.pile_stage = 0;
    std::vector<zone_move> moves;
    for (const auto& object : field) {
        const bool in_first = std::find(progress.pile.begin(), progress.pile.end(), object.id) != progress.pile.end();
        if (in_first == first_pile) moves.push_back({object.id, engine_detail::sacrifice_destination()});
    }
    progress.pile.clear();
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    return b.step == turn_step::game_over || engine_detail::pending_game_event(b);
}"""),
("""        destination.transformed = entry.back_face;
        const int owner = entry.physical_card ? entry.physical_card->owner : entry.controller;
        // A copy ceases to exist instead (rule 707.10a: start_moves removes it).
        if (entry.adventure && !to_library && !to_exile && resolved) {""",
"""        destination.transformed = entry.back_face;
        const int owner = entry.physical_card ? entry.physical_card->owner : entry.controller;
        // A copy ceases to exist instead (rule 707.10a: start_moves removes it).
        if (entry.copy && entry.source->is_permanent() && resolved) {
            // A copy of a permanent spell becomes a token as it resolves (rule 608.3f): a token with
            // the spell's characteristics, which enters without being "created".
            card as_token = entry.source;
            as_token.token = true;
            const int controller = entry.controller;
            engine_detail::move_card(b, entry.id, destination);
            engine_detail::create_tokens(b, controller, card_ref{std::move(as_token)}, 1, false, false, false);
        } else if (entry.adventure && !to_library && !to_exile && resolved) {"""),
("""    // An instruction paused partway through its players carries on first.
    if ((!progress.players_left.empty() || !progress.held_objects.empty()) &&
        continue_per_player(b, entry, progress))
        return;
""","""    // An instruction paused partway through its players carries on first.
    if ((!progress.players_left.empty() || !progress.held_objects.empty()) &&
        continue_per_player(b, entry, progress))
        return;
    if (progress.pile_stage != 0 && continue_piles(b, entry, progress)) return;
"""),
("""        if (instruction.action == effect_action::copy_spell) {
            if (resolve_copy_spell(b, entry, progress, instruction)) return;
            ++progress.next_effect;
            continue;
        }""","""        if (instruction.action == effect_action::copy_spell) {
            if (resolve_copy_spell(b, entry, progress, instruction)) return;
            ++progress.next_effect;
            continue;
        }
        if (instruction.action == effect_action::cast_exiled) {
            if (resolve_cast_exiled(b, entry, progress)) return;
            ++progress.next_effect;
            if (b.step == turn_step::game_over || pending_game_event(b)) return;
            continue;
        }
        // "The token": the first one this ability's last create_token made that is still there.
        int created_token = 0;
        for (int id : progress.created_tokens)
            if (created_token == 0 && find_permanent(b, id)) created_token = id;"""),
("""        if (instruction.optional && target_legal && decider >= 0 && !choose_up_to && !counter_of_choice) {""",
"""        const bool nothing_to_do = instruction.target == target_kind::created_token && created_token == 0;
        if (instruction.optional && target_legal && decider >= 0 && !choose_up_to && !counter_of_choice &&
            !nothing_to_do) {"""),
("""        if (instruction.optional) progress.did_optional = target_legal && decider >= 0 && !declined && !choose_up_to;
        if (instruction.condition == effect_condition::if_you_did && !progress.did_optional) {""",
"""        if (instruction.optional)
            progress.did_optional = target_legal && decider >= 0 && !declined && !choose_up_to && !nothing_to_do;
        if (instruction.condition == effect_condition::if_you_did ? !progress.did_optional
                : instruction.condition == effect_condition::if_you_didnt && progress.did_optional) {"""),
("""        } else if (instruction.target == target_kind::self || instruction.target == target_kind::event_object) {
            // The same object only: one that left and came back is new (rule 400.7).
            const int wanted = instruction.target == target_kind::self ? entry.source_object_id : entry.event_object_id;""",
"""        } else if (instruction.target == target_kind::self || instruction.target == target_kind::event_object ||
                   instruction.target == target_kind::created_token) {
            // The same object only: one that left and came back is new (rule 400.7).
            const int wanted = instruction.target == target_kind::self ? entry.source_object_id
                             : instruction.target == target_kind::created_token ? created_token
                                                                                 : entry.event_object_id;"""),
],
'permanent_choice.cpp': [
("""    std::vector<const permanent*> found;
    for (const auto& object : b.players[chooser].battlefield) {
        if (purpose == permanent_choice_purpose::untap && !object.tapped) continue;""",
"""    std::vector<const permanent*> found;
    for (const auto& object : b.players[chooser].battlefield) {
        if (purpose == permanent_choice_purpose::pile) {   // every permanent of that player
            found.push_back(&object);
            continue;
        }
        if (purpose == permanent_choice_purpose::untap && !object.tapped) continue;"""),
("""        case permanent_choice_purpose::untap: return 0;
        case permanent_choice_purpose::keep:""","""        case permanent_choice_purpose::untap: return 0;
        case permanent_choice_purpose::pile: return 0;
        case permanent_choice_purpose::keep:"""),
("""    permanent_choice_view view{request->id, request->purpose, request->count, minimum(b, *request), {}};
    const auto found = eligible(b, request->chooser, request->purpose, request->filter, request->excluded_id);""",
"""    permanent_choice_view view{request->id, request->purpose, request->count, minimum(b, *request), {}};
    const auto found = eligible(b, pool_owner(*request), request->purpose, request->filter, request->excluded_id);"""),
("""    const auto allowed = eligible(b, request->chooser, request->purpose, request->filter, request->excluded_id);
    for (int id : object_ids)
        if (std::none_of(allowed.begin(), allowed.end(), [id](const permanent* each) { return each->id == id; }))
            return false;""","""    const auto allowed = eligible(b, pool_owner(*request), request->purpose, request->filter, request->excluded_id);
    for (int id : object_ids)
        if (std::none_of(allowed.begin(), allowed.end(), [id](const permanent* each) { return each->id == id; }))
            return false;
    if (request->purpose == permanent_choice_purpose::pile) {   // the first pile; the rest is the second
        b.priority.resolving->pile = object_ids;
        engine_detail::finish_resolution_choice(b);
        return true;
    }"""),
("""int minimum(const Battle& b, const permanent_choice_request& request) {""",
"""// Whose permanents the request chooses from.
int pool_owner(const permanent_choice_request& request) {
    return request.owner >= 0 ? request.owner : request.chooser;
}

int minimum(const Battle& b, const permanent_choice_request& request) {"""),
],
}
