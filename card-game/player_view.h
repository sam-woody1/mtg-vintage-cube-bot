#pragma once

#include "battle.h"
#include "continuous_effects.h"
#include "static_abilities.h"
#include "game_actions.h"

#include <array>
#include <optional>
#include <string>
#include <vector>

// Everything one player may know about the game, and nothing else. Build observations for a model or a bot from
// this, never from Battle, which holds both hands and libraries.
//
// It is a copy: it doesn't change when the game does. Object IDs are the ones game actions use. Players are the
// engine's seats, 0 and 1, as in game actions; `viewer` says which one is looking.

struct visible_card {
    int id = 0;              // its object ID (0: a card in the opponent's hand)
    int owner = -1;
    std::string name{};      // empty: face down to the viewer, and `definition` is then a blank card
    card_ref definition{};   // what it is, as printed or copied; read its text and costs from here
};

struct visible_hand_card : visible_card {
    bool seen_by_opponent = false;   // your card, and the opponent knows you have it
};

struct visible_library_card : visible_card {
    int from_top = 0;   // 0: the top card
};

struct visible_exile_card : visible_card {
    std::vector<lent_ability> lent{};   // MTGO cube: abilities it gained while exiled (Q, Stacking the Deck)
    bool face_down = false;   // with a name: the viewer may look at it, or remembers it from the hand it came from
    std::map<std::string, int> counters{};
    int exiled_by = 0;   // the permanent it is linked to ("until this leaves the battlefield", imprint); 0: none
};

struct visible_permanent : visible_card {
    std::vector<lent_ability> lent{};   // MTGO cube: activated abilities of cards exiled with Agatha's Soul Cauldron
    int controller = -1;
    bool token = false;
    bool copied = false;       // it is a copy of something else; `real_name` is the card it is
    bool transformed = false;
    bool manifested = false;   // face down: a 2/2; its controller also gets the card itself
    std::string real_name{};
    card_ref real_definition{};
    // As every effect leaves it now.
    permanent_characteristics now{};
    int damage = 0;
    bool tapped = false;
    bool summoning_sick = false;
    std::map<std::string, int> counters{};
    int attached_to = 0;
    int enchanted_card = 0;
    bool attacking = false;
    int attacking_planeswalker = 0;   // while attacking: the planeswalker (0: the player)
    int blocking = 0;                 // the attacker it blocks (0: none)
    bool blocked = false;
    int x = 0;
    bool kicked = false, evoked = false, dashed = false, warped = false, escaped = false;
    bool monstrous = false, prepared = false, bestowed = false, saddled = false;
    bool impending = false, unearthed = false;
    bool attacked_this_turn = false, loyalty_used = false;
    int class_level = 1;
    int exerted_by = -1;               // it won't untap in this player's next untap step
    std::vector<int> used_abilities{};        // exhausted for good, or used this turn if once each turn
    std::vector<int> used_mana_abilities{};
    int chosen_player = -1;
    std::string chosen_name{};
    int noted_mana = 0;                // the mana type it noted (1-6: W U B R G C; 0: none)
    int entered_turn = 0;
};

struct visible_stack_entry {
    int id = 0;
    stack_entry_kind kind = stack_entry_kind::spell;
    int controller = -1;
    std::string name{};
    card_ref definition{};
    effect_event event{};
    int ability_index = 0;
    int source_object_id = 0;
    std::vector<stack_target> targets{};
    std::vector<int> division{};
    std::vector<int> modes{};
    int x = 0;
    bool kicked = false, evoked = false, dashed = false, warped = false, escaped = false;
    bool copy = false, bought_back = false, uncounterable = false;
    bool cast_from_exile = false, impending = false;
    int amount = 0;     // a trigger: how much its event was about
    int storm_count = 0, replicate = 0;
};

struct visible_player {
    int life = 0, poison = 0, energy = 0, experience = 0;
    bool city_blessing = false, monarch = false;
    mana_pool mana{};
    mana_pool combat_mana{};   // the part of it that lasts until end of combat
    std::vector<restricted_mana> restricted{};
    int hand_size = 0, library_size = 0;
    // Your own hand in full. The opponent's: only the cards you are sure are there, by name and without IDs (a
    // choice from that hand lists its cards with theirs: player_view::hand_choice).
    std::vector<visible_hand_card> hand{};
    std::optional<visible_card> companion{};   // outside the game: its owner may pay {3} for it once
    std::vector<visible_library_card> known_library{};   // the cards whose place you know, from the top
    std::vector<visible_card> graveyard{};               // the last one is on top
    std::vector<visible_permanent> battlefield{};
    std::vector<visible_permanent> phased_out{};   // they don't exist until this player's next untap step
    int lands_played = 0, spells_cast = 0, noncreature_spells_cast = 0, cards_drawn = 0;   // this turn
    int spells_cast_this_game = 0, turns_started = 0, mulligans = 0;
    bool kept_hand = false;
    bool gained_life_this_turn = false, lost_life_this_turn = false, permanent_left_this_turn = false;
    bool cant_gain_life = false, no_max_hand_size = false, protection_from_everything = false;
    bool plays_from_graveyard = false, graveyard_is_exiled = false, graveyard_retrace = false;
    bool sorceries_as_flash = false;
};

struct player_view {
    int viewer = 0;
    int turn_number = 0;
    int active_player = 0;
    turn_step step = turn_step::untap;
    int winner = -1;
    Battle::day_night time_of_day = Battle::day_night::neither;
    std::array<visible_player, 2> players{};
    std::vector<visible_exile_card> exile{};
    std::vector<visible_stack_entry> stack{};     // the last one resolves first
    std::vector<visible_stack_entry> waiting{};   // triggers not on the stack yet
    // The names of your cards you can't place: your library and your cards face down to you, sorted. Your own deck
    // list tells you as much; how many copies of each is all there is to it.
    std::vector<std::string> unplaced{};

    // Effects that last a while. All of them are public.
    std::vector<temporary_cast_permission> cast_permissions{};
    std::vector<continuous_effect> continuous_effects{};
    std::vector<delayed_trigger> delayed_triggers{};
    std::vector<turn_trigger> turn_triggers{};
    std::vector<turn_trigger> emblems{};
    std::vector<int> extra_turns{};
    int extra_combats = 0;
    std::vector<combat_restriction> combat_restrictions{};
    std::vector<int> exile_if_dies{};
    std::vector<int> damage_by_toughness{};
    std::vector<int> must_attack_player{};
    std::vector<engine_detail::prevention_effect> damage_prevention{};
    std::vector<engine_detail::timed_draw_rule> timed_draw_rules{};
    bool damage_unpreventable = false;
    Battle::damage_step combat_damage_step = Battle::damage_step::only;

    // The choice being made. What the opponent is asked can depend on their hand, so `decision` is set only when
    // it is yours, and so are the details. Request IDs are left out (0): they count questions the opponent was asked.
    // Answer with one of legal_game_actions.
    int deciding = -1;   // whose choice it is (-1: nobody's)
    std::optional<decision_kind> decision{};
    std::vector<int> picked{};   // chosen so far by a resolving effect: public ones, and your own
    std::vector<int> pile{};     // the first of two piles, once a player has made them
    std::optional<zone_replacement_choice> zone_choice{};
    std::optional<event_choice> event{};
    std::optional<library_look_view> look{};
    std::optional<library_search_view> search{};
    std::optional<hand_choice_view> hand_choice{};
    std::optional<permanent_choice_view> permanents{};
    std::optional<optional_choice_view> optional{};
    std::optional<mana_payment_view> payment{};
    std::optional<color_choice_view> color{};
    std::optional<copy_targets_view> copy{};
};

// Throws std::out_of_range unless `viewer` is 0 or 1.
player_view view_for(const Battle& b, int viewer);

// The whole view as text, always in the same order: two equal texts mean the player can't tell the games apart.
// For logs and tests; keywords, types and steps are the engine's numbers.
std::string format_player_view(const player_view& view);
