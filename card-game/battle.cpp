#include "battle.h"
#include "static_abilities.h"
#include "effects.h"
#include "player.h"
#include "combat.h"
#include "continuous_effects.h"
#include "mana_abilities.h"
#include "sacrifice_costs.h"
#include "triggers.h"
#include "zones.h"
#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

static bool is_main_phase_of(const Battle& b, int player_index){
    return b.active_player == player_index &&
           (b.step == turn_step::main1 || b.step == turn_step::main2);
}

bool engine_detail::sorcery_timing(const Battle& b, int player) {
    return is_main_phase_of(b, player) && b.priority.stack.empty();
}

static bool can_cast_now(const Battle& b, int player_index, const card& c){
    if (c.has_type(card_type::instant) || c.has_keyword(keyword::flash)) return true;
    return engine_detail::sorcery_timing(b, player_index);
}

static bool play_land(Battle& b, int player_index, int hand_index){
    Player& p = b.players[player_index];
    if (!is_main_phase_of(b, player_index) || !b.priority.stack.empty()) return false;
    if (p.lands_played_this_turn >= land_plays_allowed(b, player_index)) return false;

    const card_ref land = p.hand[hand_index].source;
    if (!engine_detail::request_card_move(b, p.hand[hand_index].id, {zone::battlefield, player_index}))
        return false;
    p.lands_played_this_turn++;
    engine_detail::game_event played{trigger_event::plays_land, 0, player_index};
    played.nth_this_turn = p.lands_played_this_turn;
    played.object = card_filter_subject(land, player_index);
    engine_detail::raise_event(b, played);
    engine_detail::grant_priority(b, player_index);
    return true;
}

namespace {
bool may_spend_on(mana_restriction restriction, const card& spell) {
    switch (restriction) {
        case mana_restriction::none: return true;
        case mana_restriction::artifact_spells: return spell.has_type(card_type::artifact);
        case mana_restriction::legendary_spells_uncounterable: return spell.has_supertype(card_supertype::legendary);
    }
    return false;
}

int* pool_slots(mana_pool& pool, int index) {
    int* slots[] = {&pool.white, &pool.blue, &pool.black, &pool.red, &pool.green, &pool.colorless};
    return slots[index];
}

// How a spell's cost is paid: the player's pools after payment and the life to pay.
struct spell_payment {
    mana_pool mana;
    std::vector<restricted_mana> restricted;
    int life = 0;
    bool uncounterable = false;
};

// Restricted mana the spell may use is spent before unrestricted mana of the same color,
// since it is good for nothing else.
std::optional<spell_payment> plan_spell_payment(const Player& p, const card& spell, const mana_cost& cost,
                                                const cost_choice& choice,
                                                const std::optional<mana_pool>& allocation) {
    mana_pool combined = p.mana;
    for (const auto& extra : p.restricted_mana)
        if (may_spend_on(extra.restriction, spell)) {
            mana_pool copy = extra.mana;
            for (int i = 0; i < 6; ++i) *pool_slots(combined, i) += *pool_slots(copy, i);
        }
    // "Pay X life": X is chosen as the spell is cast and paid with the other costs; a player can
    // pay only as much life as they have (rule 119.4).
    cost_choice mana_choice = choice;
    int x_life = 0;
    if (spell.x_life_cost) {
        if (choice.x < 0) return std::nullopt;   // paying more life than you have fails below
        x_life = choice.x;
        mana_choice.x = 0;
    }
    const auto chosen = choose_payment(combined, p.life - x_life, cost, mana_choice, allocation);
    if (!chosen) return std::nullopt;
    mana_pool after = combined;
    if (!(allocation ? pay(after, chosen->mana, *allocation) : pay(after, chosen->mana))) return std::nullopt;

    spell_payment result{p.mana, p.restricted_mana, chosen->life + x_life};
    for (int i = 0; i < 6; ++i) {
        int used = *pool_slots(combined, i) - *pool_slots(after, i);
        for (auto& extra : result.restricted) {
            if (used == 0) break;
            if (!may_spend_on(extra.restriction, spell)) continue;
            int& have = *pool_slots(extra.mana, i);
            const int spent = std::min(have, used);
            if (spent > 0 && extra.restriction == mana_restriction::legendary_spells_uncounterable)
                result.uncounterable = true;
            have -= spent;
            used -= spent;
        }
        *pool_slots(result.mana, i) -= used;
    }
    result.restricted.erase(std::remove_if(result.restricted.begin(), result.restricted.end(),
                                           [](const restricted_mana& extra) { return extra.mana.total() == 0; }),
                            result.restricted.end());
    return result;
}
}

// Whether an alternative cost's condition lets the player use it now.
static bool cost_option_allowed(const Battle& b, int player, const cost_option& option) {
    switch (option.condition) {
        case cost_option_condition::none: return true;
        case cost_option_condition::not_your_turn: return b.active_player != player;
        case cost_option_condition::your_turn: return b.active_player == player;
        case cost_option_condition::control:
            return std::any_of(b.players[player].battlefield.begin(), b.players[player].battlefield.end(),
                               [&](const permanent& each) {
                                   return matches_filter(option.condition_filter, permanent_filter_subject(b, each),
                                                         player);
                               });
    }
    return false;
}

// The cards and permanents an alternative cost moves: exactly as many as it asks for, each
// different, none of them the spell, and each matching its filter.
static bool cost_moves_fit(const Battle& b, int player, int spell_id, const cost_option* option,
                           const cost_choice& choice) {
    const int pitch = option ? option->exile_from_hand : 0;
    const int returns = option ? option->return_to_hand : 0;
    if (static_cast<int>(choice.pitch_ids.size()) != pitch || static_cast<int>(choice.return_ids.size()) != returns)
        return false;
    std::vector<int> seen;
    for (int id : choice.pitch_ids) {
        const auto& hand = b.players[player].hand;
        const auto found = std::find_if(hand.begin(), hand.end(), [id](const card_instance& each) { return each.id == id; });
        if (id == spell_id || found == hand.end() || std::count(seen.begin(), seen.end(), id) ||
            !matches_filter(option->exile_filter, card_filter_subject(found->source, player), player))
            return false;
        seen.push_back(id);
    }
    for (int id : choice.return_ids) {
        const permanent* object = find_permanent(b, id);
        if (!object || object->controller != player || std::count(seen.begin(), seen.end(), id) ||
            std::count(choice.sacrifice_ids.begin(), choice.sacrifice_ids.end(), id) ||
            !matches_filter(option->return_filter, permanent_filter_subject(b, *object), player))
            return false;
        seen.push_back(id);
    }
    return true;
}

// A modal spell's chosen modes in printed order (rule 700.2), or nothing if the choice isn't
// allowed. A spell that isn't modal chooses none.
static std::optional<std::vector<int>> chosen_modes(const card& definition, const cost_choice& choice) {
    if (!definition.modes) {
        if (!choice.modes.empty()) return std::nullopt;
        return std::vector<int>{};
    }
    const auto& rule = *definition.modes;
    auto modes = choice.modes;
    const int chosen = static_cast<int>(modes.size());
    if (chosen < rule.choose_min || chosen > rule.choose_max) return std::nullopt;
    std::sort(modes.begin(), modes.end());
    for (std::size_t i = 0; i < modes.size(); ++i) {
        if (modes[i] < 1 || modes[i] > rule.count) return std::nullopt;
        if (!rule.repeatable && i > 0 && modes[i] == modes[i - 1]) return std::nullopt;
    }
    return modes;
}

// Escalate's discards: the right number of distinct cards from the hand, other than the spell and
// the cards exiled to pay for it.
static bool discards_fit(const Battle& b, int player, int spell_id, const card& definition, int modes,
                         const cost_choice& choice) {
    const int wanted = definition.modes ? definition.modes->escalate_discard * std::max(0, modes - 1) : 0;
    if (static_cast<int>(choice.discard_ids.size()) != wanted) return false;
    const auto& hand = b.players[player].hand;
    std::vector<int> seen;
    for (int id : choice.discard_ids) {
        const bool in_hand = std::any_of(hand.begin(), hand.end(), [id](const card_instance& each) { return each.id == id; });
        if (id == spell_id || !in_hand || std::count(seen.begin(), seen.end(), id) ||
            std::count(choice.pitch_ids.begin(), choice.pitch_ids.end(), id))
            return false;
        seen.push_back(id);
    }
    return true;
}

// How a spell is cast besides from its card: as an adventure (the card is `whole_card`), or as a
// copy of a prepared permanent's prepare spell (`prepared_id`: that permanent).
struct cast_form {
    const card_ref* whole_card = nullptr;
    int prepared_id = 0;
    bool back_face = false;   // whole_card is a modal double-faced card cast as its back face
};

// `alternatives`: whether an alternative or evoke cost may replace `cost` (only when casting a
// card from hand for its own mana cost; rule 118.9a allows one alternative cost per spell).
static bool cast_spell(Battle& b, int player_index, zone_location from, const card_instance& object,
                       const mana_cost& cost, bool exile_on_leave_stack, const std::vector<target>& targets,
                       const std::optional<mana_pool>& allocation = std::nullopt,
                       const cost_choice& choice = {}, bool alternatives = false, cast_form form = {}){
    Player& p = b.players[player_index];
    const card& definition = object.source;
    // Only play_card casts adventures and back faces.
    if ((choice.adventure || choice.back_face) && !form.whole_card) return false;

    const cost_option* option = nullptr;
    if (choice.option != 0) {
        option = definition.cost_option_at(choice.option);
        if (!alternatives || !option || option->kind == cost_option_kind::kicker ||
            !cost_option_allowed(b, player_index, *option))
            return false;
    }
    const cost_option* kicker = nullptr;
    if (choice.kicked) {
        const auto found = std::find_if(definition.cost_options.begin(), definition.cost_options.end(),
                                        [](const cost_option& each) { return each.kind == cost_option_kind::kicker; });
        if (found == definition.cost_options.end()) return false;
        kicker = &*found;
    }
    if (!cost_moves_fit(b, player_index, object.id, option, choice)) return false;
    const auto modes = chosen_modes(definition, choice);
    if (!modes || !discards_fit(b, player_index, object.id, definition, static_cast<int>(modes->size()), choice))
        return false;
    mana_cost base = option ? option->mana : cost;
    if (kicker) base += kicker->mana;

    // check everything before changing anything
    if(definition.has_type(card_type::land) || !can_cast_now(b, player_index, definition)) return false;
    auto captured = capture_targets(b, targets_needed(definition, effect_event::cast, 1, 0, *modes), targets,
                                    player_index);
    if(!captured) return false;
    // The source will be on the stack by the time its targets are chosen.
    if (std::any_of(captured->begin(), captured->end(), [&](const stack_target& target) {
            return target.graveyard_id == object.id || target.exile_id == object.id;
        })) return false;
    // Increases from static abilities (rule 601.2f), fixed as the spell is cast.
    const mana_cost total = adjusted_spell_cost(b, player_index, definition, base);
    const auto payment = plan_spell_payment(p, definition, total, choice, allocation);
    if (!payment) return false;
    const int option_life = option ? option->life : 0;
    if (option_life > p.life - payment->life) return false;   // rule 119.4
    // Sacrifices are paid with the other costs, after the spell is on the stack (rule 601.2h).
    const auto sacrifices = engine_detail::check_sacrifices(b, player_index, 0, definition.additional_sacrifices,
                                                           choice.sacrifice_ids);
    if (!sacrifices) return false;
    if (form.prepared_id > 0) {
        if (b.step == turn_step::game_over || b.zone_moves) return false;
        // A copy: nothing moves (rule 707.10). Casting it makes the permanent unprepared.
        b.priority.stack.push_back({stack_entry_kind::spell, player_index, object.source, effect_event::cast,
                                    std::move(*captured), 1, b.next_object_id++});
        b.priority.stack.back().copy = true;
        find_permanent(b, form.prepared_id)->prepared = false;
    } else if (!engine_detail::move_spell_to_stack(b, from, player_index, std::move(*captured), exile_on_leave_stack)) {
        return false;
    }
    auto& entry = b.priority.stack.back();
    if (form.whole_card) {
        entry.adventure = !form.back_face;
        entry.back_face = form.back_face;
        entry.whole_card = *form.whole_card;
        entry.source = object.source;   // on the stack it has only that face's characteristics
    }
    entry.x = base.x_count > 0 || definition.x_life_cost ? choice.x : 0;
    entry.uncounterable = payment->uncounterable;
    entry.kicked = kicker != nullptr;
    entry.evoked = option && option->kind == cost_option_kind::evoke;
    entry.alternative = option && option->kind == cost_option_kind::alternative;
    entry.modes = *modes;
    p.mana = payment->mana;
    p.restricted_mana = payment->restricted;
    if (payment->life + option_life > 0) lose_life(p, payment->life + option_life);
    // The costs that move objects are paid together (rule 601.2h).
    std::vector<zone_move> moves;
    for (int id : *sacrifices) moves.push_back({id, engine_detail::sacrifice_destination()});
    for (int id : choice.pitch_ids) moves.push_back({id, {zone::exile}});
    for (int id : choice.return_ids) moves.push_back({id, {zone::hand}});
    for (int id : choice.discard_ids) moves.push_back({id, {zone::graveyard}, true});   // discarded
    if (!moves.empty()) engine_detail::move_cards_simultaneously(b, moves);
    // The spell becomes cast once its costs are paid (rule 601.2i).
    engine_detail::game_event cast{trigger_event::cast, entry.id, player_index, {}, trigger_zone::stack};
    cast.object = card_filter_subject(entry.source, player_index, entry.x);
    cast.nth_this_turn = ++p.spells_cast_this_turn;
    engine_detail::raise_event(b, cast);
    engine_detail::raise_targeting_events(b, entry);
    engine_detail::grant_priority(b, player_index);
    return true; 
}

static void draw_opening_hand(Battle& b, int player, int count){
    for (int i = 0; i < count; ++i)
        if (!engine_detail::draw_card(b, player)) return;
}

bool play_card(Battle& b, int player_index, int hand_index, const std::vector<target>& targets,
               const cost_choice& choice, const std::optional<mana_pool>& allocation){

    if(player_index < 0 || priority_player(b) != player_index) return false;
    Player& p = b.players[player_index];
    if(hand_index < 0 || static_cast<std::size_t>(hand_index) >= p.hand.size()) return false; 

    if (choice.back_face) {
        // A modal double-faced card as its back face: that face's cost and timing (rule 712.11).
        const card_ref whole = p.hand[hand_index].source;
        if (choice.adventure || whole->face != face_kind::modal || !whole->face_card) return false;
        const card_instance face{card_ref{whole->face_card}, p.hand[hand_index].id, p.hand[hand_index].identity};
        cast_form form{&whole, 0, true};
        return cast_spell(b, player_index, {zone::hand, player_index, static_cast<std::size_t>(hand_index)},
                          face, face.source->cost, false, targets, allocation, choice, true, form);
    }
    if (choice.adventure) {
        // The adventure's characteristics, cost and timing (rule 715.3).
        // Copies: the hand card is gone once the spell is on the stack.
        const card_ref whole = p.hand[hand_index].source;
        if (whole->face != face_kind::adventure || !whole->face_card) return false;
        const card_instance adventure{card_ref{whole->face_card}, p.hand[hand_index].id, p.hand[hand_index].identity};
        return cast_spell(b, player_index, {zone::hand, player_index, static_cast<std::size_t>(hand_index)},
                          adventure, adventure.source->cost, false, targets, allocation, choice, true, {&whole, 0});
    }
    if(p.hand[hand_index].source->has_type(card_type::land))
        return targets.empty() && !allocation && choice.x == 0 && choice.hybrid.empty() &&
               choice.phyrexian_life.empty() && choice.option == 0 && !choice.kicked && choice.pitch_ids.empty() &&
               choice.return_ids.empty() && choice.modes.empty() && choice.discard_ids.empty() && play_land(b, player_index, hand_index);
    const auto& object = p.hand[hand_index];
    return cast_spell(b, player_index, {zone::hand, player_index, static_cast<std::size_t>(hand_index)},
                      object, object.source->cost, false, targets, allocation, choice, true);
}

bool cast_from_graveyard(Battle& b, int player_index, int object_id, const std::vector<target>& targets,
                         const std::optional<mana_pool>& allocation, const cost_choice& choice){
    if (player_index < 0 || player_index > 1 || priority_player(b) != player_index) return false;
    const auto location = engine_detail::locate_card(b, object_id);
    if (!location || location->area != zone::graveyard || location->player != player_index) return false;
    const auto& object = b.players[player_index].graveyard[location->index];
    const auto& permission = object.source->cast_from_graveyard;
    if (!permission || object.identity.owner != player_index) return false;
    return cast_spell(b, player_index, *location, object, permission->cost, permission->exile_on_leave_stack,
                      targets, allocation, choice);
}

bool cast_with_permission(Battle& b, int player, int object_id, const std::vector<target>& targets,
                          const std::optional<mana_pool>& allocation, int permission_id,
                          const cost_choice& choice) {
    if (player < 0 || player > 1 || priority_player(b) != player || permission_id < 0) return false;
    const auto options = temporary_cast_options(b, player, object_id);
    if (options.empty()) return false;
    const auto location = engine_detail::locate_card(b, object_id);
    const auto* object = location ? engine_detail::spell_cast_card_at(b, *location) : nullptr;
    if (!object) return false;
    for (const auto& option : options) {
        if (permission_id != 0 && permission_id != option.id) continue;
        const mana_cost& cost = option.alternate_cost ? *option.alternate_cost : object->source->cost;
        if (cast_spell(b, player, *location, *object, cost, option.exile_on_leave_stack, targets, allocation, choice))
            return true;
    }
    return false;
}

bool cast_prepared(Battle& b, int player, int permanent_id, const std::vector<target>& targets,
                   const std::optional<mana_pool>& allocation, const cost_choice& choice) {
    if (player < 0 || player > 1 || priority_player(b) != player) return false;
    const permanent* source = find_permanent(b, permanent_id);
    if (!source || source->controller != player || !source->prepared ||
        source->source->face != face_kind::prepare || !source->source->face_card) return false;
    // The copy is no card: id -1 matches no object its costs or targets could name.
    const card_instance spell{card_ref{source->source->face_card}, -1, {}};
    return cast_spell(b, player, {zone::battlefield, player, 0}, spell, spell.source->cost, false, targets,
                      allocation, choice, false, {nullptr, permanent_id});
}

static void untap_step(Battle& b){
    b.turn_number++; 
    b.players[b.active_player].turns_started++;
    expire_until_turn_of(b, b.active_player);   // "until your next turn" ends as it begins
    for(permanent& c : b.players[b.active_player].battlefield){
        if (untaps_during_untap(b, c) && c.tapped) engine_detail::untap_permanent(c);
        c.summoning_sick = false; 
    }
    b.players[b.active_player].lands_played_this_turn = 0;
    for (Player& each : b.players) each.spells_cast_this_turn = each.cards_drawn_this_turn = 0;
    b.had_attackers = false;

}

static void draw_step(Battle& b) { 
    engine_detail::draw_cards(b, b.active_player, 1);
}

// Discarding down to max_hand_size is the player's choice: see discard_to_hand_size.
void engine_detail::complete_cleanup(Battle& b){
    engine_detail::expire_cast_permissions(b);
    expire_continuous_effects(b);
    b.damage_prevention.clear();
    b.timed_draw_rules.clear();
    // A granted trigger lasts this turn, unless it lasts until its controller's next turn.
    b.turn_triggers.erase(std::remove_if(b.turn_triggers.begin(), b.turn_triggers.end(),
                                         [](const turn_trigger& each) { return each.until_turn_of < 0; }),
                          b.turn_triggers.end());
    for (Player& pl : b.players)
        for(permanent& c : pl.battlefield){
            c.damage_marked = 0;
            c.hit_by_deathtouch = false;
            expire_stat_modifiers(c);
        }
    const bool changed = check_state_based_actions(b);
    if (b.step != turn_step::game_over && (changed || !b.priority.pending.empty())) {
        b.cleanup_priority = true;
        engine_detail::grant_priority(b, b.active_player);
    }
}

// "At the beginning of ..." triggers trigger as the step begins, after its turn-based actions.
static void raise_step_begins(Battle& b) {
    std::optional<trigger_step> step;
    switch (b.step) {
        case turn_step::upkeep: step = trigger_step::upkeep; break;
        case turn_step::draw: step = trigger_step::draw; break;
        case turn_step::main1: step = trigger_step::main1; break;
        case turn_step::begin_combat: step = trigger_step::begin_combat; break;
        case turn_step::main2: step = trigger_step::main2; break;
        case turn_step::end: step = trigger_step::end; break;
        default: return;
    }
    engine_detail::game_event event{trigger_event::step_begins, 0, b.active_player};
    event.step = step;
    engine_detail::raise_event(b, event);
    engine_detail::fire_delayed_triggers(b, *step);
}

static void enter_step(Battle& b){
    b.combat_declared = false;
    switch(b.step){
        case turn_step::untap: untap_step(b); return;
        case turn_step::declare_attackers:
        case turn_step::declare_blockers: return;
        case turn_step::draw: draw_step(b); break;
        case turn_step::combat_damage:
            b.combat_damage_dealt = false;
            engine_detail::begin_combat_damage_step(b);
            engine_detail::begin_combat_damage(b);
            return;
        case turn_step::cleanup:
            if (b.players[b.active_player].hand.size() <= hand_size_limit(b, b.active_player))
                engine_detail::complete_cleanup(b);
            return;
        default: break;
    }
    raise_step_begins(b);
    engine_detail::grant_priority(b, b.active_player);
}

static bool is_choosing_hand(const Battle& b, int player_index){
    if(b.step != turn_step::opening_hand) return false; 
    if(player_index < 0 || player_index > 1) return false;
    if(b.players[player_index].kept_hand) return false;
    return true;
}


void advance_step(Battle& b){
    if (b.priority.resolving || engine_detail::pending_game_event(b)) return;
    const bool cleanup_complete = b.step == turn_step::cleanup &&
        b.players[b.active_player].hand.size() <= hand_size_limit(b, b.active_player);
    if (b.step == turn_step::untap || (cleanup_complete && priority_player(b) < 0 &&
                                      trigger_choice_player(b) < 0))
        engine_detail::next_step(b);
}

void engine_detail::next_step(Battle& b){
    for(Player& p : b.players) {
        p.mana = mana_pool{};
        p.restricted_mana.clear();
    }

    if(b.step == turn_step::cleanup){
        if (b.cleanup_priority) {
            b.cleanup_priority = false;
            enter_step(b);
            return;
        }
        if (!b.extra_turns.empty()) {   // extra turns come directly after this one (rule 500.7)
            if (b.resume_player < 0) b.resume_player = 1 - b.active_player;
            b.active_player = b.extra_turns.back();
            b.extra_turns.pop_back();
        } else if (b.resume_player >= 0) {   // then the usual order resumes
            b.active_player = b.resume_player;
            b.resume_player = -1;
        } else {
            b.active_player = 1 - b.active_player;
        }
        b.step = turn_step::untap;
    } else if (b.step == turn_step::upkeep && b.turn_number == 1) {
        b.step = turn_step::main1;
    } else if (b.step == turn_step::declare_attackers && !b.had_attackers) {
        b.step = turn_step::end_combat;
    } else if (b.step == turn_step::combat_damage && b.combat_damage_step == Battle::damage_step::first_strike) {
        b.combat_damage_step = Battle::damage_step::regular;   // the second combat damage step
    } else{
        if (b.step == turn_step::end_combat) end_combat_step(b);
        if (b.step == turn_step::combat_damage) b.combat_damage_step = Battle::damage_step::only;
        b.step = static_cast<turn_step>(static_cast<int>(b.step) + 1);
    }
    
    enter_step(b);
}

void start_battle(Battle& b, std::vector<card> deck0, std::vector<card> deck1, unsigned seed,
                  int starting_player){
    if (starting_player < 0 || starting_player > 1) throw std::invalid_argument("Invalid starting player");
    if (deck0.size() < opening_hand_size || deck1.size() < opening_hand_size)
        throw std::invalid_argument("Each deck must have enough cards to draw an opening hand");
    b = Battle{};
    b.active_player = starting_player;
    b.rng.seed(seed);
    std::vector<card>* decks[2] = {&deck0, &deck1};
    for (int player = 0; player < 2; ++player) {
        auto& state = b.players[player];
        state.library.reserve(decks[player]->size());
        for (card& definition : *decks[player])
            state.library.push_back(engine_detail::make_card_instance(b, player, std::move(definition)));
        engine_detail::shuffle_library(b, player);
        draw_opening_hand(b, player, opening_hand_size);
    }
    b.step = turn_step::opening_hand;
}

// Shorthand for the built-in ability when it has a single output, such as a basic land.
bool tap_for_mana(Battle& b, int player_index, int permanent_index){
    if (!may_activate_mana_abilities(b, player_index)) return false;
    Player& p = b.players[player_index];
    if(permanent_index < 0 || 
        static_cast<std::size_t>(permanent_index) >= p.battlefield.size()) return false;
    const permanent& object = p.battlefield[permanent_index];
    const auto abilities = mana_abilities_of(b, object);
    if (abilities.empty() || abilities.front().index != 0 || abilities.front().options.size() != 1) return false;
    return activate_mana_ability(b, player_index, object.id, 0, 0);
}

// Use the pointer right away; don't store it (removing a permanent can invalidate it).
permanent* find_permanent(Battle& b, int id){
    return const_cast<permanent*>(find_permanent(static_cast<const Battle&>(b), id));
}

const permanent* find_permanent(const Battle& b, int id) {
    for (const Player& p : b.players)
        for (const permanent& perm : p.battlefield)
            if (perm.id == id) return &perm;
    return nullptr;
}

void mark_damage(Battle& b, const target& t, int amount, bool deathtouch) {
    const auto recipient = engine_detail::capture_damage_recipient(b, t);
    if (recipient) engine_detail::deal_damage(b, {{*recipient, amount, 0, {}, deathtouch}});
}

bool mulligan(Battle& b, int player_index){
    if(!is_choosing_hand(b, player_index)) return false;
    Player& p = b.players[player_index];
    if(p.mulligans >= opening_hand_size || p.mulligan_bottomed) return false;
    while (!p.hand.empty())
        engine_detail::move_card(b, p.hand.front().id, {zone::library});
    engine_detail::shuffle_library(b, player_index);
    draw_opening_hand(b, player_index, opening_hand_size);
    p.mulligans += 1;
    return true;
}
bool discard_to_hand_size(Battle& b, std::vector<int> hand_indexes){
    if(b.step != turn_step::cleanup || b.cleanup_priority || engine_detail::pending_game_event(b)) return false;
    Player& p = b.players[b.active_player];
    if(p.hand.size() <= hand_size_limit(b, b.active_player)) return false;   // nothing to discard
    const std::size_t extra = p.hand.size() - hand_size_limit(b, b.active_player);
    if(hand_indexes.size() != extra) return false;   // must discard exactly the extra cards

    for (int index : hand_indexes) {
        if(index < 0 || static_cast<std::size_t>(index) >= p.hand.size()) return false;
    }

    for(std::size_t i = 0; i < hand_indexes.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (hand_indexes[i] == hand_indexes[j]) return false; 

    std::sort(hand_indexes.begin(), hand_indexes.end(), std::greater<int>());

    std::vector<zone_move> moves;
    for (int index : hand_indexes) moves.push_back({p.hand[index].id, {zone::graveyard}, true});
    engine_detail::move_cards_simultaneously(b, moves);
    engine_detail::after_zone_moves(b, {engine_detail::zone_move_followup::kind::complete_cleanup});
    return true;
}

bool put_on_bottom(Battle& b, int player_index, std::vector<int> hand_indexes){
    if(!is_choosing_hand(b, player_index)) return false;
    Player& p = b.players[player_index];
    if (p.mulligan_bottomed || p.mulligans == 0) return false;
    if (hand_indexes.size() != static_cast<std::size_t>(p.mulligans)) return false; 
    for (int index : hand_indexes) {
        if(index < 0 || static_cast<std::size_t>(index) >= p.hand.size()) return false;
    }

    for(std::size_t i = 0; i < hand_indexes.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (hand_indexes[i] == hand_indexes[j]) return false; 

    std::vector<int> bottom;
    bottom.reserve(hand_indexes.size());
    for (int index : hand_indexes) bottom.push_back(p.hand[index].id);
    for (auto it = bottom.rbegin(); it != bottom.rend(); ++it)
        engine_detail::move_card(b, *it, {zone::library, -1, true});
    p.mulligan_bottomed = true;

    return true;
}

bool keep_hand(Battle& b, int player_index){
    if (!is_choosing_hand(b, player_index)) return false; 
    Player& p = b.players[player_index];
    const int required = opening_hand_size - p.mulligans;
    if(p.hand.size() != static_cast<std::size_t>(required)) return false; 
    p.kept_hand = true;
    if (b.players[0].kept_hand && b.players[1].kept_hand){
        b.step = turn_step::untap;
        enter_step(b);
    }
    return true;
}

