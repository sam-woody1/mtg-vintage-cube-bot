#include "zones.h"
#include "rng.h"
#include "auras.h"
#include "battle.h"
#include "graveyard_order.h"
#include "continuous_effects.h"
#include "casting_permissions.h"
#include "static_abilities.h"
#include "triggers.h"
#include "sagas.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {
bool valid_player(int player) {
    return player == 0 || player == 1;
}

template<class Entries>
std::optional<zone_location> find_in(const Entries& entries, int id, zone area, int player = -1) {
    const auto found = std::find_if(entries.begin(), entries.end(),
                                   [id](const auto& entry) { return entry.id == id; });
    if (found == entries.end()) return std::nullopt;
    return zone_location{area, player, static_cast<std::size_t>(found - entries.begin())};
}

template<class Entries>
auto extract(Entries& entries, std::size_t index) {
    auto value = std::move(entries[index]);
    entries.erase(entries.begin() + index);
    return value;
}

card_instance remove_card(Battle& b, zone_location location) {
    const auto index = location.index;
    if (location.area == zone::exile) return extract(b.exile, index);
    if (location.area == zone::nowhere) return extract(b.incoming_tokens, index);
    if (location.area == zone::stack) {
        auto spell = extract(b.priority.stack, index);
        const bool face = spell.uses_whole_card();
        return {face ? std::move(spell.whole_card) : std::move(spell.source), spell.id, *spell.physical_card};
    }
    auto& player = b.players[location.player];
    switch (location.area) {
        case zone::library: return extract(player.library, index);
        case zone::hand: return extract(player.hand, index);
        case zone::battlefield: return extract(player.battlefield, index);
        case zone::graveyard: return extract(player.graveyard, index);
        default: break;
    }
    throw std::logic_error("Invalid source zone");
}

const card_instance& instance_at(const Battle& b, zone_location location) {
    const auto index = location.index;
    if (location.area == zone::exile) return b.exile[index];
    if (location.area == zone::nowhere) return b.incoming_tokens[index];
    const auto& player = b.players[location.player];
    switch (location.area) {
        case zone::library: return player.library[index];
        case zone::hand: return player.hand[index];
        case zone::battlefield: return player.battlefield[index];
        case zone::graveyard: return player.graveyard[index];
        default: break;
    }
    throw std::logic_error("Invalid source zone");
}

void remember_leaving(Battle& b, const permanent& leaving) {
    last_known known;
    const current_view now(b, leaving);
    known.values = leaving.bestowed && !leaving.copied ? leaving.whole_card : leaving.source;
    if (leaving.transformed) known.whole = leaving.whole_card;
    known.transformed = leaving.transformed && !leaving.copied;
    known.controller = leaving.controller;
    known.power = now.stats().power;
    known.colors = now.colors();
    known.x = leaving.x;
    known.attached_to = leaving.attached_to;
    known.tapped = leaving.tapped;
    known.saddled = leaving.saddled_turn == b.turn_number && b.turn_number > 0;
    for (const auto ability : {keyword::lifelink, keyword::deathtouch, keyword::infect})
        if (now.has_keyword(ability)) known.keywords.push_back(ability);
    known.hidden_cards = leaving.hidden_cards;
    known.counters = leaving.counters;
    b.departed.edit()[leaving.id] = std::make_shared<const last_known>(std::move(known));
}

void forget_hidden_card(Battle& b, int card) {
    const auto hides = [card](const auto& entry) {
        return std::count(entry.second->hidden_cards.begin(), entry.second->hidden_cards.end(), card) > 0;
    };
    if (std::none_of(b.departed->begin(), b.departed->end(), hides)) return;
    for (auto& entry : b.departed.edit()) {
        if (!hides(entry)) continue;
        auto known = *entry.second;
        known.hidden_cards.erase(std::remove(known.hidden_cards.begin(), known.hidden_cards.end(), card), known.hidden_cards.end());
        entry.second = std::make_shared<const last_known>(std::move(known));
    }
}

void update_hand_memory(Player& owner, std::size_t index, const zone_destination& to) {
    auto& previous = owner.previous_hand_seen_by_opponent;
    auto& known = owner.hand_seen_by_opponent;
    const bool hidden = (to.area == zone::library && !to.revealed) || (to.face_down && !to.exile_whole_hand);
    if (hidden && !known.empty()) {
        std::vector<std::string> names;
        for (const auto& each : owner.hand)
            if (std::find(known.begin(), known.end(), each.id) != known.end())
                names.push_back(each.source->card_name);
        if (!names.empty()) {
            std::sort(names.begin(), names.end());
            previous.min_remaining = static_cast<int>(names.size());
            previous.names = std::move(names);
        }
        known.clear();
    }
    if (owner.hand.size() == 1) previous = {};
    else if (previous.min_remaining > 0 &&
             (hidden || to.face_down || std::binary_search(previous.names.begin(), previous.names.end(), owner.hand[index].source->card_name)))
        --previous.min_remaining;
}

int move(Battle& b, zone_location from, zone_destination to, std::vector<stack_target> targets = {},
         bool exile_on_leave_stack = false) {
    if (from.area == zone::battlefield) {
        auto& leaving = b.players[from.player].battlefield[from.index];
        if (to.area == zone::library && !leaving.source->token && has_printed_abilities(b, leaving) &&
            std::any_of(leaving.source->triggers.begin(), leaving.source->triggers.end(), [](const triggered_ability& ability) {
                return ability.condition.event == trigger_event::cards_into_library;
            }))
            b.departed_watchers.push_back({leaving.source, leaving.controller, leaving.id});
        if (!last_known_of(b, leaving.id)) remember_leaving(b, leaving);
        b.players[leaving.controller].permanent_left_turn = b.turn_number;
        if (leaving.copied) leaving.source = leaving.uncopied;
        if (leaving.transformed || leaving.manifested || leaving.bestowed || leaving.creature_elsewhere) leaving.source = leaving.whole_card;
    }
    if (from.area == zone::hand) update_hand_memory(b.players[from.player], from.index, to);
    card_instance object = remove_card(b, from);
    if (from.area == zone::exile) {
        const auto same = [&](int card) { return card == object.identity.id; };
        auto& links = b.linked_exiles;
        links.erase(std::remove_if(links.begin(), links.end(), [&](const auto& link) { return same(link.card); }), links.end());
        for (auto& player : b.players)
            for (auto& each : player.battlefield)
                each.hidden_cards.erase(std::remove_if(each.hidden_cards.begin(), each.hidden_cards.end(), same),
                                        each.hidden_cards.end());
        forget_hidden_card(b, object.identity.id);
    }
    engine_detail::revoke_cast_permissions(b, object.id);
    const int new_id = from.area == zone::nowhere ? object.id : b.next_object_id++;
    if (to.area == zone::library && from.area != zone::library && !object.source->token && b.step != turn_step::opening_hand)
        b.library_grew = true;
    if (to.area != zone::stack)
        for (std::size_t i = 0; i < b.gains_as_permanent.size();) {
            auto& [card_id, gained] = b.gains_as_permanent[i];
            if (card_id != object.identity.id) {
                ++i;
                continue;
            }
            gained.object_id = new_id;
            gained.gained_at = b.next_timestamp;
            if (to.area == zone::battlefield) b.emblems.push_back(gained);
            b.gains_as_permanent.erase(b.gains_as_permanent.begin() + static_cast<std::ptrdiff_t>(i));
        }
    if (from.area == zone::battlefield) {
        auto& departed = b.departed.edit();
        departed[new_id] = departed[object.id];
    }
    const int old_id = std::exchange(object.id, new_id);
    const bool seen = to.revealed || from.area == zone::battlefield || from.area == zone::graveyard ||
                      from.area == zone::stack ||
                      (from.area == zone::exile && (!object.face_down || object.remembered_by[1 - object.identity.owner]));
    object.face_down = to.area == zone::exile && to.face_down;
    object.looked_at_by[0] = object.looked_at_by[1] = false;
    object.remembered_by[0] = object.remembered_by[1] = false;
    auto& owner = b.players[object.identity.owner];
    if (from.area == zone::hand) {
        auto& known = owner.hand_seen_by_opponent;
        const bool was_known = std::find(known.begin(), known.end(), old_id) != known.end();
        if (object.face_down) {
            object.remembered_by[object.identity.owner] = true;
            object.remembered_by[1 - object.identity.owner] = was_known;
        }
        else if (!was_known && !known.empty())
            for (const auto& each : owner.hand) {
                const auto twin = std::find(known.begin(), known.end(), each.id);
                if (twin == known.end() || each.source->card_name != object.source->card_name) continue;
                known.erase(std::remove(known.begin(), known.end(), each.id), known.end());
                break;
            }
    }
    const int controller = to.controller == -1 ? object.identity.owner : to.controller;
    switch (to.area) {
        case zone::library:
            if (!to.library_random)
                for (int viewer = 0; viewer < 2; ++viewer)
                    if (seen || (from.area == zone::hand && viewer == object.identity.owner))
                        owner.library_seen_by[viewer].push_back(new_id);
            if (to.library_bottom) owner.library.insert(owner.library.begin(), std::move(object));
            else owner.library.insert(owner.library.end() - std::min<std::ptrdiff_t>(std::max(to.library_depth, 0),
                                          static_cast<std::ptrdiff_t>(owner.library.size())), std::move(object));
            break;
        case zone::hand:
            if (seen) owner.hand_seen_by_opponent.push_back(new_id);
            owner.hand.push_back(std::move(object));
            break;
        case zone::graveyard: owner.graveyard.push_back(std::move(object)); break;
        case zone::exile:
            if (!to.counter_kind.empty() && to.counters > 0) b.exile_counters[new_id][to.counter_kind] += to.counters;
            b.exile.push_back(std::move(object));
            break;
        case zone::battlefield: {
            permanent incoming{std::move(object), controller};
            incoming.tapped = to.enters_tapped;
            const bool night = b.time_of_day == Battle::day_night::night &&
                               incoming.source->has_keyword(keyword::daybound);
            if (to.bestowed) {
                incoming.whole_card = incoming.source;
                incoming.source = card_ref{bestowed_definition(incoming.source)};
                incoming.bestowed = true;
            } else if (to.face_down) {
                incoming.whole_card = incoming.source;
                incoming.source = engine_detail::face_down_creature();
                incoming.manifested = true;
            } else if ((to.transformed || night) && incoming.source->has_battlefield_back()) {
                incoming.whole_card = incoming.source;
                incoming.source = card_ref{incoming.source->face_card};
                incoming.transformed = true;
            }
            if (to.copy_of) {
                incoming.uncopied = incoming.source;
                incoming.source = card_ref{to.copy_of};
                incoming.copied = true;
            }
            if (incoming.source->creature_elsewhere) {
                if (!incoming.copied) {
                    incoming.whole_card = incoming.source;
                    incoming.creature_elsewhere = true;
                }
                incoming.source = card_ref{battlefield_form(incoming.source)};
            }
            for (const auto& [kind, amount] : incoming.source->entering_counters) incoming.counters[kind] += amount;
            incoming.x = std::max(to.x, 0);
            incoming.evoked = to.evoked;
            incoming.dashed = to.dashed;
            incoming.warped = to.warped;
            incoming.unearthed = to.unearthed;
            if (to.time_counters > 0) {
                incoming.impending = true;
                incoming.counters["time"] += to.time_counters;
            }
            incoming.kicked = to.kicked;
            incoming.was_cast = to.was_cast;
            incoming.mana_spent = to.mana_spent;
            if (to.delved_spells > 0)
                for (const auto& kind : incoming.source->entering_counters_per_delved) incoming.counters[kind] += to.delved_spells;
            incoming.escaped = to.escaped;
            incoming.chosen_player = to.chosen_player;
            incoming.chosen_name = to.chosen_name;
            if (to.counters > 0) incoming.counters[to.counter_kind] += to.counters;
            if (incoming.source->enters_prepared) engine_detail::become_prepared(incoming);
            if (incoming.x > 0)
                for (const auto& kind : incoming.source->entering_counters_x) incoming.counters[kind] += incoming.x;
            if (to.colors_spent > 0)
                for (const auto& kind : incoming.source->entering_counters_per_color)
                    incoming.counters[kind] += to.colors_spent;
            incoming.entered_turn = b.turn_number;
            incoming.timestamp = b.next_timestamp++;
            for (const auto& each : incoming.counters) incoming.counter_timestamps[each.first] = incoming.timestamp;
            incoming.enchanted_card = to.enchants_card;
            if (to.attacking) {
                incoming.attacking = true;
                incoming.attacking_planeswalker = to.attack_target;
            }
            b.players[controller].battlefield.push_back(std::move(incoming));
            for (const auto& change : to.as_enters) {
                continuous_effect lasting{new_id, {}, change, false};
                add_continuous_effect(b, lasting);
            }
            break;
        }
        case zone::nowhere: break;
        case zone::stack:
            b.priority.stack.push_back({stack_entry_kind::spell, controller, std::move(object.source),
                                        effect_event::cast, std::move(targets), 1, new_id,
                                        object.identity, exile_on_leave_stack});
            break;
    }
    return new_id;
}

void leaving_graveyard(Battle& b, zone_location from) {
    if (from.area != zone::graveyard) return;
    const card_instance& leaving = b.players[from.player].graveyard[from.index];
    if (leaving.source->token) return;
    b.players[from.player].card_left_graveyard_turn = b.turn_number;
    engine_detail::game_event event{trigger_event::leaves_graveyard, leaving.id, from.player};
    event.object = painted_subject(b, leaving.source, from.player);
    engine_detail::raise_event(b, event);
}

std::optional<engine_detail::planned_zone_move> prepare_move(const Battle& b, zone_move request) {
    const auto& destination = request.destination;
    if (destination.area == zone::stack ||
        (destination.area != zone::battlefield && (destination.controller != -1 || destination.enters_tapped)) ||
        (destination.controller != -1 && !valid_player(destination.controller))) return std::nullopt;
    const auto from = engine_detail::locate_card(b, request.object_id);
    if (!from || from->area == destination.area) return std::nullopt;
    if (destination.area == zone::battlefield) {
        const card& whole = engine_detail::definition_at(b, *from);
        const card& source = destination.transformed && whole.has_battlefield_back() ? *whole.face_card : whole;
        if (!destination.face_down && std::none_of(source.types.begin(), source.types.end(), is_battlefield_type)) return std::nullopt;
    }
    const int owner = engine_detail::identity_at(b, *from).owner;
    int affected = owner;
    if (from->area == zone::battlefield) affected = from->player;
    if (from->area == zone::stack) affected = b.priority.stack[from->index].controller;
    return engine_detail::planned_zone_move{request, owner, affected, false, {}, {}};
}

struct move_result {
    bool accepted = false;
    std::vector<int> ids;
};

move_result start_moves(Battle& b, const std::vector<zone_move>& requests, int token_creator = -1) {
    if (b.step == turn_step::game_over || requests.empty()) return {};
    if (b.zone_moves) {
        b.waiting_moves.push_back({requests, token_creator});
        return {true, {}};
    }
    engine_detail::zone_move_batch batch;
    batch.token_creator = token_creator;
    batch.moves.reserve(requests.size());
    for (const auto& request : requests) {
        auto& stack = b.priority.stack;
        const auto copy = std::find_if(stack.begin(), stack.end(), [&](const stack_entry& entry) {
            return entry.id == request.object_id && entry.copy;
        });
        if (copy != stack.end()) {
            stack.erase(copy);
            continue;
        }
        const auto plan = prepare_move(b, request);
        const bool duplicate = std::any_of(batch.moves.begin(), batch.moves.end(), [&](const auto& existing) {
            return existing.move.object_id == request.object_id;
        });
        if (plan && !duplicate) batch.moves.push_back(*plan);
    }
    if (batch.moves.empty()) return {};
    b.zone_moves = std::move(batch);
    if (engine_detail::plan_zone_moves(b)) return {true, engine_detail::commit_zone_moves(b)};
    return {true, {}};
}
}

card_instance engine_detail::make_card_instance(Battle& b, int owner, card source) {
    if (!valid_player(owner)) throw std::invalid_argument("Invalid card owner");
    return {std::move(source), b.next_object_id++, {b.next_card_id++, owner}};
}

std::optional<zone_location> engine_detail::locate_card(const Battle& b, int object_id) {
    if (object_id <= 0) return std::nullopt;
    const auto stack = find_in(b.priority.stack, object_id, zone::stack);
    if (stack && b.priority.stack[stack->index].physical_card) return stack;
    for (int player = 0; player < 2; ++player) {
        const auto& state = b.players[player];
        if (auto found = find_in(state.battlefield, object_id, zone::battlefield, player)) return found;
        if (auto found = find_in(state.hand, object_id, zone::hand, player)) return found;
        if (auto found = find_in(state.graveyard, object_id, zone::graveyard, player)) return found;
        if (auto found = find_in(state.library, object_id, zone::library, player)) return found;
    }
    if (auto found = find_in(b.exile, object_id, zone::exile)) return found;
    return find_in(b.incoming_tokens, object_id, zone::nowhere);
}

const card_ref& engine_detail::source_at(const Battle& b, zone_location location) {
    return location.area == zone::stack ? b.priority.stack[location.index].source : instance_at(b, location).source;
}

const card& engine_detail::definition_at(const Battle& b, zone_location location) {
    return source_at(b, location);
}

card_identity engine_detail::identity_at(const Battle& b, zone_location location) {
    return location.area == zone::stack ? *b.priority.stack[location.index].physical_card :
        instance_at(b, location).identity;
}

namespace {
void created_tokens(Battle& b, int creator, const std::vector<int>& ids) {
    const int batch = b.next_event_batch++;
    for (int id : ids) {
        const permanent* token = find_permanent(b, id);
        if (!token) continue;
        engine_detail::game_event event{trigger_event::creates_tokens, id, creator};
        event.object = permanent_filter_subject(b, *token);
        event.batch = batch;
        engine_detail::raise_event(b, event);
    }
}

bool entry_needs_choice(const Battle& b, const card& entering, int controller, bool attacking) {
    if (attacking) {
        const auto& field = b.players[1 - controller].battlefield;
        if (std::any_of(field.begin(), field.end(), [&](const permanent& each) {
                return current_has_type(b, each, card_type::planeswalker);
            })) return true;
    }
    if (entering.entry_choice || entering.enters_as_copy) return true;
    if (const effect* row = enchant_row(entering); row && row->target == target_kind::graveyard_creature) return true;
    return std::any_of(entering.zone_replacements.begin(), entering.zone_replacements.end(),
                       [](const zone_replacement_rule& rule) {
                           return rule.kind == zone_replacement_kind::pay_life_or_enter_tapped ||
                                  rule.kind == zone_replacement_kind::discard_land_or_graveyard;
                       });
}

card as_token(card face) {
    face.token = true;
    return face;
}
}

std::vector<int> engine_detail::commit_zone_moves(Battle& b) {
    auto batch = std::move(*b.zone_moves);
    b.zone_moves.reset();
    for (int player = 0; player < 2; ++player)
        if (batch.life_reserved[player] > 0) lose_life(b.players[player], batch.life_reserved[player]);
    const int leaving_batch = b.next_event_batch++;
    for (const auto& plan : batch.moves) {
        const auto from = locate_card(b, plan.move.object_id);
        if (from && plan.move.destination.area != zone::graveyard) leaving_graveyard(b, *from);
        if (!from || from->area != zone::battlefield || plan.move.destination.area == zone::battlefield) continue;
        const auto& leaving = b.players[from->player].battlefield[from->index];
        game_event event{trigger_event::leaves_battlefield, leaving.id, leaving.controller,
                         trigger_zone::battlefield, trigger_zone_of(plan.move.destination.area)};
        event.object = permanent_filter_subject(b, leaving);
        event.batch = leaving_batch;
        raise_event(b, event);
        if (plan.move.destination.area == zone::graveyard) {
            event.kind = trigger_event::put_into_graveyard;
            const int controller = event.player;
            event.player = identity_at(b, *from).owner;
            raise_event(b, event);
            event.player = controller;
        }
        if (plan.move.destination.sacrificed) {
            event.kind = trigger_event::sacrificed;
            event.to.reset();
            raise_event(b, event);
        }
    }
    std::vector<game_event> arrivals;
    std::vector<int> ids;
    std::vector<int> left_battlefield;
    int exile_batch = 0;
    int discard_batch = 0;
    std::vector<std::size_t> entering;
    for (std::size_t i = 0; i < batch.moves.size(); ++i)
        if (batch.moves[i].move.destination.area == zone::battlefield) entering.push_back(i);
    if (entering.size() > 1) {
        std::vector<planned_zone_move> in_turn;
        for (const bool active : {true, false})
            for (std::size_t i : entering) {
                const auto from = locate_card(b, batch.moves[i].move.object_id);
                const int to = batch.moves[i].move.destination.controller;
                const int controller = to >= 0 || !from ? to : identity_at(b, *from).owner;
                if ((controller == b.active_player) == active) in_turn.push_back(batch.moves[i]);
            }
        for (std::size_t i = 0; i < entering.size(); ++i) batch.moves[entering[i]] = std::move(in_turn[i]);
    }
    std::vector<int> buried;
    for (const auto& plan : batch.moves)
        if (const permanent* leaving = find_permanent(b, plan.move.object_id);
            leaving && plan.move.destination.area != zone::battlefield)
            remember_leaving(b, *leaving);
    std::vector<int> shuffled;
    for (const auto& plan : batch.moves) {
        const auto from = locate_card(b, plan.move.object_id);
        if (from && from->area == zone::library && plan.move.destination.area == zone::library &&
            plan.move.destination.shuffle)
            shuffled.push_back(identity_at(b, *from).owner);
        const bool exiled_again = from && from->area == zone::exile && plan.move.destination.area == zone::exile &&
                                  plan.move.destination.counters > 0;
        if (!from || (from->area == plan.move.destination.area && !exiled_again)) continue;
        if (from->area == zone::battlefield) left_battlefield.push_back(plan.move.object_id);
        const auto origin = from->area == zone::nowhere ? std::nullopt
                                                        : std::optional<trigger_zone>{trigger_zone_of(from->area)};
        const auto destination = plan.move.destination.area;
        const int owner = identity_at(b, *from).owner;
        const int id = move(b, *from, plan.move.destination);
        ids.push_back(id);
        if (destination == zone::graveyard) {
            b.graveyard_arrivals.push_back(id);
            buried.push_back(id);
        }
        for (auto& waiting : b.priority.pending)
            if (waiting.event_object_id == plan.move.object_id) waiting.event_moved_id = id;
        if (destination == zone::library && plan.move.destination.shuffle) shuffled.push_back(owner);
        if (destination == zone::battlefield) {
            if (plan.move.destination.spell) finish_permanent_spell(b, id, *plan.move.destination.spell);
            game_event event{trigger_event::enters, id, -1, origin, trigger_zone::battlefield};
            arrivals.push_back(event);
            if (const permanent* entered = find_permanent(b, id);
                entered && entered->copied && plan.move.destination.exile_copied_card > 0) {
                stack_entry reflexive{stack_entry_kind::trigger, entered->controller, entered->uncopied,
                                      effect_event::reflexive, {}, copy_exile_ability_index};
                reflexive.source_object_id = id;
                reflexive.event_object_id = plan.move.destination.exile_copied_card;
                b.priority.pending.push_back(std::move(reflexive));
            }
        } else if (destination == zone::graveyard) {
            const auto owner = locate_card(b, id);
            const int player = owner ? owner->player : -1;
            if (origin != trigger_zone::battlefield) {
                game_event event{trigger_event::put_into_graveyard, id, player, origin, trigger_zone::graveyard};
                event.batch = leaving_batch;
                arrivals.push_back(event);
            } else {
                game_event event{trigger_event::put_into_graveyard, id, player, origin, trigger_zone::graveyard};
                event.arrived = true;
                event.batch = leaving_batch;
                arrivals.push_back(event);
            }
        } else if (destination == zone::exile &&
                   (origin == trigger_zone::library || origin == trigger_zone::graveyard)) {
            if (exile_batch == 0) exile_batch = b.next_event_batch++;
            game_event event{trigger_event::put_into_exile, id, owner, origin, trigger_zone::exile};
            event.batch = exile_batch;
            arrivals.push_back(event);
        }
        if (plan.move.discard && origin == trigger_zone::hand) {
            b.discarded_this_turn.push_back(id);
            if (discard_batch == 0) discard_batch = b.next_event_batch++;
            game_event event{trigger_event::discards, id, owner, trigger_zone::hand, trigger_zone_of(destination)};
            event.batch = discard_batch;
            arrivals.push_back(event);
        }
    }
    for (auto& event : arrivals) {
        const auto location = locate_card(b, event.object_id);
        if (!location) continue;
        int lore = 0;
        if (location->area == zone::battlefield) {
            const auto& entered = b.players[location->player].battlefield[location->index];
            event.player = entered.controller;
            event.object = permanent_filter_subject(b, entered);
            if (event.kind == trigger_event::enters) lore = entered.counter_count("lore");
        } else {
            event.object = painted_subject(b, definition_at(b, *location), event.player);
        }
        raise_event(b, event);
        if (lore > 0) raise_lore_counters(b, event.object_id, 0);
    }
    if (buried.size() > 1) ask_graveyard_order(b, buried);
    for (int player = 0; player < 2; ++player)
        if (std::count(shuffled.begin(), shuffled.end(), player)) shuffle_library(b, player);
    if (b.waiting_moves.empty()) b.incoming_tokens.clear();
    if (batch.token_creator >= 0 && !ids.empty()) created_tokens(b, batch.token_creator, ids);
    return_linked_exiles(b, left_battlefield, true);
    return ids;
}

const card_ref& engine_detail::face_down_creature() {
    static const card_ref face_down = [] {
        card blank;
        blank.card_name = "Face-down creature";
        blank.types = {card_type::creature};
        blank.power = 2;
        blank.toughness = 2;
        return card_ref{std::move(blank)};
    }();
    return face_down;
}

void engine_detail::become_prepared(permanent& object) {
    if (object.prepared || object.source->face != face_kind::prepare || !object.source->face_card) return;
    object.prepared = true;
    object.prepare_spell = object.source->face_card;
}

card engine_detail::copiable_values(const card& values, bool token) {
    card copy = values;
    copy.token = token;
    copy.is_face = false;
    copy.face_of = face_kind::none;
    copy.front_mana_value = -1;
    if (copy.face != face_kind::prepare) {
        copy.face = face_kind::none;
        copy.face_card_id = 0;
        copy.face_card.reset();
        copy.enters_prepared = false;
    }
    return copy;
}

engine_detail::token_copy engine_detail::token_copy_of(const card& up, const card& whole, bool transformed) {
    const card& front = transformed ? whole : up;
    if (!front.transforms()) return {copiable_values(up, true), false};
    card both = as_token(front);
    both.is_face = false;
    both.face_card = std::make_shared<const card>(as_token(*front.face_card));
    return {std::move(both), transformed};
}

engine_detail::token_copy engine_detail::token_copy_of(const permanent& original) {
    if (original.bestowed && !original.copied) return token_copy_of(original.whole_card, original.whole_card, false);
    return token_copy_of(original.source, original.whole_card, original.transformed && !original.copied);
}

void engine_detail::set_copied_stats(card& copy, int power, int toughness) {
    copy.power = power;
    copy.toughness = toughness;
    auto& statics = copy.statics;
    statics.erase(std::remove_if(statics.begin(), statics.end(), [](const static_ability& each) {
                      return each.effect == static_effect::power_equals_count ||
                             each.effect == static_effect::stats_equal_domain ||
                             each.effect == static_effect::stats_equal_graveyard_types;
                  }),
                  statics.end());
}

namespace {
constexpr int carried_key = 100;
void carry_gained(permanent& object, const card_ref& before) {
    const auto held = std::exchange(object.gained_abilities, {});
    const auto when = std::exchange(object.gained_at, {});
    card values = *object.source;
    const auto carry = [&](auto ability, auto& to) {
        if (ability.gained == 0 || std::find(held.begin(), held.end(), ability.gained) == held.end()) return 0;
        const int old_key = ability.gained;
        if (old_key < carried_key) {
            ability.gained += carried_key;
            ability.index += carried_key;
        }
        if (std::find(object.gained_abilities.begin(), object.gained_abilities.end(), ability.gained) !=
            object.gained_abilities.end())
            return 0;
        object.gained_abilities.push_back(ability.gained);
        const auto at = when.find(old_key);
        object.gained_at[ability.gained] = at == when.end() ? 0 : at->second;
        if (std::any_of(to.begin(), to.end(), [&](const auto& each) { return each.gained == ability.gained; })) return 0;
        to.push_back(ability);
        return to.back().index;
    };
    for (const auto& ability : before->mana_abilities) carry(ability, values.mana_abilities);
    for (const auto& ability : before->activated_abilities) {
        const int index = carry(ability, values.activated_abilities);
        if (index == 0) continue;
        for (auto each : before->effects) {
            if (each.event != effect_event::activated || each.ability_index != ability.index) continue;
            each.ability_index = index;
            values.effects.push_back(std::move(each));
        }
    }
    if (object.gained_abilities.empty()) return;
    if (!object.copied) object.uncopied = object.source;
    object.copied = true;
    object.source = card_ref{std::move(values)};
}
}

bool engine_detail::become_copy(Battle& b, int object_id, const card_ref& values, bool until_end_of_turn) {
    permanent* object = find_permanent(b, object_id);
    if (!object) return false;
    if (until_end_of_turn && !object->copy_until_end_of_turn) {
        object->copy_until_end_of_turn = true;
        object->copy_turn_base = object->source;
        object->copy_turn_base_copied = object->copied;
        object->set_aside = {object->gained_abilities, object->gained_at, object->chosen_player, object->chosen_name};
        object->chosen_player = -1;
        object->chosen_name.clear();
        for (auto& link : b.linked_exiles)
            if (link.source_object_id == object_id && !link.on_leave && link.until_monarch_opponent_of < 0)
                link.source_object_id = -object_id;
    }
    const card_ref before = object->source;
    if (!object->copied) object->uncopied = object->source;
    object->copied = true;
    object->source = card_ref{copiable_values(values, object->source->token)};
    carry_gained(*object, before);
    return true;
}

void engine_detail::end_turn_copies(Battle& b) {
    for (auto& player : b.players)
        for (auto& object : player.battlefield) {
            if (!object.copy_until_end_of_turn) continue;
            const card_ref before = object.source;
            object.source = object.copy_turn_base;
            object.copied = object.copy_turn_base_copied;
            if (!object.copied) object.uncopied = card_ref{};
            object.copy_until_end_of_turn = false;
            object.copy_turn_base = card_ref{};
            const auto own = std::exchange(object.set_aside, {});
            carry_gained(object, before);
            for (int key : own.gained_abilities) {
                if (key >= carried_key) continue;
                object.gained_abilities.push_back(key);
                object.gained_at[key] = own.gained_at.count(key) ? own.gained_at.at(key) : 0;
            }
            object.chosen_player = own.chosen_player;
            object.chosen_name = own.chosen_name;
            auto& links = b.linked_exiles;
            links.erase(std::remove_if(links.begin(), links.end(), [&](const linked_exile& link) {
                            return link.source_object_id == object.id && !link.on_leave && link.until_monarch_opponent_of < 0;
                        }), links.end());
            for (auto& link : links)
                if (link.source_object_id == -object.id) link.source_object_id = object.id;
        }
}

bool engine_detail::transform_permanent(Battle& b, int object_id) {
    permanent* object = find_permanent(b, object_id);
    if (!object || b.step == turn_step::game_over) return false;
    if (object->copied) return false;
    if (object->transformed) {
        if (!object->whole_card->transforms()) return false;
        object->source = object->whole_card;
        object->whole_card = card_ref{};
        object->transformed = false;
    } else if (object->source->transforms()) {
        object->whole_card = object->source;
        object->source = card_ref{object->source->face_card};
        object->transformed = true;
    } else {
        return false;
    }
    object->timestamp = b.next_timestamp++;
    game_event event{trigger_event::transforms, object->id, object->controller};
    event.object = permanent_filter_subject(b, *object);
    raise_event(b, event);
    return true;
}

std::optional<int> engine_detail::move_card(Battle& b, int object_id, zone_destination destination) {
    const auto result = start_moves(b, {{object_id, destination}});
    return result.ids.empty() ? std::nullopt : std::optional<int>{result.ids.front()};
}

bool engine_detail::request_card_move(Battle& b, int object_id, zone_destination destination) {
    return start_moves(b, {{object_id, destination}}).accepted;
}

void engine_detail::move_cards_simultaneously(Battle& b, const std::vector<zone_move>& moves) {
    start_moves(b, moves);
}

void engine_detail::run_waiting_moves(Battle& b) {
    while (!b.zone_moves && !b.waiting_moves.empty()) {
        const auto next = std::move(b.waiting_moves.front());
        b.waiting_moves.erase(b.waiting_moves.begin());
        start_moves(b, next.moves, next.token_creator);
    }
}

void engine_detail::move_battlefield_to_graveyard(Battle& b, const std::vector<int>& object_ids) {
    std::vector<zone_move> batch;
    for (int id : object_ids) {
        const auto from = locate_card(b, id);
        if (from && from->area == zone::battlefield)
            batch.push_back({id, {zone::graveyard}});
    }
    move_cards_simultaneously(b, batch);
}

const card_instance* engine_detail::spell_cast_card_at(const Battle& b, zone_location from) {
    if (from.area == zone::exile)
        return from.player == -1 && from.index < b.exile.size() ? &b.exile[from.index] : nullptr;
    if (!valid_player(from.player) ||
        (from.area != zone::hand && from.area != zone::graveyard && from.area != zone::library))
        return nullptr;
    const auto& player = b.players[from.player];
    const auto& cards = from.area == zone::hand ? player.hand
                      : from.area == zone::library ? player.library : player.graveyard;
    return from.index < cards.size() ? &cards[from.index] : nullptr;
}

bool engine_detail::move_spell_to_stack(Battle& b, zone_location from, int caster, std::vector<stack_target> targets,
                                        bool exile_on_leave_stack) {
    if (b.step == turn_step::game_over || b.zone_moves || !valid_player(caster) || !spell_cast_card_at(b, from) ||
        (from.area == zone::hand && from.player != caster)) return false;
    leaving_graveyard(b, from);
    move(b, from, {zone::stack, caster}, std::move(targets), exile_on_leave_stack);
    return true;
}

bool engine_detail::draw_card(Battle& b, int player) {
    if (!valid_player(player) || b.step == turn_step::game_over || b.zone_moves) return false;
    const auto& library = b.players[player].library;
    if (library.empty()) {
        b.players[player].drew_from_empty = true;
        return false;
    }
    const auto& known = b.players[player].library_seen_by[1 - player];
    const bool seen = std::count(known.begin(), known.end(), library.back().id) > 0;
    const int id = move(b, {zone::library, player, library.size() - 1}, {zone::hand});
    if (seen) b.players[player].hand_seen_by_opponent.push_back(id);
    game_event drew{trigger_event::draws, id, player, trigger_zone::library, trigger_zone::hand};
    drew.object = painted_subject(b, b.players[player].hand.back().source, player);
    drew.nth_this_turn = ++b.players[player].cards_drawn_this_turn;
    if (b.step == turn_step::draw && b.active_player == player &&
        b.players[player].draw_step_draw_turn != b.turn_number) {
        drew.first_draw_step_draw = true;
        b.players[player].draw_step_draw_turn = b.turn_number;
    }
    raise_event(b, drew);
    return true;
}

void engine_detail::shuffle_library(Battle& b, int player) {
    auto& library = b.players[player].library;
    engine_rng::shuffle(library, b.rng);
    auto side = b.rng;
    std::mt19937 dealer(side() ^ 0x9e3779b9u);
    std::vector<int> ids;
    for (const auto& each : library) ids.push_back(each.id);
    engine_rng::shuffle(ids, dealer);
    for (std::size_t i = 0; i < library.size(); ++i) library[i].id = ids[i];
    for (auto& seen : b.players[player].library_seen_by) seen.clear();
    ++b.players[player].times_shuffled;
}

void engine_detail::return_linked_exiles(Battle& b, const std::vector<int>& source_object_ids, bool leaving) {
    std::vector<zone_move> moves;
    auto& links = b.linked_exiles;
    for (auto it = links.begin(); it != links.end();) {
        if (std::find(source_object_ids.begin(), source_object_ids.end(), it->source_object_id) == source_object_ids.end() ||
            (leaving && !it->on_leave)) {
            ++it;
            continue;
        }
        for (const auto& each : b.exile)
            if (each.identity.id == it->card) moves.push_back({each.id, {it->return_to}});
        it = links.erase(it);
    }
    if (!moves.empty()) move_cards_simultaneously(b, moves);
}

std::vector<int> engine_detail::create_tokens(Battle& b, int controller, const card_ref& definition, int count,
                                             bool tapped, bool attacking, bool created, bool transformed) {
    const bool in_combat = b.had_attackers && controller == b.active_player &&
                           (b.step == turn_step::declare_attackers || b.step == turn_step::declare_blockers ||
                            b.step == turn_step::combat_damage);
    std::vector<int> ids;
    b.last_created_tokens.clear();
    if (b.step == turn_step::game_over || !valid_player(controller) || !definition->token) return ids;
    if (created)
        for (int doubling = token_doublings(b, controller); doubling > 0 && count > 0 && count < 100000; --doubling)
            count *= 2;
    const bool back = definition->transforms() &&
                      (transformed || (b.time_of_day == Battle::day_night::night &&
                                       definition->has_keyword(keyword::daybound)));
    const card_ref up = back ? card_ref{definition->face_card} : definition;
    if (entry_needs_choice(b, up, controller, attacking && in_combat)) {
        std::vector<zone_move> moves;
        for (int i = 0; i < count; ++i) {
            const int id = b.next_object_id++;
            b.incoming_tokens.push_back({definition, id, {b.next_card_id++, controller}});
            zone_destination to{zone::battlefield, controller};
            to.enters_tapped = tapped;
            to.transformed = back;
            to.attacking = attacking && in_combat;
            moves.push_back({id, to});
            ids.push_back(id);
        }
        b.last_created_tokens = ids;
        start_moves(b, moves, created ? controller : -1);
        return ids;
    }
    const bool enters_tapped = tapped || token_enters_tapped(b, up, controller);
    for (int i = 0; i < count; ++i) {
        permanent token;
        token.source = up;
        token.id = b.next_object_id++;
        token.identity = {b.next_card_id++, controller};
        token.controller = controller;
        if (back) {
            token.whole_card = definition;
            token.transformed = true;
        }
        if (up->enters_prepared) engine_detail::become_prepared(token);
        token.entered_turn = b.turn_number;
        token.timestamp = b.next_timestamp++;
        token.tapped = enters_tapped;
        token.attacking = attacking && in_combat;
        for (const auto& [kind, amount] : up->entering_counters) token.counters[kind] += amount;
        ids.push_back(token.id);
        b.players[controller].battlefield.push_back(std::move(token));
    }
    for (int id : ids) {
        const auto location = locate_card(b, id);
        if (!location) continue;
        const auto& entered = b.players[location->player].battlefield[location->index];
        game_event event{trigger_event::enters, id, controller, std::nullopt, trigger_zone::battlefield};
        event.object = permanent_filter_subject(b, entered);
        const bool lore = entered.counter_count("lore") > 0;
        raise_event(b, event);
        if (lore) raise_lore_counters(b, id, 0);
    }
    b.last_created_tokens = ids;
    if (created && !ids.empty()) created_tokens(b, controller, ids);
    return ids;
}

void engine_detail::create_tokens_together(Battle& b, int controller, std::vector<token_copy> copies) {
    b.last_created_tokens.clear();
    if (b.step == turn_step::game_over || !valid_player(controller)) return;
    std::vector<zone_move> moves;
    for (auto& each : copies) {
        const bool back = each.definition.transforms() &&
                          (each.transformed || (b.time_of_day == Battle::day_night::night &&
                                                each.definition.has_keyword(keyword::daybound)));
        const card_ref definition{std::move(each.definition)};
        int count = 1;
        for (int doubling = token_doublings(b, controller); doubling > 0 && count < 100000; --doubling) count *= 2;
        for (int i = 0; i < count; ++i) {
            const int id = b.next_object_id++;
            b.incoming_tokens.push_back({definition, id, {b.next_card_id++, controller}});
            zone_destination to{zone::battlefield, controller};
            to.transformed = back;
            moves.push_back({id, to});
            b.last_created_tokens.push_back(id);
        }
    }
    if (!moves.empty()) start_moves(b, moves, controller);
}

void engine_detail::phase_out(Battle& b, int object_id) {
    const permanent* chosen = find_permanent(b, object_id);
    if (!chosen || b.step == turn_step::game_over) return;
    const int player = chosen->controller;
    std::vector<int> ids{object_id};
    for (std::size_t i = 0; i < ids.size(); ++i)
        for (const auto& each : b.players)
            for (const auto& object : each.battlefield)
                if (object.attached_to == ids[i] && std::find(ids.begin(), ids.end(), object.id) == ids.end())
                    ids.push_back(object.id);
    for (int id : ids) remember_leaving(b, *find_permanent(b, id));
    for (int id : ids) {
        const auto from = locate_card(b, id);
        auto object = extract(b.players[from->player].battlefield, from->index);
        object.attacking = object.blocked = false;
        object.attacking_planeswalker = 0;
        object.blocking_id = -1;
        b.players[player].phased_out.push_back(std::move(object));
    }
}

void engine_detail::phase_in(Battle& b, int player) {
    auto returning = std::exchange(b.players[player].phased_out, {});
    if (returning.empty()) return;
    for (auto& object : returning) {
        b.departed.edit().erase(object.id);
        b.players[object.controller].battlefield.push_back(std::move(object));
    }
    turn_with_the_time(b);
}

bool engine_detail::still_exists(const Battle& b, int object_id) {
    if (find_permanent(b, object_id)) return true;
    for (const auto& player : b.players)
        for (const auto& object : player.phased_out)
            if (object.id == object_id) return true;
    return false;
}

bool engine_detail::change_control(Battle& b, int permanent_id, int controller, bool lasting) {
    if (valid_player(controller))
        for (auto& player : b.players)
            for (auto& object : player.phased_out)
                if (object.id == permanent_id) {
                    object.controller = controller;
                    object.summoning_sick = true;
                    return true;
                }
    if (b.step == turn_step::game_over || b.zone_moves || !valid_player(controller)) return false;
    const auto from = locate_card(b, permanent_id);
    if (lasting && from && from->area == zone::battlefield)
        b.borrowed.erase(std::remove_if(b.borrowed.begin(), b.borrowed.end(),
                                        [&](const auto& loan) { return loan.permanent_id == permanent_id; }),
                         b.borrowed.end());
    if (!from || from->area != zone::battlefield || from->player == controller) return false;
    auto object = extract(b.players[from->player].battlefield, from->index);
    object.controller = controller;
    object.summoning_sick = true;
    object.attacking = false;
    object.blocked = false;
    object.blocking_id = -1;
    b.players[controller].battlefield.push_back(std::move(object));
    return true;
}
