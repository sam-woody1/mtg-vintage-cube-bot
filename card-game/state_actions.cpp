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

    if (b.time_of_day == Battle::day_night::neither)
        for (const auto& [ability, time] : {std::pair{keyword::daybound, Battle::day_night::day},
                                            std::pair{keyword::nightbound, Battle::day_night::night}})
            for (const auto& player : b.players)
                for (const auto& object : player.battlefield)
                    if (b.time_of_day == Battle::day_night::neither && object.source->has_keyword(ability))
                        b.time_of_day = time;
    engine_detail::turn_with_the_time(b);

    for (int player = 0; player < 2; ++player)
        if (!b.players[player].city_blessing && has_city_blessing(b, player)) b.players[player].city_blessing = true;

    if (b.library_grew) {
        b.library_grew = false;
        engine_detail::raise_event(b, {trigger_event::cards_into_library, 0, -1});
        for (const auto& each : std::exchange(b.departed_watchers, {}))
            engine_detail::raise_event_for(b, each.source, each.controller, each.id, {trigger_event::cards_into_library, 0, -1});
    }

    for (int player = 0; player < 2; ++player)
        for (std::size_t i = 0; i < b.players[player].battlefield.size(); ++i) {
            auto& object = b.players[player].battlefield[i];
            const int now = object.counter_count("+1/+1");
            const int before = std::exchange(object.plus_counters_seen, now);
            if (now <= before) continue;
            engine_detail::game_event event{trigger_event::plus_counters_put, object.id, player};
            event.object = permanent_filter_subject(b, object);
            engine_detail::raise_event(b, event);
        }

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
    engine_detail::remove_noncreatures_from_combat(b);
    for (;;) {
        for (std::size_t i = 0; i < b.borrowed.size();) {
            if (find_permanent(b, b.borrowed[i].source_id)) {
                ++i;
                continue;
            }
            const auto loan = b.borrowed[i];
            b.borrowed.erase(b.borrowed.begin() + static_cast<std::ptrdiff_t>(i));
            const auto later = std::find_if(b.borrowed.begin() + static_cast<std::ptrdiff_t>(i), b.borrowed.end(),
                                            [&](const auto& each) { return each.permanent_id == loan.permanent_id; });
            if (later != b.borrowed.end()) later->previous = loan.previous;
            else if (engine_detail::change_control(b, loan.permanent_id, loan.previous, false)) changed = true;
        }
        if (engine_detail::start_legend_rule_choice(b)) return true;
        std::vector<int> detach;
        for (auto& player : b.players)
            for (auto& object : player.battlefield) {
                if (object.attached_to == 0) continue;
                const permanent* attached = find_permanent(b, object.attached_to);
                const bool aura = is_aura(b, object);
                if (!attached || !current_has_type(b, *attached, card_type::creature) ||
                    current_has_type(b, object, card_type::creature) ||
                    (!aura && (!current_has_subtype(b, object, "Equipment") ||
                               has_protection_from(b, *attached, permanent_qualities(b, object))))) {
                    if (aura) object.attached_to = 0;
                    else detach.push_back(object.id);
                    changed = true;
                }
            }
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
        std::vector<int> deaths;
        for (int controller = 0; controller < 2; ++controller) {
            const auto& field = b.players[controller].battlefield;
            for (const auto& object : field) {
                const bool creature = current_has_type(b, object, card_type::creature);
                const int toughness = creature ? current_toughness(b, object) : 1;
                const bool destroyed = creature && (object.damage_marked >= toughness || object.hit_by_deathtouch);
                const bool no_loyalty = current_has_type(b, object, card_type::planeswalker) &&
                                        object.counter_count("loyalty") <= 0;
                if (toughness <= 0 || no_loyalty ||
                    (destroyed && !current_has_keyword(b, object, keyword::indestructible)) ||
                    (is_aura(b, object) && !aura_legally_attached(b, object)))
                    deaths.push_back(object.id);
            }
        }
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
        for (auto& player : b.players)
            for (auto& object : player.battlefield) object.hit_by_deathtouch = false;
        for (auto& player : b.players)
            for (auto& object : player.battlefield) {
                const int pairs = std::min(object.counter_count("+1/+1"), object.counter_count("-1/-1"));
                if (pairs == 0 || std::find(deaths.begin(), deaths.end(), object.id) != deaths.end()) continue;
                for (const char* kind : {"+1/+1", "-1/-1"})
                    if ((object.counters[kind] -= pairs) == 0) object.counters.erase(kind);
                changed = true;
            }
        std::vector<int> sagas;
        for (int id : engine_detail::sagas_to_sacrifice(b))
            if (std::find(deaths.begin(), deaths.end(), id) == deaths.end()) sagas.push_back(id);
        if (deaths.empty() && sagas.empty() && detach.empty()) return changed;

        changed = true;
        if (!sagas.empty()) {
            std::vector<zone_move> batch;
            for (int id : deaths) batch.push_back({id, {zone::graveyard}});
            for (int id : sagas) batch.push_back({id, engine_detail::sacrifice_destination()});
            engine_detail::move_cards_simultaneously(b, batch);
        } else if (!deaths.empty()) {
            engine_detail::move_battlefield_to_graveyard(b, deaths);
        }
        if (b.zone_moves) return changed;
        for (int id : detach)
            if (auto* equipment = find_permanent(b, id)) equipment->attached_to = 0;
        erase_all_tokens();
    }
}
