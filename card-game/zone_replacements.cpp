#include "zone_replacements.h"
#include "battle.h"
#include "continuous_effects.h"
#include "effects.h"

#include <algorithm>
#include <utility>

namespace {
using engine_detail::planned_zone_move;
using engine_detail::replacement_source;
using engine_detail::zone_move_batch;

int entry_controller(const planned_zone_move& plan) {
    const int controller = plan.move.destination.controller;
    return controller < 0 ? plan.owner : controller;
}

int life_available(const Battle& b, int player) {
    return b.players[player].life - b.zone_moves->life_reserved[player];
}

// Whether an "enters tapped unless ..." condition fails, so the permanent enters tapped.
bool condition_requires_tapped(const Battle& b, const zone_replacement_rule& rule, int controller) {
    const auto& player = b.players[controller];
    switch (rule.kind) {
        case zone_replacement_kind::enter_tapped_unless_control_subtype: {
            // Lane S: "unless you control a Forest" (current subtypes; alternatives split by '|').
            target_filter wanted;
            std::size_t start = 0;
            while (start <= rule.subtype.size()) {
                const auto bar = rule.subtype.find('|', start);
                target_alternative alternative;
                alternative.subtypes.push_back(
                    rule.subtype.substr(start, bar == std::string::npos ? std::string::npos : bar - start));
                wanted.alternatives.push_back(alternative);
                if (bar == std::string::npos) break;
                start = bar + 1;
            }
            return std::none_of(player.battlefield.begin(), player.battlefield.end(), [&](const permanent& object) {
                return matches_filter(wanted, permanent_filter_subject(b, object), controller);
            });
        }
        case zone_replacement_kind::enter_tapped_unless_two_or_fewer_other_lands:
            return std::count_if(player.battlefield.begin(), player.battlefield.end(), [&](const permanent& object) {
                return current_has_type(b, object, card_type::land);
            }) > 2;
        case zone_replacement_kind::enter_tapped_unless_first_three_turns:
            return b.active_player != controller || player.turns_started > 3;
        case zone_replacement_kind::enter_tapped_unless_control_basic:
            return std::none_of(player.battlefield.begin(), player.battlefield.end(), [&](const permanent& object) {
                return current_has_type(b, object, card_type::land) &&
                       object.source->has_supertype(card_supertype::basic);
            });
        default:
            return true;
    }
}

// The land cards `player` could discard for "you may discard a land card instead": those in their
// hand that aren't already moving in this batch (another card's discard included).
std::vector<int> discardable_lands(const Battle& b, int player) {
    std::vector<int> ids;
    for (const auto& each : b.players[player].hand) {
        const bool moving = std::any_of(b.zone_moves->moves.begin(), b.zone_moves->moves.end(),
                                        [&](const planned_zone_move& plan) { return plan.move.object_id == each.id; });
        if (each.source->has_type(card_type::land) && !moving) ids.push_back(each.id);
    }
    return ids;
}
// Lane S, "enter as a copy of": the moving card's rule, if it has one.
const card::copy_entry_rule* copy_rule(const Battle& b, const planned_zone_move& plan) {
    if (plan.move.destination.face_down) return nullptr;   // lane Y
    const auto from = engine_detail::locate_card(b, plan.move.object_id);
    if (!from) return nullptr;
    const auto& rule = engine_detail::definition_at(b, *from).enters_as_copy;
    return rule ? &*rule : nullptr;
}

// What it may enter as a copy of: permanents on the battlefield, or cards in graveyards, matching
// the rule's filter (as they are now; "you" is the player it enters under). Object IDs.
std::vector<int> copy_candidates(const Battle& b, const planned_zone_move& plan) {
    std::vector<int> ids;
    const auto* rule = copy_rule(b, plan);
    if (!rule) return ids;
    const int controller = entry_controller(plan);
    for (const auto& player : b.players) {
        if (rule->from_graveyard) {
            for (const auto& each : player.graveyard)
                if (each.id != plan.move.object_id &&
                    matches_filter(rule->filter, card_filter_subject(*each.source, each.identity.owner), controller))
                    ids.push_back(each.id);
        } else {
            for (const auto& each : player.battlefield)
                if (each.id != plan.move.object_id &&
                    matches_filter(rule->filter, permanent_filter_subject(b, each), controller))
                    ids.push_back(each.id);
        }
    }
    return ids;
}

// The copiable values it enters with as a copy of `object_id`, with the rule's exceptions
// (rule 707.9b: they are part of the copy).
std::shared_ptr<const card> copy_values(const Battle& b, const card& own, const card::copy_entry_rule& rule,
                                        int object_id) {
    const auto at = engine_detail::locate_card(b, object_id);
    if (!at) return nullptr;
    card copy = engine_detail::copiable_values(engine_detail::definition_at(b, *at), own.token);
    if (rule.add_type && !copy.has_type(*rule.add_type)) copy.types.push_back(*rule.add_type);
    if (rule.keep_name) copy.card_name = own.card_name;
    if (rule.keep_stats) {
        copy.power = own.power;
        copy.toughness = own.toughness;
    }
    if (rule.add_own_subtypes)
        for (const auto& subtype : own.subtypes)
            if (!copy.has_subtype(subtype)) copy.subtypes.push_back(subtype);
    return std::make_shared<const card>(std::move(copy));
}

// Lane V: the moving card's "as this enters, choose ..." (rule 614.12), judged as it would enter:
// as a copy, or with its back face up, if it enters that way.
const card::entry_choice_rule* entry_rule(const Battle& b, const planned_zone_move& plan) {
    if (plan.move.destination.area != zone::battlefield || plan.move.destination.face_down) return nullptr;
    const auto from = engine_detail::locate_card(b, plan.move.object_id);
    if (!from) return nullptr;
    const card* entering = plan.move.destination.copy_of ? plan.move.destination.copy_of.get()
                                                        : &engine_detail::definition_at(b, *from);
    if (plan.move.destination.transformed && !plan.move.destination.copy_of && entering->transforms())
        entering = entering->face_card.get();
    return entering->entry_choice ? &*entering->entry_choice : nullptr;
}

std::vector<zone_replacement_option> entry_options(const Battle& b, const card::entry_choice_rule& rule) {
    std::vector<zone_replacement_option> options;
    const auto kind = zone_replacement_kind::entry_choice;
    switch (rule.kind) {
        case entry_choice_kind::player:
            for (int player = 0; player < 2; ++player)
                options.push_back({kind, player, "Player " + std::to_string(player)});
            break;
        case entry_choice_kind::basic_land_type: {
            int index = 0;
            for (const auto& name : basic_land_type_names()) options.push_back({kind, index++, name});
            break;
        }
        case entry_choice_kind::card_name: {
            int index = 0;
            for (auto& name : card_names_in_game(b, rule.name_filter)) options.push_back({kind, index++, std::move(name)});
            break;
        }
    }
    return options;
}

// The rule index of a player's turn-long replacement (no card's own rule has it).
constexpr std::size_t turn_rule_index = 1000;

bool already_applied(const planned_zone_move& plan, const replacement_source& source) {
    return std::any_of(plan.applied.begin(), plan.applied.end(), [&](const auto& item) {
        return item.object_id == source.object_id && item.rule_index == source.rule_index;
    });
}

// The replacements that modify how `object` enters the battlefield (rules 614.1c, 614.12): its
// own "enters tapped" clauses, judged as it would exist there, and statics of the permanents
// already there. `cast`: it comes from the stack. A token is never "a nontoken creature".
template<class Add>
void entering_replacements(const Battle& b, const permanent& object, bool cast, int object_id, const Add& add) {
    std::optional<permanent_characteristics> incoming;
    const auto entering = [&]() -> const permanent_characteristics& {
        if (!incoming) incoming = entering_characteristics(b, object);
        return *incoming;
    };
    const auto& card = *object.source;
    if (!card.zone_replacements.empty() && entering().printed_abilities) {
        for (std::size_t i = 0; i < card.zone_replacements.size(); ++i) {
            const auto rule = card.zone_replacements[i];
            if (rule.kind == zone_replacement_kind::enter_tapped ||
                rule.kind == zone_replacement_kind::pay_life_or_enter_tapped ||
                rule.kind == zone_replacement_kind::discard_land_or_graveyard ||
                rule.kind == zone_replacement_kind::enter_as_copy) {
                add({object_id, i + 1, rule});
            } else if ((rule.kind == zone_replacement_kind::enter_tapped_unless_two_or_fewer_other_lands ||
                        rule.kind == zone_replacement_kind::enter_tapped_unless_first_three_turns ||
                        rule.kind == zone_replacement_kind::enter_tapped_unless_control_basic ||
                        rule.kind == zone_replacement_kind::enter_tapped_unless_control_subtype) &&
                       condition_requires_tapped(b, rule, object.controller)) {
                add({object_id, i + 1, rule});
            }
        }
    }
    for (const auto& player : b.players) {
        for (const auto& source : player.battlefield) {
            for (std::size_t i = 0; i < source.source->zone_replacements.size(); ++i) {
                const auto rule = source.source->zone_replacements[i];
                const bool matches =
                    rule.kind == zone_replacement_kind::permanents_enter_tapped ||
                    (rule.kind == zone_replacement_kind::exile_uncast_creature && !cast && !card.token &&
                     entering().has_type(card_type::creature));
                if (matches && has_printed_abilities(b, source)) add({source.id, i + 1, rule});
            }
        }
    }
}

std::vector<replacement_source> applicable(const Battle& b, const planned_zone_move& plan,
                                           zone_location from) {
    std::vector<replacement_source> result;
    const auto add = [&](replacement_source source) {
        if (!already_applied(plan, source)) result.push_back(source);
    };
    const zone to = plan.move.destination.area;
    if (from.area == zone::stack && to != zone::exile &&
        b.priority.stack[from.index].exile_on_leave_stack) {
        add({plan.move.object_id, 0, {zone_replacement_kind::exile_spell_on_exit}});
    }
    if (to != zone::battlefield && to != zone::graveyard) return result;

    if (to == zone::battlefield) {
        const auto& card = engine_detail::definition_at(b, from);
        const auto controller = entry_controller(plan);
        // Use a prospective object ID. Effects on an earlier incarnation
        // do not follow the card onto the battlefield.
        const permanent object{{plan.move.destination.face_down ? engine_detail::face_down_creature() : card_ref{card}, 0,
                                engine_detail::identity_at(b, from)}, controller};
        entering_replacements(b, object, from.area == zone::stack, plan.move.object_id, add);
        return result;
    }
    // The card's own "if this would be put into a graveyard from anywhere, ... shuffle it into its
    // owner's library instead", wherever it is. On the battlefield it needs its abilities.
    const auto& moving = engine_detail::definition_at(b, from);
    for (std::size_t i = 0; i < moving.zone_replacements.size(); ++i) {
        const auto rule = moving.zone_replacements[i];
        if (rule.kind == zone_replacement_kind::shuffle_into_library_instead &&
            (from.area != zone::battlefield ||
             has_printed_abilities(b, b.players[from.player].battlefield[from.index])))
            add({plan.move.object_id, i + 1, rule});
    }
    // "If that creature would die this turn, exile it instead": that object, still a creature.
    if (from.area == zone::battlefield) {
        const auto& dying = b.players[from.player].battlefield[from.index];
        if (std::count(b.exile_if_dies.begin(), b.exile_if_dies.end(), dying.id) &&
            current_has_type(b, dying, card_type::creature))
            add({plan.move.object_id, 0, {zone_replacement_kind::exile_if_dies}});
        // Lane Y: a finality counter (rule 122.1h): exiled instead, whatever kind of permanent it is.
        else if (dying.counter_count("finality") > 0)
            add({plan.move.object_id, 0, {zone_replacement_kind::exile_if_dies}});
    }
    for (const auto& player : b.players) {
        for (const auto& source : player.battlefield) {
            for (std::size_t i = 0; i < source.source->zone_replacements.size(); ++i) {
                const auto rule = source.source->zone_replacements[i];
                if (rule.kind == zone_replacement_kind::exile_opponents_graveyard_cards &&
                    plan.owner != source.controller && has_printed_abilities(b, source))
                    add({source.id, i + 1, rule});
            }
        }
    }
    // "If a card would be put into your graveyard from anywhere this turn, exile that card instead"
    // (a token isn't a card). Not offered when another replacement already exiles it: the result
    // is the same, so there is nothing to choose.
    const bool exiled_anyway = std::any_of(result.begin(), result.end(), [](const replacement_source& each) {
        return each.rule.kind != zone_replacement_kind::shuffle_into_library_instead;
    });
    if (!moving.token && !exiled_anyway && b.players[plan.owner].graveyard_exile_turn == b.turn_number)
        add({plan.move.object_id, turn_rule_index, {zone_replacement_kind::exile_instead_of_graveyard}});
    return result;
}

void apply(Battle& b, planned_zone_move& plan, const replacement_source& source) {
    plan.applied.push_back(source);
    switch (source.rule.kind) {
        case zone_replacement_kind::enter_tapped:
        case zone_replacement_kind::enter_tapped_unless_two_or_fewer_other_lands:
        case zone_replacement_kind::enter_tapped_unless_first_three_turns:
        case zone_replacement_kind::enter_tapped_unless_control_basic:
        case zone_replacement_kind::enter_tapped_unless_control_subtype:
        case zone_replacement_kind::permanents_enter_tapped:
            plan.move.destination.enters_tapped = true;
            break;
        case zone_replacement_kind::enter_as_copy:
            // Lane S: asked of its controller (prepare), unless there is nothing it could copy.
            if (plan.move.destination.area == zone::battlefield && !copy_candidates(b, plan).empty())
                plan.payment = source;
            break;
        case zone_replacement_kind::pay_life_or_enter_tapped:
            if (life_available(b, entry_controller(plan)) >= source.rule.life) plan.payment = source;
            else plan.move.destination.enters_tapped = true;
            break;
        case zone_replacement_kind::exile_uncast_creature:
        case zone_replacement_kind::exile_opponents_graveyard_cards:
        case zone_replacement_kind::exile_spell_on_exit:
        case zone_replacement_kind::exile_if_dies:
        case zone_replacement_kind::exile_instead_of_graveyard: {
            // A sacrificed permanent is still sacrificed wherever it goes (rule 701.21a).
            const bool sacrificed = plan.move.destination.sacrificed;
            plan.move.destination = {zone::exile};
            plan.move.destination.sacrificed = sacrificed;
            if (!source.rule.counter_kind.empty()) {   // lane W: "with a void counter on it"
                plan.move.destination.counter_kind = source.rule.counter_kind;
                plan.move.destination.counters = 1;
            }
            break;
        }
        case zone_replacement_kind::shuffle_into_library_instead: {
            const bool sacrificed = plan.move.destination.sacrificed;
            plan.move.destination = {zone::library};
            plan.move.destination.shuffle = true;
            plan.move.destination.sacrificed = sacrificed;
            break;
        }
        case zone_replacement_kind::entry_choice:   // lane V: asked once the rest is settled (prepare)
            break;
        case zone_replacement_kind::discard_land_or_graveyard:
            // With no land card to discard it goes to its owner's graveyard instead of entering.
            if (!discardable_lands(b, entry_controller(plan)).empty()) plan.payment = source;
            else plan.move.destination = {zone::graveyard};
            break;
    }
}

struct unanswered_choice {
    std::size_t move;
    int player;
    zone_choice_kind kind;
    std::vector<replacement_source> options;
};

std::optional<unanswered_choice> prepare(Battle& b, std::size_t index) {
    auto& plan = b.zone_moves->moves[index];
    if (plan.complete) return std::nullopt;
    const auto from = engine_detail::locate_card(b, plan.move.object_id);
    if (!from) {
        plan.complete = true;
        return std::nullopt;
    }
    while (true) {
        if (plan.payment && plan.payment->rule.kind == zone_replacement_kind::enter_as_copy) {
            // Lane S: "you may have it enter as a copy of ...": another move in this batch may
            // have taken the last thing it could copy.
            if (!copy_candidates(b, plan).empty())
                return unanswered_choice{index, entry_controller(plan), zone_choice_kind::copy, {*plan.payment}};
            plan.payment.reset();
        } else if (plan.payment && plan.payment->rule.kind == zone_replacement_kind::discard_land_or_graveyard) {
            const int player = entry_controller(plan);
            // Another card entering in this batch may have taken the last land card.
            if (!discardable_lands(b, player).empty())
                return unanswered_choice{index, player, zone_choice_kind::discard_land, {*plan.payment}};
            plan.payment.reset();
            plan.move.destination = {zone::graveyard};
        } else if (plan.payment) {
            const int player = entry_controller(plan);
            // Another move in this batch may have reserved some of this life.
            if (life_available(b, player) >= plan.payment->rule.life)
                return unanswered_choice{index, player, zone_choice_kind::pay_life, {*plan.payment}};
            plan.payment.reset();
            plan.move.destination.enters_tapped = true;
        }
        auto options = applicable(b, plan, *from);
        if (options.empty()) {
            // Lane V: "As this enters, choose ..." is asked last, once it is known what enters
            // (a copy, a face). With no option (no nameable card), nothing is chosen.
            if (const auto* rule = entry_rule(b, plan); rule && !plan.move.destination.entry_chosen) {
                if (!entry_options(b, *rule).empty())
                    return unanswered_choice{index, entry_controller(plan), zone_choice_kind::entry_choice, {}};
                plan.move.destination.entry_chosen = true;
            }
            plan.complete = true;
            return std::nullopt;
        }
        if (options.size() > 1)
            return unanswered_choice{index, plan.affected_player, zone_choice_kind::order, std::move(options)};
        apply(b, plan, options.front());
    }
}

zone_replacement_option describe(const Battle& b, const replacement_source& source) {
    auto from = engine_detail::locate_card(b, source.object_id);
    return {source.rule.kind, source.object_id,
            from ? engine_detail::definition_at(b, *from).card_name : std::string{}};
}
}

bool engine_detail::token_enters_tapped(const Battle& b, const card_ref& definition, int controller) {
    // Each replacement a token can meet only taps it, so their order needs no choice. A token
    // can't pay life as it's created: the loader refuses pay_life_or_enter_tapped on one.
    bool tapped = false;
    const permanent object{{definition, 0, {0, controller}}, controller};
    entering_replacements(b, object, false, 0, [&](const replacement_source& source) {
        if (source.rule.kind != zone_replacement_kind::discard_land_or_graveyard &&
            source.rule.kind != zone_replacement_kind::enter_as_copy) tapped = true;
    });
    return tapped;
}

bool engine_detail::plan_zone_moves(Battle& b) {
    auto& batch = *b.zone_moves;
    std::optional<unanswered_choice> next;
    // When several objects need simultaneous replacement choices, the active
    // player makes their choices first. All moves still commit together.
    for (std::size_t i = 0; i < batch.moves.size(); ++i) {
        auto candidate = prepare(b, i);
        if (!candidate) continue;
        if (!next || (candidate->player == b.active_player && next->player != b.active_player))
            next = std::move(candidate);
        if (next->player == b.active_player) break;
    }
    if (!next) return true;

    batch.chosen_move = next->move;
    batch.choices = std::move(next->options);
    const auto moving = locate_card(b, batch.moves[batch.chosen_move].move.object_id);
    zone_replacement_choice view{b.next_zone_choice_id++, next->player, next->kind,
                                 definition_at(b, *moving).card_name, {}};
    for (const auto& option : batch.choices) view.options.push_back(describe(b, option));
    if (next->kind == zone_choice_kind::pay_life) view.life_cost = batch.choices.front().rule.life;
    if (next->kind == zone_choice_kind::discard_land) {   // the land cards that may be discarded
        view.options.clear();
        for (int id : discardable_lands(b, next->player))
            view.options.push_back({zone_replacement_kind::discard_land_or_graveyard, id,
                                    definition_at(b, *locate_card(b, id)).card_name});
    }
    if (next->kind == zone_choice_kind::copy) {   // lane S: what it may enter as a copy of
        view.options.clear();
        for (int id : copy_candidates(b, batch.moves[batch.chosen_move]))
            view.options.push_back({zone_replacement_kind::enter_as_copy, id,
                                    definition_at(b, *locate_card(b, id)).card_name});
    }
    if (next->kind == zone_choice_kind::entry_choice) {   // lane V: "as this enters, choose ..."
        const auto* rule = entry_rule(b, batch.moves[batch.chosen_move]);
        view.options = entry_options(b, *rule);
        view.entry_kind = rule->kind;
    }
    batch.choice = std::move(view);
    return false;
}

const std::vector<std::string>& basic_land_type_names() {
    static const std::vector<std::string> names{"Plains", "Island", "Swamp", "Mountain", "Forest"};
    return names;
}

std::vector<std::string> card_names_in_game(const Battle& b, const target_filter& filter) {
    std::vector<std::string> names;
    const auto add = [&](const card& whole, int owner) {
        if (whole.token) return;
        const auto consider = [&](const card& face) {
            if (filter.empty() || matches_filter(filter, card_filter_subject(face, owner), owner))
                names.push_back(face.card_name);
        };
        consider(whole);
        // Both faces of a double-faced card are card names.
        if ((whole.face == face_kind::transform || castable_back(whole.face)) && whole.face_card)
            consider(*whole.face_card);
    };
    const auto add_all = [&](const std::vector<card_instance>& cards) {
        for (const auto& each : cards) add(each.source, each.identity.owner);
    };
    for (const auto& player : b.players) {
        add_all(player.library);
        add_all(player.hand);
        add_all(player.graveyard);
        for (const auto& object : player.battlefield) {
            const card_ref& own = object.copied ? object.uncopied : object.source;
            add(object.transformed && !object.copied ? *object.whole_card : *own, object.identity.owner);
        }
    }
    add_all(b.exile);
    for (const auto& entry : b.priority.stack)
        if (entry.kind == stack_entry_kind::spell && !entry.copy && entry.physical_card)
            add(entry.uses_whole_card() ? *entry.whole_card : *entry.source, entry.physical_card->owner);
    std::sort(names.begin(), names.end());
    names.erase(std::unique(names.begin(), names.end()), names.end());
    return names;
}

int zone_choice_player(const Battle& b) {
    return b.step != turn_step::game_over && b.zone_moves && b.zone_moves->choice ?
        b.zone_moves->choice->player : -1;
}

std::optional<zone_replacement_choice> zone_choice_for(const Battle& b, int viewer) {
    if (viewer < 0 || zone_choice_player(b) != viewer) return std::nullopt;
    return b.zone_moves->choice;
}

bool choose_zone_replacement(Battle& b, int player, int request_id, int selection) {
    if (player < 0 || zone_choice_player(b) != player || selection < 0) return false;
    auto& batch = *b.zone_moves;
    auto& plan = batch.moves[batch.chosen_move];
    if (batch.choice->id != request_id) return false;
    if (batch.choice->kind == zone_choice_kind::pay_life) {
        const int amount = batch.choice->life_cost;
        if (selection > 1 || (selection == 1 && life_available(b, player) < amount)) return false;
        if (selection == 1) batch.life_reserved[player] += amount;
        else plan.move.destination.enters_tapped = true;
        plan.payment.reset();
    } else if (batch.choice->kind == zone_choice_kind::copy) {
        // Lane S: 0 enters as itself; N as a copy of the Nth listed object.
        const auto& options = batch.choice->options;
        if (static_cast<std::size_t>(selection) > options.size()) return false;
        const auto* rule = copy_rule(b, plan);
        if (selection > 0 && rule) {
            const int copied = options[static_cast<std::size_t>(selection) - 1].source_id;
            const auto from = engine_detail::locate_card(b, plan.move.object_id);
            plan.move.destination.copy_of = copy_values(b, engine_detail::definition_at(b, *from), *rule, copied);
            if (rule->exile_copied) plan.move.destination.exile_copied_card = copied;
        }
        plan.payment.reset();
    } else if (batch.choice->kind == zone_choice_kind::entry_choice) {
        // Lane V: one of the options must be chosen.
        const auto& options = batch.choice->options;
        if (static_cast<std::size_t>(selection) >= options.size()) return false;
        const auto& picked = options[static_cast<std::size_t>(selection)];
        if (batch.choice->entry_kind == entry_choice_kind::player) plan.move.destination.chosen_player = picked.source_id;
        else plan.move.destination.chosen_name = picked.source_name;
        plan.move.destination.entry_chosen = true;
        // "Look at an opponent's hand, then choose any card name": they have seen that hand.
        const auto* rule = entry_rule(b, plan);
        if (rule && rule->look_opponent_hand) {
            auto& opponent = b.players[1 - player];
            for (const auto& each : opponent.hand)
                if (std::find(opponent.hand_seen_by_opponent.begin(), opponent.hand_seen_by_opponent.end(), each.id) ==
                    opponent.hand_seen_by_opponent.end())
                    opponent.hand_seen_by_opponent.push_back(each.id);
        }
    } else if (batch.choice->kind == zone_choice_kind::discard_land) {
        const auto& lands = batch.choice->options;
        if (static_cast<std::size_t>(selection) > lands.size()) return false;
        plan.payment.reset();
        if (selection == 0) {
            plan.move.destination = {zone::graveyard};   // "If you don't, put it into its owner's graveyard"
        } else {
            // The discard happens with the move it replaces part of (`plan` is no longer valid after this).
            const int land = lands[static_cast<std::size_t>(selection) - 1].source_id;
            batch.moves.push_back({zone_move{land, {zone::graveyard}, true}, player, player, false, {}, {}});
        }
    } else {
        if (static_cast<std::size_t>(selection) >= batch.choices.size()) return false;
        apply(b, plan, batch.choices[selection]);
    }
    batch.choice.reset();
    if (engine_detail::plan_zone_moves(b)) {
        engine_detail::commit_zone_moves(b);
        engine_detail::continue_after_game_event(b);
    }
    return true;
}
