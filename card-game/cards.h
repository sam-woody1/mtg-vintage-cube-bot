#pragma once

#include <algorithm>
#include <optional>
#include <string>
#include <vector>

struct mana_cost {
    
    int generic_cost = 0; // anytype 

    int w_cost = 0;
    int u_cost = 0;
    int b_cost = 0;
    int r_cost = 0;
    int g_cost = 0;

    int colorless_cost = 0; //colorless mana only
    
    int mana_value () const {
        return generic_cost + w_cost + u_cost + b_cost + r_cost
            + g_cost + colorless_cost; 
    };

};

enum class effect_event {cast, enters, dies, upkeep, attacks, activated};
enum class effect_action {damage, draw, gain_life, destroy, adjust_stats, counter, exile, exile_return, change_control, search_library};
enum class target_kind {none, any, creature, player, you, opponent, each_creature, each_opponent, spell};
enum class keyword {flying, haste, trample, vigilance, deathtouch};

enum class card_type {
    creature,
    instant,
    sorcery,
    land,
    artifact,
    enchantment
};

struct effect {
    effect_event event = effect_event::cast;
    effect_action action = effect_action::damage;
    int amount = 0; 
    target_kind target = target_kind::none;
    int ability_index = 1;
    std::optional<card_type> search_type = std::nullopt;
};

enum class sacrifice_cost { none, source, creature, another_creature };

struct activated_ability {
    int index = 1;
    mana_cost mana;
    bool tap_source = false;
    sacrifice_cost sacrifice = sacrifice_cost::none;
};

struct card{
    int id = 0;

    mana_cost cost;
    std::string card_name;
    std::string rules_text;
    std::vector<card_type> types; // one or more types
    mana_cost produces;           // mana made when tapped (lands); all zero if none

    std::optional<int> power;
    std::optional<int> toughness;

    bool has_type(card_type t) const {
        return std::find(types.begin(), types.end(), t) != types.end();
    }

    // Cast and then stays on the battlefield. Lands are left out on purpose:
    // they are played, not cast.
    bool is_permanent() const {
        return has_type(card_type::creature) || has_type(card_type::artifact) ||
               has_type(card_type::enchantment);
    }

    std::vector<effect> effects;    // what the card does, in order (from card_effects)
    std::vector<activated_ability> activated_abilities{};
    std::vector<keyword> keywords;  // flying, haste... (from card_keywords)

    bool has_keyword(keyword k) const {
        return std::find(keywords.begin(), keywords.end(), k) != keywords.end();
    }
};

// Load one card by its exact name. Throws std::runtime_error if the
// database can't be opened, the card isn't found, or any card's data is invalid.
// (Loads the whole database each call: to get many cards, use load_all_cards once.)
card load_card(const std::string& database_path,
               const std::string& card_name);

// Load every card in the database, ordered by id, using one connection.
std::vector<card> load_all_cards(const std::string& database_path);

std::vector<card> load_deck(const std::string& database_path, const std::string& deck_name);
