#include "battle.h"
#include "effects.h"
#include "player.h"
#include "combat.h"
#include "zones.h"
#include <algorithm>
#include <functional>
#include <stdexcept>
#include <utility>

static bool is_main_phase_of(const Battle& b, int player_index){
    return b.active_player == player_index &&
           (b.step == turn_step::main1 || b.step == turn_step::main2);
}

static bool can_cast_now(const Battle& b, int player_index, const card& c){
    if(c.has_type(card_type::instant)) return true;
    return is_main_phase_of(b, player_index) && b.priority.stack.empty();
}

static bool play_land(Battle& b, int player_index, int hand_index){
    Player& p = b.players[player_index];
    if (!is_main_phase_of(b, player_index) || !b.priority.stack.empty()) return false;
    if (p.lands_played_this_turn >= 1) return false; 

    if (!engine_detail::move_card(b, p.hand[hand_index].id, {zone::battlefield, player_index}))
        return false;
    p.lands_played_this_turn++;
    engine_detail::grant_priority(b, player_index);
    return true;
}

static bool cast_spell(Battle& b, zone_location from, const card_instance& object,
                       const std::vector<target>& targets, const std::optional<mana_pool>& allocation = std::nullopt){
    const int player_index = from.player;
    Player& p = b.players[player_index];
    const card& definition = object.source;
    const auto* permission = from.area == zone::graveyard && definition.cast_from_graveyard
        ? &*definition.cast_from_graveyard : nullptr;
    if (from.area == zone::graveyard && (!permission || object.identity.owner != player_index))
        return false;

    // check everything before changing anything
    if(definition.has_type(card_type::land) || !can_cast_now(b, player_index, definition)) return false;
    auto captured = capture_targets(b, targets_needed(definition), targets, player_index);
    if(!captured) return false;
    // The source will be on the stack by the time its targets are chosen.
    if (from.area == zone::graveyard &&
        std::any_of(captured->begin(), captured->end(), [&](const stack_target& target) {
            return target.graveyard_id == object.id;
        })) return false;
    const mana_cost& cost = permission ? permission->cost : definition.cost;
    mana_pool remaining = p.mana;
    const bool paid = allocation ? pay(remaining, cost, *allocation) : pay(remaining, cost);
    if (!paid) return false;
    if (!engine_detail::move_spell_to_stack(b, from, std::move(*captured),
                                            permission && permission->exile_on_leave_stack))
        return false;
    p.mana = remaining;
    engine_detail::grant_priority(b, player_index);
    return true; 
}

static void draw_cards(Battle& b, int player, int count){
    for (int i = 0; i < count; ++i)
        if (!engine_detail::draw_card(b, player)) return;
}

bool play_card(Battle& b, int player_index, int hand_index, const std::vector<target>& targets){

    if(player_index < 0 || priority_player(b) != player_index) return false;
    Player& p = b.players[player_index];
    if(hand_index < 0 || static_cast<std::size_t>(hand_index) >= p.hand.size()) return false; 

    if(p.hand[hand_index].source.has_type(card_type::land))
        return targets.empty() && play_land(b, player_index, hand_index);
    return cast_spell(b, {zone::hand, player_index, static_cast<std::size_t>(hand_index)}, p.hand[hand_index], targets);
}

bool cast_from_graveyard(Battle& b, int player_index, int object_id, const std::vector<target>& targets,
                         const std::optional<mana_pool>& allocation){
    if (player_index < 0 || player_index > 1 || priority_player(b) != player_index) return false;
    const auto location = engine_detail::locate_card(b, object_id);
    if (!location || location->area != zone::graveyard || location->player != player_index) return false;
    return cast_spell(b, *location, b.players[player_index].graveyard[location->index], targets, allocation);
}

static void untap_step(Battle& b){
    b.turn_number++; 
    for(permanent& c : b.players[b.active_player].battlefield){
        c.tapped = false; 
        c.summoning_sick = false; 
    }
    b.players[b.active_player].lands_played_this_turn = 0;
    b.had_attackers = false;

}

static void draw_step(Battle& b) { 
    engine_detail::draw_card(b, b.active_player);
}

// Discarding down to max_hand_size is the player's choice: see discard_to_hand_size.
static void cleanup_step(Battle& b){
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

static void upkeep_step(Battle& b){
    for (const permanent& perm : b.players[b.active_player].battlefield)
        engine_detail::collect_trigger(b, b.active_player, perm.source, effect_event::upkeep);
}

static void enter_step(Battle& b){
    b.combat_declared = false;
    switch(b.step){
        case turn_step::untap: untap_step(b); return;
        case turn_step::declare_attackers:
        case turn_step::declare_blockers: return;
        case turn_step::upkeep: upkeep_step(b); break;
        case turn_step::draw: draw_step(b); break; 
        case turn_step::combat_damage:
            b.combat_damage_dealt = false;
            engine_detail::begin_combat_damage(b);
            return;
        case turn_step::cleanup:
            if (b.players[b.active_player].hand.size() <= max_hand_size) cleanup_step(b);
            return;
        default: break;
    }
    engine_detail::grant_priority(b, b.active_player);
}

static bool is_choosing_hand(const Battle& b, int player_index){
    if(b.step != turn_step::opening_hand) return false; 
    if(player_index < 0 || player_index > 1) return false;
    if(b.players[player_index].kept_hand) return false;
    return true;
}


void advance_step(Battle& b){
    if (b.priority.resolving) return;
    const bool cleanup_complete = b.step == turn_step::cleanup &&
        b.players[b.active_player].hand.size() <= max_hand_size;
    if (b.step == turn_step::untap || (cleanup_complete && priority_player(b) < 0 &&
                                      trigger_choice_player(b) < 0))
        engine_detail::next_step(b);
}

void engine_detail::next_step(Battle& b){
    for(Player& p : b.players) p.mana = mana_pool{};

    if(b.step == turn_step::cleanup){
        if (b.cleanup_priority) {
            b.cleanup_priority = false;
            enter_step(b);
            return;
        }
        b.active_player = 1 - b.active_player; 
        b.step = turn_step::untap;
    } else if (b.step == turn_step::upkeep && b.turn_number == 1) {
        b.step = turn_step::main1;
    } else if (b.step == turn_step::declare_attackers && !b.had_attackers) {
        b.step = turn_step::end_combat;
    } else{
        if (b.step == turn_step::end_combat) end_combat_step(b);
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
        draw_cards(b, player, opening_hand_size);
    }
    b.step = turn_step::opening_hand;
}

bool tap_for_mana(Battle& b, int player_index, int permanent_index){
    if (player_index < 0 || priority_player(b) != player_index) return false;
    Player& p = b.players[player_index];

    if(permanent_index < 0 || 
        static_cast<std::size_t>(permanent_index) >= p.battlefield.size()) return false;
    permanent& land = p.battlefield[permanent_index];

    if (!can_tap_as_cost(land)) return false;
    if (land.source.produces.mana_value() == 0) return false;

    land.tapped = true;
    add_mana (p.mana, land.source.produces);
    b.priority.one_pass = false;
    return true;
}

// Use the pointer right away; don't store it (removing a permanent can invalidate it).
permanent* find_permanent(Battle& b, int id){
    for(Player& p : b.players)
        for(permanent& perm: p.battlefield)
            if(perm.id == id) return &perm;

    return nullptr;
}

void mark_damage(Battle& b, const target& t, int amount, bool deathtouch) {
    if (amount <= 0 || t.player_index < 0 || t.player_index > 1 || t.stack_id != 0 || t.graveyard_id != 0) return;
    Player& p = b.players[t.player_index];
    if (t.permanent_index == -1) {
        lose_life(p, amount);   // deathtouch only matters for creatures
    } else if (t.permanent_index >= 0 && static_cast<std::size_t>(t.permanent_index) < p.battlefield.size()) {
        permanent& perm = p.battlefield[t.permanent_index];
        perm.damage_marked += amount;
        if (deathtouch) perm.hit_by_deathtouch = true;
    }
}

bool mulligan(Battle& b, int player_index){
    if(!is_choosing_hand(b, player_index)) return false;
    Player& p = b.players[player_index];
    if(p.mulligans >= opening_hand_size || p.mulligan_bottomed) return false;
    while (!p.hand.empty())
        engine_detail::move_card(b, p.hand.front().id, {zone::library});
    engine_detail::shuffle_library(b, player_index);
    draw_cards(b, player_index, opening_hand_size);
    p.mulligans += 1;
    return true;
}
bool discard_to_hand_size(Battle& b, std::vector<int> hand_indexes){
    if(b.step != turn_step::cleanup || b.cleanup_priority) return false;
    Player& p = b.players[b.active_player];
    if(p.hand.size() <= static_cast<std::size_t>(max_hand_size)) return false;   // nothing to discard
    const std::size_t extra = p.hand.size() - max_hand_size;
    if(hand_indexes.size() != extra) return false;   // must discard exactly the extra cards

    for (int index : hand_indexes) {
        if(index < 0 || static_cast<std::size_t>(index) >= p.hand.size()) return false;
    }

    for(std::size_t i = 0; i < hand_indexes.size(); ++i)
        for (std::size_t j = 0; j < i; ++j)
            if (hand_indexes[i] == hand_indexes[j]) return false; 

    std::sort(hand_indexes.begin(), hand_indexes.end(), std::greater<int>());

    for (int index : hand_indexes)
        engine_detail::move_card(b, p.hand[index].id, {zone::graveyard});
    cleanup_step(b);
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

