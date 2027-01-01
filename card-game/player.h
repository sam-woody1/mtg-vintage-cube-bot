#pragma once

#include "card_instance.h"
#include <map>
#include <optional>
#include <string>
#include <vector>
#include "mana.h"
#include "stats.h"

struct permanent : card_instance {
    int controller = -1;
    int damage_marked = 0;
    bool hit_by_deathtouch = false;
    bool tapped = false;
    bool escaped = false;
    bool summoning_sick = true;
    int entered_turn = 0;
    int timestamp = 0;
    std::map<std::string, int> counter_timestamps{};
    bool attacking = false;
    int blocking_id = -1;   
    bool blocked = false;   
    std::vector<stat_modifier> stat_modifiers{};
    int x = 0;
    bool evoked = false;
    bool dashed = false;
    bool warped = false;
    bool impending = false;
    bool unearthed = false;
    bool kicked = false;
    int mana_spent = 0;
    int noted_mana = 0;
    bool was_cast = false;
    bool monstrous = false;
    int attacked_turn = 0;
    int attack_count = 0;
    int saddled_turn = 0;
    int graveyard_cast_turn = 0;
    std::map<int, int> ability_turns{};
    std::map<std::pair<int, int>, std::pair<int, int>> limited_triggers{};
    int plus_counters_seen = 0;
    bool manifested = false;
    bool bestowed = false;
    int exerted_by = -1;
    int loyalty_turn = 0;
    int attacking_planeswalker = 0;
    bool prepared = false;
    std::shared_ptr<const card> prepare_spell{};
    bool transformed = false;
    bool creature_elsewhere = false;
    card_ref whole_card{};
    int class_level = 1;
    std::vector<int> exhausted_abilities{};
    std::vector<int> exhausted_mana_abilities{};
    std::map<int, int> mana_ability_turns{};
    int attached_to = 0;
    int enchanted_card = 0;
    bool became_aura = false;
    int returned_creature = 0;
    std::map<std::string, int> counters{};
    std::vector<int> gained_abilities{};
    std::map<int, int> gained_at{};
    bool copied = false;
    card_ref uncopied{};
    bool copy_until_end_of_turn = false;
    card_ref copy_turn_base{};
    bool copy_turn_base_copied = false;
    struct own_choices {
        std::vector<int> gained_abilities{};
        std::map<int, int> gained_at{};
        int chosen_player = -1;
        std::string chosen_name{};
    } set_aside{};
    std::vector<int> hidden_cards{};
    int chosen_player = -1;
    std::string chosen_name{};
    int counter_count(const std::string& kind) const {
        const auto found = counters.find(kind);
        return found == counters.end() ? 0 : found->second;
    }
};

struct Player {
    std::string name;

    int life = 20;
    int poison = 0;
    bool lost_life_this_turn = false;
    bool gained_life_this_turn = false;
    bool city_blessing = false;
    int experience = 0;
    int energy = 0;
    bool cant_gain_life = false;
    int graveyard_play_turn = -1;
    int graveyard_exile_turn = -1;
    bool drew_from_empty = false;

    mana_pool mana;
    std::vector<::restricted_mana> restricted_mana{};
    mana_pool combat_mana{};
    int lands_played_this_turn = 0;
    int spells_cast_this_turn = 0;
    int noncreature_spells_cast_this_turn = 0;
    int spells_cast_this_game = 0;
    int cards_drawn_this_turn = 0;
    int draw_step_draw_turn = -1;
    int turns_started = 0;
    bool no_max_hand_size = false;
    bool graveyard_retrace = false;
    int permanent_left_turn = -1;
    int card_left_graveyard_turn = -1;
    int extra_lands_this_turn = 0;
    int mulligans = 0;
    bool mulligan_bottomed = false;
    bool kept_hand = false;

    std::vector<card_instance> library;
    std::vector<card_instance> hand;
    std::vector<permanent> battlefield;
    std::vector<permanent> phased_out;
    std::vector<card_instance> graveyard;
    std::optional<card_instance> companion{};
    std::vector<int> hand_seen_by_opponent{};
    struct hand_memory {
        std::vector<std::string> names{};
        int min_remaining = 0;
    } previous_hand_seen_by_opponent{};
    std::vector<int> library_seen_by[2]{};
    int times_shuffled = 0;
    bool sorceries_as_flash = false;
    bool protection_from_everything = false;
};

void lose_life (Player& player, int amount);
void gain_life(Player& player, int amount);
void spend_combat_mana(Player& player);
struct Battle;
bool can_tap_as_cost(const Battle& b, const permanent& object);
