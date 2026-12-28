#include "battle.h"
#include "continuous_effects.h"
#include "static_abilities.h"
#include "triggers.h"
#include "zones.h"
#include "auras.h"
#include "protection.h"
#include "sagas.h"

#include <algorithm>
#include <utility>

void engine_detail::finish_game(Battle& b, int winner) {
    b.winner = winner;
    b.step = turn_step::game_over;
    b.priority.holder = -1;
    b.priority.recipient = -1;
    b.priority.one_pass = false;
    b.priority.pending.clear();
    b.priority.resolving.reset();
    b.zone_moves.reset();
    b.waiting_moves.clear();
    b.legend_rule_losers.clear();
    b.pending_damage.reset();
    b.pending_draws.reset();
    b.pending_event_choice.reset();
    b.pending_legend_rule.reset();
    b.pending_mana_choice.reset();
    b.pending_exiled_choice.reset();
    b.after_zone_moves.clear();
}

void lose_game(Battle& b, int loser) {
    if (b.step == turn_step::game_over || loser < 0 || loser > 1) return;
    engine_detail::finish_game(b, 1 - loser);
}

bool check_state_based_actions(Battle& b) {
    if (b.step == turn_step::game_over || engine_detail::pending_game_event(b)) return false;
    // No life, a draw from an empty library, or ten or more poison counters (rules 704.5a-c).
    const auto out = [](const Player& player) {
        return player.life <= 0 || player.drew_from_empty || player.poison >= poison_to_lose;
    };
    const bool p0_out = out(b.players[0]);
    const bool p1_out = out(b.players[1]);
    if (p0_out && p1_out) {
        engine_detail::finish_game(b, draw_result);
        return true;
    }
    if (p0_out || p1_out) {
        lose_game(b, p0_out ? 0 : 1);
        return true;
    }

    // Lane V (rule 726.2): if it's neither day nor night, a daybound permanent makes it day and a
    // nightbound one night.
    // With both it is day: nightbound looks for the absence of daybound permanents (rule 702.145g).
    if (b.time_of_day == Battle::day_night::neither)
        for (const auto& [ability, time] : {std::pair{keyword::daybound, Battle::day_night::day},
                                            std::pair{keyword::nightbound, Battle::day_night::night}})
            for (const auto& player : b.players)
                for (const auto& object : player.battlefield)
                    if (b.time_of_day == Battle::day_night::neither && object.source->has_keyword(ability))
                        b.time_of_day = time;
    engine_detail::turn_with_the_time(b);

    // Lane Y: ascend gives the city's blessing as soon as there are ten permanents (rule 702.131b).
    for (int player = 0; player < 2; ++player)
        if (!b.players[player].city_blessing && has_city_blessing(b, player)) b.players[player].city_blessing = true;

    if (b.library_grew) {   // lane Y (Wan Shi Tong)
        b.library_grew = false;
        engine_detail::raise_event(b, {trigger_event::cards_into_library, 0, -1});
        for (const auto& each : std::exchange(b.departed_watchers, {}))
            engine_detail::raise_event_for(b, each.source, each.controller, each.id, {trigger_event::cards_into_library, 0, -1});
    }

    for (int player = 0; player < 2; ++player)   // lane Y (Emperor of Bones)
        for (std::size_t i = 0; i < b.players[player].battlefield.size(); ++i) {
            auto& object = b.players[player].battlefield[i];
            const int now = object.counter_count("+1/+1");
            const int before = std::exchange(object.plus_counters_seen, now);
            if (now <= before) continue;
            engine_detail::game_event event{trigger_event::plus_counters_put, object.id, player};
            event.object = permanent_filter_subject(b, object);
            engine_detail::raise_event(b, event);
        }

    // MTGO cube: state triggers (rule 603.8), once until the ability has left the stack.
    std::vector<const permanent*> states;
    for (const auto& player : b.players)
        for (const auto& object : player.battlefield)
            for (const auto& ability : object.source->triggers)
                if (ability.condition.event == trigger_event::no_counters &&
                    object.counter_count(ability.if_source_counter) == 0 && has_printed_abilities(b, object)) {
                    const auto already = [&](const stack_entry& entry) {
                        return entry.kind == stack_entry_kind::trigger && entry.source_object_id == object.id &&
                               entry.event == effect_event::triggered && entry.ability_index == ability.ability_index;
                    };
                    if (std::none_of(b.priority.stack.begin(), b.priority.stack.end(), already) &&
                        std::none_of(b.priority.pending.begin(), b.priority.pending.end(), already))
                        states.push_back(&object);
                }
    for (const permanent* object : states)
        engine_detail::raise_event_for(b, object->source, object->controller, object->id,
                                       {trigger_event::no_counters, object->id, object->controller});

    bool changed = false;
    // A token that has left the battlefield ceases to exist (rule 704.5d).
    const auto gone = [](const card_instance& object) { return object.source->token; };
    const auto erase_tokens = [&](auto& objects) {
        const auto before = objects.size();
        objects.erase(std::remove_if(objects.begin(), objects.end(), gone), objects.end());
        if (objects.size() != before) changed = true;
    };
    const auto erase_all_tokens = [&] {
        for (auto& player : b.players) {
            erase_tokens(player.hand);
            erase_tokens(player.graveyard);
            erase_tokens(player.library);
        }
        erase_tokens(b.exile);
    };
    erase_all_tokens();
    // An attacking or blocking permanent that is no longer a creature leaves combat (rule 506.4).
    engine_detail::remove_noncreatures_from_combat(b);
    for (;;) {
        // Lane Y: borrowed permanents go back once what borrowed them has left, before anything else is checked:
        // the effect has ended already.
        for (std::size_t i = 0; i < b.borrowed.size();) {
            if (find_permanent(b, b.borrowed[i].source_id)) {
                ++i;
                continue;
            }
            const auto loan = b.borrowed[i];
            b.borrowed.erase(b.borrowed.begin() + static_cast<std::ptrdiff_t>(i));
            // A later effect still applies, now over what this one had changed (rule 613.7).
            const auto later = std::find_if(b.borrowed.begin() + static_cast<std::ptrdiff_t>(i), b.borrowed.end(),
                                            [&](const auto& each) { return each.permanent_id == loan.permanent_id; });
            if (later != b.borrowed.end()) later->previous = loan.previous;
            else if (engine_detail::change_control(b, loan.permanent_id, loan.previous, false)) changed = true;
        }
        // The legend rule (704.5j) needs its controller's choice, which pauses the game; what isn't kept goes at
        // the same time as everything else below (704.3).
        if (engine_detail::start_legend_rule_choice(b)) return true;
        // An Equipment attached to something gone, no longer a creature or protected from it, or
        // that is itself a creature, becomes unattached (704.5n, 301.5c). Leave events were raised while it was
        // still attached, so "whenever equipped creature dies" has already seen it.
        for (auto& player : b.players)
            for (auto& object : player.battlefield) {
                if (object.attached_to == 0) continue;
                const permanent* attached = find_permanent(b, object.attached_to);
                if (!attached || !current_has_type(b, *attached, card_type::creature) ||
                    current_has_type(b, object, card_type::creature) ||
                    (!is_aura(b, object) && (!current_has_subtype(b, object, "Equipment") ||   // 704.5p
                                             has_protection_from(b, *attached, permanent_qualities(b, object))))) {
                    object.attached_to = 0;
                    changed = true;
                }
            }
        // Lane Y: a bestowed Aura that isn't attached to a creature it can enchant is a creature again (702.103f).
        for (auto& player : b.players)
            for (auto& object : player.battlefield)
                if (object.bestowed && !aura_legally_attached(b, object)) {
                    if (object.copied) object.uncopied = object.whole_card;
                    else object.source = object.whole_card;
                    object.whole_card = card_ref{};
                    object.bestowed = false;
                    object.attached_to = 0;
                    changed = true;
                }
        // Evaluate both battlefields before applying this batch.
        std::vector<int> deaths;
        for (int controller = 0; controller < 2; ++controller) {
            const auto& field = b.players[controller].battlefield;
            for (const auto& object : field) {
                // Toughness 0 or less puts a creature into the graveyard (704.5f), indestructible or
                // not; lethal damage and deathtouch damage destroy it (704.5g-h).
                const bool creature = current_has_type(b, object, card_type::creature);
                const int toughness = creature ? current_toughness(b, object) : 1;
                const bool destroyed = creature && (object.damage_marked >= toughness || object.hit_by_deathtouch);
                // A planeswalker with no loyalty counters goes too (704.5i).
                const bool no_loyalty = current_has_type(b, object, card_type::planeswalker) &&
                                        object.counter_count("loyalty") <= 0;
                if (toughness <= 0 || no_loyalty ||
                    (destroyed && !current_has_keyword(b, object, keyword::indestructible)) ||
                    // An Aura attached to nothing, or to something it can't enchant (704.5m).
                    (is_aura(b, object) && !aura_legally_attached(b, object)))
                    deaths.push_back(object.id);
            }
        }
        // MTGO cube (704.5y): of a player's Roles attached to one permanent only the newest stays.
        for (const auto& player : b.players)
            for (const auto& role : player.battlefield) {
                if (role.attached_to == 0 || !role.source->has_subtype("Role") ||
                    std::find(deaths.begin(), deaths.end(), role.id) != deaths.end()) continue;
                if (std::any_of(player.battlefield.begin(), player.battlefield.end(), [&](const permanent& other) {
                        return other.id != role.id && other.attached_to == role.attached_to &&
                               other.source->has_subtype("Role") && other.timestamp > role.timestamp;
                    }))
                    deaths.push_back(role.id);
            }
        for (int id : std::exchange(b.legend_rule_losers, {}))
            if (find_permanent(b, id) && std::find(deaths.begin(), deaths.end(), id) == deaths.end()) deaths.push_back(id);
        // Deathtouch counts only damage dealt since the last check (704.5h): an indestructible
        // creature that survived it isn't destroyed by losing indestructible later.
        for (auto& player : b.players)
            for (auto& object : player.battlefield) object.hit_by_deathtouch = false;
        // A permanent with both +1/+1 and -1/-1 counters loses that many of each (704.5q), at the
        // same time as the deaths: one that dies is last known with all its counters (704.8).
        for (auto& player : b.players)
            for (auto& object : player.battlefield) {
                const int pairs = std::min(object.counter_count("+1/+1"), object.counter_count("-1/-1"));
                if (pairs == 0 || std::find(deaths.begin(), deaths.end(), object.id) != deaths.end()) continue;
                for (const char* kind : {"+1/+1", "-1/-1"})
                    if ((object.counters[kind] -= pairs) == 0) object.counters.erase(kind);
                changed = true;
            }
        // A Saga past its last chapter is sacrificed (rule 714.4), with the rest.
        std::vector<int> sagas;
        for (int id : engine_detail::sagas_to_sacrifice(b))
            if (std::find(deaths.begin(), deaths.end(), id) == deaths.end()) sagas.push_back(id);
        if (deaths.empty() && sagas.empty()) return changed;

        changed = true;
        if (sagas.empty()) {
            engine_detail::move_battlefield_to_graveyard(b, deaths);
        } else {
            std::vector<zone_move> batch;
            for (int id : deaths) batch.push_back({id, {zone::graveyard}});
            for (int id : sagas) batch.push_back({id, engine_detail::sacrifice_destination()});
            engine_detail::move_cards_simultaneously(b, batch);
        }
        if (b.zone_moves) return changed;
        // The checks repeat until none apply (rule 704.3): tokens that just died cease to exist.
        erase_all_tokens();
    }
}
