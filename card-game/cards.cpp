#include "cards.h"
#include "sqlite3.h"
#include <algorithm>
#include <set>
#include <bitset>
#include <cctype>
#include <charconv>
#include <functional>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

struct database_closer {
    void operator()(sqlite3* db) const { sqlite3_close(db); }
};

struct statement_finalizer {
    void operator()(sqlite3_stmt* statement) const { sqlite3_finalize(statement); }
};

using database_handle  = std::unique_ptr<sqlite3, database_closer>;
using statement_handle = std::unique_ptr<sqlite3_stmt, statement_finalizer>;

static database_handle open_database(const std::string& path) {
    sqlite3* raw = nullptr;
    const int status = sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READONLY, nullptr);
    database_handle db(raw);

    if (status != SQLITE_OK) {
        const std::string reason = raw ? sqlite3_errmsg(raw) : "out of memory";
        throw std::runtime_error("Could not open " + path + ": " + reason);
    }
    return db;
}

static void check(sqlite3* db, int status) {
    if (status != SQLITE_OK) {
        throw std::runtime_error(sqlite3_errmsg(db));
    }
}

static statement_handle prepare(sqlite3* db, const std::string& sql) {
    sqlite3_stmt* raw = nullptr;
    check(db, sqlite3_prepare_v2(db, sql.c_str(), -1, &raw, nullptr));
    return statement_handle(raw);
}

static bool next_row(sqlite3* db, sqlite3_stmt* statement) {
    const int status = sqlite3_step(statement);
    if (status == SQLITE_ROW)  return true;
    if (status == SQLITE_DONE) return false;
    throw std::runtime_error(sqlite3_errmsg(db));
}

static bool has_table(sqlite3* db, const char* name) {
    auto row = prepare(db, "SELECT 1 FROM sqlite_schema WHERE type = 'table' AND name = ?;");
    check(db, sqlite3_bind_text(row.get(), 1, name, -1, SQLITE_TRANSIENT));
    return next_row(db, row.get());
}

static bool require_table(sqlite3* db, const char* name) {
    if (!has_table(db, name)) throw std::runtime_error(std::string("cards.db has no ") + name + " table");
    return true;
}

static std::string column_string(sqlite3_stmt* statement, int column) {
    const unsigned char* text = sqlite3_column_text(statement, column);
    return text ? reinterpret_cast<const char*>(text) : "";
}

static std::optional<int> column_optional_int(sqlite3_stmt* statement, int column) {
    if (sqlite3_column_type(statement, column) == SQLITE_NULL) {
        return std::nullopt;
    }
    return sqlite3_column_int(statement, column);
}

static bool read_flag(sqlite3_stmt* statement, int column, const char* label);
static int read_int_value(sqlite3_stmt* statement, int column, const char* label);

class named_row {
public:
    explicit named_row(sqlite3_stmt* statement) : statement_(statement) {
        for (int i = 0; i < sqlite3_column_count(statement); ++i) columns_.emplace(sqlite3_column_name(statement, i), i);
    }
    sqlite3_stmt* statement() const { return statement_; }
    int index(const char* name) const {
        const auto found = columns_.find(name);
        if (found == columns_.end()) throw std::logic_error(std::string("the loader reads a missing column: ") + name);
        return found->second;
    }
    bool supplied(const char* name) const { return sqlite3_column_type(statement_, index(name)) != SQLITE_NULL; }
    std::string text(const char* name) const { return column_string(statement_, index(name)); }
    int integer(const char* name) const { return read_int_value(statement_, index(name), name); }
    bool flag(const char* name) const { return read_flag(statement_, index(name), name); }

private:
    sqlite3_stmt* statement_;
    std::unordered_map<std::string, int> columns_;
};

static card_type parse_card_type(std::string_view text) {
    if (text == "Creature")    return card_type::creature;
    if (text == "Instant")     return card_type::instant;
    if (text == "Sorcery")     return card_type::sorcery;
    if (text == "Land")        return card_type::land;
    if (text == "Artifact")    return card_type::artifact;
    if (text == "Enchantment") return card_type::enchantment;
    if (text == "Planeswalker") return card_type::planeswalker;
    if (text == "Kindred")     return card_type::kindred;

    throw std::runtime_error("Unknown card type: " + std::string(text));
}

static card_supertype parse_supertype(std::string_view text) {
    if (text == "Basic") return card_supertype::basic;
    if (text == "Legendary") return card_supertype::legendary;
    if (text == "Snow") return card_supertype::snow;
    if (text == "World") return card_supertype::world;
    if (text == "Ongoing") return card_supertype::ongoing;
    throw std::runtime_error("Unknown card supertype: " + std::string(text));
}

static search_destination parse_search_destination(std::string_view text) {
    if (text == "hand") return search_destination::hand;
    if (text == "battlefield") return search_destination::battlefield;
    if (text == "library_top") return search_destination::library_top;
    if (text == "graveyard") return search_destination::graveyard;
    if (text == "exile") return search_destination::exile;
    throw std::runtime_error("Unknown search destination: " + std::string(text));
}

static std::vector<std::string> split_alternatives(const std::string& text) {
    std::vector<std::string> items;
    std::size_t start = 0;
    while (true) {
        const auto end = text.find('|', start);
        items.push_back(text.substr(start, end == std::string::npos ? std::string::npos : end - start));
        if (end == std::string::npos) return items;
        start = end + 1;
    }
}

static std::string read_subtype(sqlite3_stmt* statement, int column) {
    auto name = column_string(statement, column);
    if (name.empty() || name.find_first_not_of(" \t\r\n") != 0 ||
        name.find_last_not_of(" \t\r\n") != name.size() - 1)
        throw std::runtime_error("Subtype must be a nonempty name without surrounding whitespace");
    return name;
}

static effect_event parse_event(std::string_view text) {
    if (text == "cast")    return effect_event::cast;
    if (text == "overloaded") return effect_event::cast;
    if (text == "enters")  return effect_event::enters;
    if (text == "enters_tapped") return effect_event::enters_tapped;
    if (text == "dies")    return effect_event::dies;
    if (text == "put_into_graveyard_from_battlefield") return effect_event::put_into_graveyard_from_battlefield;
    if (text == "upkeep")  return effect_event::upkeep;
    if (text == "attacks") return effect_event::attacks;
    if (text == "activated") return effect_event::activated;
    if (text == "other_creature_dies") return effect_event::other_creature_dies;
    if (text == "other_creature_you_control_enters") return effect_event::other_creature_you_control_enters;
    if (text == "land_you_control_enters") return effect_event::land_you_control_enters;
    if (text == "triggered") return effect_event::triggered;
    if (text == "reflexive") return effect_event::reflexive;
    if (text == "delayed") return effect_event::delayed;

    throw std::runtime_error("Unknown effect event: " + std::string(text));
}

static const std::pair<const char*, effect_action> action_names[] = {
    {"damage", effect_action::damage},
    {"draw", effect_action::draw},
    {"gain_life", effect_action::gain_life},
    {"lose_life", effect_action::lose_life},
    {"destroy", effect_action::destroy},
    {"exile", effect_action::exile},
    {"adjust_stats", effect_action::adjust_stats},
    {"counter", effect_action::counter},
    {"search_library", effect_action::search_library},
    {"return_graveyard_to_battlefield", effect_action::return_graveyard_to_battlefield},
    {"return_graveyard_to_owner_battlefield", effect_action::return_graveyard_to_owner_battlefield},
    {"return_graveyard_to_hand", effect_action::return_graveyard_to_hand},
    {"exile_graveyard_card", effect_action::exile_graveyard_card},
    {"graveyard_to_library_top", effect_action::graveyard_to_library_top},
    {"graveyard_to_library_bottom", effect_action::graveyard_to_library_bottom},
    {"exile_graveyard", effect_action::exile_graveyard},
    {"graveyard_to_bottom", effect_action::graveyard_to_bottom},
    {"mill", effect_action::mill},
    {"grant_temporary_cast", effect_action::grant_temporary_cast},
    {"apply_continuous", effect_action::apply_continuous},
    {"prevent_damage", effect_action::prevent_damage},
    {"prevent_combat_damage", effect_action::prevent_combat_damage},
    {"damage_unpreventable", effect_action::damage_unpreventable},
    {"skip_next_draw", effect_action::skip_next_draw},
    {"replace_next_draw_with_life", effect_action::replace_next_draw_with_life},
    {"add_mana", effect_action::add_mana},
    {"discard_random", effect_action::discard_random},
    {"untap_source", effect_action::untap_source},
    {"source_to_library_top", effect_action::source_to_library_top},
    {"discard", effect_action::discard},
    {"discard_chosen", effect_action::discard_chosen},
    {"put_from_hand", effect_action::put_from_hand},
    {"sacrifice", effect_action::sacrifice},
    {"untap_chosen", effect_action::untap_chosen},
    {"tap_chosen_for_damage", effect_action::tap_chosen_for_damage},
    {"return_top_graveyard_creature", effect_action::return_top_graveyard_creature},
    {"attach", effect_action::attach},
    {"prepare", effect_action::prepare},
    {"transform", effect_action::transform},
    {"exile_return_transformed", effect_action::exile_return_transformed},
    {"sacrifice_it", effect_action::sacrifice_it},
    {"exile_it", effect_action::exile_it},
    {"return_it", effect_action::return_it},
    {"put_counters", effect_action::put_counters},
    {"double_counters", effect_action::double_counters},
    {"create_token", effect_action::create_token},
    {"remove_counters", effect_action::remove_counters},
    {"source_to_opponent", effect_action::source_to_opponent},
    {"cant_block", effect_action::cant_block},
    {"cant_be_blocked", effect_action::cant_be_blocked},
    {"top_to_hand", effect_action::top_to_hand},
    {"into_library", effect_action::into_library},
    {"exile_chosen", effect_action::exile_chosen},
    {"return_linked", effect_action::return_linked},
    {"schedule", effect_action::schedule},
    {"look_library_top", effect_action::look_library_top},
    {"look_random_hand", effect_action::look_random_hand},
    {"shuffle_self_into_library", effect_action::shuffle_self_into_library},
    {"exile_self", effect_action::exile_self},
    {"shuffle_hand_graveyard", effect_action::shuffle_hand_graveyard},
    {"exile_hand", effect_action::exile_hand},
    {"extra_turn", effect_action::extra_turn},
    {"grant_trigger", effect_action::grant_trigger},
    {"create_emblem", effect_action::create_emblem},
    {"reflexive_trigger", effect_action::reflexive_trigger},
    {"sacrifice_unchosen", effect_action::sacrifice_unchosen},
    {"no_maximum_hand_size", effect_action::no_maximum_hand_size},
    {"remove_counter_or_sacrifice", effect_action::remove_counter_or_sacrifice},
    {"explore", effect_action::explore},
    {"fight", effect_action::fight},
    {"sorceries_as_flash", effect_action::sorceries_as_flash},
    {"sacrifice_source", effect_action::sacrifice_source},
    {"return_to_hand", effect_action::return_to_hand},
    {"look_hand", effect_action::look_hand},
    {"discard_hand", effect_action::discard_hand},
    {"win_game", effect_action::win_game},
    {"tap", effect_action::tap},
    {"untap", effect_action::untap},
    {"tap_or_untap", effect_action::tap_or_untap},
    {"hand_to_library_top", effect_action::hand_to_library_top},
    {"exile_library_top", effect_action::exile_library_top},
    {"exile_graveyard_random", effect_action::exile_graveyard_random},
    {"copy_spell", effect_action::copy_spell},
    {"change_control", effect_action::change_control},
    {"cast_exiled", effect_action::cast_exiled},
    {"graveyard_retrace", effect_action::graveyard_retrace},
    {"top_to_bottom", effect_action::top_to_bottom},
    {"exile_library", effect_action::exile_library},
    {"shuffle_hand_into_library", effect_action::shuffle_hand_into_library},
    {"separate_piles", effect_action::separate_piles},
    {"gain_level", effect_action::gain_level},
    {"flip_coin", effect_action::flip_coin},
    {"pay_mana", effect_action::pay_mana},
    {"remove_counters_for_mana", effect_action::remove_counters_for_mana},
    {"player_protection", effect_action::player_protection},
    {"become_monarch", effect_action::become_monarch},
    {"create_linked_token", effect_action::create_linked_token},
    {"exile_return", effect_action::exile_return},
    {"return_it_from_graveyard", effect_action::return_it_from_graveyard},
    {"shuffle_it_into_library", effect_action::shuffle_it_into_library},
    {"owner_shuffles_graveyard", effect_action::owner_shuffles_graveyard},
    {"play_from_graveyard", effect_action::play_from_graveyard},
    {"exile_instead_of_graveyard", effect_action::exile_instead_of_graveyard},
    {"event_object_damage", effect_action::event_object_damage},
    {"vote_exile", effect_action::vote_exile},
    {"enchant", effect_action::enchant},
    {"return_and_attach", effect_action::return_and_attach},
    {"sacrifice_returned", effect_action::sacrifice_returned},
    {"create_token_attach", effect_action::create_token_attach},
    {"create_token_copy", effect_action::create_token_copy},
    {"exchange_control", effect_action::exchange_control},
    {"become_copy", effect_action::become_copy},
    {"emblem_grant_keyword", effect_action::emblem_grant_keyword},
    {"endure", effect_action::endure}, {"amass", effect_action::amass},
    {"spell_to_library", effect_action::spell_to_library},
    {"sacrifice_put_unless_pays", effect_action::sacrifice_put_unless_pays},
    {"get_energy", effect_action::get_energy}, {"pay_energy", effect_action::pay_energy},
    {"monstrosity", effect_action::monstrosity},
    {"no_life_gain", effect_action::no_life_gain},
    {"become_saddled", effect_action::become_saddled},
    {"cascade", effect_action::cascade},
    {"miracle", effect_action::miracle},
    {"proliferate", effect_action::proliferate},
    {"play_hidden", effect_action::play_hidden},
    {"exile_it_from_graveyard", effect_action::exile_it_from_graveyard},
    {"linked_to_battlefield", effect_action::linked_to_battlefield},
    {"linked_to_graveyard", effect_action::linked_to_graveyard},
    {"play_marked_exiled", effect_action::play_marked_exiled},
    {"shuffle_library", effect_action::shuffle_library},
    {"damage_cant_be_prevented", effect_action::damage_cant_be_prevented},
    {"destroy_chosen_random", effect_action::destroy_chosen_random},
    {"assigns_damage_by_toughness", effect_action::assigns_damage_by_toughness},
    {"attacks_player_this_combat", effect_action::attacks_player_this_combat},
    {"grant_sacrifice_mana", effect_action::grant_sacrifice_mana},
    {"oath_reveal", effect_action::oath_reveal},
    {"weld", effect_action::weld},
    {"keep_cards_exile_rest", effect_action::keep_cards_exile_rest},
    {"let_controller_draw", effect_action::let_controller_draw},
    {"mill_for_life_loss", effect_action::mill_for_life_loss},
    {"enter_attacking", effect_action::enter_attacking},
    {"incubate", effect_action::incubate},
    {"additional_combat", effect_action::additional_combat},
    {"cast_discarded", effect_action::cast_discarded},
    {"get_experience", effect_action::get_experience},
    {"random_permanent_copy", effect_action::random_permanent_copy},
    {"exile_own_graveyard", effect_action::exile_own_graveyard},
    {"copy_new_tokens", effect_action::copy_new_tokens},
    {"reveal_top_land", effect_action::reveal_top_land},
    {"return_it_tapped", effect_action::return_it_tapped},
    {"exile_until_nonland_cast", effect_action::exile_until_nonland_cast},
    {"reveal_two_opponent_chooses", effect_action::reveal_two_opponent_chooses},
    {"choose_fighter", effect_action::choose_fighter},
    {"nantuko_landfall", effect_action::nantuko_landfall},
    {"manifest_dread", effect_action::manifest_dread},
    {"extra_land_play", effect_action::extra_land_play}, {"exhume", effect_action::exhume},
    {"split_top_three", effect_action::split_top_three}, {"cast_from_own_graveyard", effect_action::cast_from_own_graveyard},
    {"untap_put", effect_action::untap_put}, {"tap_stun", effect_action::tap_stun},
    {"mill_repeat", effect_action::mill_repeat}, {"note_mana", effect_action::note_mana}, {"grist_mill", effect_action::grist_mill},
    {"exile_three_cast_one", effect_action::exile_three_cast_one}, {"exile_copyable", effect_action::exile_copyable},
    {"cast_copy_of_this", effect_action::cast_copy_of_this},
    {"phase_out", effect_action::phase_out},
    {"copy_trigger", effect_action::copy_trigger},
    {"name_card_reveal", effect_action::name_card_reveal},
    {"widow_exile", effect_action::widow_exile},
    {"exile_hand_or_chosen", effect_action::exile_hand_or_chosen},
    {"adapt", effect_action::adapt},
    {"permanent_to_library", effect_action::permanent_to_library},
    {"pay_one_repeatedly", effect_action::pay_one_repeatedly},
    {"fighters_fight", effect_action::fighters_fight},
    {"animate_lands", effect_action::animate_lands},
    {"airbend", effect_action::airbend},
    {"silver_to_hand", effect_action::silver_to_hand},
    {"poison_event_amount", effect_action::poison_event_amount},
    {"roll_for_red_mana", effect_action::roll_for_red_mana},
    {"grant_lasting_trigger", effect_action::grant_lasting_trigger},
    {"copy_chosen_token", effect_action::copy_chosen_token},
    {"unearth", effect_action::unearth}, {"graveyard_choice_to_hand", effect_action::graveyard_choice_to_hand},
    {"cast_or_take_searched", effect_action::cast_or_take_searched},
    {"return_this_card", effect_action::return_this_card},
    {"attach_to_source", effect_action::attach_to_source},
    {"return_self_attach", effect_action::return_self_attach},
    {"gain_ability", effect_action::gain_ability},
    {"unattach", effect_action::unattach},
    {"scry", effect_action::library_look}, {"surveil", effect_action::library_look},
    {"look_arrange", effect_action::library_look}, {"look_take", effect_action::library_look},
};

static effect_action parse_action(std::string_view text) {
    for (const auto& [name, action] : action_names)
        if (text == name) return action;
    throw std::runtime_error("Unknown effect action: " + std::string(text));
}

std::string describe_action(const effect& e) {
    if (e.action == effect_action::library_look && e.look()) {
        switch (e.look()->mode) {
            case look_mode::scry: return "scry";
            case look_mode::surveil: return "surveil";
            case look_mode::arrange: return "look_arrange";
            case look_mode::take: return "look_take";
        }
    }
    for (const auto& [name, action] : action_names)
        if (e.action == action) return name;
    return "unknown";
}

static target_kind parse_target(std::string_view text) {
    if (text == "none")          return target_kind::none;
    if (text == "any")           return target_kind::any;
    if (text == "creature")      return target_kind::creature;
    if (text == "player")        return target_kind::player;
    if (text == "you")           return target_kind::you;
    if (text == "opponent")      return target_kind::opponent;
    if (text == "each_creature") return target_kind::each_creature;
    if (text == "each_permanent") return target_kind::each_permanent;
    if (text == "each_opponent") return target_kind::each_opponent;
    if (text == "spell") return target_kind::spell;
    if (text == "ability") return target_kind::ability;
    if (text == "spell_or_permanent") return target_kind::spell_or_permanent;
    if (text == "spell_or_ability") return target_kind::spell_or_ability;
    if (text == "countered_source") return target_kind::countered_source;
    if (text == "graveyard_card") return target_kind::graveyard_card;
    if (text == "own_graveyard_card") return target_kind::own_graveyard_card;
    if (text == "graveyard_creature") return target_kind::graveyard_creature;
    if (text == "own_graveyard_creature") return target_kind::own_graveyard_creature;
    if (text == "graveyard_permanent") return target_kind::graveyard_permanent;
    if (text == "own_graveyard_permanent") return target_kind::own_graveyard_permanent;
    if (text == "exile_card") return target_kind::exile_card;
    if (text == "permanent") return target_kind::permanent;
    if (text == "each_player") return target_kind::each_player;
    if (text == "targeting_object") return target_kind::targeting_object;
    if (text == "target_controller") return target_kind::target_controller;
    if (text == "target_opponent") return target_kind::target_opponent;
    if (text == "self") return target_kind::self;
    if (text == "event_object") return target_kind::event_object;
    if (text == "previous_target") return target_kind::previous_target;
    if (text == "created_token") return target_kind::created_token;
    if (text == "event_targets") return target_kind::event_targets;
    if (text == "event_player") return target_kind::event_player;
    if (text == "event_attackers") return target_kind::event_attackers;
    if (text == "attached") return target_kind::attached;

    throw std::runtime_error("Unknown effect target: " + std::string(text));
}

static keyword parse_keyword(std::string_view text) {
    if (text == "flying")     return keyword::flying;
    if (text == "haste")      return keyword::haste;
    if (text == "trample")    return keyword::trample;
    if (text == "vigilance")  return keyword::vigilance;
    if (text == "deathtouch") return keyword::deathtouch;
    if (text == "reach")      return keyword::reach;
    if (text == "defender")   return keyword::defender;
    if (text == "menace")     return keyword::menace;
    if (text == "lifelink")   return keyword::lifelink;
    if (text == "indestructible") return keyword::indestructible;
    if (text == "hexproof")   return keyword::hexproof;
    if (text == "shroud")     return keyword::shroud;
    if (text == "flash")      return keyword::flash;
    if (text == "first_strike") return keyword::first_strike;
    if (text == "double_strike") return keyword::double_strike;
    if (text == "battle_cry") return keyword::battle_cry;
    if (text == "prowess")    return keyword::prowess;
    if (text == "exalted")    return keyword::exalted;
    if (text == "ravenous")   return keyword::ravenous;
    if (text == "unblockable") return keyword::unblockable;
    if (text == "shadow")     return keyword::shadow;
    if (text == "storm")      return keyword::storm;
    if (text == "persist")    return keyword::persist;
    if (text == "infect")     return keyword::infect;
    if (text == "cant_be_countered") return keyword::cant_be_countered;
    if (text == "flash_sacrifice") return keyword::flash_sacrifice;
    if (text == "reconfigure") return keyword::reconfigure;
    if (text == "devoid") return keyword::devoid;
    if (text == "cascade") return keyword::cascade;
    if (text == "ascend") return keyword::ascend;
    if (text == "improvise") return keyword::improvise;
    if (text == "daybound") return keyword::daybound;
    if (text == "nightbound") return keyword::nightbound;

    throw std::runtime_error("Unknown keyword: " + std::string(text));
}

mana_cost parse_mana_cost(std::string_view text) {
    mana_cost cost;

    for (std::size_t pos = 0; pos < text.size();) {
        const auto end = text.find('}', pos);
        if (text[pos] != '{' || end == std::string_view::npos || end == pos + 1) {
            throw std::runtime_error("Invalid mana cost: " + std::string(text));
        }

        const auto symbol = text.substr(pos + 1, end - pos - 1);
        pos = end + 1;

        int amount = 1;
        int* component = &cost.generic_cost;
        const auto color_of = [](char letter) -> std::optional<mana_color> {
            switch (letter) {
                case 'W': return mana_color::white;
                case 'U': return mana_color::blue;
                case 'B': return mana_color::black;
                case 'R': return mana_color::red;
                case 'G': return mana_color::green;
            }
            return std::nullopt;
        };
        if (symbol.size() == 3 && symbol[1] == '/') {
            const auto first = color_of(symbol[0]);
            if (!first) throw std::runtime_error("Unsupported mana symbol: " + std::string(symbol));
            if (symbol[2] == 'P') {
                ++cost.phyrexian[static_cast<std::size_t>(*first)];
                continue;
            }
            const auto second = color_of(symbol[2]);
            if (!second || *second == *first)
                throw std::runtime_error("Unsupported mana symbol: " + std::string(symbol));
            cost.hybrid.push_back({*first, *second});
            continue;
        }
        if (symbol == "X") {
            ++cost.x_count;
            continue;
        }
        if (symbol == "W") {
            component = &cost.w_cost;
        } else if (symbol == "U") {
            component = &cost.u_cost;
        } else if (symbol == "B") {
            component = &cost.b_cost;
        } else if (symbol == "R") {
            component = &cost.r_cost;
        } else if (symbol == "G") {
            component = &cost.g_cost;
        } else if (symbol == "C") {
            component = &cost.colorless_cost;
        } else {
            const auto* last = symbol.data() + symbol.size();
            const auto parsed = std::from_chars(symbol.data(), last, amount);
            if (parsed.ec != std::errc{} || parsed.ptr != last || symbol.front() == '-') {
                throw std::runtime_error("Unsupported mana symbol: " + std::string(symbol));
            }
        }

        if (amount > std::numeric_limits<int>::max() - cost.mana_value()) {
            throw std::runtime_error("Mana cost is too large: " + std::string(text));
        }
        *component += amount;
    }

    return cost;
}

static const std::string card_select =
    "SELECT id, name, mana_cost, rules_text, power, toughness, produces, loyalty, is_face "
    "FROM cards";

static card read_card_row(const named_row& row) {
    card result;
    result.id         = sqlite3_column_int(row.statement(), row.index("id"));
    result.card_name  = row.text("name");
    result.rules_text = row.text("rules_text");
    result.power      = column_optional_int(row.statement(), row.index("power"));
    result.toughness  = column_optional_int(row.statement(), row.index("toughness"));
    if (row.supplied("loyalty")) {
        result.loyalty = row.integer("loyalty");
        if (result.loyalty <= 0) throw std::runtime_error(result.card_name + ": loyalty must be positive");
    }
    result.is_face = row.integer("is_face") != 0;

    try {
        result.cost     = parse_mana_cost(row.text("mana_cost"));
        result.produces = parse_mana_cost(row.text("produces"));
    } catch (const std::exception& error) {
        throw std::runtime_error(result.card_name + ": " + error.what());
    }
    return result;
}

static void add_type(card& target, const std::string& type_text) {
    try {
        target.types.push_back(parse_card_type(type_text));
    } catch (const std::exception& error) {
        throw std::runtime_error(target.card_name + ": " + error.what());
    }
}

static target_filter parse_target_filter(const std::string& text, bool allow_another = false);

static void add_prowess(card& c) {
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability prowess;
    prowess.condition.event = trigger_event::cast;
    prowess.condition.subject = trigger_subject::any;
    prowess.condition.player = trigger_player::you;
    prowess.filter = parse_target_filter("noncreature");
    prowess.ability_index = index;
    c.triggers.push_back(prowess);
    c.effects.push_back(effect(effect_event::triggered, effect_action::adjust_stats, 1, target_kind::self, index));
}

static void add_exalted(card& c) {
    if (!c.is_permanent()) throw std::runtime_error(c.card_name + ": exalted needs a permanent");
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability exalted;
    exalted.condition.event = trigger_event::attacks_alone;
    exalted.condition.subject = trigger_subject::any;
    exalted.condition.player = trigger_player::you;
    exalted.ability_index = index;
    c.triggers.push_back(exalted);
    c.effects.push_back(effect(effect_event::triggered, effect_action::adjust_stats, 1, target_kind::event_object, index));
}

static void add_ravenous(card& c) {
    if (!c.has_type(card_type::creature) || c.cost.x_count == 0)
        throw std::runtime_error(c.card_name + ": ravenous needs a creature with {X} in its cost");
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    c.entering_counters_x.push_back("+1/+1");
    triggered_ability draw;
    draw.condition.event = trigger_event::enters;
    draw.condition.subject = trigger_subject::self;
    draw.condition.min_source_x = 5;
    draw.ability_index = index;
    c.triggers.push_back(draw);
    c.effects.push_back(effect(effect_event::triggered, effect_action::draw, 1, target_kind::you, index));
}

static void add_evoke_sacrifice(card& c) {
    if (!c.is_permanent()) return;
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability sacrifice;
    sacrifice.condition.event = trigger_event::enters;
    sacrifice.condition.subject = trigger_subject::self;
    sacrifice.condition.evoked = true;
    sacrifice.ability_index = index;
    c.triggers.push_back(sacrifice);
    c.effects.push_back(effect(effect_event::triggered, effect_action::sacrifice_source, 0, target_kind::none, index));
}

static void add_dash_return(card& c) {
    int index = 0;
    for (const auto& e : c.effects)
        if (e.event == effect_event::delayed) index = std::max(index, e.ability_index);
    c.effects.push_back(effect(effect_event::delayed, effect_action::return_it_to_hand, 0, target_kind::none, index + 1));
}

static void add_warp_exile(card& c) {
    int index = 0;
    for (const auto& e : c.effects)
        if (e.event == effect_event::delayed) index = std::max(index, e.ability_index);
    c.effects.push_back(effect(effect_event::delayed, effect_action::warp_exile, 0, target_kind::none, index + 1));
}

static void add_impending_trigger(card& c) {
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability counts;
    counts.condition.event = trigger_event::step_begins;
    counts.condition.subject = trigger_subject::any;
    counts.condition.player = trigger_player::you;
    counts.condition.step = trigger_step::end;
    counts.condition.impending = true;
    counts.if_source_counter = "time";
    counts.ability_index = index;
    c.triggers.push_back(counts);
    effect remove(effect_event::triggered, effect_action::remove_counters, 1, target_kind::self, index);
    remove.counter_kind = "time";
    c.effects.push_back(remove);
}

static void add_cleanup_sacrifice(card& c) {
    if (!c.is_permanent()) throw std::runtime_error(c.card_name + ": flash_sacrifice needs a permanent spell");
    int index = 0;
    for (const auto& e : c.effects)
        if (e.event == effect_event::delayed) index = std::max(index, e.ability_index);
    effect sacrifice(effect_event::delayed, effect_action::sacrifice_it, 0, target_kind::none, index + 1);
    sacrifice.delay_step = trigger_step::cleanup;
    c.effects.push_back(sacrifice);
}

static void add_cast_copy_trigger(card& c, bool storm) {
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability copies;
    copies.condition.event = trigger_event::cast;
    copies.condition.subject = trigger_subject::self;
    copies.condition.replicated = !storm;
    copies.ability_index = index;
    c.triggers.push_back(copies);
    effect copy(effect_event::triggered, effect_action::copy_spell, 0, target_kind::you, index);
    (storm ? copy.amount_is_storm : copy.amount_is_replicate) = true;
    c.effects.push_back(copy);
}

static void add_cascade(card& c) {
    if (c.has_type(card_type::land)) throw std::runtime_error(c.card_name + ": cascade belongs to a spell");
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability cascade;
    cascade.condition.event = trigger_event::cast;
    cascade.condition.subject = trigger_subject::self;
    cascade.ability_index = index;
    c.triggers.push_back(cascade);
    c.effects.push_back(effect(effect_event::triggered, effect_action::cascade, 0, target_kind::you, index));
}

static void add_miracle_trigger(card& c) {
    if (c.has_type(card_type::land)) throw std::runtime_error(c.card_name + ": miracle belongs to a spell");
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability miracle;
    miracle.condition.event = trigger_event::draws;
    miracle.condition.subject = trigger_subject::self;
    miracle.condition.player = trigger_player::you;
    miracle.condition.nth_this_turn = 1;
    miracle.ability_index = index;
    c.triggers.push_back(miracle);
    c.effects.push_back(effect(effect_event::triggered, effect_action::miracle, 0, target_kind::you, index));
}

static void add_persist(card& c) {
    if (!c.is_permanent()) throw std::runtime_error(c.card_name + ": persist needs a permanent");
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability persist;
    persist.condition.event = trigger_event::leaves_battlefield;
    persist.condition.subject = trigger_subject::self;
    persist.condition.to = trigger_zone::graveyard;
    persist.condition.no_minus_counters = true;
    persist.ability_index = index;
    c.triggers.push_back(persist);
    effect back(effect_event::triggered, effect_action::return_it_from_graveyard, 1, target_kind::none, index);
    back.counter_kind = "-1/-1";
    c.effects.push_back(back);
}

static void add_battle_cry(card& c) {
    if (!c.has_type(card_type::creature)) throw std::runtime_error(c.card_name + ": battle cry needs a creature");
    int index = 0;
    for (const auto& ability : c.triggers) index = std::max(index, ability.ability_index);
    for (const auto& e : c.effects)
        if (e.event == effect_event::triggered) index = std::max(index, e.ability_index);
    ++index;
    triggered_ability cry;
    cry.condition.event = trigger_event::attacks;
    cry.condition.subject = trigger_subject::self;
    cry.ability_index = index;
    c.triggers.push_back(cry);
    effect boost(effect_event::triggered, effect_action::apply_continuous, 0, target_kind::each_creature, index);
    boost.filter = parse_target_filter("another attacking", true);
    continuous_change change{continuous_operation::adjust_stats};
    change.stats = {1, 0};
    boost.details = change;
    c.effects.push_back(boost);
}

static std::string parse_counter_kind(const std::string& text) {
    const bool named = !text.empty() && std::all_of(text.begin(), text.end(), [](char ch) { return ch >= 'a' && ch <= 'z'; });
    if (text != "+1/+1" && text != "-1/-1" && !named) throw std::runtime_error("unknown counter kind: " + text);
    return text;
}

static void add_keyword(card& target, const std::string& keyword_text) {
    if (keyword_text == "protection_from_colored_spells") {
        protection shield;
        shield.colored_spells = true;
        target.protections.push_back(shield);
        return;
    }
    try {
        target.keywords.push_back(parse_keyword(keyword_text));
    } catch (const std::exception& error) {
        throw std::runtime_error(target.card_name + ": " + error.what());
    }
}

static int read_ability_index(sqlite3_stmt* statement, int column) {
    const auto index = sqlite3_column_int64(statement, column);
    if (sqlite3_column_type(statement, column) != SQLITE_INTEGER || index < 1 ||
        index > std::numeric_limits<int>::max())
        throw std::runtime_error("invalid ability index");
    return static_cast<int>(index);
}

static bool read_flag(sqlite3_stmt* statement, int column, const char* label);

static std::optional<library_search_spec> read_search(const named_row& row, effect_action action) {
    if (action != effect_action::search_library) {
        for (const char* column : {"search_type", "search_supertype", "search_subtype", "search_destination",
                                    "search_enters_tapped", "search_filter"})
            if (row.supplied(column)) throw std::runtime_error("Search options require search_library");
        return std::nullopt;
    }
    library_search_spec search;
    if (row.supplied("search_type")) search.type = parse_card_type(row.text("search_type"));
    if (row.supplied("search_filter")) {
        search.filter = parse_target_filter(row.text("search_filter"));
        for (const auto& alternative : search.filter.alternatives)
            if (alternative.controller != filter_controller::any || alternative.tapped)
                throw std::runtime_error("search_filter can't name a controller or tapped state");
    }
    if (row.supplied("search_supertype")) search.supertype = parse_supertype(row.text("search_supertype"));
    if (row.supplied("search_subtype")) {
        search.subtype = row.text("search_subtype");
        for (const auto& alternative : split_alternatives(search.subtype))
            if (alternative.empty() || alternative.find_first_of(" \t\r\n") == 0 ||
                alternative.find_last_of(" \t\r\n") == alternative.size() - 1)
                throw std::runtime_error("search_subtype must list nonempty subtypes separated by '|'");
    }
    if (row.supplied("search_destination")) {
        search.face_down = row.text("search_destination") == "exile_face_down";
        search.destination = search.face_down ? search_destination::exile : parse_search_destination(row.text("search_destination"));
    }
    if (row.supplied("search_enters_tapped")) {
        const auto tapped = sqlite3_column_int64(row.statement(), row.index("search_enters_tapped"));
        if (sqlite3_column_type(row.statement(), row.index("search_enters_tapped")) != SQLITE_INTEGER || (tapped != 0 && tapped != 1))
            throw std::runtime_error("search_enters_tapped must be 0 or 1");
        search.enters_tapped = tapped == 1;
    }
    return search;
}

static int read_int_value(sqlite3_stmt* statement, int column, const char* label) {
    const auto value = sqlite3_column_int64(statement, column);
    if (sqlite3_column_type(statement, column) != SQLITE_INTEGER ||
        value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max())
        throw std::runtime_error(std::string(label) + " must be an integer in range");
    return static_cast<int>(value);
}

static draw_rule read_draw_rule(const named_row& row) {
    const auto name = row.text("kind");
    const int amount = row.integer("amount");
    const int opponent = row.integer("opponent");
    const int empty_hand = row.integer("only_empty_hand");
    const auto kind = [&]() {
        if (name == "skip") return draw_rule_kind::skip;
        if (name == "gain_life") return draw_rule_kind::gain_life;
        if (name == "draw_two") return draw_rule_kind::draw_two;
        if (name == "mill_and_return") return draw_rule_kind::mill_and_return;
        if (name == "win_with_empty_library") return draw_rule_kind::win_with_empty_library;
        if (name == "create_token") return draw_rule_kind::create_token;
        throw std::runtime_error("Unknown draw replacement: " + name);
    }();
    const bool requires_amount = kind == draw_rule_kind::gain_life || kind == draw_rule_kind::mill_and_return ||
                                 kind == draw_rule_kind::create_token;
    if ((requires_amount ? amount <= 0 : amount != 0) || opponent < 0 || opponent > 1 ||
        empty_hand < 0 || empty_hand > 1 ||
        (kind == draw_rule_kind::mill_and_return && (opponent != 0 || empty_hand != 0)))
        throw std::runtime_error("Invalid draw replacement parameters for " + name);
    draw_rule rule{kind, amount, opponent == 1, empty_hand == 1};
    rule.except_first_draw_step = row.flag("except_first_draw_step");
    if (row.supplied("token_card_id")) rule.token_card_id = row.integer("token_card_id");
    if ((kind == draw_rule_kind::create_token) != (rule.token_card_id > 0))
        throw std::runtime_error("create_token, and only it, needs a token_card_id");
    if (rule.except_first_draw_step && kind == draw_rule_kind::mill_and_return)
        throw std::runtime_error("except_first_draw_step is for a battlefield source's replacement");
    return rule;
}

static std::optional<temporary_cast_spec> read_temporary_cast(const named_row& row, effect_action action) {
    const bool has_cost = row.supplied("cast_permission_cost");
    const bool has_exile = row.supplied("cast_permission_exile");
    if (action != effect_action::grant_temporary_cast) {
        if (has_cost || has_exile) throw std::runtime_error("Cast permission options require grant_temporary_cast");
        return std::nullopt;
    }
    temporary_cast_spec permit;
    if (has_cost) permit.alternate_cost = parse_mana_cost(row.text("cast_permission_cost"));
    if (has_exile) {
        const int value = row.integer("cast_permission_exile");
        if (value < 0 || value > 3) throw std::runtime_error("cast_permission_exile must be 0 to 3");
        permit.exile_on_leave_stack = value == 1 || value == 2;
        permit.plain_cast = value >= 2;
    }
    return permit;
}

static continuous_operation parse_continuous_operation(std::string_view text) {
    if (text == "add_type") return continuous_operation::add_type;
    if (text == "remove_type") return continuous_operation::remove_type;
    if (text == "set_type") return continuous_operation::set_type;
    if (text == "set_colors") return continuous_operation::set_colors;
    if (text == "grant_keyword") return continuous_operation::grant_keyword;
    if (text == "remove_keyword") return continuous_operation::remove_keyword;
    if (text == "remove_abilities") return continuous_operation::remove_abilities;
    if (text == "grant_protection") return continuous_operation::grant_protection;
    if (text == "set_stats") return continuous_operation::set_stats;
    if (text == "adjust_stats") return continuous_operation::adjust_stats;
    if (text == "swap_stats") return continuous_operation::swap_stats;
    if (text == "add_subtype") return continuous_operation::add_subtype;
    if (text == "set_subtypes") return continuous_operation::set_subtypes;
    if (text == "set_creature_types") return continuous_operation::set_creature_types;
    if (text == "adjust_stats_per_count" || text == "adjust_stats_per_graveyard_card")
        return continuous_operation::adjust_stats_per_count;
    throw std::runtime_error("Unknown continuous operation: " + std::string(text));
}

static color_mask parse_colors(std::string_view symbols) {
    color_mask result = 0;
    for (char symbol : symbols) {
        card_color color;
        switch (symbol) {
            case 'W': color = card_color::white; break;
            case 'U': color = card_color::blue; break;
            case 'B': color = card_color::black; break;
            case 'R': color = card_color::red; break;
            case 'G': color = card_color::green; break;
            default: throw std::runtime_error("Invalid continuous color symbol: " + std::string(1, symbol));
        }
        result |= static_cast<color_mask>(color);
    }
    return result;
}

static std::vector<std::string> read_subtype_list(const std::string& text) {
    std::vector<std::string> subtypes;
    std::size_t start = 0;
    while (start <= text.size()) {
        const auto end = std::min(text.find(' ', start), text.size());
        const std::string subtype = text.substr(start, end - start);
        if (subtype.empty() || !std::isupper(static_cast<unsigned char>(subtype.front())) ||
            std::find(subtypes.begin(), subtypes.end(), subtype) != subtypes.end())
            throw std::runtime_error("subtypes are capitalised words separated by single spaces, each once");
        subtypes.push_back(subtype);
        start = end + 1;
    }
    return subtypes;
}

static continuous_change read_continuous_change(const named_row& row);
static std::optional<continuous_change> read_continuous(const named_row& row, effect_action action) {
    if (action != effect_action::apply_continuous && action != effect_action::emblem_grant_keyword) {
        for (const char* column : {"continuous_operation", "continuous_argument", "continuous_power",
                                    "continuous_toughness"})
            if (row.supplied(column)) throw std::runtime_error("Continuous options require apply_continuous");
        return std::nullopt;
    }
    auto change = read_continuous_change(row);
    if (change.shield.from_chosen_player || change.chosen_subtype)
        throw std::runtime_error("'chosen_player' and 'chosen_type' are for static abilities");
    return change;
}

static continuous_change read_continuous_change(const named_row& row) {
    continuous_change change{parse_continuous_operation(row.text("continuous_operation"))};
    const bool sets_type = change.operation == continuous_operation::set_type ||
                           change.operation == continuous_operation::add_type ||
                           change.operation == continuous_operation::remove_type;
    const bool edits_keyword = change.operation == continuous_operation::grant_keyword ||
                               change.operation == continuous_operation::remove_keyword;
    const bool changes_color = change.operation == continuous_operation::set_colors;
    const bool protects = change.operation == continuous_operation::grant_protection;
    const bool names_subtypes = change.operation == continuous_operation::add_subtype ||
                                change.operation == continuous_operation::set_subtypes ||
                                change.operation == continuous_operation::set_creature_types;
    const bool uses_numbers = change.operation == continuous_operation::set_stats ||
                              change.operation == continuous_operation::adjust_stats ||
                              change.operation == continuous_operation::adjust_stats_per_count;
    if (row.supplied("continuous_argument") != (sets_type || edits_keyword || changes_color || protects ||
                                                names_subtypes) ||
        row.supplied("continuous_power") != uses_numbers || row.supplied("continuous_toughness") != uses_numbers)
        throw std::runtime_error("Continuous operation received the wrong arguments");
    if (sets_type) {
        change.type = parse_card_type(row.text("continuous_argument"));
        if (!is_battlefield_type(change.type)) throw std::runtime_error("Continuous type changes require a permanent type");
    }
    if (edits_keyword) change.ability = parse_keyword(row.text("continuous_argument"));
    if (changes_color) change.colors = parse_colors(row.text("continuous_argument"));
    if (protects) {
        const std::string from = row.text("continuous_argument");
        if (from == "everything") change.shield.everything = true;
        else if (from == "colorless") change.shield.colorless = true;
        else if (from == "chosen_color") change.shield.choose_color = true;
        else if (from == "chosen_color_or_colorless") change.shield.choose_color = change.shield.choice_allows_colorless = true;
        else if (from == "opponents") change.shield.from_opponents = true;
        else if (from == "instants") change.shield.instants = true;
        else if (from == "chosen_player") change.shield.from_chosen_player = true;
        else change.shield.colors = parse_colors(from);
    }
    if (change.operation == continuous_operation::add_subtype && row.text("continuous_argument") == "chosen_type")
        change.chosen_subtype = true;
    else if (names_subtypes) change.subtypes = read_subtype_list(row.text("continuous_argument"));
    if (change.operation == continuous_operation::set_creature_types)
        for (const auto& subtype : change.subtypes)
            if (is_noncreature_subtype(subtype))
                throw std::runtime_error("set_creature_types names creature types only, not " + subtype);
    if (uses_numbers) change.stats = {row.integer("continuous_power"),
                                      row.integer("continuous_toughness")};
    return change;
}

static std::vector<mana_cost> parse_produced_options(const std::string& text) {
    std::vector<mana_cost> options;
    for (const auto& item : split_alternatives(text)) {
        const auto option = parse_mana_cost(item);
        if (option.mana_value() <= 0 || option.generic_cost != 0 || !option.is_plain())
            throw std::runtime_error("each produced option needs colored or {C} symbols: " + item);
        if (std::find(options.begin(), options.end(), option) != options.end())
            throw std::runtime_error("produced options repeat " + item);
        options.push_back(option);
    }
    return options;
}

static bool is_chosen_target_kind(target_kind kind);

static target_filter parse_target_filter(const std::string& text, bool allow_another) {
    static const std::pair<const char*, card_type> types[] = {
        {"creature", card_type::creature}, {"instant", card_type::instant}, {"sorcery", card_type::sorcery},
        {"land", card_type::land}, {"artifact", card_type::artifact}, {"enchantment", card_type::enchantment},
        {"planeswalker", card_type::planeswalker}, {"kindred", card_type::kindred}};
    static const std::pair<const char*, card_supertype> supertypes[] = {
        {"basic", card_supertype::basic}, {"legendary", card_supertype::legendary}, {"snow", card_supertype::snow}};
    static const std::pair<const char*, card_color> colors[] = {
        {"white", card_color::white}, {"blue", card_color::blue}, {"black", card_color::black},
        {"red", card_color::red}, {"green", card_color::green}};
    static const std::pair<const char*, filter_stat> stats[] = {
        {"power+toughness", filter_stat::power_plus_toughness}, {"mv", filter_stat::mana_value},
        {"power", filter_stat::power}, {"toughness", filter_stat::toughness}};

    target_filter filter;
    for (const auto& item : split_alternatives(text)) {
        if (item.empty()) throw std::runtime_error("target_filter has an empty alternative: '" + text + "'");
        target_alternative alternative;
        std::size_t start = 0;
        while (start <= item.size()) {
            const auto end = item.find(' ', start);
            const std::string term = item.substr(start, end == std::string::npos ? std::string::npos : end - start);
            start = end == std::string::npos ? item.size() + 1 : end + 1;
            if (term.empty()) throw std::runtime_error("target_filter terms need single spaces: '" + text + "'");
            const bool negated = term.rfind("non", 0) == 0;
            const std::string word = negated ? term.substr(3) : term;
            const auto add_once = [&](auto& list, auto value) {
                if (std::find(list.begin(), list.end(), value) != list.end())
                    throw std::runtime_error("target_filter repeats " + term);
                list.push_back(value);
            };
            bool known = false;
            for (const auto& [name, type] : types)
                if (word == name) {
                    add_once(negated ? alternative.excluded_types : alternative.types, type);
                    known = true;
                }
            for (const auto& [name, supertype] : supertypes)
                if (word == name) {
                    add_once(negated ? alternative.excluded_supertypes : alternative.supertypes, supertype);
                    known = true;
                }
            for (const auto& [name, color] : colors)
                if (word == name) {
                    auto& mask = negated ? alternative.excluded_colors : alternative.colors;
                    if (mask & color_bit(color)) throw std::runtime_error("target_filter repeats " + term);
                    mask |= color_bit(color);
                    known = true;
                }
            if (known) continue;
            if (term.rfind("non-", 0) == 0) {
                add_once(alternative.excluded_subtypes, term.substr(4));
                continue;
            }
            if (term == "another") {
                if (!allow_another) throw std::runtime_error("'another' is only valid in target_filter");
                if (filter.another) throw std::runtime_error("target_filter repeats another");
                filter.another = alternative.another = true;
                continue;
            }
            if (term == "you_control" || term == "opponent_controls") {
                if (alternative.controller != filter_controller::any)
                    throw std::runtime_error("target_filter names a controller twice");
                alternative.controller = term == "you_control" ? filter_controller::you : filter_controller::opponent;
                continue;
            }
            if (!negated && term.front() >= 'A' && term.front() <= 'Z') {
                if (term.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz'-") != std::string::npos)
                    throw std::runtime_error("Unknown target_filter term: " + term);
                add_once(alternative.subtypes, term);
                continue;
            }
            if (term == "colored" || term == "colorless") {
                if (alternative.colored) throw std::runtime_error("target_filter names colored twice");
                alternative.colored = term == "colored";
                continue;
            }
            if (static const char* const keyword_terms[] = {"flying", "haste", "trample", "vigilance", "deathtouch",
                                                            "lifelink", "reach", "menace", "indestructible",
                                                            "hexproof", "first_strike", "double_strike"};
                std::find(std::begin(keyword_terms), std::end(keyword_terms), term) != std::end(keyword_terms)) {
                add_once(alternative.keywords, parse_keyword(term));
                continue;
            }
            if (term == "attacking") {
                if (alternative.attacking) throw std::runtime_error("target_filter repeats attacking");
                alternative.attacking = true;
                continue;
            }
            if (term == "+1/+1_counter") {
                if (alternative.plus_one_counter) throw std::runtime_error("target_filter repeats +1/+1_counter");
                alternative.plus_one_counter = true;
                continue;
            }
            if (term == "toughness>power") {
                if (alternative.toughness_over_power) throw std::runtime_error("target_filter repeats toughness>power");
                alternative.toughness_over_power = true;
                continue;
            }
            if (term == "token" || term == "nontoken") {
                if (alternative.token) throw std::runtime_error("target_filter names token twice");
                alternative.token = term == "token";
                continue;
            }
            if (term.rfind("cost=", 0) == 0) {
                if (alternative.exact_cost) throw std::runtime_error("target_filter names a mana cost twice");
                const auto cost = parse_mana_cost(term.substr(5));
                if (term.size() == 5 || cost.x_count > 0) throw std::runtime_error("cost= needs a mana cost without {X}");
                alternative.exact_cost = cost;
                continue;
            }
            if (term == "tapped" || term == "untapped") {
                if (alternative.tapped) throw std::runtime_error("target_filter names tapped state twice");
                alternative.tapped = term == "tapped";
                continue;
            }
            for (const auto& [name, stat] : stats) {
                const std::string prefix = name;
                if (term.rfind(prefix, 0) != 0 || term.size() < prefix.size() + 3) continue;
                const auto comparison = term.substr(prefix.size(), 2);
                const auto number = term.substr(prefix.size() + 2);
                if (number == "x" && comparison == ">=" && stat == filter_stat::mana_value) {
                    add_once(alternative.bounds, stat_bound{stat, false, 0, true});
                    known = true;
                    break;
                }
                if (number == "x" && comparison == "<=" && stat == filter_stat::mana_value) {
                    add_once(alternative.bounds, stat_bound{stat, true, 0, true});
                    known = true;
                    break;
                }
                if ((comparison != "<=" && comparison != ">=") ||
                    number.find_first_not_of("0123456789") != std::string::npos || number.size() > 3)
                    break;
                add_once(alternative.bounds, stat_bound{stat, comparison == "<=", std::stoi(number)});
                known = true;
                break;
            }
            if (!known) throw std::runtime_error("Unknown target_filter term: " + term);
        }
        for (card_type type : alternative.types)
            if (std::find(alternative.excluded_types.begin(), alternative.excluded_types.end(), type) !=
                alternative.excluded_types.end())
                throw std::runtime_error("target_filter requires and excludes the same type: '" + text + "'");
        if (alternative.colors & alternative.excluded_colors)
            throw std::runtime_error("target_filter requires and excludes the same color: '" + text + "'");
        filter.alternatives.push_back(alternative);
    }
    return filter;
}

static std::optional<library_look_spec> read_look(const named_row& row, const std::string& action) {
    std::optional<look_mode> mode;
    if (action == "scry") mode = look_mode::scry;
    else if (action == "surveil") mode = look_mode::surveil;
    else if (action == "look_arrange") mode = look_mode::arrange;
    else if (action == "look_take") mode = look_mode::take;
    if (!mode) {
        for (const char* column : {"look_take", "look_filter", "look_optional", "look_shuffle", "look_rest",
                                   "look_one_per_type"})
            if (row.supplied(column) &&
                !(std::string_view(column) == "look_filter" && (action == "discard_chosen" || action == "exile_chosen")))
                throw std::runtime_error("look options require a library look action");
        return std::nullopt;
    }
    library_look_spec look;
    look.mode = *mode;
    const bool takes = look.mode == look_mode::take;
    if (row.supplied("look_take") != takes || (!takes && (row.supplied("look_filter") || row.supplied("look_optional") || row.supplied("look_rest"))))
        throw std::runtime_error("look_take, and only it, uses look_take, look_filter, look_optional and look_rest");
    if (row.supplied("look_shuffle") && look.mode != look_mode::arrange)
        throw std::runtime_error("look_shuffle belongs to look_arrange");
    if (takes) {
        look.take = row.integer("look_take");
        if (look.take <= 0) throw std::runtime_error("look_take must be positive");
        if (row.supplied("look_filter")) {
            look.filter = parse_target_filter(row.text("look_filter"));
            for (const auto& alternative : look.filter.alternatives)
                if (alternative.controller != filter_controller::any || alternative.tapped)
                    throw std::runtime_error("look_filter can't name a controller or tapped state");
        }
        if (row.supplied("look_optional")) look.take_optional = row.flag("look_optional");
        if (row.supplied("look_rest")) {
            const auto rest = row.text("look_rest");
            if (rest == "bottom_random") look.bottom_random = true;
            else if (rest == "graveyard") look.rest_to_graveyard = true;
            else if (rest == "mill") look.rest_to_graveyard = look.mill_first = true;
            else if (rest == "hideaway")
                look.hideaway = look.bottom_random = true;
            else if (rest == "mill_battlefield")
                look.rest_to_graveyard = look.mill_first = look.take_to_battlefield = true;
            else if (rest == "graveyard_battlefield_tapped")
                look.rest_to_graveyard = look.take_to_battlefield = look.take_tapped = true;
            else if (rest == "random_battlefield") look.bottom_random = look.take_to_battlefield = true;
            else if (rest == "keep_top") look.take_to_top = look.bottom_random = true;
            else if (rest != "bottom") throw std::runtime_error("Unknown look_rest: " + rest);
        }
    }
    if (row.supplied("look_shuffle")) look.may_shuffle = row.flag("look_shuffle");
    if (look.hideaway && (look.take != 1 || look.take_optional || !look.filter.empty()))
        throw std::runtime_error("look_rest 'hideaway' exiles exactly one card (look_take 1, not optional, no filter)");
    if (look.take_to_battlefield &&
        (look.filter.empty() || std::any_of(look.filter.alternatives.begin(), look.filter.alternatives.end(),
                                            [](const target_alternative& each) {
                                                return each.types.empty() || !std::all_of(each.types.begin(), each.types.end(), is_battlefield_type);
                                            })))
        throw std::runtime_error("look_rest 'mill_battlefield' needs a look_filter of permanent card types");
    if (row.supplied("look_one_per_type")) {
        look.one_per_card_type = row.flag("look_one_per_type");
        if (look.one_per_card_type && (!takes || !look.take_optional || look.take_to_top || look.mill_first))
            throw std::runtime_error("look_one_per_type belongs to an optional look_take into the hand");
    }
    return look;
}

static effect read_effect_row(const named_row& row, const std::string& card_name) {
    effect e;
    try {
        e.event  = parse_event (row.text("event"));
        e.action = parse_action(row.text("action"));
        const auto set_details = [&e](effect_details details) {
            if (!std::holds_alternative<std::monostate>(e.details))
                throw std::runtime_error("an effect row has settings for two different mechanics");
            e.details = std::move(details);
        };
        if (auto look = read_look(row, row.text("action"))) set_details(std::move(*look));
        if ((e.action == effect_action::discard_chosen || e.action == effect_action::exile_chosen) &&
            row.supplied("look_filter")) {
            card_choice_spec choice{parse_target_filter(row.text("look_filter"))};
            for (const auto& alternative : choice.filter.alternatives)
                if (alternative.controller != filter_controller::any || alternative.tapped)
                    throw std::runtime_error("look_filter can't name a controller or tapped state");
            set_details(std::move(choice));
        }
        e.amount = row.integer("amount");
        e.target = parse_target(row.text("target"));
        e.ability_index = read_ability_index(row.statement(), row.index("ability_index"));
        if (auto search = read_search(row, e.action)) {
            if (e.amount > 1) search->count = e.amount;
            if (e.amount == -1) search->count = std::numeric_limits<int>::max();
            set_details(std::move(*search));
        }
        if (auto cast = read_temporary_cast(row, e.action)) set_details(std::move(*cast));
        if (auto change = read_continuous(row, e.action)) set_details(std::move(*change));
        const bool has_mana = row.supplied("mana");
        if (has_mana != (e.action == effect_action::add_mana || e.action == effect_action::pay_mana ||
                         e.action == effect_action::remove_counters_for_mana ||
                         e.action == effect_action::grant_sacrifice_mana))
            throw std::runtime_error("the mana column is required by add_mana, pay_mana and remove_counters_for_mana "
                                     "and only valid there");
        if (has_mana && e.action == effect_action::pay_mana) {
            const auto cost = parse_mana_cost(row.text("mana"));
            if (cost.mana_value() <= 0 || !cost.is_plain())
                throw std::runtime_error("pay_mana needs a plain mana cost such as {4}");
            set_details(mana_options{{cost}});
        } else if (has_mana) {
            set_details(mana_options{parse_produced_options(row.text("mana"))});
        }
        const bool chooses = e.action == effect_action::put_from_hand || e.action == effect_action::sacrifice ||
                             e.action == effect_action::untap_chosen || e.action == effect_action::sacrifice_unchosen ||
                             e.action == effect_action::tap_chosen_for_damage ||
                             e.action == effect_action::vote_exile ||
                             e.action == effect_action::linked_to_battlefield ||
                             e.action == effect_action::destroy_chosen_random;
        if (row.supplied("choice_filter")) {
            if (!chooses)
                throw std::runtime_error(
                    "choice_filter is only valid on put_from_hand, sacrifice, sacrifice_unchosen, untap_chosen, "
                    "vote_exile, linked_to_battlefield and destroy_chosen_random");
            card_choice_spec choice{parse_target_filter(row.text("choice_filter"), e.action == effect_action::sacrifice)};
            for (const auto& alternative : choice.filter.alternatives)
                if (alternative.controller != filter_controller::any || alternative.tapped)
                    throw std::runtime_error("choice_filter can't name a controller or tapped state");
            set_details(std::move(choice));
        }
        if (row.supplied("amount_from")) {
            const auto from = row.text("amount_from");
            if (from == "target_mana_value") e.amount_is_target_mana_value = true;
            else if (from == "recipient_artifacts") e.amount_is_recipient_artifacts = true;
            else if (from == "target_power") e.amount_is_target_power = true;
            else if (from == "moved_mana_value") e.amount_is_moved_mana_value = true;
            else if (from == "source_power") e.amount_is_source_power = true;
            else if (from == "count") e.amount_is_count = true;
            else if (from == "half_library") e.amount_is_half_library = true;
            else if (from == "colors_spent") e.amount_is_colors_spent = true;
            else if (from == "event_amount") e.amount_is_event_amount = true;
            else if (from == "recipient_hand") e.amount_is_recipient_hand = true;
            else if (from == "discarded") e.amount_is_discarded = true;
            else if (from == "discarded_nonland") e.amount_is_discarded_nonland = true;
            else if (from == "discarded_card_types") {
                e.amount_is_discarded_nonland = true;
                e.amount_is_discarded_card_types = true;
            }
            else if (from == "storm") e.amount_is_storm = true;
            else if (from == "replicate") e.amount_is_replicate = true;
            else if (from == "source_counters") e.amount_is_source_counters = true;
            else if (from == "over_fewest") e.amount_is_over_fewest = true;
            else if (from == "devotion") e.amount_is_devotion = true;
            else if (from == "energy_paid") e.amount_is_energy_paid = true;
            else if (from == "plus_sacrificed") e.amount_plus_sacrificed = true;
            else if (from == "event_counters") e.amount_is_event_counters = true;
            else if (from == "graveyard_card_types") e.amount_is_graveyard_types = true;
            else if (from == "half_life") e.amount_is_half_life = true;
            else if (from == "exiled_this_way") e.amount_is_exiled = true;
            else if (from == "experience") e.amount_is_experience = true;
            else if (from == "one_plus_sacrificed") e.amount_is_one_plus_sacrificed = true;
            else if (from == "draws_minus_one") e.amount_is_draws_minus_one = true;
            else if (from == "graveyard_creatures") e.special = special_amount::graveyard_creatures;
            else if (from == "exiled_creatures") e.special = special_amount::exiled_creatures;
            else if (from == "hand_size") e.special = special_amount::hand_size;
            else if (from == "half_x") e.special = special_amount::half_x;
            else if (from == "mana_spent") e.special = special_amount::mana_spent;
            else if (from == "returned_to_hand") e.special = special_amount::returned;
            else throw std::runtime_error("unknown amount_from: " + from);
        }
        if (row.supplied("then_gains")) e.then_gains = parse_keyword(row.text("then_gains"));
        if (row.supplied("then_subtype")) {
            e.then_subtypes = read_subtype_list(row.text("then_subtype"));
        }
        if (row.supplied("then_power") || row.supplied("then_toughness")) {
            if (!row.supplied("then_power") || !row.supplied("then_toughness") || row.integer("then_power") < 0 ||
                row.integer("then_toughness") < 0)
                throw std::runtime_error("then_power and then_toughness go together, 0 or more");
            e.then_stats = combat_stats{row.integer("then_power"), row.integer("then_toughness")};
        }
        if (row.supplied("then_not_creature")) e.then_not_creature = row.flag("then_not_creature");
        if (row.supplied("duration")) {
            const auto duration = row.text("duration");
            if (duration == "indefinite") e.duration = continuous_duration::indefinite;
            else if (duration == "while_source") e.duration = continuous_duration::while_source;
            else throw std::runtime_error("unknown duration: " + duration);
            if (e.action != effect_action::apply_continuous &&
                !(e.action == effect_action::change_control && e.duration == continuous_duration::while_source))
                throw std::runtime_error("duration is for apply_continuous, or 'while_source' for change_control");
        }
        if (row.supplied("counter_kind")) e.counter_kind = parse_counter_kind(row.text("counter_kind"));
        if (row.supplied("token_card_id")) e.token_card_id = row.integer("token_card_id");
        if (row.supplied("token_tapped")) e.token_tapped = row.flag("token_tapped");
        if (row.supplied("token_attacking")) e.token_attacking = row.flag("token_attacking");
        if (row.supplied("target_optional")) e.target_optional = row.flag("target_optional");
        if (row.supplied("linked_one")) {
            e.linked_one = row.flag("linked_one");
            if (e.linked_one && e.action != effect_action::linked_to_battlefield)
                throw std::runtime_error("linked_one is for linked_to_battlefield");
        }
        if (row.supplied("group_mana_value")) {
            e.group_mana_value = row.integer("group_mana_value");
            if (e.group_mana_value < 0 || !row.supplied("target_group"))
                throw std::runtime_error("group_mana_value is 0 or more, for the targets of a target_group");
        }
        if (row.supplied("target_group")) e.target_group = row.integer("target_group");
        if (row.supplied("divided")) e.divided = row.flag("divided");
        if (row.supplied("targets_x")) e.targets_x = row.flag("targets_x");
        if (row.supplied("any_targets") && row.flag("any_targets")) e.any_targets = e.targets_x = e.target_optional = true;
        if (row.supplied("graveyard_this_turn")) e.graveyard_this_turn = row.flag("graveyard_this_turn");
        if (e.graveyard_this_turn && !is_graveyard_card_target(e.target))
            throw std::runtime_error("graveyard_this_turn is for a graveyard card target");
        if (row.supplied("then_until_end_of_turn")) {
            if (!e.then_gains) throw std::runtime_error("then_until_end_of_turn needs then_gains");
            e.then_gains_until_end_of_turn = row.flag("then_until_end_of_turn");
        }
        if (row.supplied("then_delayed")) e.then_delayed = row.flag("then_delayed");
        if (row.supplied("then_play")) {
            const auto play = row.text("then_play");
            if (play == "cast") e.then_play = impulse_play::cast;
            else if (play == "play") e.then_play = impulse_play::play;
            else throw std::runtime_error("unknown then_play: " + play);
        }
        if (row.supplied("then_play_until")) {
            const auto until = row.text("then_play_until");
            if (until == "end_of_turn") e.then_play_until = impulse_duration::end_of_turn;
            else if (until == "end_of_your_next_turn") e.then_play_until = impulse_duration::end_of_your_next_turn;
            else if (until == "while_exiled") e.then_play_until = impulse_duration::while_exiled;
            else if (until == "your_next_end_step") e.then_play_until = impulse_duration::your_next_end_step;
            else throw std::runtime_error("unknown then_play_until: " + until);
        }
        if (row.supplied("then_play_free")) e.then_play_free = row.flag("then_play_free");
        if (row.supplied("then_play_cost_increase")) {
            e.then_play_cost_increase = row.integer("then_play_cost_increase");
        }
        if (row.supplied("then_play_by_owner")) e.then_play_by_owner = row.flag("then_play_by_owner");
        if (row.supplied("exiled_face_down")) {
            e.exiled_face_down = row.flag("exiled_face_down");
            if (e.exiled_face_down && (e.action != effect_action::exile_library_top || e.then_play == impulse_play::none))
                throw std::runtime_error("exiled_face_down is for an exile_library_top with then_play");
        }
        if (row.supplied("until_your_next_turn")) {
            e.until_your_next_turn = row.flag("until_your_next_turn");
            if (e.action != effect_action::apply_continuous && e.action != effect_action::adjust_stats &&
                e.action != effect_action::grant_trigger && e.action != effect_action::sorceries_as_flash &&
                e.action != effect_action::player_protection)
                throw std::runtime_error("until_your_next_turn is for apply_continuous, adjust_stats, grant_trigger, "
                                         "sorceries_as_flash and player_protection");
        }
        if (e.until_your_next_turn && e.duration != continuous_duration::end_of_turn)
            throw std::runtime_error("until_your_next_turn and duration are two different durations");
        const bool per_count = e.continuous() &&
                               e.continuous()->operation == continuous_operation::adjust_stats_per_count;
        if (per_count != row.supplied("count_filter") && per_count)
            throw std::runtime_error("apply_continuous 'adjust_stats_per_count' needs a count_filter");
        if (row.supplied("count_filter")) {
            if (!e.amount_is_count && !e.amount_is_devotion && !per_count &&
                e.action != effect_action::cast_from_own_graveyard && e.action != effect_action::graveyard_choice_to_hand &&
                e.action != effect_action::grant_sacrifice_mana)
                throw std::runtime_error("count_filter belongs to amount_from 'count' (or 'devotion')");
            e.count_filter = parse_target_filter(row.text("count_filter"), true);
            if (per_count) {
                if (e.count_filter.another || e.count_filter.uses_x() || e.amount_is_count || e.amount_is_devotion)
                    throw std::runtime_error("an adjust_stats_per_count count_filter has no 'another' or X");
                e.continuous()->per_count = std::make_shared<const target_filter>(e.count_filter);
            }
        }
        if (e.amount_is_count && e.count_filter.empty()) throw std::runtime_error("amount_from 'count' needs count_filter");
        if (e.amount_is_devotion &&
            (e.count_filter.alternatives.size() != 1 || std::bitset<8>(e.count_filter.alternatives[0].colors).count() != 1 ||
             e.action != effect_action::library_look || e.amount != 0))
            throw std::runtime_error("amount_from 'devotion' is a library look's amount 0 with one color as count_filter");
        if (e.amount_is_half_library && e.action != effect_action::draw)
            throw std::runtime_error("amount_from 'half_library' is for draw");
        if (row.supplied("amount_kicked")) {
            e.amount_kicked = row.integer("amount_kicked");
            if (e.amount <= 0 || e.amount_kicked == e.amount || e.amount_is_x || e.amount_is_target_mana_value ||
                e.amount_is_recipient_artifacts || e.amount_is_target_power || e.amount_is_moved_mana_value ||
                e.amount_is_source_power || e.amount_is_count || e.event != effect_event::cast)
                throw std::runtime_error("amount_kicked replaces a spell's own fixed, positive amount");
        }
        if (row.supplied("amount_multiplier")) {
            e.amount_multiplier = row.integer("amount_multiplier");
            if (e.amount_multiplier == 0 || e.amount_multiplier == 1)
                throw std::runtime_error("amount_multiplier is a factor other than 0 or 1");
        }
        if (row.supplied("link")) {
            const auto link = row.text("link");
            if (link == "until_source_leaves") e.link = exile_link::until_source_leaves;
            else if (link == "exiled_with_source") e.link = exile_link::exiled_with_source;
            else if (link == "until_opponent_monarch") e.link = exile_link::until_opponent_monarch;
            else throw std::runtime_error("unknown link: " + link);
        }
        if (row.supplied("delay_step")) {
            const auto step = row.text("delay_step");
            if (step == "upkeep") e.delay_step = trigger_step::upkeep;
            else if (step == "end") e.delay_step = trigger_step::end;
            else if (step == "your_next_main") e.delay_your_main = true;
            else throw std::runtime_error("unknown delay_step: " + step);
            if (e.action != effect_action::schedule) throw std::runtime_error("delay_step belongs to schedule");
        }
        if (row.supplied("amount_x")) e.amount_is_x = row.flag("amount_x");
        if (e.amount_is_x && e.amount != 0) throw std::runtime_error("amount_x needs amount 0");
        if ((e.amount_is_target_mana_value || e.amount_is_target_power || e.amount_is_moved_mana_value ||
             e.amount_is_colors_spent || e.amount_is_source_counters) &&
            (e.amount != 0 || e.amount_is_x))
            throw std::runtime_error("amount_from needs amount 0 and no amount_x");
        if (row.supplied("condition")) {
            const auto condition = row.text("condition");
            if (condition == "threshold") e.condition = effect_condition::threshold;
            else if (condition == "no_threshold") e.condition = effect_condition::no_threshold;
            else if (condition == "if_you_did") e.condition = effect_condition::if_you_did;
            else if (condition == "kicked") e.condition = effect_condition::kicked;
            else if (condition == "not_kicked") e.condition = effect_condition::not_kicked;
            else if (condition == "target_matches") e.condition = effect_condition::target_matches;
            else if (condition == "delirium") e.condition = effect_condition::delirium;
            else if (condition == "no_delirium") e.condition = effect_condition::no_delirium;
            else if (condition == "alternative_paid") e.condition = effect_condition::alternative_paid;
            else if (condition == "city_blessing") e.condition = effect_condition::city_blessing;
            else if (condition == "opponent_lost_life") e.condition = effect_condition::opponent_lost_life;
            else if (condition == "source_counters_at_least")
                e.condition = effect_condition::source_counters_at_least;
            else if (condition == "no_source_counters") e.condition = effect_condition::no_source_counters;
            else if (condition == "controls_at_least") e.condition = effect_condition::controls_at_least;
            else if (condition == "graveyard_at_least") e.condition = effect_condition::graveyard_at_least;
            else if (condition == "target_card_matches") e.condition = effect_condition::target_card_matches;
            else if (condition == "revolt") e.condition = effect_condition::revolt;
            else if (condition == "library_empty") e.condition = effect_condition::library_empty;
            else if (condition == "nth_resolution") e.condition = effect_condition::nth_resolution;
            else if (condition == "not_nth_resolution") e.condition = effect_condition::not_nth_resolution;
            else if (condition == "target_mv_at_most_colors_spent")
                e.condition = effect_condition::target_mv_at_most_colors_spent;
            else if (condition == "source_matches") e.condition = effect_condition::source_matches;
            else if (condition == "if_you_didnt") e.condition = effect_condition::if_you_didnt;
            else if (condition == "lost_flip") e.condition = effect_condition::lost_flip;
            else if (condition == "won_flip") e.condition = effect_condition::won_flip;
            else if (condition == "no_target_chosen") e.condition = effect_condition::no_target_chosen;
            else if (condition == "monarch") e.condition = effect_condition::monarch;
            else if (condition == "it_returned_to_you") e.condition = effect_condition::it_returned_to_you;
            else if (condition == "not_escaped") e.condition = effect_condition::not_escaped;
            else if (condition == "sacrificed_matches") e.condition = effect_condition::sacrificed_matches;
            else if (condition == "looked_at_library") e.condition = effect_condition::looked_at_library;
            else if (condition == "another_target") e.condition = effect_condition::another_target;
            else if (condition == "source_saddled") e.condition = effect_condition::source_saddled;
            else if (condition == "source_not_saddled") e.condition = effect_condition::source_not_saddled;
            else if (condition == "library_at_most") e.condition = effect_condition::library_at_most;
            else if (condition == "target_was_yours") e.condition = effect_condition::target_was_yours;
            else if (condition == "cards_drawn_at_least") e.condition = effect_condition::cards_drawn_at_least;
            else if (condition == "life_at_most") e.condition = effect_condition::life_at_most;
            else if (condition == "exiled_creature") e.condition = effect_condition::exiled_creature;
            else if (condition == "discarded_nonland") e.condition = effect_condition::discarded_nonland;
            else if (condition == "cast_from_exile") e.condition = effect_condition::cast_from_exile;
            else if (condition == "not_cast_from_exile") e.condition = effect_condition::not_cast_from_exile;
            else throw std::runtime_error("Unknown effect condition: " + condition);
        }
        const bool counts = e.condition == effect_condition::controls_at_least;
        const bool card_matches = e.condition == effect_condition::target_card_matches ||
                                  e.condition == effect_condition::source_matches ||
                                  e.condition == effect_condition::sacrificed_matches;
        if (row.supplied("condition_filter") != (e.condition == effect_condition::target_matches || counts || card_matches))
            throw std::runtime_error(
                "condition_filter belongs to (and is needed by) target_matches, target_card_matches, source_matches, "
                "sacrificed_matches "
                "and controls_at_least");
        if (card_matches) e.condition_filter = parse_target_filter(row.text("condition_filter"));
        e.condition_count = row.integer("condition_count");
        const bool nth = e.condition == effect_condition::nth_resolution ||
                         e.condition == effect_condition::not_nth_resolution;
        if ((e.condition_count > 0) != (counts || e.condition == effect_condition::graveyard_at_least || nth ||
                                        e.condition == effect_condition::source_counters_at_least ||
                                        e.condition == effect_condition::library_at_most ||
                                        e.condition == effect_condition::life_at_most ||
                                        e.condition == effect_condition::cards_drawn_at_least))
            throw std::runtime_error(
                "controls_at_least, graveyard_at_least, nth_resolution, not_nth_resolution, source_counters_at_least and "
                "library_at_most need a positive condition_count, and only they have one");
        if (nth && e.event != effect_event::activated && e.event != effect_event::triggered)
            throw std::runtime_error("nth_resolution and not_nth_resolution are for activated and triggered abilities");
        if (counts) e.condition_filter = parse_target_filter(row.text("condition_filter"), true);
        if (e.condition == effect_condition::target_matches) {
            if (!is_chosen_target_kind(e.target) && e.target != target_kind::created_token &&
                e.target != target_kind::previous_target)
                throw std::runtime_error("target_matches needs a chosen target, 'previous_target' or 'created_token'");
            e.condition_filter = parse_target_filter(row.text("condition_filter"));
            if (e.condition_filter.another)
                throw std::runtime_error("condition_filter can't use 'another'");
        }
        if (e.condition == effect_condition::another_target && !is_chosen_target_kind(e.target) &&
            e.target != target_kind::previous_target)
            throw std::runtime_error("another_target needs a chosen target or 'previous_target'");
        if (row.supplied("mode")) {
            e.mode = row.integer("mode");
            if (e.mode < 1 || e.event == effect_event::delayed)
                throw std::runtime_error("mode belongs to a spell's own effects or a triggered or activated ability's");
            if (e.condition == effect_condition::if_you_did || e.condition == effect_condition::if_you_didnt ||
                e.target == target_kind::previous_target)
                throw std::runtime_error("a modal instruction can't depend on an earlier instruction");
        }
        if (row.supplied("optional")) e.optional = row.flag("optional");
        if (row.supplied("unless_pays") || row.supplied("spell_destination") || row.supplied("unless_pays_life") ||
            row.supplied("unless_discards")) {
            const bool pays_to_copy = e.action == effect_action::copy_spell && row.supplied("unless_pays") &&
                                      !row.supplied("spell_destination") && !row.supplied("unless_pays_life") &&
                                      !row.supplied("unless_discards");
            if (e.action != effect_action::counter && !pays_to_copy)
                throw std::runtime_error("unless_pays, unless_pays_life and spell_destination are only valid on counter "
                                         "(and unless_pays on copy_spell)");
            counter_spec spec;
            if (row.supplied("unless_pays")) {
                const auto cost = parse_mana_cost(row.text("unless_pays"));
                if (cost.mana_value() <= 0 || cost.x_count > 0 || !cost.hybrid.empty() ||
                    std::any_of(cost.phyrexian.begin(), cost.phyrexian.end(), [](int n) { return n > 0; }))
                    throw std::runtime_error("unless_pays needs a plain mana cost such as {2}");
                spec.unless_pays = cost;
            }
            if (row.supplied("unless_pays_life")) {
                spec.unless_pays_life = row.integer("unless_pays_life");
                if (spec.unless_pays_life <= 0 || spec.unless_pays)
                    throw std::runtime_error("unless_pays_life needs a positive amount and no unless_pays");
            }
            if (row.supplied("unless_discards")) {
                spec.unless_discards = row.flag("unless_discards");
                if (spec.unless_pays || spec.unless_pays_life > 0 || e.optional)
                    throw std::runtime_error("unless_discards is the counter's only way out");
            }
            if (row.supplied("spell_destination")) {
                const auto where = row.text("spell_destination");
                if (where == "library_top") spec.destination = spell_destination::library_top;
                else if (where == "hand") spec.destination = spell_destination::hand;
                else if (where == "exile") spec.destination = spell_destination::exile;
                else throw std::runtime_error("unknown spell_destination: " + where);
            }
            if ((spec.unless_pays || spec.unless_pays_life > 0) && e.optional && e.action == effect_action::counter)
                throw std::runtime_error("an optional counter can't have unless_pays");
            set_details(std::move(spec));
        }
        if (row.supplied("target_filter")) {
            e.filter = parse_target_filter(row.text("target_filter"), true);
            if (e.target == target_kind::any && row.text("target_filter") != "another")
                throw std::runtime_error("target 'any' takes only target_filter 'another' (\"any other target\")");
        }
        if (row.supplied("exile_if_dies")) e.exile_if_dies = row.flag("exile_if_dies");
        if (row.supplied("mana_until_end_of_combat")) {
            e.mana_until_end_of_combat = row.flag("mana_until_end_of_combat");
            if (e.mana_until_end_of_combat &&
                (e.action != effect_action::add_mana || e.mana().size() != 1 || e.amount_is_x))
                throw std::runtime_error("mana_until_end_of_combat is for add_mana with one fixed output");
        }
        if (row.supplied("copy_add_type")) {
            e.copy_add_type = parse_card_type(row.text("copy_add_type"));
            if (e.action != effect_action::create_token_copy && e.action != effect_action::become_copy)
                throw std::runtime_error("copy_add_type is for create_token_copy and become_copy");
        }
        if (row.supplied("copy_keeps_ability")) {
            e.copy_keeps_ability = row.flag("copy_keeps_ability");
            if (e.copy_keeps_ability && (e.action != effect_action::become_copy || e.event != effect_event::activated))
                throw std::runtime_error("copy_keeps_ability is for an activated ability's become_copy");
        }
        if (row.supplied("copy_for_others")) {
            e.copy_for_others = row.flag("copy_for_others");
            if (e.copy_for_others && e.action != effect_action::create_token_copy)
                throw std::runtime_error("copy_for_others is for create_token_copy");
        }
        if (row.supplied("copy_power") || row.supplied("copy_toughness")) {
            if (!row.supplied("copy_power") || !row.supplied("copy_toughness") ||
                e.action != effect_action::create_token_copy)
                throw std::runtime_error("copy_power and copy_toughness go together, on create_token_copy");
            e.copy_power = row.integer("copy_power");
            e.copy_toughness = row.integer("copy_toughness");
            if (*e.copy_power < 0 || *e.copy_toughness < 0)
                throw std::runtime_error("copy_power and copy_toughness can't be negative");
        }
        if (row.supplied("copy_no_mana_cost")) e.copy_no_mana_cost = row.flag("copy_no_mana_cost");
        if (row.supplied("copy_colors")) e.copy_colors = parse_colors(row.text("copy_colors"));
        if (row.supplied("copy_subtype")) e.copy_subtypes = read_subtype_list(row.text("copy_subtype"));
        if ((e.copy_no_mana_cost || e.copy_colors || !e.copy_subtypes.empty()) &&
            e.action != effect_action::create_token_copy)
            throw std::runtime_error("copy_no_mana_cost, copy_colors and copy_subtype are for create_token_copy");
        if (e.copy_colors && !e.copy_no_mana_cost)
            throw std::runtime_error("copy_colors needs copy_no_mana_cost (its mana cost would color it too)");
        if (row.supplied("connive")) {
            e.connive = row.flag("connive");
            if (e.connive && (e.action != effect_action::draw || e.target != target_kind::you))
                throw std::runtime_error("connive marks a draw for 'you'");
        }
    } catch (const std::exception& error) {
        throw std::runtime_error(card_name + ": " + error.what());
    }
    return e;
}

static bool read_flag(sqlite3_stmt* statement, int column, const char* label) {
    const auto value = sqlite3_column_int64(statement, column);
    if (sqlite3_column_type(statement, column) != SQLITE_INTEGER || (value != 0 && value != 1))
        throw std::runtime_error(std::string(label) + " must be 0 or 1");
    return value == 1;
}

static activation_condition read_condition(sqlite3_stmt* statement, int kind_column, int argument_column) {
    const bool has_kind = sqlite3_column_type(statement, kind_column) != SQLITE_NULL;
    const bool has_argument = sqlite3_column_type(statement, argument_column) != SQLITE_NULL;
    activation_condition condition;
    if (!has_kind) {
        if (has_argument) throw std::runtime_error("condition_argument requires a condition");
        return condition;
    }
    const auto kind = column_string(statement, kind_column);
    if (kind == "control_subtype") {
        condition.kind = activation_condition_kind::control_subtype;
        if (!has_argument) throw std::runtime_error("control_subtype needs subtypes in condition_argument");
        condition.subtypes = split_alternatives(column_string(statement, argument_column));
        for (const auto& subtype : condition.subtypes)
            if (subtype.empty() || subtype.find_first_of(" \t\r\n") == 0)
                throw std::runtime_error("condition_argument must list subtypes separated by '|'");
        return condition;
    }
    if (kind == "control_artifacts_at_least") {
        condition.kind = activation_condition_kind::control_artifacts_at_least;
        if (!has_argument) throw std::runtime_error("control_artifacts_at_least needs a count");
        const auto text = column_string(statement, argument_column);
        int count = 0;
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), count);
        if (parsed.ec != std::errc{} || parsed.ptr != text.data() + text.size() || count <= 0)
            throw std::runtime_error("control_artifacts_at_least needs a positive count");
        condition.count = count;
        return condition;
    }
    if (kind == "entered_this_turn_or_control_basic")
        condition.kind = activation_condition_kind::entered_this_turn_or_control_basic;
    else if (kind == "exactly_seven_cards_in_hand")
        condition.kind = activation_condition_kind::exactly_seven_cards_in_hand;
    else if (kind == "your_turn")
        condition.kind = activation_condition_kind::your_turn;
    else if (kind == "attached")
        condition.kind = activation_condition_kind::attached;
    else if (kind == "delirium")
        condition.kind = activation_condition_kind::delirium;
    else if (kind == "no_charge_counters")
        condition.kind = activation_condition_kind::no_charge_counters;
    else if (kind == "attacked_this_turn")
        condition.kind = activation_condition_kind::attacked_this_turn;
    else if (kind == "control_matching") {
        if (!has_argument) throw std::runtime_error("control_matching needs a target filter in condition_argument");
        condition.kind = activation_condition_kind::control_matching;
        condition.filter = parse_target_filter(column_string(statement, argument_column));
        for (const auto& alternative : condition.filter.alternatives)
            if (alternative.controller != filter_controller::any || alternative.attacking)
                throw std::runtime_error("control_matching names what you control: no controller or attacking terms");
        if (condition.filter.uses_x() || condition.filter.another)
            throw std::runtime_error("control_matching has no X or 'another'");
        return condition;
    }
    else
        throw std::runtime_error("Unknown activation condition: " + kind);
    if (has_argument) throw std::runtime_error(kind + " takes no condition_argument");
    return condition;
}

static int read_life_cost(sqlite3_stmt* statement, int column) {
    const int life = read_int_value(statement, column, "life cost");
    if (life < 0) throw std::runtime_error("life cost cannot be negative");
    return life;
}

static target_filter read_sacrifice_filter(const std::string& text) {
    auto filter = parse_target_filter(text);
    for (const auto& alternative : filter.alternatives)
        if (alternative.controller != filter_controller::any || alternative.tapped)
            throw std::runtime_error("a sacrifice filter can't name a controller or tapped state");
    return filter;
}

static activated_ability read_activation_row(const named_row& row, const std::string& card_name) {
    try {
        activated_ability ability;
        ability.index = read_ability_index(row.statement(), row.index("ability_index"));
        ability.mana = parse_mana_cost(row.text("mana_cost"));
        ability.tap_source = row.flag("tap_source");
        const auto sacrifice = row.text("sacrifice");
        const bool has_filter = row.supplied("sacrifice_filter");
        if (sacrifice == "source") {
            ability.sacrifice_source = true;
        } else if (sacrifice == "permanent" || sacrifice == "another") {
            ability.sacrifices.push_back({has_filter ? read_sacrifice_filter(row.text("sacrifice_filter"))
                                                     : target_filter{}, sacrifice == "another"});
        } else if (sacrifice != "none") {
            throw std::runtime_error("Unknown sacrifice cost: " + sacrifice);
        }
        if (has_filter && ability.sacrifices.empty())
            throw std::runtime_error("sacrifice_filter needs sacrifice 'permanent' or 'another'");
        const int sacrifice_count = row.integer("sacrifice_count");
        if (sacrifice_count < 1 || (sacrifice_count > 1 && ability.sacrifices.empty()))
            throw std::runtime_error("sacrifice_count is 1 or more, and goes with sacrifice 'permanent' or 'another'");
        for (int i = 1; i < sacrifice_count; ++i) {
            ability.sacrifices.push_back(sacrifice_requirement{ability.sacrifices.front()});
            ability.sacrifices.back().repeated = true;
        }
        ability.return_source_to_hand = row.flag("return_to_hand");
        ability.sorcery_speed = row.flag("sorcery_speed");
        ability.life = read_life_cost(row.statement(), row.index("life"));
        ability.condition = read_condition(row.statement(), row.index("condition"), row.index("condition_argument"));
        ability.from_hand = row.flag("from_hand");
        ability.exile_source = row.flag("exile_source");
        if (row.supplied("return_filter")) ability.return_filter = read_sacrifice_filter(row.text("return_filter"));
        if (row.supplied("x_from_counters")) ability.x_from_counters = parse_counter_kind(row.text("x_from_counters"));
        if ((ability.exile_source || ability.return_filter || !ability.x_from_counters.empty()) &&
            (ability.from_hand || row.flag("from_graveyard") || row.supplied("loyalty") || row.integer("crew") > 0 ||
             row.flag("return_to_hand") || (ability.exile_source && ability.sacrifice_source) || ability.mana.x_count > 0))
            throw std::runtime_error("exile_source, return_filter and x_from_counters are for a permanent's ability "
                                     "without {X}, loyalty, crew or return_to_hand");
        ability.from_exile = row.flag("from_exile");
        ability.exile_hand_cost = row.integer("exile_hand_cost");
        if (ability.exile_hand_cost < 0 || (ability.from_exile && (ability.from_hand || row.flag("from_graveyard") || ability.tap_source ||
                                                                   ability.sacrifice_source || row.supplied("loyalty"))))
            throw std::runtime_error("a from_exile ability has no cost that needs a permanent");
        ability.ninjutsu = row.flag("ninjutsu");
        if (ability.ninjutsu && !ability.from_hand) throw std::runtime_error("ninjutsu is activated from hand: from_hand 1");
        ability.from_graveyard = row.flag("from_graveyard");
        ability.stays_in_graveyard = row.flag("stays_in_graveyard");
        if (ability.stays_in_graveyard && !ability.from_graveyard && !ability.from_hand)
            throw std::runtime_error("stays_in_graveyard goes with from_graveyard 1, or from_hand 1 (it stays there)");
        ability.waterbend = row.flag("waterbend");
        if (ability.waterbend && (ability.mana.generic_cost == 0 || row.supplied("tap_filter") || row.integer("crew") > 0 ||
                                  ability.from_hand || ability.from_graveyard))
            throw std::runtime_error("waterbend is a permanent's ability with generic mana, and no crew or tap_filter");
        if (row.supplied("tap_filter")) {
            ability.tap_filter = parse_target_filter(row.text("tap_filter"));
            if (ability.tap_filter->empty() || ability.tap_filter->uses_x() || row.integer("crew") > 0)
                throw std::runtime_error("tap_filter names the permanent to tap, without X, on an ability without crew");
        }
        if (row.supplied("remove_counter_kind")) {
            const auto kind = row.text("remove_counter_kind");
            ability.remove_counter_kind = kind == "any" ? kind : parse_counter_kind(kind);
            ability.remove_counter_count = row.integer("remove_counter_count");
            if (ability.remove_counter_count <= 0) throw std::runtime_error("removing counters needs a count above 0");
        } else if (row.integer("remove_counter_count") != 0) {
            throw std::runtime_error("remove_counter_count needs remove_counter_kind");
        }
        ability.discard_cost = row.integer("discard_cost");
        ability.exile_graveyard_cost = row.integer("exile_graveyard_cost");
        if (ability.discard_cost < 0 || ability.exile_graveyard_cost < 0)
            throw std::runtime_error("discard_cost and exile_graveyard_cost can't be negative");
        if (ability.mana.x_count > 0 && ability.from_hand)
            throw std::runtime_error("{X} in an activation cost needs a battlefield source");
        ability.exhaust = row.flag("exhaust");
        ability.once_each_turn = row.flag("once_each_turn");
        if (ability.once_each_turn && (ability.from_hand || ability.from_graveyard || ability.loyalty))
            throw std::runtime_error("once_each_turn is for a permanent's activated ability");
        if (ability.from_hand && (ability.tap_source || ability.sacrifice_source || !ability.sacrifices.empty() ||
                                  ability.remove_counter_count > 0 || ability.discard_cost > 0 ||
                                  ability.exile_graveyard_cost > 0 || ability.return_source_to_hand ||
                                  ability.condition.kind != activation_condition_kind::none))
            throw std::runtime_error("an ability activated from hand cannot tap, sacrifice, discard, exile or have a condition");
        if (ability.from_graveyard && (ability.from_hand || ability.tap_source || ability.sacrifice_source ||
                                       !ability.sacrifices.empty() || ability.remove_counter_count > 0 ||
                                       ability.discard_cost > 0 || ability.exile_graveyard_cost > 0 ||
                                       ability.return_source_to_hand || row.supplied("loyalty") ||
                                       row.integer("crew") > 0))
            throw std::runtime_error("an ability activated from the graveyard exiles its card and pays mana or life, "
                                     "nothing else");
        if (ability.return_source_to_hand && ability.sacrifice_source)
            throw std::runtime_error("a source can't be both sacrificed and returned to hand");
        if (row.supplied("loyalty")) ability.loyalty = row.integer("loyalty");
        ability.loyalty_x = row.flag("loyalty_x");
        if (ability.loyalty_x && ability.loyalty != 0) throw std::runtime_error("-X loyalty needs loyalty 0");
        if (ability.exhaust && (ability.loyalty || ability.from_hand))
            throw std::runtime_error("exhaust is for a permanent's own activated ability, not a loyalty or hand ability");
        if (ability.loyalty && (!ability.mana.is_free() || ability.tap_source || ability.sacrifice_source ||
                                !ability.sacrifices.empty() || ability.return_source_to_hand ||
                                ability.sorcery_speed || ability.life > 0 || ability.from_hand ||
                                ability.remove_counter_count > 0 || ability.discard_cost > 0 ||
                                ability.exile_graveyard_cost > 0 ||
                                ability.condition.kind != activation_condition_kind::none))
            throw std::runtime_error("a loyalty ability has no cost but its loyalty and no condition");
        ability.crew = row.integer("crew");
        ability.saddle = row.flag("saddle");
        if (ability.saddle && (ability.crew <= 0 || ability.sorcery_speed))
            throw std::runtime_error("saddle needs crew N (its power) and is a sorcery by itself (sorcery_speed 0)");
        ability.level_up = row.integer("level_up");
        if (ability.level_up != 0 && (ability.level_up < 2 || !ability.sorcery_speed || ability.tap_source ||
                                      ability.sacrifice_source || !ability.sacrifices.empty() || ability.loyalty ||
                                      ability.from_hand || ability.crew > 0 || ability.life > 0 ||
                                      ability.condition.kind != activation_condition_kind::none))
            throw std::runtime_error("level_up is 2 or more, on a sorcery-speed ability that costs only mana");
        if (ability.crew > 0 && (!ability.mana.is_free() || ability.tap_source || ability.sacrifice_source ||
                                 !ability.sacrifices.empty() || ability.return_source_to_hand || ability.exhaust ||
                                 ability.sorcery_speed || ability.life > 0 || ability.from_hand || ability.loyalty ||
                                 ability.remove_counter_count > 0 || ability.discard_cost > 0 ||
                                 ability.exile_graveyard_cost > 0 ||
                                 ability.condition.kind != activation_condition_kind::none))
            throw std::runtime_error("crew is an ability's whole cost");
        if (row.supplied("cost_reduction_filter")) {
            ability.cost_reduction_filter = read_sacrifice_filter(row.text("cost_reduction_filter"));
            if (ability.cost_reduction_filter.empty())
                throw std::runtime_error("cost_reduction_filter can't be empty");
            if (ability.mana.generic_cost == 0)
                throw std::runtime_error("cost_reduction_filter reduces generic mana, and the cost has none");
        }
        ability.gained = row.integer("gained");
        if (ability.gained < 0 || (ability.gained > 0 && (ability.from_hand || ability.from_graveyard ||
                                                          ability.loyalty || ability.crew > 0)))
            throw std::runtime_error("gained is a positive key, on a battlefield ability that isn't loyalty or crew");
        return ability;
    } catch (const std::exception& error) {
        throw std::runtime_error(card_name + ": " + error.what());
    }
}

static mana_ability read_mana_ability_row(const named_row& row, const std::string& card_name) {
    try {
        mana_ability ability;
        ability.index = read_ability_index(row.statement(), row.index("ability_index"));
        ability.cost = parse_mana_cost(row.text("mana_cost"));
        ability.tap_source = row.flag("tap_source");
        ability.life = read_life_cost(row.statement(), row.index("life"));
        ability.sacrifice_source = row.flag("sacrifice_source");
        if (row.supplied("sacrifice_filter"))
            ability.sacrifices.push_back({read_sacrifice_filter(row.text("sacrifice_filter")), false});
        ability.exile_from_hand = row.flag("exile_from_hand");
        ability.self_damage = row.integer("self_damage");
        if (ability.self_damage < 0) throw std::runtime_error("self_damage cannot be negative");
        ability.options = parse_produced_options(row.text("produces"));
        ability.condition = read_condition(row.statement(), row.index("condition"), row.index("condition_argument"));
        ability.discard_hand = row.flag("discard_hand");
        const auto multiplier = row.text("multiplier");
        if (multiplier == "creatures_you_control") ability.multiplier = mana_multiplier::creatures_you_control;
        else if (multiplier == "artifacts_you_control") ability.multiplier = mana_multiplier::artifacts_you_control;
        else if (multiplier == "charge_counters") ability.multiplier = mana_multiplier::charge_counters;
        else if (multiplier != "one") throw std::runtime_error("Unknown multiplier: " + multiplier);
        const auto restriction = row.text("spend_restriction");
        if (restriction == "artifact_spells") ability.restriction = mana_restriction::artifact_spells;
        else if (restriction == "legendary_spells_uncounterable")
            ability.restriction = mana_restriction::legendary_spells_uncounterable;
        else if (restriction == "not_nonartifact_spells") ability.restriction = mana_restriction::not_nonartifact_spells;
        else if (restriction == "creature_spells_haste") ability.restriction = mana_restriction::creature_spells_haste;
        else if (restriction != "none") throw std::runtime_error("Unknown spend restriction: " + restriction);
        ability.exert = row.flag("exert");
        if (ability.exert && (ability.exile_from_hand || ability.sacrifice_source))
            throw std::runtime_error("exert is for a permanent that stays on the battlefield");
        if (ability.cost.x_count > 0 || ability.cost.phyrexian_count() > 0)
            throw std::runtime_error("{X} and Phyrexian symbols in mana ability costs are not supported");
        if (ability.sacrifice_source && !ability.sacrifices.empty())
            throw std::runtime_error("a mana ability sacrifices either its source or sacrifice_filter");
        if (ability.exile_from_hand && (ability.tap_source || ability.sacrifice_source || !ability.sacrifices.empty()))
            throw std::runtime_error("a hand mana ability cannot also tap or sacrifice its source");
        if (row.supplied("tap_filter")) {
            ability.tap_cost = parse_target_filter(row.text("tap_filter"));
            if (ability.tap_cost->empty() || ability.tap_source || ability.exile_from_hand || ability.sacrifice_source ||
                !ability.sacrifices.empty())
                throw std::runtime_error("tap_filter names what is tapped instead of the source ({T}), and the "
                                         "source stays");
            for (const auto& alternative : ability.tap_cost->alternatives)
                if (alternative.tapped || alternative.attacking || alternative.controller != filter_controller::any)
                    throw std::runtime_error("tap_filter is an untapped permanent you control: no tapped, attacking "
                                             "or controller terms");
        }
        if (row.supplied("remove_counter_kind")) {
            ability.remove_counter_kind = parse_counter_kind(row.text("remove_counter_kind"));
            if (ability.remove_counter_kind == "any") throw std::runtime_error("a mana ability removes a named counter kind");
            ability.remove_counter_count = row.integer("remove_counter_count");
            if (ability.remove_counter_count <= 0) throw std::runtime_error("removing counters needs a count above 0");
            if (ability.exile_from_hand || ability.sacrifice_source)
                throw std::runtime_error("counters come off a source that stays on the battlefield");
        } else if (row.integer("remove_counter_count") != 0) {
            throw std::runtime_error("remove_counter_count needs remove_counter_kind");
        }
        ability.sacrifice_if_no_counters = row.flag("sacrifice_if_no_counters");
        if (ability.sacrifice_if_no_counters && ability.remove_counter_count == 0)
            throw std::runtime_error("sacrifice_if_no_counters needs remove_counter_kind");
        ability.exhaust = row.flag("exhaust");
        ability.once_per_turn = row.flag("once_per_turn");
        if ((ability.exhaust || ability.once_per_turn) && ability.exile_from_hand)
            throw std::runtime_error("exhaust and once_per_turn are for a permanent's mana ability");
        if (row.supplied("variable")) {
            const auto variable = row.text("variable");
            const auto single = [](const mana_cost& option) { return option.mana_value() == 1; };
            if (variable == "imprinted_colors") {
                ability.variable = mana_variable::imprinted_colors;
                if (!std::all_of(ability.options.begin(), ability.options.end(), [&](const mana_cost& option) {
                        return single(option) && option.colorless_cost == 0;
                    }))
                    throw std::runtime_error("imprinted_colors chooses among single colored mana options");
            } else if (variable == "noted_mana") {
                ability.variable = mana_variable::noted_mana;
                if (!std::all_of(ability.options.begin(), ability.options.end(), single))
                    throw std::runtime_error("noted_mana chooses among single mana options");
            } else if (variable == "luck_counter") {
                ability.variable = mana_variable::luck_counter;
                if (ability.options.size() < 2) throw std::runtime_error("luck_counter needs an option without the counter and others with it");
            } else if (variable == "source_power") {
                ability.variable = mana_variable::source_power;
                if (ability.options.size() != 2 || !single(ability.options[0]) || !single(ability.options[1]))
                    throw std::runtime_error("source_power combines exactly two single-mana options");
            } else {
                throw std::runtime_error("Unknown variable: " + variable);
            }
            if (ability.exile_from_hand || ability.multiplier != mana_multiplier::one)
                throw std::runtime_error("a variable mana ability belongs to a permanent and has no multiplier");
        }
        ability.gained = row.integer("gained");
        if (ability.gained < 0 || (ability.gained > 0 && ability.exile_from_hand))
            throw std::runtime_error("gained is a positive key, on a battlefield mana ability");
        return ability;
    } catch (const std::exception& error) {
        throw std::runtime_error(card_name + ": mana ability: " + error.what());
    }
}

static graveyard_casting read_graveyard_casting(const named_row& row, const std::string& card_name) {
    try {
        const auto exile = sqlite3_column_int64(row.statement(), row.index("exile_on_leave_stack"));
        if (sqlite3_column_type(row.statement(), row.index("exile_on_leave_stack")) != SQLITE_INTEGER || (exile != 0 && exile != 1))
            throw std::runtime_error("exile_on_leave_stack must be 0 or 1");
        graveyard_casting casting{parse_mana_cost(row.text("mana_cost")), exile == 1};
        casting.escape_exiles = row.integer("escape_exiles");
        if (casting.escape_exiles < 0) throw std::runtime_error("escape_exiles can't be negative");
        casting.escape_types = row.integer("escape_types");
        if (casting.escape_types < 0 || (casting.escape_types > 0 && (casting.escape_exiles > 0 || casting.exile_on_leave_stack)))
            throw std::runtime_error("escape_types is an escape cost of its own");
        if (casting.escape_exiles > 0 && casting.exile_on_leave_stack)
            throw std::runtime_error("escape doesn't exile the spell as it leaves the stack");
        casting.by_bestow = row.flag("by_bestow");
        if (casting.by_bestow && (casting.escape_exiles > 0 || casting.escape_types > 0 || casting.exile_on_leave_stack))
            throw std::runtime_error("by_bestow is a way of its own to cast it from the graveyard");
        if (row.supplied("sacrifice_filter")) casting.sacrifice_filter = read_sacrifice_filter(row.text("sacrifice_filter"));
        return casting;
    } catch (const std::exception& error) {
        throw std::runtime_error(card_name + ": " + error.what());
    }
}

static card& card_for_id(std::vector<card>& cards,
                         const std::unordered_map<int, std::size_t>& index_by_id,
                         int card_id, const std::string& table) {
    const auto found = index_by_id.find(card_id);
    if (found == index_by_id.end()) {
        throw std::runtime_error(table + " lists card_id " + std::to_string(card_id)
                                 + ", but no card has that id");
    }
    return cards[found->second];
}

static void validate_graveyard_effect(const card& c, const effect& e, bool hits_players) {
    const bool battlefield_return = e.action == effect_action::return_graveyard_to_battlefield ||
                                    e.action == effect_action::return_graveyard_to_owner_battlefield;
    const bool card_move = battlefield_return || e.action == effect_action::return_graveyard_to_hand ||
                           e.action == effect_action::exile_graveyard_card ||
                           e.action == effect_action::graveyard_to_library_top ||
                           e.action == effect_action::graveyard_to_library_bottom;
    const bool takes_graveyard_target = is_graveyard_card_target(e.target);
    const bool grants_cast = e.action == effect_action::grant_temporary_cast;
    const bool aura = e.action == effect_action::enchant || e.action == effect_action::return_and_attach;
    const bool copied = e.action == effect_action::become_copy ||
                        e.action == effect_action::weld;
    if ((card_move && !takes_graveyard_target) ||
        (takes_graveyard_target && !card_move && !grants_cast && !aura && !copied))
        throw std::runtime_error(c.card_name + ": graveyard card moves require a graveyard card target");
    if ((grants_cast && ((!takes_graveyard_target && e.target != target_kind::exile_card) || e.amount != 0)) ||
        (e.target == target_kind::exile_card && !grants_cast))
        throw std::runtime_error(c.card_name + ": temporary casting requires a graveyard or exile card target and amount 0");
    if (battlefield_return) {
        if (e.target == target_kind::graveyard_card || e.target == target_kind::own_graveyard_card ||
            (e.amount != 0 && e.amount != 1))
            throw std::runtime_error(c.card_name + ": battlefield return requires a creature or permanent filter and amount 0 or 1");
    } else if (card_move && e.amount != 0) {
        throw std::runtime_error(c.card_name + ": a graveyard move requires amount 0");
    }
    if (e.action == effect_action::mill && (!hits_players || e.amount <= 0))
        throw std::runtime_error(c.card_name + ": mill requires a player recipient and positive amount");
    if ((e.action == effect_action::exile_graveyard || e.action == effect_action::graveyard_to_bottom) &&
        (!hits_players || e.amount != 0))
        throw std::runtime_error(c.card_name + ": exile_graveyard and graveyard_to_bottom need a player recipient and amount 0");
}

static bool is_chosen_target_kind(target_kind kind) {
    return kind == target_kind::any || kind == target_kind::creature || kind == target_kind::player ||
           kind == target_kind::spell || kind == target_kind::permanent || kind == target_kind::exile_card ||
           kind == target_kind::target_opponent || is_graveyard_card_target(kind) || kind == target_kind::ability ||
           kind == target_kind::spell_or_ability || kind == target_kind::spell_or_permanent;
}
static bool one_player(target_kind kind) {
    return kind == target_kind::player || kind == target_kind::you || kind == target_kind::opponent ||
           kind == target_kind::each_opponent || kind == target_kind::target_controller ||
           kind == target_kind::target_opponent;
}
static bool reaches_players(target_kind kind) {
    return one_player(kind) || kind == target_kind::each_player || kind == target_kind::event_player;
}
static bool reaches_creatures(target_kind kind) {
    return kind == target_kind::creature || kind == target_kind::each_creature || kind == target_kind::self ||
           kind == target_kind::event_object || kind == target_kind::previous_target || kind == target_kind::attached ||
           kind == target_kind::event_attackers;
}
static bool permanent_has_x(const card& c) {
    return c.is_permanent() &&
           (c.cost.x_count > 0 || std::any_of(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
                return (option.kind == cost_option_kind::kicker && option.mana.x_count > 0) ||
                       option.kind == cost_option_kind::multikicker || option.kind == cost_option_kind::squad;
            }));
}

static bool positive_or_x(const effect& e) {
    return e.amount_is_x || e.special != special_amount::none ? e.amount == 0 : e.amount > 0;
}
static bool counted_copy(const effect& e) { return e.amount_is_storm || e.amount_is_replicate; }

static void validate_card_shape(const card& c, bool is_spell, bool is_land) {
    if (c.types.empty()) throw std::runtime_error(c.card_name + ": has no types in card_types");
    if (c.has_type(card_type::creature) && (!c.power || !c.toughness))
        throw std::runtime_error(c.card_name + ": creature is missing power or toughness");
    if (!c.has_type(card_type::creature) && (c.power || c.toughness) &&
        (!c.has_subtype("Vehicle") || !c.power || !c.toughness))
        throw std::runtime_error(c.card_name + ": only creatures and Vehicles have power and toughness");
    if (c.cast_from_graveyard && (is_land || (!is_spell && !c.is_permanent())))
        throw std::runtime_error(c.card_name + ": graveyard casting requires a nonland spell");
    const bool battlefield_source = !is_spell && (is_land || c.is_permanent());
    if (std::any_of(c.activated_abilities.begin(), c.activated_abilities.end(), [](const auto& ability) {
            return !ability.from_hand && !ability.from_graveyard;
        }) && !battlefield_source)
        throw std::runtime_error(c.card_name + ": activated abilities require a battlefield source");
    if (!c.produces.is_plain())
        throw std::runtime_error(c.card_name + ": produces must list fixed mana symbols");
    if (c.doesnt_untap && !is_land && !c.is_permanent())
        throw std::runtime_error(c.card_name + ": doesnt_untap requires a permanent");
    if (!c.zone_replacements.empty() && !battlefield_source)
        throw std::runtime_error(c.card_name + ": zone replacements require a permanent source");
    if (c.token && std::any_of(c.zone_replacements.begin(), c.zone_replacements.end(), [](const auto& rule) {
            return rule.kind == zone_replacement_kind::pay_life_or_enter_tapped ||
                   rule.kind == zone_replacement_kind::discard_land_or_graveyard;
        })) throw std::runtime_error(c.card_name + ": a token can't pay life or discard as it enters");
    if (is_land && std::any_of(c.zone_replacements.begin(), c.zone_replacements.end(), [](const auto& rule) {
            return rule.kind == zone_replacement_kind::discard_land_or_graveyard;
        })) throw std::runtime_error(c.card_name + ": discard_land_or_graveyard is for a nonland permanent");
    if (!battlefield_source &&
        std::any_of(c.draw_replacements.begin(), c.draw_replacements.end(), [](const auto& rule) {
            return rule.kind != draw_rule_kind::mill_and_return;
        })) throw std::runtime_error(c.card_name + ": static draw replacements require a permanent source");
    for (const auto& ability : c.mana_abilities)
        if (!ability.exile_from_hand && !is_land && !c.is_permanent())
            throw std::runtime_error(c.card_name + ": battlefield mana abilities require a permanent source");
    for (const auto& ability : c.activated_abilities) {
        if (std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
            return e.event == effect_event::activated && e.ability_index == ability.index;
        })) throw std::runtime_error(c.card_name + ": activated ability has no effect rows");
    }
}

static void validate_effect_event(const card& c, const effect& e, bool is_spell, bool is_land) {
    if (e.ability_index < 1 || (e.event == effect_event::cast && e.ability_index != 1))
        throw std::runtime_error(c.card_name + ": invalid ability index");
    if (e.event == effect_event::activated &&
        std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&](const activated_ability& ability) {
            return ability.index == e.ability_index;
        })) throw std::runtime_error(c.card_name + ": activated effect has no cost definition");
    if (c.is_permanent() && e.event == effect_event::cast && e.action != effect_action::enchant)
        throw std::runtime_error(c.card_name + ": permanents use 'enters', not 'cast'");
    if (is_spell && (e.event == effect_event::enters || e.event == effect_event::enters_tapped))
        throw std::runtime_error(c.card_name + ": instants/sorceries never enter the battlefield, use 'cast'");
    if (is_spell && (e.event == effect_event::other_creature_dies ||
                     e.event == effect_event::other_creature_you_control_enters ||
                     e.event == effect_event::land_you_control_enters))
        throw std::runtime_error(c.card_name + ": zone event watchers require a battlefield source");
    if (is_land && e.event == effect_event::cast)
        throw std::runtime_error(c.card_name + ": a land cannot have a spell effect");
    const bool scheduled_x = e.event == effect_event::delayed &&
        std::any_of(c.effects.begin(), c.effects.end(), [&e](const effect& other) {
            return other.action == effect_action::schedule && other.amount_is_target_mana_value &&
                   other.ability_index == e.ability_index && other.event != effect_event::delayed;
        });
    const bool loyalty_x = e.event == effect_event::activated &&
        std::any_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&e](const activated_ability& ability) {
            return ability.index == e.ability_index && ability.loyalty_x;
        });
    const bool activation_x = e.event == effect_event::activated &&
        std::any_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&e](const activated_ability& ability) {
            return ability.index == e.ability_index && ability.mana.x_count > 0;
        });
    const bool source_x = e.event == effect_event::triggered && permanent_has_x(c);
    const bool spell_x = e.event == effect_event::cast && !c.is_permanent() && c.cost.x_count > 0;
    if (e.amount_is_x && !scheduled_x && !loyalty_x && !activation_x && !source_x &&
        (e.event != effect_event::cast || (c.cost.x_count == 0 && !c.x_life_cost)))
        throw std::runtime_error(c.card_name + ": amount_x needs a spell with {X} in its cost, an X life cost, a -X loyalty cost, "
                                 "an activation cost with {X}, a permanent with X, or a schedule that fixes it");
    const bool x_targets_ok =
        (activation_x && !e.target_optional && (e.action == effect_action::untap || e.action == effect_action::tap)) ||
        ((spell_x || source_x) && e.target_optional &&
         (e.action == effect_action::damage || e.action == effect_action::destroy)) ||
        (e.any_targets && e.event == effect_event::cast && !c.is_permanent() && e.action == effect_action::return_to_hand) ||
        (e.event == effect_event::reflexive && e.target_optional && e.action == effect_action::tap_stun);
    if (e.targets_x && (!x_targets_ok || !is_chosen_target_kind(e.target) || e.target_group != 0 ||
                        e.divided || e.optional || e.condition != effect_condition::none || e.mode != 0 ||
                        std::count_if(c.effects.begin(), c.effects.end(), [&e](const effect& other) {
                            return other.targets_x && other.event == e.event && other.ability_index == e.ability_index;
                        }) != 1))
        throw std::runtime_error(c.card_name + ": targets_x is one tap or untap instruction of an activated ability "
                                 "with {X} in its cost, or one 'up to' damage or destroy instruction of a spell with "
                                 "{X} or a permanent with X's triggered ability; with a chosen target and no option, "
                                 "group, mode or condition");
    if (e.amount_multiplier != 1 &&
        !(e.amount_is_x || e.amount_is_target_mana_value || e.amount_is_target_power || e.amount_is_moved_mana_value ||
          e.amount_is_source_power || e.amount_is_count))
        throw std::runtime_error(c.card_name + ": amount_multiplier needs amount_x or amount_from");
    if (e.amount_is_over_fewest &&
        ((e.action != effect_action::sacrifice && e.action != effect_action::discard) || e.target != target_kind::each_player ||
         e.optional || (e.action == effect_action::sacrifice && e.card_choice().empty()) ||
         (e.action == effect_action::discard && !e.card_choice().empty())))
        throw std::runtime_error(c.card_name + ": amount_from 'over_fewest' is a sacrifice (with a choice_filter) or a "
                                 "discard (of any cards) for each player");
    if (e.amount_is_source_power && (e.event == effect_event::cast || !c.is_permanent()))
        throw std::runtime_error(c.card_name + ": amount_from 'source_power' needs a permanent's ability");
    const bool x_filter = e.filter.uses_x() || (e.search() && e.search()->filter.uses_x());
    const bool x_trigger =
        e.event == effect_event::triggered && c.is_permanent() &&
        (c.cost.x_count > 0 || std::any_of(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
             return option.kind == cost_option_kind::kicker && option.mana.x_count > 0;
         })) &&
        std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
            return ability.ability_index == e.ability_index && ability.condition.min_source_x > 0;
        });
    const bool x_counters =
        e.event == effect_event::activated &&
        std::any_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&](const activated_ability& each) {
            return each.index == e.ability_index && !each.x_from_counters.empty();
        });
    if (x_filter && !x_trigger && !x_counters && (e.event != effect_event::cast || (c.cost.x_count == 0 && !c.x_life_cost)))
        throw std::runtime_error(c.card_name + ": 'mv<=x' needs a spell with X");
    if (e.filter.uses_x() && e.target != target_kind::each_permanent && e.target != target_kind::each_creature &&
        !(x_trigger && (e.target == target_kind::creature || e.target == target_kind::permanent)))
        throw std::runtime_error(c.card_name + ": 'mv<=x' can't restrict a chosen target");
    if (e.action == effect_action::shuffle_self_into_library && (e.event != effect_event::cast || c.is_permanent()))
        throw std::runtime_error(c.card_name + ": shuffle_self_into_library belongs to an instant or sorcery");
    if (e.event == effect_event::put_into_graveyard_from_battlefield && !is_land && !c.is_permanent())
        throw std::runtime_error(c.card_name + ": put_into_graveyard_from_battlefield needs a permanent");
}

static void validate_target_filter(const card& c, const effect& e) {
    if (e.filter.empty() || e.action == effect_action::emblem_grant_keyword) return;
    const bool on_battlefield = e.target == target_kind::creature || e.target == target_kind::permanent ||
                                e.target == target_kind::each_creature || e.target == target_kind::each_permanent ||
                                e.target == target_kind::previous_target ||
                                e.target == target_kind::countered_source;
    if (!on_battlefield && e.target != target_kind::spell && e.target != target_kind::spell_or_permanent && e.target != target_kind::exile_card &&
        !is_graveyard_card_target(e.target) && e.target != target_kind::any)
        throw std::runtime_error(c.card_name + ": target_filter needs a chosen card, spell or permanent target");
    if (e.filter.another && ((!on_battlefield && e.target != target_kind::any) || (!c.is_permanent() && !c.has_type(card_type::land)) ||
                             e.event == effect_event::cast))
        throw std::runtime_error(c.card_name + ": 'another' needs a permanent's ability with a creature or permanent target");
    for (const auto& alternative : e.filter.alternatives) {
        if (alternative.tapped && !on_battlefield)
            throw std::runtime_error(c.card_name + ": tapped and untapped filter only permanents");
        if (alternative.controller != filter_controller::any && !on_battlefield && e.target != target_kind::spell && e.target != target_kind::spell_or_permanent)
            throw std::runtime_error(c.card_name + ": a controller filter needs a permanent or spell target");
    }
}

static void validate_effect_action(const card& c, const effect& e) {
    const auto fail = [&c](const char* why) { throw std::runtime_error(c.card_name + ": " + why); };
    const target_kind t = e.target;
    if ((e.amount_is_storm || e.amount_is_replicate) && e.action != effect_action::copy_spell)
        fail("amount_from 'storm' and 'replicate' are for copy_spell");
    if (e.divided) {
        if (e.action != effect_action::damage || (t != target_kind::creature && t != target_kind::permanent &&
                                                  t != target_kind::any) ||
            (e.amount <= 0 && !e.amount_is_x) || e.amount_is_target_mana_value || e.amount_is_recipient_artifacts ||
            e.amount_is_target_power || e.amount_is_moved_mana_value || e.amount_is_source_power || e.amount_is_count ||
            e.amount_multiplier != 1 || e.amount_kicked != 0 || e.target_optional || e.target_group != 0 || e.optional ||
            e.condition != effect_condition::none || e.event == effect_event::activated || e.mode != 0)
            fail("divided is damage to creatures, permanents or any target, a fixed amount or X, in a spell or "
                 "trigger with no condition, option, group or mode");
        if (std::count_if(c.effects.begin(), c.effects.end(), [&](const effect& other) {
                return other.divided && other.event == e.event && other.ability_index == e.ability_index;
            }) > 1)
            fail("one divided instruction per spell or ability");
    }
    const bool delayed_action = e.action == effect_action::sacrifice_it || e.action == effect_action::exile_it ||
                                e.action == effect_action::return_it || e.action == effect_action::return_it_to_hand ||
                                e.action == effect_action::warp_exile;
    const bool copy_exile = e.action == effect_action::exile_it && e.event == effect_event::reflexive &&
                            e.ability_index == copy_exile_ability_index && c.enters_as_copy &&
                            c.enters_as_copy->exile_copied;
    if (delayed_action && e.event != effect_event::delayed && !copy_exile)
        fail("sacrifice_it, exile_it and return_it are only valid in 'delayed' rows");
    if (e.event == effect_event::delayed && is_chosen_target_kind(t))
        fail("'delayed' rows can't choose targets");
    const bool no_target = e.action == effect_action::prevent_combat_damage ||
                           e.action == effect_action::return_linked || e.action == effect_action::schedule ||
                           e.action == effect_action::shuffle_self_into_library ||
                           e.action == effect_action::exile_self ||
                           e.action == effect_action::source_to_opponent ||
                           e.action == effect_action::untap_source || e.action == effect_action::sacrifice_source ||
                           e.action == effect_action::source_to_library_top || delayed_action ||
                           e.action == effect_action::create_linked_token ||
                           e.action == effect_action::shuffle_it_into_library ||
                           e.action == effect_action::owner_shuffles_graveyard ||
                           e.action == effect_action::vote_exile ||
                           e.action == effect_action::sacrifice_returned ||
                           e.action == effect_action::exile_it_from_graveyard ||
                           e.action == effect_action::linked_to_graveyard ||
                           e.action == effect_action::play_marked_exiled ||
                           e.action == effect_action::damage_cant_be_prevented ||
                           e.action == effect_action::oath_reveal ||
                           e.action == effect_action::enter_attacking ||
                           e.action == effect_action::return_this_card || e.action == effect_action::unearth ||
                           e.action == effect_action::graveyard_choice_to_hand || e.action == effect_action::grist_mill ||
                           e.action == effect_action::cast_or_take_searched ||
                           e.action == effect_action::random_permanent_copy ||
                           e.action == effect_action::copy_new_tokens ||
                           e.action == effect_action::reveal_top_land ||
                           e.action == effect_action::copy_chosen_token ||
                           e.action == effect_action::nantuko_landfall ||
                           e.action == effect_action::manifest_dread ||
                           e.action == effect_action::exhume || e.action == effect_action::split_top_three ||
                           e.action == effect_action::cast_from_own_graveyard || e.action == effect_action::untap_put ||
                           e.action == effect_action::widow_exile ||
                           e.action == effect_action::exile_hand_or_chosen || e.action == effect_action::cast_copy_of_this ||
                           e.action == effect_action::animate_lands ||
                           e.action == effect_action::reveal_two_opponent_chooses ||
                           e.action == effect_action::silver_to_hand ||
                           e.action == effect_action::exile_until_nonland_cast ||
                           e.action == effect_action::poison_event_amount ||
                           e.action == effect_action::roll_for_red_mana ||
                           e.action == effect_action::return_it_tapped ||
                           e.action == effect_action::additional_combat;
    if (no_target && (t != target_kind::none || (e.amount != 0 && e.action != effect_action::cast_or_take_searched))) fail("this action takes no targets and amount 0");
    const bool amount_no_target = e.action == effect_action::grant_trigger ||
                                  e.action == effect_action::grant_lasting_trigger || e.action == effect_action::reflexive_trigger ||
                                  e.action == effect_action::remove_counter_or_sacrifice ||
                                  e.action == effect_action::gain_level ||
                                  e.action == effect_action::return_it_from_graveyard ||
                                  e.action == effect_action::return_and_attach ||
                                  e.action == effect_action::exile_copyable ||
                                  e.action == effect_action::name_card_reveal ||
                                  e.action == effect_action::attach_to_source ||
                                  e.action == effect_action::return_self_attach || e.action == effect_action::unattach ||
                                  e.action == effect_action::linked_to_battlefield;
    if (!no_target && !amount_no_target && t == target_kind::none)
        fail("effect has no target (use 'you', 'any', ...)");
    if (t == target_kind::each_permanent && e.action != effect_action::destroy && e.action != effect_action::exile &&
        e.action != effect_action::return_to_hand && e.action != effect_action::damage)
        fail("each_permanent destroys, exiles, returns to hand or is dealt damage");
    static const effect_action each_player_actions[] = {
        effect_action::draw, effect_action::discard, effect_action::discard_random, effect_action::discard_hand,
        effect_action::lose_life, effect_action::gain_life, effect_action::damage,
        effect_action::damage_unpreventable, effect_action::mill, effect_action::put_from_hand,
        effect_action::sacrifice, effect_action::shuffle_hand_graveyard, effect_action::exile_hand,
        effect_action::cant_block};
    if (t == target_kind::each_player &&
        std::find(std::begin(each_player_actions), std::end(each_player_actions), e.action) ==
            std::end(each_player_actions))
        fail("this action can't affect each player");
    if (t == target_kind::permanent && e.action != effect_action::apply_continuous &&
        e.action != effect_action::destroy && e.action != effect_action::exile &&
        e.action != effect_action::put_counters && e.action != effect_action::remove_counters &&
        e.action != effect_action::into_library && e.action != effect_action::damage &&
        e.action != effect_action::return_to_hand && e.action != effect_action::tap &&
        e.action != effect_action::untap && e.action != effect_action::tap_or_untap &&
        e.action != effect_action::change_control && e.action != effect_action::exile_return &&
        e.action != effect_action::create_token_copy && e.action != effect_action::exchange_control &&
        e.action != effect_action::become_copy && e.action != effect_action::weld &&
        e.action != effect_action::permanent_to_library)
        fail("target 'permanent' is for apply_continuous, destroy, exile, counters, into_library, damage, "
             "return_to_hand, tap, untap, tap_or_untap, change_control, exile_return, create_token_copy and "
             "become_copy");
    if ((e.token_card_id != 0 || e.token_tapped || e.token_attacking) && e.action != effect_action::create_token &&
        ((e.action != effect_action::create_linked_token && e.action != effect_action::create_token_attach &&
          e.action != effect_action::endure && e.action != effect_action::amass &&
          e.action != effect_action::incubate && e.action != effect_action::nantuko_landfall) ||
         e.token_tapped || e.token_attacking))
        fail("token_card_id, token_tapped and token_attacking are for create_token");
    if (e.token_attacking && !e.token_tapped) fail("tokens that enter attacking here also enter tapped");
    if (e.amount_is_recipient_artifacts &&
        (e.action != effect_action::damage || e.amount != 0 ||
         (t != target_kind::opponent && t != target_kind::target_opponent && t != target_kind::player)))
        fail("amount_from 'recipient_artifacts' is for damage to a player, with amount 0");
    if (e.amount_is_recipient_hand &&
        (e.action != effect_action::damage || e.amount != 0 || e.amount_is_x || e.divided ||
         (t != target_kind::opponent && t != target_kind::target_opponent && t != target_kind::player)))
        fail("amount_from 'recipient_hand' is for damage to a player, with amount 0");
    if (e.condition == effect_condition::looked_at_library &&
        std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
            return &earlier < &e && earlier.action == effect_action::library_look && earlier.event == e.event &&
                   earlier.ability_index == e.ability_index;
        }))
        fail("looked_at_library follows a library look of the same ability");
    if (e.condition == effect_condition::it_returned_to_you &&
        (e.event != effect_event::delayed ||
         std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
             return &earlier < &e && earlier.action == effect_action::return_it && earlier.event == e.event &&
                    earlier.ability_index == e.ability_index;
         })))
        fail("it_returned_to_you follows return_it in the same 'delayed' rows");
    if ((e.condition == effect_condition::if_you_did || e.condition == effect_condition::if_you_didnt) &&
        std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
            return &earlier < &e &&
                   (earlier.optional || earlier.action == effect_action::pay_mana ||
                    earlier.action == effect_action::sacrifice || earlier.action == effect_action::pay_energy ||
                    earlier.action == effect_action::sacrifice_source ||
                    earlier.action == effect_action::pay_one_repeatedly) &&
                   earlier.event == e.event && earlier.ability_index == e.ability_index;
        }))
        fail("if_you_did and if_you_didnt need an earlier 'you may' instruction or sacrifice in the same ability");
    if (e.condition == effect_condition::sacrificed_matches &&
        (e.event != effect_event::reflexive ||
         std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& setup) {
             return setup.action == effect_action::reflexive_trigger && setup.amount == e.ability_index &&
                    std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& sacrifice) {
                        return &sacrifice < &setup && sacrifice.action == effect_action::sacrifice &&
                               sacrifice.event == setup.event && sacrifice.ability_index == setup.ability_index;
                    });
         })))
        fail("sacrificed_matches is a 'reflexive' row set up after a sacrifice in the same ability");
    if (t == target_kind::created_token) {
        const effect_action maker =
            e.action == effect_action::attach ? effect_action::create_token : effect_action::create_token_copy;
        if ((e.action != effect_action::attach && e.action != effect_action::apply_continuous) ||
            std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                return &earlier < &e && earlier.action == maker && earlier.event == e.event &&
                       earlier.ability_index == e.ability_index;
            }))
            fail("target 'created_token' is for attach after a create_token, or apply_continuous after a "
                 "create_token_copy, in the same ability");
    }
    if (t == target_kind::event_targets) {
        const bool from_targets = e.event == effect_event::triggered &&
            std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                return ability.ability_index == e.ability_index && ability.targets_permanent;
            });
        if (!from_targets || e.action != effect_action::change_control)
            fail("target 'event_targets' is for change_control in a trigger with targets_permanent");
    }
    const auto same_ability = [&e](const effect& other) {
        return other.event == e.event && other.ability_index == e.ability_index;
    };
    if ((e.condition == effect_condition::lost_flip || e.condition == effect_condition::won_flip) &&
        std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
            return &earlier < &e && earlier.action == effect_action::flip_coin && same_ability(earlier);
        }))
        fail("lost_flip and won_flip need an earlier flip_coin in the same ability");
    if (e.condition == effect_condition::no_target_chosen &&
        (is_chosen_target_kind(t) || e.event == effect_event::delayed ||
         std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& other) {
             return same_ability(other) && is_chosen_target_kind(other.target);
         }) ||
         std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& other) {
             return same_ability(other) && is_chosen_target_kind(other.target) && !other.target_optional;
         })))
        fail("no_target_chosen is for a row without a target, in an ability whose targets are all target_optional");
    if (e.amount_is_source_counters &&
        ((e.action != effect_action::draw && e.action != effect_action::lose_life &&
          e.action != effect_action::gain_life) ||
         e.counter_kind.empty() || e.counter_kind == "any" || e.event == effect_event::cast ||
         (!c.is_permanent() && !c.has_type(card_type::land))))
        fail("amount_from 'source_counters' is a permanent's draw, lose_life or gain_life with a counter_kind and amount 0");
    if (e.amount_is_event_counters &&
        (e.action != effect_action::create_token || e.amount != 0 || e.amount_is_x || e.counter_kind.empty() ||
         e.counter_kind == "any" || e.event != effect_event::triggered ||
         std::none_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
             return ability.ability_index == e.ability_index && !ability.once_per_batch &&
                    ability.condition.event == trigger_event::leaves_battlefield;
         })))
        fail("amount_from 'event_counters' is a leaves_battlefield trigger's create_token with a counter_kind and "
             "amount 0");
    if (t == target_kind::attached) {
        if (!c.has_subtype("Equipment") || e.event == effect_event::cast)
            fail("target 'attached' is for an Equipment's own abilities");
        if (e.action != effect_action::adjust_stats && e.action != effect_action::apply_continuous &&
            e.action != effect_action::put_counters)
            fail("target 'attached' works with adjust_stats, apply_continuous and put_counters");
    }
    if ((e.target_optional || e.target_group != 0) && !is_chosen_target_kind(t))
        fail("target_optional and target_group need a chosen target");
    if (e.target_group < 0) fail("target_group is positive");
    if (!e.counter_kind.empty() && e.action != effect_action::put_counters &&
        e.action != effect_action::double_counters && e.action != effect_action::remove_counters &&
        e.action != effect_action::remove_counters_for_mana && !e.amount_is_source_counters &&
        !e.amount_is_event_counters &&
        e.action != effect_action::remove_counter_or_sacrifice && e.condition != effect_condition::no_source_counters &&
        e.action != effect_action::return_it_from_graveyard && e.action != effect_action::return_it &&
        e.action != effect_action::return_graveyard_to_battlefield &&
        e.action != effect_action::linked_to_battlefield && e.action != effect_action::play_marked_exiled &&
        e.action != effect_action::mill_for_life_loss &&
        e.condition != effect_condition::source_counters_at_least)
        fail("counter_kind is for put_counters, double_counters, remove_counters, remove_counter_or_sacrifice "
             "and the no_source_counters condition");
    if (e.condition == effect_condition::source_counters_at_least &&
        (e.counter_kind.empty() || !c.is_permanent() || e.event == effect_event::cast ||
         e.action == effect_action::put_counters || e.action == effect_action::double_counters ||
         e.action == effect_action::remove_counters || e.action == effect_action::remove_counter_or_sacrifice))
        fail("source_counters_at_least needs counter_kind, on a permanent's ability whose action doesn't use counters");
    if (e.condition == effect_condition::no_source_counters &&
        (e.counter_kind.empty() || !c.is_permanent() || e.event != effect_event::activated ||
         e.action == effect_action::put_counters || e.action == effect_action::double_counters ||
         e.action == effect_action::remove_counters || e.action == effect_action::remove_counter_or_sacrifice))
        fail("no_source_counters needs counter_kind, on a permanent's activated ability whose action "
             "doesn't use counters");
    if (t == target_kind::event_object) {
        const auto trigger = std::find_if(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
            return ability.ability_index == e.ability_index;
        });
        const bool about_a_permanent = trigger != c.triggers.end() &&
            (trigger->condition.event == trigger_event::attacks || trigger->condition.event == trigger_event::attacks_alone ||
             trigger->condition.event == trigger_event::deals_combat_damage ||
             trigger->condition.event == trigger_event::enters);
        const bool damaged = trigger != c.triggers.end() &&
                             trigger->condition.event == trigger_event::deals_combat_damage_to_creature;
        if (e.event != effect_event::triggered || (!about_a_permanent && !damaged))
            fail("target 'event_object' is for a trigger about a permanent (enters, attacks, attacks alone, combat damage)");
        if (damaged ? e.action != effect_action::exile && e.action != effect_action::destroy
                    : e.action != effect_action::adjust_stats && e.action != effect_action::apply_continuous &&
                          e.action != effect_action::put_counters &&
                          e.action != effect_action::create_token_copy)
            fail("target 'event_object' works with adjust_stats, apply_continuous and put_counters (exile and "
                 "destroy for the creature dealt combat damage)");
    }
    if (e.amount_is_event_amount && e.event == effect_event::reflexive) {
        const bool after_sacrifice = std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& setup) {
            return setup.action == effect_action::reflexive_trigger && setup.amount == e.ability_index &&
                   std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& sacrifice) {
                       return &sacrifice < &setup && sacrifice.action == effect_action::sacrifice &&
                              sacrifice.event == setup.event && sacrifice.ability_index == setup.ability_index;
                   });
        });
        if (!after_sacrifice || e.amount != 0 ||
            (e.action != effect_action::damage && e.action != effect_action::draw &&
             e.action != effect_action::gain_life))
            fail("amount_from 'event_amount' in a 'reflexive' row is damage, draw or gain_life with amount 0, set "
                 "up after a sacrifice");
    } else if (e.amount_is_event_amount) {
        const auto trigger = std::find_if(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
            return ability.ability_index == e.ability_index;
        });
        const bool combat = trigger != c.triggers.end() && trigger->condition.event == trigger_event::deals_combat_damage;
        const bool dealt = trigger != c.triggers.end() && (trigger->condition.event == trigger_event::dealt_damage ||
                                                           trigger->condition.event == trigger_event::deals_damage);
        const bool amount_event = trigger != c.triggers.end() &&
            (combat || dealt || trigger->condition.event == trigger_event::cast ||
             trigger->condition.event == trigger_event::gains_life);
        const bool mills = e.action == effect_action::library_look && e.look() && e.look()->mill_first;
        if (e.event != effect_event::triggered || !amount_event || e.amount != 0 ||
            (e.action != effect_action::damage && !(e.action == effect_action::lose_life && !combat) && !(mills && combat)))
            fail("amount_from 'event_amount' is damage or a look_rest 'mill' look in a deals_combat_damage trigger, or "
                 "damage or lose_life in a cast or gains_life trigger, with amount 0");
    }
    if (t == target_kind::previous_target &&
        e.action != effect_action::adjust_stats && e.action != effect_action::apply_continuous &&
        e.action != effect_action::put_counters && e.action != effect_action::damage &&
        e.action != effect_action::destroy && e.action != effect_action::double_counters &&
        e.action != effect_action::grant_trigger && e.action != effect_action::untap &&
        e.action != effect_action::grant_lasting_trigger &&
        e.action != effect_action::attach_to_source &&
        e.action != effect_action::create_token_attach &&
        e.action != effect_action::no_life_gain &&
        e.action != effect_action::exile_chosen &&
        e.action != effect_action::draw &&
        e.action != effect_action::create_token_copy)
        fail("target 'previous_target' works with adjust_stats, apply_continuous, put_counters, double_counters, "
             "damage, destroy, grant_trigger, untap and attach_to_source");
    if (e.counter_kind == "any" && (e.action != effect_action::remove_counters || t != target_kind::self ||
                                    e.amount != 1 || !e.optional))
        fail("counter_kind 'any' is for an optional remove_counters of one counter from 'self'");
    if (t == target_kind::self) {
        if ((!c.is_permanent() && !c.has_type(card_type::land)) || e.event == effect_event::cast)
            fail("target 'self' is for a permanent's own abilities");
        if (e.action != effect_action::adjust_stats && e.action != effect_action::apply_continuous &&
            e.action != effect_action::put_counters && e.action != effect_action::double_counters &&
            e.action != effect_action::remove_counters &&
            e.action != effect_action::note_mana && e.action != effect_action::grant_trigger &&
            e.action != effect_action::prepare && e.action != effect_action::transform &&
            e.action != effect_action::exile_return_transformed && e.action != effect_action::cant_block &&
            e.action != effect_action::cant_be_blocked && e.action != effect_action::remove_counters_for_mana &&
            e.action != effect_action::adapt && e.action != effect_action::tap &&
            e.action != effect_action::monstrosity && e.action != effect_action::become_saddled &&
            e.action != effect_action::endure && e.action != effect_action::gain_ability &&
            e.action != effect_action::create_token_copy &&
            e.action != effect_action::assigns_damage_by_toughness &&
            e.action != effect_action::attacks_player_this_combat)
            fail("target 'self' works with adjust_stats, apply_continuous, counters, prepare, transform, cant_block, "
                 "cant_be_blocked and "
                 "exile_return_transformed");
        if (!c.has_type(card_type::creature) && e.action == effect_action::adjust_stats)
            fail("adjust_stats on 'self' needs a creature");
    }
    if (e.action == effect_action::counter && t != target_kind::spell && t != target_kind::targeting_object &&
        t != target_kind::ability && t != target_kind::spell_or_ability)
        fail("counter requires a spell or ability target, or targeting_object");
    if (t == target_kind::ability && e.action != effect_action::counter && e.action != effect_action::copy_trigger)
        fail("target 'ability' is for counter and copy_trigger");
    if (t == target_kind::spell_or_permanent && e.action != effect_action::return_to_hand)
        fail("target 'spell_or_permanent' is for return_to_hand");
    if (t == target_kind::spell_or_ability &&
        (e.action != effect_action::counter || !e.filter.alternatives.empty() || e.counter().unless_pays ||
         e.counter().unless_discards || e.counter().unless_pays_life != 0 || e.counter().destination != spell_destination::graveyard))
        fail("target 'spell_or_ability' is for a plain counter, with no target_filter");
    if (t == target_kind::countered_source) {
        const bool after_counter = std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
            return &earlier < &e && earlier.action == effect_action::counter && earlier.target == target_kind::ability &&
                   earlier.event == e.event && earlier.ability_index == e.ability_index;
        });
        if (!after_counter || e.action != effect_action::apply_continuous)
            fail("target 'countered_source' is for apply_continuous after a counter of target 'ability'");
    }
    if (t == target_kind::targeting_object) {
        const bool from_targeting = e.action == effect_action::counter && e.event == effect_event::triggered &&
            std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                return ability.effects == effect_event::triggered && ability.ability_index == e.ability_index &&
                       ability.condition.event == trigger_event::becomes_target;
            });
        if (!from_targeting) fail("targeting_object is for counter in a becomes_target trigger");
    }
    if (t == target_kind::spell && e.action != effect_action::counter && e.action != effect_action::return_to_hand &&
        e.action != effect_action::copy_spell &&
        e.action != effect_action::airbend && e.action != effect_action::spell_to_library)
        fail("a spell target needs counter, return_to_hand or spell_to_library");
    if (e.action == effect_action::spell_to_library && (t != target_kind::spell || e.amount != 0 || e.optional))
        fail("spell_to_library needs a spell target and amount 0");
    if (e.amount_is_energy_paid &&
        (e.action != effect_action::damage || e.amount != 0 ||
         std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
             return &earlier < &e && earlier.action == effect_action::pay_energy && earlier.amount == 0 &&
                    earlier.event == e.event && earlier.ability_index == e.ability_index;
         })))
        fail("amount_from 'energy_paid' is damage with amount 0 after a pay_energy of any amount");
    if (e.amount_plus_sacrificed &&
        (e.action != effect_action::damage || e.event != effect_event::activated ||
         std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&](const activated_ability& ability) {
             return ability.index == e.ability_index && !ability.sacrifices.empty();
         })))
        fail("amount_from 'plus_sacrificed' is damage from an activated ability that sacrifices a permanent");
    if (e.action == effect_action::sacrifice_put_unless_pays &&
        (t != target_kind::you || e.amount < 0 || e.optional || e.amount_is_x || e.condition != effect_condition::none ||
         std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
             return &earlier < &e && earlier.action == effect_action::put_from_hand && earlier.amount == 1 &&
                    earlier.target == target_kind::you && earlier.event == e.event &&
                    earlier.ability_index == e.ability_index;
         })))
        fail("sacrifice_put_unless_pays follows a put_from_hand of one card for 'you', with the reduction as amount");
    if (e.amount_is_one_plus_sacrificed &&
        (e.action != effect_action::search_library || e.amount != 0 || e.condition != effect_condition::if_you_did ||
         std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
             return &earlier < &e && earlier.action == effect_action::sacrifice && earlier.amount == 1 &&
                    earlier.event == e.event && earlier.ability_index == e.ability_index;
         })))
        fail("amount_from 'one_plus_sacrificed' is an if_you_did search_library for one card after a sacrifice of one "
             "permanent in the same ability");
    if (e.amount_is_exiled &&
        ((e.action != effect_action::incubate && e.action != effect_action::search_library) || e.amount != 0 ||
         std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
             return &earlier < &e && earlier.action == effect_action::exile && earlier.event == e.event &&
                    earlier.ability_index == e.ability_index;
         })))
        fail("amount_from 'exiled_this_way' is an incubate or search_library with amount 0 after an exile in the same ability");
    if (e.amount_is_experience && (e.action != effect_action::create_token || t != target_kind::you || e.amount != 0))
        fail("amount_from 'experience' is a create_token for 'you' with amount 0");
    if (e.amount_is_half_life && (e.action != effect_action::lose_life || t != target_kind::you || e.amount != 0 || e.amount_is_x))
        fail("amount_from 'half_life' is lose_life for you with amount 0");
    validate_graveyard_effect(c, e, reaches_players(t));

    switch (e.action) {
        case effect_action::damage:
            if (e.amount_is_count || e.amount_is_event_amount || e.amount_is_energy_paid || e.amount_is_source_power
                    ? e.amount != 0
                    : e.amount <= 0 && !e.amount_is_x && !e.amount_is_recipient_artifacts && !e.amount_is_colors_spent &&
                          !e.amount_is_recipient_hand)
                fail("effect needs an amount greater than 0 (amount 0 with amount_from 'count' or 'event_amount')");
            break;
        case effect_action::damage_unpreventable:
        case effect_action::prevent_damage:
            if (e.amount <= 0 && !e.amount_is_x) fail("effect needs an amount greater than 0");
            if (!reaches_players(t) && !reaches_creatures(t) && t != target_kind::any)
                fail("damage or prevention requires a creature or player recipient");
            break;
        case effect_action::draw:
        case effect_action::gain_life:
        case effect_action::lose_life:
            if (e.amount_is_half_library && (e.action != effect_action::draw || t != target_kind::you || e.amount != 0))
                fail("amount_from 'half_library' is a draw for you with amount 0");
            if (e.amount <= 0 && !e.amount_is_half_life && !e.amount_is_x && !e.amount_is_half_library && !e.amount_is_discarded &&
                !e.amount_is_target_mana_value && !e.amount_is_target_power &&
                !e.amount_is_moved_mana_value && !e.amount_is_colors_spent && !e.amount_is_event_amount &&
                !e.amount_is_source_counters && !(e.amount_is_count && e.action == effect_action::draw) &&
                e.special == special_amount::none)
                fail("effect needs an amount greater than 0");
            if (e.amount_is_count && (e.action != effect_action::draw || e.amount != 0 || t != target_kind::you))
                fail("amount_from 'count' on a draw is for you, with amount 0");
            if (!reaches_players(t) &&
                !(t == target_kind::previous_target && e.action == effect_action::draw &&
                  std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                      return (earlier.target == target_kind::player || earlier.target == target_kind::target_opponent) &&
                             earlier.event == e.event && earlier.ability_index == e.ability_index;
                  })))
                fail("draw and life effects require a player recipient");
            break;
        case effect_action::skip_next_draw:
            if (!reaches_players(t) || e.amount != 0) fail("invalid draw replacement recipient or amount");
            break;
        case effect_action::replace_next_draw_with_life:
            if (e.amount <= 0 && !e.amount_is_x) fail("effect needs an amount greater than 0");
            if (!reaches_players(t)) fail("invalid draw replacement recipient or amount");
            break;
        case effect_action::destroy:
            if (!reaches_creatures(t) && t != target_kind::permanent && t != target_kind::each_permanent)
                fail("destroy must target a creature or permanent (creature, each_creature, permanent, each_permanent)");
            break;
        case effect_action::exile:
            if ((t != target_kind::creature && t != target_kind::permanent && t != target_kind::each_permanent &&
                 t != target_kind::event_object) ||
                e.amount != 0)
                fail("exile needs a chosen creature or permanent target, or each_permanent, and amount 0");
            break;
        case effect_action::exile_chosen:
            if ((!one_player(t) && t != target_kind::previous_target) || (t == target_kind::you && !e.optional) ||
                e.amount <= 0 || e.amount_is_x)
                fail("exile_chosen needs another player (or 'you', optional) and a positive amount");
            break;
        case effect_action::look_library_top:
        case effect_action::look_random_hand:
            if (!one_player(t) || e.amount != 0) fail("look_library_top and look_random_hand need one player and amount 0");
            break;
        case effect_action::into_library:
            if ((t != target_kind::creature && t != target_kind::permanent) || (e.amount_is_x ? e.amount != 0 : e.amount <= 0))
                fail("into_library needs a chosen creature or permanent target and a position from the top (1 or more), "
                     "or amount_x (just beneath the top X cards)");
            break;
        case effect_action::adjust_stats:
            if (!reaches_creatures(t) ||
                (e.amount_is_x || e.amount_is_source_power || e.amount_is_count ? e.amount != 0 : e.amount == 0))
                fail("adjust_stats requires a creature and a nonzero amount, or amount 0 with amount_x or amount_from");
            break;
        case effect_action::apply_continuous:
            if ((!reaches_creatures(t) && t != target_kind::permanent && t != target_kind::countered_source &&
                 t != target_kind::created_token) ||
                e.amount != 0)
                fail("continuous changes require a battlefield recipient and amount 0");
            if (!e.continuous()) fail("apply_continuous needs its continuous_operation");
            if ((e.amount_is_x || e.amount_is_source_power || e.amount_is_count || e.amount_is_target_power ||
                 e.amount_is_target_mana_value || e.amount_is_moved_mana_value || e.amount_is_graveyard_types) &&
                (!(e.amount_is_count || e.amount_is_graveyard_types) ||
                 e.continuous()->operation != continuous_operation::adjust_stats))
                fail("apply_continuous counts only with amount_from 'count' or 'graveyard_card_types' on adjust_stats");
            break;
        case effect_action::add_mana:
            if (t != target_kind::you || e.amount != 0)
                fail("add_mana adds to the controller's pool: target 'you', amount 0 (or amount_x)");
            if (e.amount_is_x && e.mana().size() != 1) fail("add_mana with amount_x adds one kind of mana");
            if (e.mana().empty()) fail("add_mana needs the mana it adds");
            break;
        case effect_action::search_library:
            if (!e.search() || (t != target_kind::you && t != target_kind::target_controller &&
                                !(t == target_kind::opponent && e.amount_is_exiled)) || e.amount == 1 ||
                e.amount < -1 || e.amount_is_x)
                fail("search_library requires target 'you' or 'target_controller' and amount 0 (or 2 or more: up to "
                     "N cards; -1: any number)");
            if (e.amount != 0 && e.search()->destination == search_destination::library_top)
                fail("only one searched card goes on top of the library");
            if (!e.search()->valid_destination())
                fail("tapped entry and battlefield search require a permanent battlefield destination");
            break;
        case effect_action::library_look:
            if (t != target_kind::you ||
                (e.amount_is_count || e.amount_is_event_amount || e.amount_is_devotion ? e.amount != 0 : !positive_or_x(e)))
                fail("a library look needs target 'you' and a positive amount, amount_x or amount_from 'count' "
                     "or 'event_amount'");
            if (!e.look()) fail("a library look needs its look settings");
            break;
        case effect_action::grant_temporary_cast:
            if (!e.temporary_cast()) fail("grant_temporary_cast needs its cast settings");
            break;
        case effect_action::discard_random:
            if (!reaches_players(t)) fail("discard_random needs a player recipient");
            if (e.amount <= 0 && !e.amount_is_x) fail("discard_random needs an amount or amount_x");
            break;
        case effect_action::discard:
            if (!reaches_players(t) || !(e.amount_is_count ? e.amount == 0 && t == target_kind::you
                                         : e.amount_is_over_fewest ? e.amount == 0 : positive_or_x(e)))
                fail("discard needs one player and a positive amount or amount_x (or 'you' and amount_from 'count')");
            break;
        case effect_action::discard_chosen:
            if (!one_player(t) || (t == target_kind::you && !e.optional) || e.amount <= 0 || e.amount_is_x)
                fail("discard_chosen needs another player (or 'you', optional) and a positive amount");
            break;
        case effect_action::look_hand:
            if (!one_player(t) || t == target_kind::you || e.amount != 0)
                fail("look_hand needs another player and amount 0");
            break;
        case effect_action::discard_hand:
            if (!reaches_players(t) || e.amount != 0) fail("discard_hand needs a player recipient and amount 0");
            break;
        case effect_action::return_linked:
        case effect_action::schedule:
        case effect_action::shuffle_self_into_library:
            break;
        case effect_action::exile_self:
            if (e.event != effect_event::cast || c.is_permanent()) fail("exile_self belongs to an instant or sorcery");
            break;
        case effect_action::shuffle_hand_graveyard:
        case effect_action::exile_hand:
            if (!reaches_players(t) || e.amount != 0) fail("shuffle_hand_graveyard and exile_hand need players and amount 0");
            break;
        case effect_action::extra_turn:
            if (!one_player(t) || e.amount != 0) fail("extra_turn needs one player and amount 0");
            break;
        case effect_action::permanent_to_library:
            if (t != target_kind::permanent || e.amount != 0 || e.optional)
                fail("permanent_to_library has a chosen permanent target and amount 0");
            break;
        case effect_action::adapt:
            if (t != target_kind::self || e.amount <= 0 || e.event != effect_event::activated)
                fail("adapt is an activated ability's instruction with target 'self' and amount N > 0");
            break;
        case effect_action::name_card_reveal:
            if (t != target_kind::none || e.amount <= 0 || e.optional)
                fail("name_card_reveal has target 'none' and how many cards to reveal");
            break;
        case effect_action::copy_trigger:
            if (t != target_kind::ability || e.amount <= 0 || e.optional)
                fail("copy_trigger has target 'ability' and how many copies to make");
            break;
        case effect_action::choose_fighter:
        case effect_action::fighters_fight:
            if (t != target_kind::creature || e.amount != 0 || e.optional)
                fail("choose_fighter and fighters_fight each have a chosen creature target and amount 0");
            if (e.action == effect_action::fighters_fight &&
                std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                    return &earlier < &e && earlier.action == effect_action::choose_fighter && earlier.event == e.event &&
                           earlier.ability_index == e.ability_index;
                }))
                fail("fighters_fight follows choose_fighter in the same ability");
            break;
        case effect_action::pay_one_repeatedly:
            if (t != target_kind::you || e.amount <= 0 || e.optional || e.condition != effect_condition::none)
                fail("pay_one_repeatedly has target 'you' and the most times to pay (it is a 'may' by itself)");
            break;
        case effect_action::airbend:
            if ((t != target_kind::creature && t != target_kind::permanent && t != target_kind::spell) || e.amount != 0 ||
                e.optional)
                fail("airbend has a chosen creature, permanent or spell target and amount 0");
            break;
        case effect_action::grant_lasting_trigger:
            if (t != target_kind::previous_target) fail("grant_lasting_trigger has target 'previous_target'");
            [[fallthrough]];
        case effect_action::grant_trigger:
            if ((t != target_kind::none && t != target_kind::previous_target && t != target_kind::self && t != target_kind::creature) ||
                (c.is_permanent() || c.has_type(card_type::land) ? e.event == effect_event::cast
                                                                 : e.event != effect_event::cast) ||
                e.event == effect_event::delayed)
                fail("grant_trigger belongs to a permanent's ability or an instant's or sorcery's own effects, "
                     "with target 'none', 'self' or 'previous_target'");
            if (std::none_of(c.triggers.begin(), c.triggers.end(), [&e](const triggered_ability& ability) {
                    return ability.granted && ability.ability_index == e.amount;
                }))
                fail("grant_trigger's amount names a granted card_triggers row");
            break;
        case effect_action::reflexive_trigger:
            if (t != target_kind::none || e.amount <= 0 ||
                (e.event != effect_event::activated && e.event != effect_event::triggered))
                fail("reflexive_trigger is in an activated or triggered ability, with target 'none' and the "
                     "reflexive ability's index");
            if (std::none_of(c.effects.begin(), c.effects.end(), [&e](const effect& other) {
                    return other.event == effect_event::reflexive && other.ability_index == e.amount;
                }))
                fail("reflexive_trigger's amount names 'reflexive' rows");
            break;
        case effect_action::create_emblem:
            if (t != target_kind::you || e.event != effect_event::activated || !c.has_type(card_type::planeswalker))
                fail("create_emblem is a planeswalker's loyalty ability with target 'you'");
            if (std::none_of(c.triggers.begin(), c.triggers.end(), [&e](const triggered_ability& ability) {
                    return ability.granted && ability.ability_index == e.amount;
                }))
                fail("create_emblem's amount names a granted card_triggers row");
            break;
        case effect_action::emblem_grant_keyword: {
            const auto only_a_type = [](const target_alternative& a) {
                return a.types.size() + a.subtypes.size() == 1 && a.excluded_types.empty() && a.supertypes.empty() &&
                       a.excluded_supertypes.empty() && a.colors == 0 && a.excluded_colors == 0 && a.bounds.empty() &&
                       a.controller == filter_controller::any && !a.tapped && !a.token && !a.attacking &&
                       !a.colored && a.keywords.empty();
            };
            const bool one_type = e.filter.alternatives.size() == 1 && !e.filter.another &&
                                  only_a_type(e.filter.alternatives.front());
            if (t != target_kind::you || e.amount != 0 || e.event != effect_event::activated ||
                !c.has_type(card_type::planeswalker) || !one_type || !e.continuous() ||
                (e.continuous()->operation != continuous_operation::grant_keyword &&
                 e.continuous()->operation != continuous_operation::adjust_stats) || e.optional ||
                e.condition != effect_condition::none)
                fail("emblem_grant_keyword is a planeswalker's emblem with target 'you', amount 0, a target_filter of "
                     "one card type or subtype and continuous_operation grant_keyword or adjust_stats");
            break;
        }
        case effect_action::no_maximum_hand_size:
            if (t != target_kind::you || e.amount != 0 || e.event != effect_event::activated || !c.has_type(card_type::planeswalker))
                fail("no_maximum_hand_size is a planeswalker's emblem with target 'you' and amount 0");
            break;
        case effect_action::sorceries_as_flash:
            if (t != target_kind::you || e.amount != 0 || !e.until_your_next_turn)
                fail("sorceries_as_flash has target 'you', amount 0 and until_your_next_turn 1");
            break;
        case effect_action::cant_block:
        case effect_action::cant_be_blocked: {
            const bool reaches = t == target_kind::creature || t == target_kind::self || reaches_players(t);
            if (!reaches || e.amount != 0)
                fail("cant_block and cant_be_blocked need a creature, 'self' or a player, and amount 0");
            break;
        }
        case effect_action::copy_spell: {
            if (t == target_kind::spell) {
                if (!c.is_permanent() || e.event != effect_event::triggered || e.amount != 1 || counted_copy(e) ||
                    e.amount_is_storm || e.amount_is_replicate || e.amount_is_x || e.optional || e.target_optional ||
                    e.condition != effect_condition::none || e.target_group != 0 || e.mode != 0)
                    fail("copy_spell of a target spell is a permanent's trigger: one copy, amount 1");
                break;
            }
            const bool own_cast_trigger = e.event == effect_event::triggered &&
                std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                    return ability.ability_index == e.ability_index && ability.condition.event == trigger_event::cast &&
                           ability.condition.subject == trigger_subject::self;
                });
            const bool counted = e.amount_is_storm || e.amount_is_replicate;
            const bool spell_card = c.has_type(card_type::instant) || c.has_type(card_type::sorcery);
            if ((t != target_kind::you && t != target_kind::target_controller) ||
                !(spell_card || (c.is_permanent() && own_cast_trigger && !counted_copy(e))) ||
                (e.event != effect_event::cast && !own_cast_trigger) || (counted ? e.amount != 0 : e.amount <= 0) ||
                (counted && e.event == effect_event::cast) || e.amount_is_x || e.condition != effect_condition::none)
                fail("copy_spell copies an instant or sorcery (its own instruction or its own cast trigger) or a "
                     "permanent spell (its own cast trigger) for you "
                     "or target_controller, a positive amount or amount_from 'storm'/'replicate'");
            break;
        }
        case effect_action::remove_counter_or_sacrifice:
            if (t != target_kind::none || e.amount != 1 || e.counter_kind.empty() || !c.is_permanent() ||
                (e.event != effect_event::triggered && e.event != effect_event::upkeep))
                fail("remove_counter_or_sacrifice is a permanent's trigger: target 'none', amount 1, a counter_kind");
            break;
        case effect_action::sacrifice_source:
            if ((e.event != effect_event::triggered && e.event != effect_event::activated) ||
                (!c.is_permanent() && !c.has_type(card_type::land)))
                fail("sacrifice_source belongs to a permanent's triggered or activated ability");
            break;
        case effect_action::return_it_from_graveyard:
        case effect_action::shuffle_it_into_library: {
            const bool own_graveyard_trigger = e.event == effect_event::triggered &&
                std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                    const auto& when = ability.condition;
                    return ability.ability_index == e.ability_index && when.subject == trigger_subject::self &&
                           (when.event == trigger_event::put_into_graveyard ||
                            (when.event == trigger_event::leaves_battlefield && when.to == trigger_zone::graveyard));
                });
            if (!own_graveyard_trigger)
                fail("return_it_from_graveyard and shuffle_it_into_library belong to the card's own "
                     "\"put into a graveyard\" trigger");
            if (e.action == effect_action::return_it_from_graveyard &&
                (t != target_kind::none || e.amount < 0 || (e.amount > 0) == e.counter_kind.empty() ||
                 !c.is_permanent()))
                fail("return_it_from_graveyard returns a permanent card: target 'none', and an amount with a "
                     "counter_kind or neither");
            break;
        }
        case effect_action::owner_shuffles_graveyard:
            if (e.event != effect_event::triggered) fail("owner_shuffles_graveyard belongs to a triggered ability");
            break;
        case effect_action::play_from_graveyard:
        case effect_action::exile_instead_of_graveyard:
            if (t != target_kind::you || e.amount != 0)
                fail("play_from_graveyard and exile_instead_of_graveyard need target 'you' and amount 0");
            break;
        case effect_action::untap_source:
            if (e.event != effect_event::activated && (e.event != effect_event::triggered || !c.is_permanent()))
                fail("untap_source belongs to an activated or triggered ability of a permanent");
            break;
        case effect_action::put_from_hand:
        case effect_action::sacrifice:
            if (!reaches_players(t) || (e.amount_is_over_fewest ? e.amount != 0 : e.amount <= 0) || e.amount_is_x)
                fail("put_from_hand and sacrifice need a player recipient and a positive amount");
            break;
        case effect_action::sacrifice_unchosen: {
            if (!reaches_players(t) || e.amount != 0) fail("sacrifice_unchosen needs a player recipient and amount 0");
            const auto& alternatives = e.card_choice().alternatives;
            if (alternatives.size() < 2 || std::any_of(alternatives.begin(), alternatives.end(), [](const auto& each) {
                    return each.types.size() != 1 || each.types.front() == card_type::land;
                }))
                fail("sacrifice_unchosen's choice_filter lists two or more nonland card types ('artifact|creature')");
            break;
        }
        case effect_action::tap_chosen_for_damage:
            if (t != target_kind::you || e.amount != 0 || e.event != effect_event::triggered || e.optional ||
                std::none_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& each) {
                    return each.ability_index == e.ability_index && each.condition.event == trigger_event::attacks &&
                           each.condition.subject == trigger_subject::self;
                }))
                fail("tap_chosen_for_damage is for a creature's own attacks trigger, target 'you' and amount 0");
            break;
        case effect_action::untap_chosen:
            if (t != target_kind::you || e.amount <= 0 || e.amount_is_x)
                fail("untap_chosen needs target 'you' and a positive amount");
            break;
        case effect_action::hand_to_library_top:
            if (t != target_kind::you || e.amount <= 0)
                fail("hand_to_library_top needs target 'you' and a positive amount");
            break;
        case effect_action::return_top_graveyard_creature:
            if (t != target_kind::you || e.amount != 0)
                fail("return_top_graveyard_creature needs target 'you' and amount 0");
            break;
        case effect_action::exile_return_transformed:
            if (t != target_kind::self || (e.amount != 0 && e.amount != 1))
                fail("exile_return_transformed needs target 'self' and amount 0 (its owner's control) or 1 (yours)");
            if (c.face != face_kind::transform) fail("only a transforming card's front returns transformed");
            break;
        case effect_action::transform:
            if (t != target_kind::self || e.amount != 0) fail("transform needs target 'self' and amount 0");
            if (c.face != face_kind::transform && c.face != face_kind::modal && c.face_of != face_kind::transform &&
                c.face_of != face_kind::modal)
                fail("only a double-faced permanent transforms");
            break;
        case effect_action::prepare:
            if (t != target_kind::self || e.amount != 0) fail("prepare needs target 'self' and amount 0");
            if (c.face != face_kind::prepare) fail("only a card with a prepare spell becomes prepared");
            break;
        case effect_action::attach:
            if (e.amount != 0 || (t == target_kind::creature ? e.event != effect_event::activated &&
                                                                   e.event != effect_event::triggered
                                                             : t != target_kind::created_token ||
                                                                   e.event != effect_event::triggered))
                fail("attach is an activated ability's instruction with target 'creature', or a triggered "
                     "ability's with target 'created_token', and amount 0");
            if (!c.has_subtype("Equipment")) fail("only an Equipment attaches");
            break;
        case effect_action::enchant:
            if ((t != target_kind::creature && t != target_kind::graveyard_creature) || e.amount != 0 ||
                e.event != effect_event::cast || e.optional || e.target_optional || e.condition != effect_condition::none)
                fail("enchant is an Aura's 'cast' row with target 'creature' or 'graveyard_creature' and amount 0");
            if (!c.has_subtype("Aura") || !c.has_type(card_type::enchantment)) fail("only an Aura enchants");
            break;
        case effect_action::return_and_attach: {
            const bool enters_trigger = e.event == effect_event::enters ||
                (e.event == effect_event::triggered &&
                 std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                     return ability.ability_index == e.ability_index && ability.condition.event == trigger_event::enters &&
                            ability.condition.subject == trigger_subject::self;
                 }));
            if (!enters_trigger || e.amount != 0 || !c.has_type(card_type::enchantment) || e.optional)
                fail("return_and_attach is an enchantment's own enters trigger, amount 0");
            const effect* aura = nullptr;
            for (const effect& other : c.effects)
                if (other.action == effect_action::enchant) aura = &other;
            if (t == target_kind::none ? !aura || aura->target != target_kind::graveyard_creature
                                       : t != target_kind::graveyard_creature || c.has_subtype("Aura"))
                fail("return_and_attach returns the card an Aura with 'enchant creature card in a graveyard' "
                     "enchants (target 'none'), or a non-Aura's target 'graveyard_creature'");
            break;
        }
        case effect_action::sacrifice_returned:
            if (e.event != effect_event::triggered ||
                std::none_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                    return ability.ability_index == e.ability_index &&
                           ability.condition.event == trigger_event::leaves_battlefield &&
                           ability.condition.subject == trigger_subject::self && !ability.condition.to;
                }) ||
                std::none_of(c.effects.begin(), c.effects.end(), [](const effect& other) {
                    return other.action == effect_action::return_and_attach;
                }))
                fail("sacrifice_returned is the card's own leaves_battlefield trigger, after a return_and_attach");
            break;
        case effect_action::endure:
            if (t != target_kind::self || e.amount <= 0 || e.token_card_id <= 0 || !c.is_permanent() ||
                e.event == effect_event::cast || e.optional || e.amount_is_x)
                fail("endure is a permanent's ability with target 'self', a positive amount and a Spirit token_card_id");
            break;
        case effect_action::amass:
            if (t != target_kind::you || e.amount <= 0 || e.token_card_id <= 0 || e.optional || e.amount_is_x)
                fail("amass needs target 'you', a positive amount and the Army token_card_id");
            break;
        case effect_action::create_token_attach:
            if (e.event == effect_event::cast && t == target_kind::previous_target && e.amount == 1 && e.token_card_id > 0) break;
            if (t != target_kind::you || e.amount != 1 || e.token_card_id <= 0 || !c.has_subtype("Equipment") ||
                (e.event != effect_event::enters && e.event != effect_event::triggered))
                fail("create_token_attach is an Equipment's enters instruction: target 'you', amount 1, a token_card_id");
            break;
        case effect_action::attach_to_source: {
            const bool after_put = std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                return &earlier < &e && earlier.event == e.event && earlier.ability_index == e.ability_index &&
                       earlier.action == effect_action::put_from_hand && earlier.amount == 1;
            });
            if ((t != target_kind::previous_target && !(t == target_kind::none && after_put)) || e.amount != 0 ||
                e.optional || !c.has_type(card_type::creature) || e.event == effect_event::cast)
                fail("attach_to_source is a creature's ability: target 'previous_target', or 'none' after a "
                     "put_from_hand of one card; amount 0");
            break;
        }
        case effect_action::return_self_attach: {
            const auto trigger = std::find_if(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& each) {
                return each.ability_index == e.ability_index && each.effects == effect_event::triggered;
            });
            if (t != target_kind::none || e.amount != 0 || e.event != effect_event::triggered ||
                !c.has_subtype("Equipment") || trigger == c.triggers.end() || !trigger->from_graveyard)
                fail("return_self_attach is an Equipment card's from_graveyard trigger, target 'none', amount 0");
            break;
        }
        case effect_action::gain_ability: {
            const int key = e.amount;
            const bool names_some =
                std::any_of(c.activated_abilities.begin(), c.activated_abilities.end(),
                            [key](const activated_ability& each) { return each.gained == key; }) ||
                std::any_of(c.mana_abilities.begin(), c.mana_abilities.end(),
                            [key](const mana_ability& each) { return each.gained == key; }) ||
                std::any_of(c.triggers.begin(), c.triggers.end(),
                            [key](const triggered_ability& each) { return each.gained == key; }) ||
                std::any_of(c.statics.begin(), c.statics.end(),
                            [key](const static_ability& each) { return each.condition == static_condition::gained && each.condition_count == key; });
            if (t != target_kind::self || key <= 0 || !names_some || e.optional || e.event == effect_event::cast)
                fail("gain_ability needs target 'self' and an amount naming this card's gained abilities");
            break;
        }
        case effect_action::unattach:
            if (t != target_kind::none || e.amount != 0 || e.event != effect_event::activated ||
                !c.has_keyword(keyword::reconfigure))
                fail("unattach is a reconfigure card's activated ability, target 'none', amount 0");
            break;
        case effect_action::sacrifice_it:
        case effect_action::exile_it:
        case effect_action::return_it:
        case effect_action::return_it_to_hand:
        case effect_action::warp_exile:
            break;
        case effect_action::exile_library_top:
            if (!one_player(t) || e.amount <= 0) fail("exile_library_top needs one player and a positive amount");
            break;
        case effect_action::exile_graveyard_random:
            if (t != target_kind::you || e.amount <= 0) fail("exile_graveyard_random needs target 'you' and a positive amount");
            break;
        case effect_action::create_token:
            if (!reaches_players(t) ||
                !(e.amount_is_source_power || e.amount_is_count || e.amount_is_discarded_nonland ||
                          e.amount_is_event_counters || e.amount_is_experience ||
                          e.amount_is_target_mana_value
                      ? e.amount == 0
                                                                                                  : positive_or_x(e)) ||
                e.token_card_id <= 0)
                fail("create_token needs a player recipient, a positive amount or X, and a token_card_id");
            break;
        case effect_action::remove_counters:
            if ((t != target_kind::creature && t != target_kind::permanent && t != target_kind::self) ||
                e.amount <= 0 || e.amount_is_x || e.counter_kind.empty())
                fail("remove_counters needs a permanent recipient, a counter_kind and a positive amount");
            break;
        case effect_action::put_counters:
        case effect_action::double_counters: {
            const bool recipient = t == target_kind::creature || t == target_kind::permanent ||
                                   t == target_kind::self || t == target_kind::each_creature ||
                                   t == target_kind::event_object || t == target_kind::previous_target;
            const bool own_x = e.amount_is_x && e.event == effect_event::triggered && c.is_permanent() && c.cost.x_count > 0;
            const bool from_object = e.amount_is_source_power || e.amount_is_count || e.amount_is_discarded_nonland ||
                                     e.amount_is_draws_minus_one || own_x || e.special != special_amount::none;
            const bool amount_ok = e.action == effect_action::put_counters && !from_object ? e.amount > 0 : e.amount == 0;
            if (!recipient || !amount_ok || (e.amount_is_x && !own_x) || e.counter_kind.empty())
                fail("put_counters needs a permanent recipient, a counter_kind and a positive amount; "
                     "double_counters amount 0");
            break;
        }
        case effect_action::source_to_library_top:
            if (e.event != effect_event::activated) fail("source_to_library_top belongs to an activated ability");
            break;
        case effect_action::source_to_opponent:
            if (e.event == effect_event::cast || !c.is_permanent())
                fail("source_to_opponent belongs to a permanent's ability");
            break;
        case effect_action::top_to_hand:
            if (t != target_kind::you || e.amount <= 0 || e.amount_is_x)
                fail("top_to_hand needs target 'you' and a positive amount");
            break;
        case effect_action::return_to_hand:
            if ((t != target_kind::spell && t != target_kind::creature && t != target_kind::permanent &&
                 t != target_kind::each_permanent && t != target_kind::spell_or_permanent) ||
                e.amount != 0)
                fail("return_to_hand needs a spell, creature or permanent target, or each_permanent, and amount 0");
            break;
        case effect_action::win_game:
            if (t != target_kind::you || e.amount != 0) fail("win_game needs target 'you' and amount 0");
            break;
        case effect_action::flip_coin:
            if (t != target_kind::you || e.amount != 0 || e.optional || e.condition != effect_condition::none)
                fail("flip_coin has target 'you', amount 0 and no condition");
            break;
        case effect_action::play_hidden:
            if (t != target_kind::you || e.amount != 0 || !e.optional || e.event != effect_event::activated ||
                std::none_of(c.effects.begin(), c.effects.end(), [](const effect& each) {
                    return each.look() && each.look()->hideaway;
                }))
                fail("play_hidden is an activated 'you may' (optional 1, target 'you', amount 0) of a card with hideaway");
            break;
        case effect_action::exile_it_from_graveyard: {
            const bool card_event = e.event == effect_event::triggered &&
                std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                    return ability.ability_index == e.ability_index &&
                           (ability.condition.event == trigger_event::discards ||
                            ability.condition.event == trigger_event::put_into_graveyard) &&
                           !ability.once_per_batch;
                });
            if (!card_event || e.condition != effect_condition::none)
                fail("exile_it_from_graveyard belongs to a discards or put_into_graveyard trigger (one card at a "
                     "time), with no condition");
            break;
        }
        case effect_action::linked_to_battlefield:
            if (!c.is_permanent() || e.optional ||
                (e.event != effect_event::activated && !(e.event == effect_event::triggered && e.linked_one)) ||
                e.condition != effect_condition::none || e.card_choice().empty() ||
                (e.amount > 0) == e.counter_kind.empty() || e.amount < 0)
                fail("linked_to_battlefield is a permanent's activated ability with a choice_filter, and an amount "
                     "with a counter_kind or neither");
            break;
        case effect_action::linked_to_graveyard:
            if (!c.is_permanent() || e.event != effect_event::activated || e.optional ||
                e.condition != effect_condition::none)
                fail("linked_to_graveyard is a permanent's activated ability with no option or condition");
            break;
        case effect_action::play_marked_exiled:
            if (!c.is_permanent() || e.event != effect_event::activated || e.optional ||
                e.condition != effect_condition::none || e.counter_kind.empty() ||
                std::none_of(c.zone_replacements.begin(), c.zone_replacements.end(),
                             [&](const zone_replacement_rule& rule) { return rule.counter_kind == e.counter_kind; }))
                fail("play_marked_exiled is a permanent's activated ability with the counter_kind its own zone "
                     "replacement puts on the cards it exiles");
            break;
        case effect_action::proliferate:
            if (t != target_kind::you || e.amount != 0 || e.optional || e.amount_is_x)
                fail("proliferate needs target 'you' and amount 0");
            break;
        case effect_action::miracle:
            if (t != target_kind::you || e.amount != 0 || e.event != effect_event::triggered || e.optional ||
                std::none_of(c.cost_options.begin(), c.cost_options.end(),
                             [](const cost_option& option) { return option.kind == cost_option_kind::miracle; }))
                fail("miracle comes from a miracle cost");
            break;
        case effect_action::cascade:
            if (t != target_kind::you || e.amount != 0 || e.event != effect_event::triggered || e.optional ||
                !c.has_keyword(keyword::cascade))
                fail("cascade comes from the cascade keyword");
            break;
        case effect_action::become_saddled:
            if (t != target_kind::self || e.amount != 0 || e.event != effect_event::activated || e.optional ||
                std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(),
                             [&](const activated_ability& ability) {
                                 return ability.index == e.ability_index && ability.saddle;
                             }))
                fail("become_saddled is a saddle ability's instruction with target 'self' and amount 0");
            break;
        case effect_action::no_life_gain:
            if ((t != target_kind::previous_target && t != target_kind::player && t != target_kind::target_opponent &&
                 t != target_kind::opponent) ||
                e.amount != 0 || e.optional)
                fail("no_life_gain has amount 0 and target 'previous_target' (if it is a player), 'player', "
                     "'target_opponent' or 'opponent'");
            break;
        case effect_action::monstrosity:
            if (t != target_kind::self || e.amount <= 0 || e.event != effect_event::activated || e.optional ||
                e.condition != effect_condition::none)
                fail("monstrosity is an activated ability's instruction with target 'self' and amount N > 0");
            break;
        case effect_action::get_energy:
            if (t != target_kind::you || e.amount <= 0 || e.optional || e.condition == effect_condition::if_you_didnt)
                fail("get_energy has target 'you' and a positive amount");
            break;
        case effect_action::incubate:
            if (t != target_kind::you || (e.amount_is_exiled ? e.amount != 0 : e.amount <= 0) || e.token_card_id <= 0)
                fail("incubate needs target 'you', an amount and its token_card_id");
            break;
        case effect_action::additional_combat:
            if (e.event != effect_event::triggered || e.optional ||
                std::none_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& each) {
                    return each.ability_index == e.ability_index && (each.condition.event == trigger_event::attacks ||
                                                                     each.condition.event == trigger_event::player_attacks);
                }))
                fail("additional_combat belongs to an attack trigger");
            break;
        case effect_action::cast_discarded:
            if (t != target_kind::you || e.amount != 0 || !e.optional || e.event == effect_event::cast ||
                std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                    return &earlier < &e && earlier.action == effect_action::discard && earlier.target == target_kind::you &&
                           earlier.amount == 1 && earlier.event == e.event && earlier.ability_index == e.ability_index;
                }))
                fail("cast_discarded is an ability's 'you may' (optional 1, target 'you', amount 0) after its discard of "
                     "one card by 'you'");
            break;
        case effect_action::get_experience:
            if (t != target_kind::you || e.amount <= 0 || e.optional)
                fail("get_experience has target 'you' and a positive amount");
            break;
        case effect_action::exile_own_graveyard:
            if (t != target_kind::you || e.amount <= 0 || !e.optional || e.amount_is_x ||
                e.condition != effect_condition::none)
                fail("exile_own_graveyard is a 'you may' (optional 1) with target 'you', a positive amount and no condition");
            break;
        case effect_action::copy_new_tokens:
        case effect_action::reveal_top_land:
        case effect_action::copy_chosen_token:
        case effect_action::nantuko_landfall:
        case effect_action::exhume:
        case effect_action::split_top_three:
        case effect_action::grist_mill:
        case effect_action::untap_put:
        case effect_action::manifest_dread:
        case effect_action::widow_exile:
        case effect_action::exile_hand_or_chosen:
        case effect_action::animate_lands:
        case effect_action::reveal_two_opponent_chooses:
        case effect_action::silver_to_hand:
        case effect_action::exile_until_nonland_cast:
        case effect_action::poison_event_amount:
        case effect_action::roll_for_red_mana:
        case effect_action::return_it_tapped:
        case effect_action::random_permanent_copy:
            if (e.optional) fail("this action isn't optional");
            break;
        case effect_action::exile_three_cast_one:
            if (t != target_kind::target_opponent || e.amount != 0 || e.optional) fail("exile_three_cast_one has target 'target_opponent' and amount 0");
            break;
        case effect_action::exile_copyable:
            if (t != target_kind::none || e.optional ||
                std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&](const activated_ability& each) {
                    return each.from_exile && each.index == e.amount;
                }))
                fail("exile_copyable has target 'none' and the index of a from_exile ability as its amount");
            break;
        case effect_action::cast_copy_of_this:
            if (e.event != effect_event::activated || e.optional) fail("cast_copy_of_this belongs to a from_exile ability");
            break;
        case effect_action::extra_land_play:
            if (t != target_kind::you || e.amount <= 0 || e.optional) fail("extra_land_play has target 'you' and how many lands");
            break;
        case effect_action::cast_from_own_graveyard:
            if (e.count_filter.empty() || e.optional) fail("cast_from_own_graveyard needs a count_filter (and is a 'may' by itself)");
            break;
        case effect_action::mill_repeat:
            if (t != target_kind::player || e.amount <= 1 || e.optional) fail("mill_repeat has target 'player' and 2 or more cards");
            break;
        case effect_action::note_mana:
            if (t != target_kind::self || e.amount != 0 || e.optional || e.event != effect_event::activated)
                fail("note_mana belongs to an activated ability: target 'self', amount 0");
            break;
        case effect_action::tap_stun:
            if (t != target_kind::creature || e.amount != 0 || !e.targets_x) fail("tap_stun is for up to X target creatures (targets_x)");
            break;
        case effect_action::phase_out:
            if ((t != target_kind::creature && t != target_kind::permanent) || e.amount != 0) fail("phase_out needs a creature or permanent target and amount 0");
            break;
        case effect_action::graveyard_choice_to_hand:
            if (e.amount != 0 || e.optional || e.count_filter.empty()) fail("graveyard_choice_to_hand has a count_filter, amount 0, and is a 'may' by itself");
            break;
        case effect_action::cast_or_take_searched:
            if (e.amount <= 0 || e.optional || e.event != effect_event::cast ||
                std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                    return &earlier < &e && earlier.search() && earlier.search()->destination == search_destination::exile;
                }))
                fail("cast_or_take_searched follows a spell's search into exile and has the greatest mana value");
            break;
        case effect_action::unearth:
        case effect_action::return_this_card:
            if (e.event != effect_event::activated || e.optional || e.condition != effect_condition::none ||
                (!c.is_permanent() && !c.has_type(card_type::land)) ||
                std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&](const activated_ability& each) {
                    return each.index == e.ability_index && each.stays_in_graveyard;
                }))
                fail("return_this_card is the effect of a permanent card's stays_in_graveyard ability");
            break;
        case effect_action::pay_energy:
            if (t != target_kind::you || e.amount < 0 || e.optional || e.condition != effect_condition::none)
                fail("pay_energy has target 'you', the energy to pay (0: any amount) and no condition; it is a "
                     "'may' by itself");
            break;
        case effect_action::pay_mana:
            if (t != target_kind::you || e.amount != 0 || e.optional || e.mana().size() != 1 ||
                e.condition != effect_condition::none)
                fail("pay_mana has target 'you', amount 0 and the mana to pay (it is a 'may' by itself)");
            break;
        case effect_action::remove_counters_for_mana:
            if (t != target_kind::self || e.amount != 0 || e.counter_kind.empty() || e.counter_kind == "any" ||
                e.mana().empty() || e.optional)
                fail("remove_counters_for_mana has target 'self', amount 0, a counter_kind and the mana to add");
            break;
        case effect_action::player_protection:
            if (t != target_kind::you || e.amount != 0 || !e.until_your_next_turn)
                fail("player_protection has target 'you', amount 0 and until_your_next_turn 1");
            break;
        case effect_action::tap:
        case effect_action::untap:
        case effect_action::tap_or_untap:
            if ((t != target_kind::creature && t != target_kind::permanent &&
                 (t != target_kind::previous_target || e.action != effect_action::untap) &&
                 (t != target_kind::self || e.action != effect_action::tap)) ||
                e.amount != 0)
                fail("tap, untap and tap_or_untap need a chosen creature or permanent target and amount 0 (tap may "
                     "have target 'self', untap 'previous_target')");
            if (e.action == effect_action::tap_or_untap && !e.optional) fail("tap_or_untap is a 'you may' (optional 1)");
            break;
        case effect_action::exile_return:
            if ((t != target_kind::creature && t != target_kind::permanent) || e.amount != 0)
                fail("exile_return needs a chosen creature or permanent target and amount 0");
            if (e.then_gains || e.then_delayed || !e.then_subtypes.empty() || e.link != exile_link::none)
                fail("exile_return has no follow-ups");
            break;
        case effect_action::become_monarch:
            if (t != target_kind::you || e.amount != 0) fail("become_monarch needs target 'you' and amount 0");
            break;
        case effect_action::destroy_chosen_random:
            if (t != target_kind::each_opponent || e.amount != 0 || e.card_choice().empty() || e.optional ||
                e.condition != effect_condition::none)
                fail("destroy_chosen_random needs target 'each_opponent', amount 0 and a choice_filter, with no "
                     "option or condition");
            break;
        case effect_action::grant_sacrifice_mana:
            if (t != target_kind::you || e.amount != 0 || e.optional || e.count_filter.empty() ||
                e.count_filter.another || e.count_filter.uses_x() ||
                std::any_of(e.count_filter.alternatives.begin(), e.count_filter.alternatives.end(),
                            [](const target_alternative& each) { return each.controller != filter_controller::any; }))
                fail("grant_sacrifice_mana needs target 'you', amount 0, mana and a count_filter of your permanents");
            break;
        case effect_action::attacks_player_this_combat:
            if (t != target_kind::self || e.amount != 0 || e.optional || !c.has_type(card_type::creature))
                fail("attacks_player_this_combat is a creature's own: target 'self', amount 0");
            break;
        case effect_action::enter_attacking:
            if (e.event != effect_event::activated || e.optional || e.condition != effect_condition::none ||
                !c.is_permanent() ||
                std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&](const activated_ability& each) {
                    return each.index == e.ability_index && each.ninjutsu;
                }))
                fail("enter_attacking is the effect of a permanent card's ninjutsu ability");
            break;
        case effect_action::let_controller_draw:
            if (t != target_kind::target_opponent || e.amount <= 0 || !e.optional || e.amount_is_x)
                fail("let_controller_draw is optional, with target 'target_opponent' and how many cards");
            break;
        case effect_action::mill_for_life_loss:
            if (t != target_kind::opponent || e.amount != 0 || e.counter_kind.empty() || !c.is_permanent() ||
                e.event != effect_event::triggered || e.condition != effect_condition::if_you_didnt)
                fail("mill_for_life_loss is a permanent's trigger with target 'opponent', amount 0, a "
                     "counter_kind and condition 'if_you_didnt'");
            break;
        case effect_action::oath_reveal:
            if (!e.optional || e.condition != effect_condition::none || e.event != effect_event::triggered ||
                std::none_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                    return ability.ability_index == e.ability_index && ability.fewer_creatures;
                }))
                fail("oath_reveal is the 'you may' (optional 1) of a trigger with if_fewer_creatures, with no condition");
            break;
        case effect_action::weld: {
            const auto same = [&](const effect& other) {
                return other.action == effect_action::weld && other.event == e.event &&
                       other.ability_index == e.ability_index;
            };
            const bool first_row = &e == &*std::find_if(c.effects.begin(), c.effects.end(), same);
            const auto next = first_row ? static_cast<std::size_t>(&e - c.effects.data()) + 1 : 0;
            if (t != (first_row ? target_kind::permanent : target_kind::graveyard_card) || e.filter.empty() ||
                e.amount != 0 || e.optional || e.target_optional || e.target_group != 0 || e.mode != 0 ||
                e.condition != effect_condition::none ||
                (first_row && (next >= c.effects.size() || !same(c.effects[next]))) ||
                std::count_if(c.effects.begin(), c.effects.end(), same) != 2)
                fail("weld is two consecutive rows of one ability, target 'permanent' and then 'graveyard_card', each "
                     "with a target_filter and amount 0, with no option, group, mode or condition");
            break;
        }
        case effect_action::keep_cards_exile_rest:
            if (t != target_kind::you || e.amount <= 0 || e.amount_is_x || e.optional)
                fail("keep_cards_exile_rest needs target 'you' and how many cards, and is not optional");
            break;
        case effect_action::assigns_damage_by_toughness:
            if ((t != target_kind::creature && t != target_kind::self) || e.amount != 0 || e.optional)
                fail("assigns_damage_by_toughness needs a creature target or 'self' and amount 0");
            break;
        case effect_action::damage_cant_be_prevented:
            if (e.optional || e.condition != effect_condition::none || e.mode != 0)
                fail("damage_cant_be_prevented has no option, condition or mode");
            break;
        case effect_action::create_linked_token:
            if (e.token_card_id <= 0 || !c.is_permanent() || e.event != effect_event::triggered)
                fail("create_linked_token is a permanent's triggered instruction with a token_card_id");
            break;
        case effect_action::create_token_copy:
            if ((t != target_kind::creature && t != target_kind::permanent && t != target_kind::self &&
                 t != target_kind::event_object && t != target_kind::previous_target) ||
                e.amount != 0 || e.optional || e.then_gains_until_end_of_turn || !e.then_subtypes.empty())
                fail("create_token_copy needs a creature, permanent, self, event_object or previous_target target and "
                     "amount 0; its then_gains is part of the copy");
            if ((t == target_kind::self || t == target_kind::event_object) && !c.is_permanent() &&
                !c.has_type(card_type::land))
                fail("create_token_copy of 'self' or 'event_object' is a permanent's ability");
            break;
        case effect_action::become_copy: {
            const auto same_ability = [&](const effect& other) {
                return other.action == effect_action::become_copy && other.event == e.event &&
                       other.ability_index == e.ability_index && other.mode == e.mode;
            };
            const auto rows = std::count_if(c.effects.begin(), c.effects.end(), same_ability);
            const bool first_row = &e == &*std::find_if(c.effects.begin(), c.effects.end(), same_ability);
            const bool copied_kind = t == target_kind::creature || t == target_kind::permanent ||
                                     (!(rows == 2 && first_row) && (t == target_kind::own_graveyard_permanent ||
                                                                    t == target_kind::graveyard_permanent));
            const int wanted_amount = rows == 2 && first_row ? 1 : 0;
            if (!copied_kind || e.amount != wanted_amount || rows > 2 || e.optional || e.target_optional ||
                (rows == 1 && !c.is_permanent() && !c.has_type(card_type::land)) ||
                (rows == 2 && first_row && e.copy_add_type))
                fail("become_copy is one row of a permanent's ability (the source becomes a copy of the target) or "
                     "two rows, the first with amount 1; targets are creatures, permanents or permanent cards in a "
                     "graveyard, not optional");
            break;
        }
        case effect_action::change_control:
            if ((t != target_kind::creature && t != target_kind::permanent && t != target_kind::event_targets) ||
                e.amount != 0)
                fail("change_control needs a chosen creature or permanent target, or 'event_targets', and amount 0");
            break;
        case effect_action::exchange_control:
            if ((t != target_kind::creature && t != target_kind::permanent) || e.amount != 0 || e.optional ||
                e.target_optional || e.condition != effect_condition::none ||
                std::count_if(c.effects.begin(), c.effects.end(), [&](const effect& other) {
                    return other.action == effect_action::exchange_control && other.event == e.event &&
                           other.ability_index == e.ability_index && other.mode == e.mode;
                }) != 2)
                fail("exchange_control is two rows of one ability, each with a chosen creature or permanent target, "
                     "amount 0 and no option or condition");
            break;
        case effect_action::cast_exiled:
            if (t != target_kind::you || e.amount != 0 || !e.optional ||
                (e.event != effect_event::activated && e.event != effect_event::triggered) ||
                std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                    return &earlier < &e && earlier.action == effect_action::exile_library_top &&
                           earlier.target == target_kind::you && earlier.amount == 1 && earlier.event == e.event &&
                           earlier.ability_index == e.ability_index;
                }))
                fail("cast_exiled is an ability's 'you may' (optional 1, target 'you', amount 0) after its "
                     "exile_library_top of one card of yours");
            break;
        case effect_action::graveyard_retrace:
            if (t != target_kind::you || e.amount != 0 || e.event != effect_event::activated ||
                !c.has_type(card_type::planeswalker))
                fail("graveyard_retrace is a planeswalker's emblem with target 'you' and amount 0");
            break;
        case effect_action::top_to_bottom:
        case effect_action::exile_library:
        case effect_action::shuffle_hand_into_library:
        case effect_action::shuffle_library:
            if (!one_player(t) || e.amount != 0)
                fail("top_to_bottom, exile_library, shuffle_hand_into_library and shuffle_library need one player and amount 0");
            break;
        case effect_action::separate_piles:
            if (t != target_kind::player || e.amount != 0) fail("separate_piles needs target 'player' and amount 0");
            break;
        case effect_action::gain_level:
            if (t != target_kind::none || e.event != effect_event::activated ||
                std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(),
                             [&](const activated_ability& ability) {
                                 return ability.index == e.ability_index && ability.level_up == e.amount;
                             }))
                fail("gain_level is the instruction of an activated ability with the same level_up, target 'none'");
            break;
        case effect_action::explore:
            if (t != target_kind::creature || e.amount != 0) fail("explore needs target 'creature' and amount 0");
            break;
        case effect_action::fight:
            if (t != target_kind::creature || e.amount != 0) fail("fight needs target 'creature' and amount 0");
            if (!c.has_type(card_type::creature)) fail("fight belongs to a creature's own ability");
            break;
        case effect_action::event_object_damage: {
            const auto trigger = std::find_if(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                return ability.effects == effect_event::triggered && ability.ability_index == e.ability_index;
            });
            const bool about_a_permanent = trigger != c.triggers.end() &&
                (trigger->condition.event == trigger_event::enters || trigger->condition.event == trigger_event::attacks ||
                 trigger->condition.event == trigger_event::attacks_alone ||
                 trigger->condition.event == trigger_event::deals_combat_damage);
            if (e.event != effect_event::triggered || !about_a_permanent)
                fail("event_object_damage is in a trigger about a permanent (enters, attacks, combat damage)");
            if ((t != target_kind::any && t != target_kind::creature && t != target_kind::player &&
                 t != target_kind::permanent) ||
                e.amount != 0 || e.amount_is_x || e.divided)
                fail("event_object_damage needs one chosen target (any, creature, player or permanent) and amount 0");
            break;
        }
        case effect_action::vote_exile:
            if (e.card_choice().empty() || e.optional ||
                e.condition != effect_condition::none)
                fail("vote_exile needs a choice_filter ('nonland'), and no option or condition");
            break;
        case effect_action::counter:
        case effect_action::prevent_combat_damage:
        case effect_action::return_graveyard_to_battlefield:
        case effect_action::return_graveyard_to_owner_battlefield:
        case effect_action::return_graveyard_to_hand:
        case effect_action::exile_graveyard_card:
        case effect_action::graveyard_to_library_top:
        case effect_action::graveyard_to_library_bottom:
        case effect_action::exile_graveyard:
        case effect_action::graveyard_to_bottom:
        case effect_action::mill:
        case effect_action::spell_to_library:
        case effect_action::sacrifice_put_unless_pays:
            break;
    }
}

static std::optional<triggered_ability> make_preset(effect_event event) {
    triggered_ability ability;
    ability.effects = event;
    auto& condition = ability.condition;
    switch (event) {
        case effect_event::enters: break;
        case effect_event::enters_tapped: ability.filter = parse_target_filter("tapped"); break;
        case effect_event::dies:
            condition.event = trigger_event::leaves_battlefield;
            condition.to = trigger_zone::graveyard;
            ability.filter = parse_target_filter("creature");
            break;
        case effect_event::put_into_graveyard_from_battlefield:
            condition.event = trigger_event::leaves_battlefield;
            condition.to = trigger_zone::graveyard;
            break;
        case effect_event::upkeep:
            condition.event = trigger_event::step_begins;
            condition.subject = trigger_subject::any;
            condition.player = trigger_player::you;
            condition.step = trigger_step::upkeep;
            break;
        case effect_event::attacks: condition.event = trigger_event::attacks; break;
        case effect_event::other_creature_dies:
            condition.event = trigger_event::leaves_battlefield;
            condition.subject = trigger_subject::another;
            condition.to = trigger_zone::graveyard;
            ability.filter = parse_target_filter("creature");
            break;
        case effect_event::other_creature_you_control_enters:
            condition.subject = trigger_subject::another;
            ability.filter = parse_target_filter("creature you_control");
            break;
        case effect_event::land_you_control_enters:
            condition.subject = trigger_subject::any;
            ability.filter = parse_target_filter("land you_control");
            break;
        case effect_event::cast:
        case effect_event::activated:
        case effect_event::triggered:
        case effect_event::reflexive:
        case effect_event::delayed:
            return std::nullopt;
    }
    return ability;
}

const triggered_ability* preset_trigger(effect_event event) {
    static const auto presets = [] {
        std::vector<std::optional<triggered_ability>> all;
        for (std::size_t i = 0; i < effect_event_count; ++i)
            all.push_back(make_preset(static_cast<effect_event>(i)));
        return all;
    }();
    const auto index = static_cast<std::size_t>(event);
    if (index >= presets.size()) return nullptr;
    const auto& preset = presets[index];
    return preset ? &*preset : nullptr;
}

static std::optional<trigger_zone> parse_trigger_zone(const named_row& row, const char* column) {
    if (!row.supplied(column)) return std::nullopt;
    const std::string text = row.text(column);
    if (text == "library") return trigger_zone::library;
    if (text == "hand") return trigger_zone::hand;
    if (text == "battlefield") return trigger_zone::battlefield;
    if (text == "graveyard") return trigger_zone::graveyard;
    if (text == "exile") return trigger_zone::exile;
    if (text == "stack") return trigger_zone::stack;
    throw std::runtime_error(std::string("unknown ") + column + ": " + text);
}

static triggered_ability read_trigger_row(const named_row& row) {
    triggered_ability ability;
    ability.ability_index = read_ability_index(row.statement(), row.index("ability_index"));
    auto& condition = ability.condition;
    const std::string event = row.text("event");
    static const std::pair<const char*, trigger_event> events[] = {
        {"enters", trigger_event::enters}, {"leaves_battlefield", trigger_event::leaves_battlefield},
        {"put_into_graveyard", trigger_event::put_into_graveyard}, {"cast", trigger_event::cast},
        {"attacks", trigger_event::attacks}, {"step_begins", trigger_event::step_begins},
        {"draws", trigger_event::draws}, {"discards", trigger_event::discards},
        {"plays_land", trigger_event::plays_land}, {"becomes_target", trigger_event::becomes_target},
        {"creates_tokens", trigger_event::creates_tokens},
        {"deals_combat_damage", trigger_event::deals_combat_damage},
        {"attacks_alone", trigger_event::attacks_alone}, {"sacrificed", trigger_event::sacrificed},
        {"blocks", trigger_event::blocks}, {"transforms", trigger_event::transforms},
        {"you_become_target", trigger_event::you_become_target},
        {"player_attacks", trigger_event::player_attacks}, {"attackers_unblocked", trigger_event::attackers_unblocked},
        {"put_into_exile", trigger_event::put_into_exile}, {"gains_life", trigger_event::gains_life},
        {"becomes_level", trigger_event::becomes_level},
        {"becomes_monstrous", trigger_event::becomes_monstrous},
        {"dealt_damage", trigger_event::dealt_damage},
        {"spell_becomes_target", trigger_event::spell_becomes_target},
        {"becomes_tapped", trigger_event::becomes_tapped},
        {"cards_into_library", trigger_event::cards_into_library},
        {"plus_counters_put", trigger_event::plus_counters_put},
        {"deals_damage", trigger_event::deals_damage}, {"searches_library", trigger_event::searches_library},
        {"leaves_graveyard", trigger_event::leaves_graveyard}, {"no_counters", trigger_event::no_counters},
        {"deals_any_combat_damage", trigger_event::deals_any_combat_damage},
        {"chapter", trigger_event::lore_counters},
        {"deals_combat_damage_to_creature", trigger_event::deals_combat_damage_to_creature}};
    const auto found = std::find_if(std::begin(events), std::end(events),
                                    [&](const auto& each) { return event == each.first; });
    if (found == std::end(events)) throw std::runtime_error("unknown trigger event: " + event);
    condition.event = found->second;
    const std::string subject = row.text("subject");
    if (subject == "self") condition.subject = trigger_subject::self;
    else if (subject == "another") condition.subject = trigger_subject::another;
    else if (subject == "any") condition.subject = trigger_subject::any;
    else if (subject == "attached") condition.subject = trigger_subject::attached;
    else throw std::runtime_error("unknown trigger subject: " + subject);
    const std::string player = row.text("player");
    if (player == "any") condition.player = trigger_player::any;
    else if (player == "you") condition.player = trigger_player::you;
    else if (player == "opponent") condition.player = trigger_player::opponent;
    else throw std::runtime_error("unknown trigger player: " + player);
    if (row.supplied("from_zone") && row.text("from_zone") == "library|graveyard") {
        condition.from = trigger_zone::library;
        condition.or_from = trigger_zone::graveyard;
    } else {
        condition.from = parse_trigger_zone(row, "from_zone");
    }
    condition.to = parse_trigger_zone(row, "to_zone");
    if (row.supplied("step")) {
        const std::string step = row.text("step");
        static const std::pair<const char*, trigger_step> steps[] = {
            {"upkeep", trigger_step::upkeep}, {"draw", trigger_step::draw}, {"main1", trigger_step::main1},
            {"begin_combat", trigger_step::begin_combat}, {"main2", trigger_step::main2}, {"end", trigger_step::end}};
        const auto named = std::find_if(std::begin(steps), std::end(steps),
                                        [&](const auto& each) { return step == each.first; });
        if (named == std::end(steps)) throw std::runtime_error("unknown trigger step: " + step);
        condition.step = named->second;
    }
    condition.nth_this_turn = row.integer("nth_this_turn");
    condition.min_nth_this_turn = row.integer("min_nth_this_turn");
    condition.nth_noncreature = row.flag("nth_noncreature");
    if (condition.nth_noncreature && (condition.event != trigger_event::cast || condition.nth_this_turn == 0))
        throw std::runtime_error("nth_noncreature is for a cast trigger with nth_this_turn");
    condition.chapter = row.integer("chapter");
    condition.except_first_draw_step = row.flag("except_first_draw_step");
    if (condition.except_first_draw_step && condition.event != trigger_event::draws)
        throw std::runtime_error("except_first_draw_step is for draws");
    if ((condition.chapter > 0) != (condition.event == trigger_event::lore_counters))
        throw std::runtime_error("event 'chapter' needs a positive chapter number, and only it has one");
    if (row.supplied("granted")) ability.granted = row.flag("granted");
    ability.once_per_batch = row.flag("once_per_batch");
    if (row.supplied("or_copy")) condition.or_copy = row.flag("or_copy");
    ability.targets_permanent = row.flag("targets_permanent");
    ability.class_level = row.integer("class_level");
    if (ability.targets_permanent && (condition.event != trigger_event::cast || condition.subject == trigger_subject::self))
        throw std::runtime_error("targets_permanent is for cast triggers about other spells");
    if (ability.class_level != 0 && (ability.class_level < 2 || ability.granted))
        throw std::runtime_error("class_level is 2 or more, on a Class's own trigger");
    if (condition.event == trigger_event::becomes_monstrous && condition.subject != trigger_subject::self)
        throw std::runtime_error("becomes_monstrous is about the creature itself: subject 'self'");
    if ((condition.event == trigger_event::becomes_level) &&
        (ability.class_level == 0 || condition.subject != trigger_subject::self))
        throw std::runtime_error("becomes_level is about the Class itself and needs its class_level");
    if (condition.event == trigger_event::gains_life && condition.subject != trigger_subject::any)
        throw std::runtime_error("gains_life has subject 'any': it is about a player");
    if (condition.or_copy && (condition.event != trigger_event::cast || condition.subject == trigger_subject::self))
        throw std::runtime_error("or_copy is for cast triggers about other spells (\"whenever you cast or copy\")");
    if (ability.once_per_batch && condition.event != trigger_event::leaves_battlefield &&
        condition.event != trigger_event::put_into_exile && condition.event != trigger_event::deals_combat_damage &&
        condition.event != trigger_event::discards &&
        condition.event != trigger_event::put_into_graveyard)
        throw std::runtime_error("once_per_batch is for leaves_battlefield, put_into_exile, deals_combat_damage, "
                                 "discards and put_into_graveyard");
    if (row.supplied("monarch")) {
        const std::string monarch = row.text("monarch");
        if (monarch == "you_attacked") ability.monarch = triggered_ability::monarch_rule::you_attacked;
        else if (monarch == "attacked") ability.monarch = triggered_ability::monarch_rule::attacked;
        else throw std::runtime_error("unknown trigger monarch rule: " + monarch);
        if (ability.monarch == triggered_ability::monarch_rule::you_attacked
                ? condition.event != trigger_event::player_attacks || condition.player != trigger_player::opponent
                : condition.event != trigger_event::attacks)
            throw std::runtime_error("monarch 'you_attacked' is for player_attacks with player 'opponent'; "
                                     "'attacked' is for attacks");
    }
    condition.min_attackers = row.integer("min_attackers");
    if (condition.min_attackers != 0 && (condition.event != trigger_event::attacks || condition.min_attackers < 2))
        throw std::runtime_error("min_attackers is 2 or more, on an attacks trigger");
    if (row.supplied("filter")) ability.filter = parse_target_filter(row.text("filter"));
    if (row.supplied("if_graveyard_count")) ability.if_graveyard_count = row.integer("if_graveyard_count");
    ability.if_controls_count = row.integer("if_controls_count");
    if (row.supplied("if_controls_filter") != (ability.if_controls_count > 0))
        throw std::runtime_error("if_controls_filter and a positive if_controls_count go together");
    if (ability.if_controls_count > 0) {
        ability.if_controls_filter = parse_target_filter(row.text("if_controls_filter"), true);
        if (ability.if_controls_filter.another && condition.event != trigger_event::enters)
            throw std::runtime_error("if_controls_filter uses 'another' for an enters trigger");
    }
    if (row.supplied("if_source_matches")) ability.if_source_filter = parse_target_filter(row.text("if_source_matches"));
    if (row.supplied("if_source_counter")) {
        ability.if_source_counter = parse_counter_kind(row.text("if_source_counter"));
        if (ability.if_source_counter == "any" || ability.granted)
            throw std::runtime_error("if_source_counter names a counter kind on the permanent's own trigger");
    }
    ability.from_graveyard = row.flag("from_graveyard");
    if (ability.from_graveyard && (condition.event != trigger_event::enters ||
                                   condition.subject != trigger_subject::another || ability.granted))
        throw std::runtime_error("from_graveyard is a card's own enters trigger about another permanent");
    condition.min_source_x = row.integer("min_source_x");
    if (condition.min_source_x != 0 && (condition.event != trigger_event::enters ||
                                        condition.subject != trigger_subject::self || ability.granted))
        throw std::runtime_error("min_source_x is for a permanent's own enters trigger");
    condition.kicked = row.flag("if_kicked");
    if (condition.kicked && ((condition.event != trigger_event::cast && condition.event != trigger_event::enters) ||
                             condition.subject != trigger_subject::self || ability.granted))
        throw std::runtime_error("if_kicked is for a card's own cast or enters trigger");
    if (row.supplied("if_cast")) condition.cast = row.flag("if_cast");
    if (condition.cast && (condition.event != trigger_event::enters || condition.subject != trigger_subject::self ||
                           ability.granted))
        throw std::runtime_error("if_cast is for a permanent's own enters trigger");
    if (row.supplied("once_each_turn")) condition.once_each_turn = row.flag("once_each_turn");
    if (condition.once_each_turn && (ability.granted || condition.chapter > 0))
        throw std::runtime_error("once_each_turn is for a permanent's own triggered ability");
    ability.fewer_creatures = row.flag("if_fewer_creatures");
    if (ability.fewer_creatures && (condition.event != trigger_event::step_begins || ability.granted))
        throw std::runtime_error("if_fewer_creatures is for a permanent's own step_begins trigger");
    condition.object_limit = row.integer("object_times_each_turn");
    if (condition.object_limit < 0 ||
        (condition.object_limit > 0 && (condition.event != trigger_event::becomes_target || ability.granted ||
                                        condition.once_each_turn)))
        throw std::runtime_error("object_times_each_turn is for a permanent's own becomes_target trigger");
    ability.sticker_goblin = row.flag("sticker_goblin");
    if (ability.sticker_goblin && (condition.event != trigger_event::enters ||
                                   condition.subject != trigger_subject::self || ability.granted))
        throw std::runtime_error("sticker_goblin is for a creature's own enters trigger");
    ability.if_cast_noncreature = row.flag("if_cast_noncreature");
    if (ability.if_cast_noncreature && ability.granted)
        throw std::runtime_error("if_cast_noncreature is for a permanent's own trigger");
    ability.if_gained_life = row.flag("if_gained_life");
    if (ability.if_gained_life && ability.granted)
        throw std::runtime_error("if_gained_life is for a permanent's own trigger");
    ability.if_card_left_graveyard = row.flag("if_card_left_graveyard");
    ability.equipped_has = row.flag("equipped_has");
    if (ability.equipped_has && (condition.subject != trigger_subject::any || ability.granted || row.integer("gained") != 0))
        throw std::runtime_error("equipped_has is for an Equipment's trigger with subject 'any'");
    ability.by_spell = row.flag("by_spell");
    if (ability.by_spell && condition.event != trigger_event::becomes_target)
        throw std::runtime_error("by_spell is for becomes_target");
    ability.if_cards_drawn = row.integer("if_cards_drawn");
    if (ability.if_cards_drawn < 0 || (ability.if_cards_drawn > 0 && ability.granted))
        throw std::runtime_error("if_cards_drawn is a positive count on a permanent's own trigger");
    ability.if_delirium = row.flag("if_delirium");
    if (ability.if_delirium && ability.granted) throw std::runtime_error("if_delirium is for a permanent's own trigger");
    condition.or_planeswalker = row.flag("or_planeswalker");
    if (condition.or_planeswalker && condition.event != trigger_event::deals_combat_damage)
        throw std::runtime_error("or_planeswalker is for deals_combat_damage");
    condition.first_attack = row.flag("first_attack_each_turn");
    if (condition.first_attack && (condition.event != trigger_event::attacks ||
                                   condition.subject != trigger_subject::self || ability.granted))
        throw std::runtime_error("first_attack_each_turn is for a creature's own attacks trigger");
    ability.gained = row.integer("gained");
    if (ability.gained < 0 || (ability.gained > 0 && (ability.granted || ability.from_graveyard)))
        throw std::runtime_error("gained is a positive key, on a permanent's own triggered ability");
    return ability;
}

static cost_option read_cost_option_row(const named_row& row) {
    cost_option option;
    const auto fail = [](const std::string& why) { throw std::runtime_error("cost option: " + why); };
    option.position = row.integer("position");
    const std::string kind = row.text("kind");
    if (kind == "alternative") option.kind = cost_option_kind::alternative;
    else if (kind == "evoke") option.kind = cost_option_kind::evoke;
    else if (kind == "kicker") option.kind = cost_option_kind::kicker;
    else if (kind == "delve") option.kind = cost_option_kind::delve;
    else if (kind == "buyback") option.kind = cost_option_kind::buyback;
    else if (kind == "dash") option.kind = cost_option_kind::dash;
    else if (kind == "warp") option.kind = cost_option_kind::warp;
    else if (kind == "plot") option.kind = cost_option_kind::plot;
    else if (kind == "miracle") option.kind = cost_option_kind::miracle;
    else if (kind == "foretell") option.kind = cost_option_kind::foretell;
    else if (kind == "impending") option.kind = cost_option_kind::impending;
    else if (kind == "splice") option.kind = cost_option_kind::splice;
    else if (kind == "overload") option.kind = cost_option_kind::overload;
    else if (kind == "bestow") option.kind = cost_option_kind::bestow;
    else if (kind == "replicate") option.kind = cost_option_kind::replicate;
    else if (kind == "multikicker") option.kind = cost_option_kind::multikicker;
    else if (kind == "squad") option.kind = cost_option_kind::squad;
    else fail("unknown kind " + kind);
    option.mana = parse_mana_cost(row.text("mana_cost"));
    if (option.mana.x_count > 0 && (option.kind != cost_option_kind::kicker || option.mana.x_count != 1))
        fail("no {X} in a cost option but a kicker's single {X}");
    option.time_counters = row.integer("time_counters");
    if ((option.time_counters > 0) != (option.kind == cost_option_kind::impending)) fail("time_counters goes with impending, and only with it");
    option.life = row.integer("life");
    option.exile_from_hand = row.integer("exile_from_hand");
    option.return_to_hand = row.integer("return_to_hand");
    if (row.supplied("exile_filter") != (option.exile_from_hand > 0))
        fail("exile_filter goes with exile_from_hand, and only with it");
    if (row.supplied("return_filter") != (option.return_to_hand > 0))
        fail("return_filter goes with return_to_hand, and only with it");
    if (option.exile_from_hand > 0) option.exile_filter = parse_target_filter(row.text("exile_filter"));
    if (option.return_to_hand > 0) option.return_filter = parse_target_filter(row.text("return_filter"));
    option.sacrifice = row.integer("sacrifice");
    if (row.supplied("sacrifice_filter") != (option.sacrifice > 0))
        fail("sacrifice_filter goes with sacrifice, and only with it");
    if (option.sacrifice > 0) option.sacrifice_filter = read_sacrifice_filter(row.text("sacrifice_filter"));
    for (const auto* filter : {&option.exile_filter, &option.return_filter})
        for (const auto& alternative : filter->alternatives)
            if (alternative.tapped || alternative.attacking || alternative.controller != filter_controller::any)
                fail("cost filters can't name tapped, attacking or a controller: the cards are always yours");
    if (row.supplied("condition")) {
        const std::string condition = row.text("condition");
        if (condition == "not_your_turn") option.condition = cost_option_condition::not_your_turn;
        else if (condition == "your_turn") option.condition = cost_option_condition::your_turn;
        else if (condition == "control") option.condition = cost_option_condition::control;
        else if (condition == "first_spell_this_game")
            option.condition = cost_option_condition::first_spell_this_game;
        else fail("unknown condition " + condition);
    }
    if (row.supplied("condition_filter") != (option.condition == cost_option_condition::control))
        fail("condition_filter goes with condition 'control', and only with it");
    if (option.condition == cost_option_condition::control)
        option.condition_filter = parse_target_filter(row.text("condition_filter"));
    option.emerge = row.flag("emerge");
    if (option.emerge && (option.kind != cost_option_kind::alternative || option.sacrifice != 1))
        fail("emerge is an alternative cost with sacrifice 1");
    option.collect_evidence = row.integer("collect_evidence");
    if (option.collect_evidence < 0 || (option.collect_evidence > 0 && option.kind != cost_option_kind::bestow))
        fail("collect_evidence goes with bestow");
    const bool pays_something = !option.mana.is_free() || option.life > 0 || option.exile_from_hand > 0 ||
                                option.return_to_hand > 0 || option.sacrifice > 0;
    const bool only_mana = option.life == 0 && option.exile_from_hand == 0 && option.return_to_hand == 0 &&
                           option.sacrifice == 0 && option.condition == cost_option_condition::none;
    if (option.kind == cost_option_kind::kicker || option.kind == cost_option_kind::buyback ||
        is_counted_cost(option.kind)) {
        const bool gift = option.kind == cost_option_kind::kicker && row.supplied("mana_cost") && row.text("mana_cost") == "{0}";
        const bool bargain = gift && option.sacrifice == 1 && option.life == 0 && option.exile_from_hand == 0 &&
                             option.return_to_hand == 0 && option.condition == cost_option_condition::none;
        if ((option.mana.is_free() && !gift) || (!only_mana && !bargain))
            fail("a kicker, buyback, replicate, multikicker or squad cost is a mana cost and nothing else");
    } else if (option.kind == cost_option_kind::delve) {
        if (!option.mana.is_free() || !only_mana) fail("delve pays nothing of its own");
    } else if (option.kind == cost_option_kind::dash || option.kind == cost_option_kind::warp ||
               option.kind == cost_option_kind::plot || option.kind == cost_option_kind::miracle ||
               option.kind == cost_option_kind::bestow || option.kind == cost_option_kind::foretell ||
               option.kind == cost_option_kind::impending ||
               option.kind == cost_option_kind::splice || option.kind == cost_option_kind::overload) {
        if (option.mana.is_free() || !only_mana)
            fail("a dash, warp, plot, miracle, splice or overload cost is a mana cost and nothing else");
    } else if (option.condition == cost_option_condition::first_spell_this_game) {
        if (option.kind != cost_option_kind::alternative || pays_something)
            fail("condition 'first_spell_this_game' is a free alternative cost");
    } else if (!pays_something) {
        fail("an alternative cost pays something");
    }
    return option;
}

static static_ability read_static_row(const named_row& row) {
    static_ability ability;
    ability.position = row.integer("position");
    const std::string effect = row.text("effect");
    static const std::pair<const char*, static_effect> effects[] = {
        {"adjust_stats", static_effect::adjust_stats}, {"grant_keyword", static_effect::grant_keyword},
        {"extra_land_plays", static_effect::extra_land_plays}, {"cost_increase", static_effect::cost_increase},
        {"attacks_each_combat", static_effect::attacks_each_combat}, {"doesnt_untap", static_effect::doesnt_untap},
        {"instant_speed_loyalty", static_effect::instant_speed_loyalty}, {"crew_bonus", static_effect::crew_bonus},
        {"blocks_only_flying", static_effect::blocks_only_flying},
        {"prevent_damage_to_self", static_effect::prevent_damage_to_self},
        {"play_lands_from_graveyard", static_effect::play_lands_from_graveyard},
        {"draw_limit", static_effect::draw_limit}, {"sorcery_speed_casting", static_effect::sorcery_speed_casting},
        {"add_subtype", static_effect::add_subtype}, {"become_creature", static_effect::become_creature},
        {"min_blockers", static_effect::min_blockers}, {"cant_be_blocked_by", static_effect::cant_be_blocked_by},
        {"combat_damage_unpreventable", static_effect::combat_damage_unpreventable},
        {"power_equals_count", static_effect::power_equals_count},
        {"double_tokens", static_effect::double_tokens},
        {"domain_cost_reduction", static_effect::domain_cost_reduction},
        {"stats_equal_domain", static_effect::stats_equal_domain},
        {"stats_equal_graveyard_types", static_effect::stats_equal_graveyard_types},
        {"extra_mana_when_tapped", static_effect::extra_mana_when_tapped},
        {"extra_produced_mana_when_tapped", static_effect::extra_produced_mana_when_tapped},
        {"grant_retrace", static_effect::grant_retrace}, {"grant_escape", static_effect::grant_escape},
        {"grant_graveyard_cast", static_effect::grant_graveyard_cast},
        {"cant_cast_spells", static_effect::cant_cast_spells},
        {"ability_cost_reduction", static_effect::ability_cost_reduction},
        {"cant_activate_named", static_effect::cant_activate_named},
        {"ability_cost_increase", static_effect::ability_cost_increase},
        {"extra_draws", static_effect::extra_draws},
        {"connive_extra_draw", static_effect::connive_extra_draw},
        {"damage_heals", static_effect::damage_heals},
        {"spells_cant_be_countered", static_effect::spells_cant_be_countered},
        {"play_from_library_top", static_effect::play_from_library_top},
        {"blocks_with_spirits", static_effect::blocks_with_spirits},
        {"no_forced_discard", static_effect::no_forced_discard},
        {"graveyard_spell_reduction", static_effect::graveyard_spell_reduction},
        {"grant_mayhem", static_effect::grant_mayhem},
        {"begins_on_battlefield", static_effect::begins_on_battlefield},
        {"cost_reduction", static_effect::cost_reduction},
        {"cost_reduction_not_from_hand", static_effect::cost_reduction_not_from_hand},
        {"affinity", static_effect::affinity}, {"no_legend_rule", static_effect::no_legend_rule},
        {"no_max_hand_size", static_effect::no_max_hand_size},
        {"cast_from_library_top", static_effect::cast_from_library_top},
        {"noncombat_damage_as_counters", static_effect::noncombat_damage_as_counters},
        {"paint_everything", static_effect::paint_everything},
        {"lend_exiled_abilities", static_effect::lend_exiled_abilities}};
    const auto found = std::find_if(std::begin(effects), std::end(effects),
                                    [&](const auto& each) { return effect == each.first; });
    if (found == std::end(effects)) throw std::runtime_error("unknown static effect: " + effect);
    ability.effect = found->second;
    const auto fail = [](const std::string& why) { throw std::runtime_error("static ability: " + why); };
    const bool characteristic = ability.effect == static_effect::adjust_stats ||
                                ability.effect == static_effect::grant_keyword ||
                                ability.effect == static_effect::add_subtype;
    const bool affects_permanents = characteristic || ability.effect == static_effect::attacks_each_combat ||
                                    ability.effect == static_effect::doesnt_untap ||
                                    ability.effect == static_effect::instant_speed_loyalty ||
                                    ability.effect == static_effect::crew_bonus ||
                                    ability.effect == static_effect::blocks_only_flying ||
                                    ability.effect == static_effect::prevent_damage_to_self ||
                                    ability.effect == static_effect::min_blockers ||
                                    ability.effect == static_effect::cant_be_blocked_by ||
                                    ability.effect == static_effect::combat_damage_unpreventable ||
                                    ability.effect == static_effect::power_equals_count ||
                                    ability.effect == static_effect::domain_cost_reduction ||
                                    ability.effect == static_effect::stats_equal_domain ||
                                    ability.effect == static_effect::stats_equal_graveyard_types ||
                                    ability.effect == static_effect::become_creature ||
                                    ability.effect == static_effect::affinity || ability.effect == static_effect::no_legend_rule ||
                                    ability.effect == static_effect::damage_heals;
    if (row.supplied("affects")) {
        const auto affects = row.text("affects");
        if (affects == "self") ability.affects_self = true;
        else if (affects == "attached") ability.affects_attached = true;
        else fail("affects is 'self', 'attached' or left out for a filter");
        if (ability.affects_attached && !characteristic)
            fail("'attached' is for adjust_stats and grant_keyword");
    }
    if (row.supplied("filter")) ability.filter = parse_target_filter(row.text("filter"), true);
    const bool named = ability.affects_self || ability.affects_attached;
    if (affects_permanents && named == !ability.filter.empty())
        fail("it affects 'self', 'attached' or the permanents matching its filter, one of the three");
    if (!affects_permanents && (named || !ability.filter.empty()))
        fail("this effect affects no permanents");
    if ((ability.effect == static_effect::doesnt_untap || ability.effect == static_effect::instant_speed_loyalty ||
         ability.effect == static_effect::crew_bonus || ability.effect == static_effect::blocks_only_flying ||
         ability.effect == static_effect::prevent_damage_to_self || ability.effect == static_effect::damage_heals) &&
        !ability.affects_self)
        fail("doesnt_untap, instant_speed_loyalty, crew_bonus, blocks_only_flying and prevent_damage_to_self "
             "affect 'self'");
    if ((ability.effect == static_effect::min_blockers || ability.effect == static_effect::cant_be_blocked_by ||
         ability.effect == static_effect::power_equals_count ||
         ability.effect == static_effect::domain_cost_reduction || ability.effect == static_effect::affinity ||
         ability.effect == static_effect::stats_equal_domain ||
         ability.effect == static_effect::stats_equal_graveyard_types) &&
        !ability.affects_self)
        fail("min_blockers, cant_be_blocked_by, power_equals_count, domain_cost_reduction, stats_equal_domain and "
             "stats_equal_graveyard_types affect 'self'");
    const bool per_count = ability.effect == static_effect::adjust_stats && row.supplied("continuous_operation") &&
                           (row.text("continuous_operation") == "adjust_stats_per_count" ||
                            row.text("continuous_operation") == "adjust_stats_per_graveyard_card");
    const bool in_graveyard = per_count && row.text("continuous_operation") == "adjust_stats_per_graveyard_card";
    if (in_graveyard && !row.supplied("object_filter")) fail("adjust_stats_per_graveyard_card counts an object_filter");
    if (per_count && row.supplied("object_filter") == row.supplied("counter_kind"))
        fail("adjust_stats_per_count counts an object_filter or a counter_kind on this permanent, one of the two");
    if (!per_count && row.supplied("counter_kind")) fail("counter_kind is for adjust_stats_per_count");
    const bool uses_object_filter = ability.effect == static_effect::cant_be_blocked_by ||
                                    ability.effect == static_effect::power_equals_count ||
                                    ability.effect == static_effect::extra_mana_when_tapped ||
                                    ability.effect == static_effect::extra_produced_mana_when_tapped ||
                                    ability.effect == static_effect::affinity ||
                                    ability.effect == static_effect::ability_cost_reduction;
    const bool filter_optional = ability.effect == static_effect::ability_cost_reduction;
    if (!per_count && !filter_optional && row.supplied("object_filter") != uses_object_filter)
        fail("object_filter goes with cant_be_blocked_by, power_equals_count and extra_mana_when_tapped, which need "
             "one");
    if ((uses_object_filter && row.supplied("object_filter")) || (per_count && row.supplied("object_filter")))
        ability.object_filter = parse_target_filter(row.text("object_filter"));
    if (row.supplied("mana") != (ability.effect == static_effect::extra_mana_when_tapped))
        fail("mana goes with extra_mana_when_tapped, which needs it");
    if (ability.effect == static_effect::extra_mana_when_tapped) {
        ability.mana = parse_mana_cost(row.text("mana"));
        if (ability.mana.mana_value() <= 0 || !ability.mana.is_plain())
            fail("extra_mana_when_tapped adds plain mana such as {G}");
        for (const auto& alternative : ability.object_filter.alternatives)
            if (alternative.tapped || alternative.attacking || alternative.controller != filter_controller::any)
                fail("what is tapped for mana is its controller's: no tapped, attacking or controller terms");
    }
    for (const auto& alternative : ability.filter.alternatives)
        if (alternative.tapped || alternative.attacking)
            fail("tapped and attacking aren't static filter terms");
    if (characteristic) {
        const auto change = read_continuous_change(row);
        const bool fits = (ability.effect == static_effect::adjust_stats &&
                           (change.operation == continuous_operation::adjust_stats ||
                            change.operation == continuous_operation::adjust_stats_per_count)) ||
                          (ability.effect == static_effect::adjust_stats && ability.affects_self &&
                           change.operation == continuous_operation::set_stats &&
                           row.supplied("condition") && row.text("condition") == "level") ||
                          (ability.effect == static_effect::grant_keyword &&
                           change.operation == continuous_operation::grant_protection && !change.shield.choose_color &&
                           !change.shield.from_opponents &&
                           (!change.shield.from_chosen_player || ability.affects_self)) ||
                          (ability.effect == static_effect::grant_keyword &&
                           change.operation == continuous_operation::grant_keyword) ||
                          (ability.effect == static_effect::add_subtype &&
                           change.operation == continuous_operation::add_subtype &&
                           (!change.chosen_subtype || ability.affects_self));
        if (!fits) fail("adjust_stats, grant_keyword and add_subtype take that continuous_operation, and nothing else yet");
        ability.change = change;
        if (per_count) {
            for (const auto& alternative : ability.object_filter.alternatives)
                if (alternative.tapped || alternative.attacking)
                    fail("tapped and attacking aren't static filter terms");
            if (ability.object_filter.uses_x() || ability.object_filter.another)
                fail("an adjust_stats_per_count object_filter has no X or 'another'");
            if (in_graveyard)
                ability.change.per_graveyard = std::make_shared<const target_filter>(ability.object_filter);
            else if (row.supplied("object_filter"))
                ability.change.per_count = std::make_shared<const target_filter>(ability.object_filter);
            else
                ability.change.per_source_counter = row.text("counter_kind");
        }
    } else if (ability.effect == static_effect::become_creature) {
        if (!ability.affects_self || row.supplied("continuous_operation") || !row.supplied("continuous_argument") ||
            !row.supplied("continuous_power") || !row.supplied("continuous_toughness"))
            fail("become_creature affects 'self' and needs its creature types, power and toughness");
        ability.change.subtypes = read_subtype_list(row.text("continuous_argument"));
        ability.change.stats = {row.integer("continuous_power"), row.integer("continuous_toughness")};
    } else {
        for (const char* column : {"continuous_operation", "continuous_argument", "continuous_power",
                                   "continuous_toughness"})
            if (row.supplied(column)) fail("continuous columns are for adjust_stats, grant_keyword and add_subtype");
    }
    ability.amount = row.integer("amount");
    if (ability.effect == static_effect::extra_land_plays && ability.amount == 0) fail("extra_land_plays needs an amount");
    if (ability.effect == static_effect::extra_land_plays && ability.amount < -1) fail("amount is -1 or more");
    if (ability.effect == static_effect::cost_increase && ability.amount <= 0) fail("cost_increase needs a positive amount");
    ability.chosen_name = row.flag("chosen_name");
    ability.no_minimum = row.flag("no_minimum");
    if (ability.no_minimum && ability.effect != static_effect::ability_cost_reduction)
        fail("no_minimum is for ability_cost_reduction");
    if (ability.chosen_name && ability.effect != static_effect::cost_increase &&
        ability.effect != static_effect::ability_cost_increase)
        fail("chosen_name is for cost_increase and ability_cost_increase");
    if (ability.effect == static_effect::ability_cost_increase &&
        (ability.amount <= 0 || !ability.chosen_name || row.supplied("condition")))
        fail("ability_cost_increase needs a positive amount and chosen_name, and has no condition");
    if (ability.effect == static_effect::cant_activate_named && row.supplied("condition"))
        fail("cant_activate_named has no condition");
    if (ability.effect == static_effect::crew_bonus && ability.amount <= 0) fail("crew_bonus needs a positive amount");
    if (ability.effect == static_effect::draw_limit && ability.amount <= 0) fail("draw_limit needs a positive amount");
    if (ability.effect == static_effect::min_blockers && ability.amount < 2) fail("min_blockers needs 2 or more");
    if (ability.effect == static_effect::stats_equal_graveyard_types && ability.amount < 0)
        fail("stats_equal_graveyard_types adds 0 or more to toughness");
    if (ability.effect == static_effect::ability_cost_reduction &&
        (ability.amount <= 0 || ability.affects_self || ability.condition != static_condition::none))
        fail("ability_cost_reduction needs a positive amount, affects no permanents and has no condition");
    if (ability.effect == static_effect::ability_cost_reduction)
        for (const auto& alternative : ability.object_filter.alternatives)
            if (alternative.tapped || alternative.attacking || alternative.controller != filter_controller::any)
                fail("ability_cost_reduction's object_filter names its controller's permanents: no tapped, "
                     "attacking or controller terms");
    if (ability.effect == static_effect::extra_draws && ability.amount <= 0)
        fail("extra_draws needs a positive amount");
    if ((ability.effect == static_effect::connive_extra_draw || ability.effect == static_effect::damage_heals) &&
        row.supplied("condition"))
        fail("connive_extra_draw and damage_heals have no condition");
    if (ability.effect == static_effect::grant_escape && ability.amount <= 0)
        fail("grant_escape needs the number of other cards exiled");
    const bool reduces = ability.effect == static_effect::cost_reduction ||
                         ability.effect == static_effect::cost_reduction_not_from_hand;
    if (reduces && ability.amount <= 0) fail("cost_reduction needs a positive amount");
    if (!reduces && ability.effect != static_effect::extra_land_plays && ability.effect != static_effect::cost_increase &&
        ability.effect != static_effect::crew_bonus && ability.effect != static_effect::draw_limit &&
        ability.effect != static_effect::min_blockers && ability.effect != static_effect::grant_escape &&
        ability.effect != static_effect::stats_equal_graveyard_types &&
        ability.effect != static_effect::ability_cost_reduction &&
        ability.effect != static_effect::ability_cost_increase && ability.effect != static_effect::extra_draws &&
        ability.effect != static_effect::graveyard_spell_reduction &&
        ability.effect != static_effect::grant_graveyard_cast &&
        ability.amount != 0)
        fail("amount is for extra_land_plays, cost_increase, crew_bonus, draw_limit, min_blockers, grant_escape and "
             "stats_equal_graveyard_types");
    const bool graveyard_grant =
        ability.effect == static_effect::grant_retrace || ability.effect == static_effect::grant_escape ||
        ability.effect == static_effect::grant_graveyard_cast;
    if (row.supplied("spell_filter")) {
        if (ability.effect != static_effect::cost_increase && !graveyard_grant && !reduces &&
            ability.effect != static_effect::cast_from_library_top)
            fail("spell_filter is for cost_increase, grant_retrace and grant_escape");
        ability.spell_filter = parse_target_filter(row.text("spell_filter"));
        for (const auto& alternative : ability.spell_filter.alternatives)
            if (alternative.tapped || alternative.attacking || alternative.controller != filter_controller::any)
                fail("a spell is never tapped, attacking or controlled by a filter here: use player");
        if (ability.spell_filter.uses_x() || ability.spell_filter.another) fail("spell_filter has no X or 'another'");
    }
    if (graveyard_grant) {
        const auto& alternatives = ability.spell_filter.alternatives;
        if (alternatives.empty() ||
            std::any_of(alternatives.begin(), alternatives.end(), [&ability](const target_alternative& each) {
                if (ability.effect == static_effect::grant_graveyard_cast &&
                    std::find(each.types.begin(), each.types.end(), card_type::land) != each.types.end())
                    return false;
                return std::find(each.excluded_types.begin(), each.excluded_types.end(), card_type::land) ==
                       each.excluded_types.end();
            }))
            fail("grant_retrace and grant_escape need a spell_filter whose every alternative says 'nonland'");
    }
    const bool names_players = ability.effect == static_effect::cost_increase || reduces ||
                               ability.effect == static_effect::draw_limit ||
                               ability.effect == static_effect::sorcery_speed_casting ||
                               ability.effect == static_effect::cant_cast_spells ||
                               ability.effect == static_effect::spells_cant_be_countered;
    if (ability.effect == static_effect::stats_equal_graveyard_types && row.supplied("player")) {
        if (row.text("player") != "you") fail("stats_equal_graveyard_types counts every graveyard, or with player 'you' its controller's");
        ability.own_graveyard = true;
    } else if (row.supplied("player")) {
        if (!names_players) fail("player is for cost_increase, draw_limit, sorcery_speed_casting and cant_cast_spells");
        const std::string player = row.text("player");
        if (player == "you") ability.player = trigger_player::you;
        else if (player == "opponent") ability.player = trigger_player::opponent;
        else if (player == "each") ability.player = trigger_player::any;
        else fail("player is 'you', 'opponent' or 'each'");
    } else if (names_players) {
        fail("cost_increase, draw_limit, sorcery_speed_casting and cant_cast_spells need a player");
    }
    if ((ability.effect == static_effect::play_from_library_top || ability.effect == static_effect::begins_on_battlefield) &&
        row.supplied("condition"))
        fail("play_from_library_top and begins_on_battlefield have no condition");
    if (ability.effect == static_effect::spells_cant_be_countered &&
        (ability.player != trigger_player::you || row.supplied("condition")))
        fail("spells_cant_be_countered is for player 'you', with no condition");
    if (row.supplied("condition")) {
        const auto condition = row.text("condition");
        if (condition == "delirium") ability.condition = static_condition::delirium;
        else if (condition == "entered_this_turn") ability.condition = static_condition::entered_this_turn;
        else if (condition == "control") ability.condition = static_condition::control;
        else if (condition == "hand_at_most") ability.condition = static_condition::hand_at_most;
        else if (condition == "your_turn") ability.condition = static_condition::your_turn;
        else if (condition == "your_turn_with_loyalty")
            ability.condition = static_condition::your_turn_with_loyalty;
        else if (condition == "level") ability.condition = static_condition::level;
        else if (condition == "linked_card_types") ability.condition = static_condition::linked_card_types;
        else if (condition == "gained") ability.condition = static_condition::gained;
        else if (condition == "graveyard_matching") ability.condition = static_condition::graveyard_matching;
        else fail("unknown static condition: " + condition);
    }
    if (ability.condition == static_condition::your_turn && ability.effect != static_effect::grant_retrace &&
        ability.effect != static_effect::grant_escape && ability.effect != static_effect::cant_cast_spells &&
        ability.effect != static_effect::grant_graveyard_cast)
        fail("condition 'your_turn' is for grant_retrace, grant_escape, grant_graveyard_cast and cant_cast_spells");
    if (ability.condition == static_condition::your_turn_with_loyalty &&
        (!ability.affects_self || (ability.effect != static_effect::become_creature &&
                                   ability.effect != static_effect::grant_keyword)))
        fail("condition 'your_turn_with_loyalty' is for a planeswalker's own become_creature or grant_keyword");
    if (ability.effect == static_effect::grant_graveyard_cast && ability.condition != static_condition::your_turn)
        fail("grant_graveyard_cast is once during each of your turns: condition 'your_turn'");
    if (row.supplied("condition_filter") != (ability.condition == static_condition::control ||
                                             ability.condition == static_condition::graveyard_matching))
        fail("condition_filter goes with condition 'control' or 'graveyard_matching', and only with them");
    if (ability.condition == static_condition::graveyard_matching) {
        ability.condition_filter = parse_target_filter(row.text("condition_filter"));
        ability.condition_count = row.integer("condition_count");
        if (ability.condition_count < 1) fail("graveyard_matching needs a condition_count of 1 or more");
    }
    if (ability.condition == static_condition::control) {
        ability.condition_filter = parse_target_filter(row.text("condition_filter"));
        for (const auto& alternative : ability.condition_filter.alternatives)
            if (alternative.tapped || alternative.attacking || alternative.controller != filter_controller::any)
                fail("a 'control' condition_filter names what its controller controls: no tapped, attacking or "
                     "controller terms");
        if (ability.condition_filter.uses_x()) fail("a 'control' condition_filter has no X");
    }
    if (row.supplied("condition_count") != (ability.condition == static_condition::hand_at_most ||
                                            ability.condition == static_condition::level ||
                                            ability.condition == static_condition::gained ||
                                            ability.condition == static_condition::graveyard_matching ||
                                            ability.condition == static_condition::linked_card_types))
        fail("condition_count goes with condition 'hand_at_most', 'level' or 'linked_card_types', and only with them");
    if (ability.condition == static_condition::gained) {
        ability.condition_count = row.integer("condition_count");
        if (ability.condition_count < 1) fail("condition 'gained' has the gain_ability key as condition_count");
    }
    if (ability.condition == static_condition::linked_card_types) {
        ability.condition_count = row.integer("condition_count");
        if (ability.condition_count < 1 || !ability.affects_self ||
            (ability.effect != static_effect::adjust_stats && ability.effect != static_effect::grant_keyword))
            fail("condition 'linked_card_types' is for the source's own adjust_stats or grant_keyword, with a "
                 "condition_count of 1 or more");
    }
    if (ability.condition == static_condition::hand_at_most) {
        ability.condition_count = row.integer("condition_count");
        if (ability.condition_count < 0) fail("hand_at_most needs a count of 0 or more");
    }
    if (ability.condition == static_condition::level) {
        if (!ability.affects_self || (ability.effect != static_effect::adjust_stats &&
                                      ability.effect != static_effect::grant_keyword))
            fail("condition 'level' is for a leveler's own adjust_stats or grant_keyword");
        ability.condition_count = row.integer("condition_count");
        ability.condition_max = row.supplied("condition_max") ? row.integer("condition_max") : -1;
        if (ability.condition_count < 1 || (ability.condition_max != -1 && ability.condition_max < ability.condition_count))
            fail("condition 'level' needs condition_count 1 or more, and condition_max at least that if given");
    } else if (row.supplied("condition_max")) {
        fail("condition_max goes with condition 'level'");
    }
    if (ability.effect == static_effect::adjust_stats && ability.change.operation == continuous_operation::set_stats &&
        ability.condition != static_condition::level)
        fail("a static set_stats is a leveler's 'LEVEL N-M' power and toughness");
    return ability;
}

static void validate_triggers(const card& c, bool is_spell, bool is_land) {
    const auto fail = [&c](const std::string& why) { throw std::runtime_error(c.card_name + ": " + why); };
    for (const auto& ability : c.triggers) {
        if (ability.effects != effect_event::triggered) continue;
        const auto& condition = ability.condition;
        const trigger_event event = condition.event;
        const bool zone_change = event == trigger_event::enters || event == trigger_event::leaves_battlefield ||
                                 event == trigger_event::put_into_graveyard || event == trigger_event::put_into_exile;
        if (event == trigger_event::plus_counters_put &&
            (condition.subject != trigger_subject::self || ability.granted || ability.once_per_batch))
            fail("plus_counters_put is about the permanent itself");
        if (event == trigger_event::cards_into_library &&
            (condition.subject != trigger_subject::any || condition.player != trigger_player::any || !ability.filter.empty() ||
             ability.granted || ability.once_per_batch))
            fail("cards_into_library has subject 'any' and no player, filter or once_per_batch");
        const bool player_event = event == trigger_event::cast || event == trigger_event::cards_into_library || event == trigger_event::step_begins ||
                                  event == trigger_event::draws || event == trigger_event::discards ||
                                  event == trigger_event::plays_land || event == trigger_event::creates_tokens ||
                                  event == trigger_event::you_become_target ||
                                  event == trigger_event::player_attacks || event == trigger_event::attackers_unblocked ||
                                  event == trigger_event::gains_life || event == trigger_event::searches_library ||
                                  event == trigger_event::leaves_graveyard;
        if ((event == trigger_event::searches_library || event == trigger_event::leaves_graveyard) &&
            condition.subject != trigger_subject::any)
            fail("searches_library and leaves_graveyard have subject 'any'");
        if (event == trigger_event::no_counters &&
            (condition.subject != trigger_subject::self || ability.granted || ability.if_source_counter.empty()))
            fail("no_counters is about the permanent itself and names if_source_counter");
        if (event == trigger_event::searches_library && !ability.filter.empty()) fail("searches_library has no object to filter");
        if (event == trigger_event::deals_damage && (condition.subject != trigger_subject::self || ability.granted))
            fail("deals_damage is about the permanent itself");
        if (ability.class_level > 0 && !c.has_subtype("Class")) fail("class_level belongs to a Class");
        const bool on_battlefield_object = event == trigger_event::enters ||
                                           event == trigger_event::leaves_battlefield ||
                                           event == trigger_event::attacks ||
                                           event == trigger_event::attacks_alone ||
                                           event == trigger_event::becomes_tapped ||
                                           event == trigger_event::plus_counters_put ||
                                           event == trigger_event::deals_combat_damage ||
                                           event == trigger_event::sacrificed ||
                                           event == trigger_event::deals_damage ||
                                           event == trigger_event::blocks ||
                                           event == trigger_event::transforms ||
                                           event == trigger_event::deals_any_combat_damage ||
                                           event == trigger_event::deals_combat_damage_to_creature;
        if (event == trigger_event::deals_combat_damage_to_creature &&
            ((condition.subject != trigger_subject::self && condition.subject != trigger_subject::attached) ||
             ability.granted || ability.once_per_batch))
            fail("deals_combat_damage_to_creature is about the source or the creature it equips");
        if (event == trigger_event::transforms && (condition.subject != trigger_subject::self || ability.granted ||
                                                   (c.face_of != face_kind::transform && c.face_of != face_kind::modal &&
                                                    c.face != face_kind::transform && c.face != face_kind::modal)))
            fail("transforms is a double-faced permanent's trigger about itself");
        if (condition.subject == trigger_subject::attached &&
            (!c.has_subtype("Equipment") || ability.granted ||
             (!on_battlefield_object && event != trigger_event::becomes_target)))
            fail("subject 'attached' is an Equipment's trigger about the creature it equips");
        if (event == trigger_event::lore_counters &&
            (condition.subject != trigger_subject::self || ability.granted || !c.has_subtype("Saga") ||
             condition.player != trigger_player::any || !ability.filter.empty() || ability.once_per_batch ||
             ability.if_controls_count > 0 || ability.if_graveyard_count > 0))
            fail("a chapter ability is a Saga's own, with subject 'self' and no player, filter or condition");
        if (std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                return e.event == effect_event::triggered && e.ability_index == ability.ability_index;
            })) fail("a card_triggers row has no 'triggered' effect rows");
        if (ability.granted && std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                return (e.action == effect_action::grant_trigger || e.action == effect_action::grant_lasting_trigger || e.action == effect_action::create_emblem) &&
                       e.amount == ability.ability_index;
            }) &&
            std::none_of(c.statics.begin(), c.statics.end(), [&](const static_ability& each) {
                return each.effect == static_effect::grant_graveyard_cast && each.amount == ability.ability_index;
            }))
            fail("a granted trigger needs a grant_trigger or create_emblem instruction");
        if (ability.granted && condition.subject == trigger_subject::self)
            fail("a granted trigger has no object of its own: subject 'another' or 'any'");
        if (condition.step.has_value() != (event == trigger_event::step_begins))
            fail("a step goes with step_begins, which needs one");
        if (event == trigger_event::spell_becomes_target &&
            (condition.subject != trigger_subject::any || ability.granted || ability.once_per_batch))
            fail("spell_becomes_target has subject 'any'");
        if (condition.player != trigger_player::any && !player_event && event != trigger_event::becomes_target &&
            event != trigger_event::spell_becomes_target &&
            event != trigger_event::deals_combat_damage && event != trigger_event::attacks_alone &&
            event != trigger_event::sacrificed && event != trigger_event::put_into_exile &&
            event != trigger_event::put_into_graveyard)
            fail("trigger player is for cast, step_begins, draws, discards, plays_land, creates_tokens, "
                 "player_attacks, attackers_unblocked, becomes_target, spell_becomes_target, deals_combat_damage, "
                 "attacks_alone, "
                 "sacrificed, put_into_exile and put_into_graveyard");
        const bool counted = event == trigger_event::cast || event == trigger_event::draws ||
                             event == trigger_event::plays_land;
        if ((condition.nth_this_turn != 0 || condition.min_nth_this_turn != 0) && !counted)
            fail("nth_this_turn and min_nth_this_turn are for cast, draws and plays_land");
        if (condition.nth_this_turn != 0 && condition.min_nth_this_turn != 0)
            fail("nth_this_turn or min_nth_this_turn, not both");
        if (condition.min_nth_this_turn == 1) fail("min_nth_this_turn 1 is every one: leave it out");
        if (ability.if_controls_count > 0)
            for (const effect& e : c.effects)
                if (e.event == effect_event::triggered && e.ability_index == ability.ability_index &&
                    (e.condition != effect_condition::controls_at_least ||
                     e.condition_count != ability.if_controls_count ||
                     e.condition_filter.another != ability.if_controls_filter.another))
                    fail("an intervening if's effect rows check it again with the same controls_at_least");
        if (ability.if_graveyard_count > 0)
            for (const effect& e : c.effects)
                if (e.event == effect_event::triggered && e.ability_index == ability.ability_index &&
                    (e.condition != effect_condition::graveyard_at_least ||
                     e.condition_count != ability.if_graveyard_count))
                    fail("an intervening if's effect rows check it again with the same graveyard_at_least");
        if (ability.if_delirium)
            for (const effect& e : c.effects)
                if (e.event == effect_event::triggered && e.ability_index == ability.ability_index &&
                    e.condition != effect_condition::delirium)
                    fail("an intervening if's effect rows check it again with condition 'delirium'");
        if (!ability.if_source_filter.empty()) {
            if (ability.granted || is_spell || (!is_land && !c.is_permanent()))
                fail("if_source_matches is a permanent's own trigger");
            for (const effect& e : c.effects)
                if (e.event == effect_event::triggered && e.ability_index == ability.ability_index &&
                    e.condition != effect_condition::source_matches)
                    fail("an intervening if's effect rows check it again with source_matches");
        }
        if ((condition.from || condition.to) && !zone_change) fail("trigger zones are for zone changes");
        if ((event == trigger_event::enters && condition.to) ||
            (event == trigger_event::leaves_battlefield && condition.from) ||
            (event == trigger_event::put_into_graveyard && condition.to) ||
            (event == trigger_event::put_into_exile && condition.to))
            fail("this event already fixes that zone");
        if (event == trigger_event::put_into_exile &&
            (!condition.from || (condition.from != trigger_zone::library && condition.from != trigger_zone::graveyard)))
            fail("put_into_exile needs from_zone 'library', 'graveyard' or 'library|graveyard'");
        if (condition.or_from && event != trigger_event::put_into_exile)
            fail("from_zone 'library|graveyard' is for put_into_exile");
        const bool another_land = event == trigger_event::plays_land && condition.subject == trigger_subject::another;
        const bool miracle_draw = event == trigger_event::draws && condition.subject == trigger_subject::self &&
            std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                return e.action == effect_action::miracle && e.ability_index == ability.ability_index;
            });
        if (condition.subject != trigger_subject::any && !another_land && !miracle_draw &&
            (event == trigger_event::step_begins || event == trigger_event::draws ||
             event == trigger_event::discards || event == trigger_event::plays_land ||
             event == trigger_event::creates_tokens || event == trigger_event::you_become_target ||
             event == trigger_event::player_attacks || event == trigger_event::attackers_unblocked))
            fail("this event is about a player: use subject 'any' (or 'another' for plays_land)");
        if (event == trigger_event::step_begins && !ability.filter.empty()) fail("a step has no object to filter");
        if ((event == trigger_event::player_attacks || event == trigger_event::attackers_unblocked) &&
            !ability.filter.empty())
            fail("player_attacks and attackers_unblocked have no object to filter");
        if (event == trigger_event::you_become_target && !ability.filter.empty())
            fail("you_become_target has no object to filter");
        for (const auto& alternative : ability.filter.alternatives)
            if (alternative.tapped && !on_battlefield_object) fail("tapped and untapped filter only permanents");
        const bool own_cast = event == trigger_event::cast && condition.subject == trigger_subject::self;
        const bool own_graveyard = event == trigger_event::put_into_graveyard &&
                                   condition.subject == trigger_subject::self &&
                                   condition.from != trigger_zone::battlefield;
        if (own_cast && is_land) fail("a land is never cast");
        if (!own_cast && !own_graveyard && !miracle_draw && !ability.granted && (is_spell || (!is_land && !c.is_permanent())))
            fail("this trigger needs a battlefield source");
    }
    if (c.has_subtype("Saga") != (c.final_chapter > 0)) fail("a Saga, and only a Saga, has chapter abilities");
    for (int chapter = 1; chapter <= c.final_chapter; ++chapter)
        if (std::none_of(c.triggers.begin(), c.triggers.end(), [chapter](const triggered_ability& ability) {
                return ability.condition.chapter == chapter;
            }))
            fail("chapter " + std::to_string(chapter) + " has no ability");
    for (const auto& e : c.effects) {
        const bool copy_exile = e.ability_index == copy_exile_ability_index && c.enters_as_copy &&
                                c.enters_as_copy->exile_copied;
        if (e.event == effect_event::reflexive && !copy_exile &&
            std::count_if(c.effects.begin(), c.effects.end(), [&](const effect& other) {
                return other.action == effect_action::reflexive_trigger && other.amount == e.ability_index;
            }) != 1)
            fail("'reflexive' rows need exactly one reflexive_trigger instruction naming them");
        if (e.event != effect_event::triggered) continue;
        if (std::count_if(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                return ability.effects == effect_event::triggered && ability.ability_index == e.ability_index;
            }) != 1) fail("'triggered' effect rows need exactly one card_triggers row");
    }
}

static void validate_follow_ups(const card& c) {
    const auto fail = [&c](const char* why) { throw std::runtime_error(c.card_name + ": " + why); };
    for (const effect& e : c.effects) {
        const bool to_battlefield = e.action == effect_action::put_from_hand ||
                                    e.action == effect_action::return_graveyard_to_battlefield ||
                                    e.action == effect_action::return_graveyard_to_owner_battlefield ||
                                    e.action == effect_action::return_top_graveyard_creature ||
                                    e.action == effect_action::create_token_copy ||
                                    e.action == effect_action::unearth ||
                                    e.action == effect_action::linked_to_battlefield;
        const bool to_exile = e.action == effect_action::exile && e.target == target_kind::permanent;
        if (e.then_not_creature &&
            (e.action != effect_action::return_it_from_graveyard || !c.has_type(card_type::creature) ||
             !c.has_type(card_type::enchantment)))
            fail("then_not_creature is an enchantment creature's return_it_from_graveyard");
        if (e.then_stats && !to_battlefield)
            fail("then_power and then_toughness need an instruction that puts a card onto the battlefield");
        if (e.then_gains && !to_battlefield) fail("then_gains needs an instruction that puts a card onto the battlefield");
        if (!e.then_subtypes.empty() && !to_battlefield)
            fail("then_subtype needs an instruction that puts a card onto the battlefield");
        const bool about_source = e.condition == effect_condition::source_matches ||
                                  e.duration == continuous_duration::while_source;
        if (about_source && ((!c.is_permanent() && !c.has_type(card_type::land)) || e.event == effect_event::cast))
            fail("source_matches and duration 'while_source' need a permanent's activated or triggered ability");
        const bool creates = e.action == effect_action::create_token;
        if (e.then_delayed && !to_battlefield && !to_exile && !creates)
            fail("then_delayed needs an instruction that puts a card onto the battlefield, exiles a permanent or "
                 "creates tokens");
        if (e.action == effect_action::return_it_to_hand || e.action == effect_action::warp_exile)
            continue;
        if (e.action == effect_action::sacrifice_it && e.delay_step == trigger_step::cleanup) continue;
        if (e.event == effect_event::delayed) {
            const auto setup = std::find_if(c.effects.begin(), c.effects.end(), [&e](const effect& other) {
                return (other.then_delayed || other.action == effect_action::schedule) &&
                       other.ability_index == e.ability_index && other.event != effect_event::delayed;
            });
            if (setup == c.effects.end())
                fail("'delayed' rows need a then_delayed or schedule instruction with their ability index");
            const bool about_object = e.action == effect_action::sacrifice_it || e.action == effect_action::exile_it ||
                                      e.action == effect_action::return_it;
            if (setup->action == effect_action::schedule) {
                const bool after_dying = e.action == effect_action::return_it &&
                    std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& each) {
                        return each.granted && each.ability_index == e.ability_index &&
                               each.condition.event == trigger_event::leaves_battlefield;
                    });
                if (about_object && !after_dying) fail("sacrifice_it, exile_it and return_it follow then_delayed, not schedule");
                continue;
            }
            if (e.condition == effect_condition::it_returned_to_you) continue;
            if (!about_object) fail("after then_delayed, 'delayed' rows are sacrifice_it, exile_it or return_it");
            const bool exiled = setup->action == effect_action::exile;
            if (exiled != (e.action == effect_action::return_it))
                fail("return_it follows an exile; sacrifice_it and exile_it follow a move onto the battlefield");
        }
        if (e.then_delayed && std::none_of(c.effects.begin(), c.effects.end(), [&e](const effect& other) {
                return other.event == effect_event::delayed && other.ability_index == e.ability_index;
            }))
            fail("then_delayed needs 'delayed' rows with the same ability index");
    }
    if (std::count_if(c.effects.begin(), c.effects.end(), [](const effect& e) { return e.then_delayed; }) > 1)
        fail("only one instruction may set up delayed triggers");
    for (const effect& e : c.effects) {
        const bool exiles_cards = e.action == effect_action::exile_library_top ||
                                  e.action == effect_action::exile_graveyard_random ||
                                  e.action == effect_action::exile_chosen ||
                                  e.action == effect_action::exile_graveyard_card ||
                                  (e.action == effect_action::search_library && e.search() &&
                                   e.search()->destination == search_destination::exile);
        if (e.then_play != impulse_play::none && !exiles_cards)
            fail("then_play needs exile_library_top, exile_graveyard_random, exile_chosen, exile_graveyard_card or "
                 "a search_library into exile");
        if (e.amount_is_discarded &&
            (e.action != effect_action::draw || e.amount != 0 ||
             std::none_of(c.effects.begin(), c.effects.end(), [&e](const effect& earlier) {
                 return &earlier < &e && earlier.event == e.event && earlier.ability_index == e.ability_index &&
                        (earlier.action == effect_action::discard || earlier.action == effect_action::discard_chosen);
             })))
            fail("amount_from 'discarded' is a draw with amount 0 after a discard of the same ability");
        if (e.amount_is_discarded_nonland &&
            ((e.action != effect_action::create_token && e.action != effect_action::put_counters) ||
             std::none_of(c.effects.begin(), c.effects.end(), [&e](const effect& earlier) {
                 return &earlier < &e && earlier.event == e.event && earlier.ability_index == e.ability_index &&
                        (earlier.action == effect_action::discard || earlier.action == effect_action::discard_chosen);
             })))
            fail("amount_from 'discarded_nonland' is a create_token or put_counters with amount 0 after a discard of the "
                 "same ability");
        if (e.then_play == impulse_play::none &&
            (e.then_play_until != impulse_duration::end_of_turn || e.then_play_free ||
             e.then_play_cost_increase != 0 || e.then_play_by_owner))
            fail("then_play_until, then_play_free, then_play_cost_increase and then_play_by_owner need then_play");
        if (e.then_play_free && e.then_play_cost_increase != 0)
            fail("a card played without paying its mana cost has no cost increase");
        if (e.then_play != impulse_play::none && e.link != exile_link::none)
            fail("an impulse exile isn't linked to its source");
    }
    const bool returns_linked = std::any_of(c.effects.begin(), c.effects.end(), [](const effect& e) {
        return e.action == effect_action::return_linked;
    });
    const bool marks_linked = std::any_of(c.effects.begin(), c.effects.end(), [](const effect& e) {
        return e.link == exile_link::exiled_with_source;
    });
    const bool imprints = std::any_of(c.mana_abilities.begin(), c.mana_abilities.end(), [](const mana_ability& each) {
        return each.variable == mana_variable::imprinted_colors;
    });
    if (imprints && (!marks_linked || returns_linked))
        fail("variable 'imprinted_colors' needs a link 'exiled_with_source' row and no return_linked");
    const bool sizes_linked = std::any_of(c.effects.begin(), c.effects.end(), [](const effect& e) {
        return e.action == effect_action::create_linked_token;
    });
    if (imprints && sizes_linked)
        fail("variable 'imprinted_colors' and create_linked_token can't share a link");
    const bool moves_linked = std::any_of(c.effects.begin(), c.effects.end(), [](const effect& e) {
        return e.action == effect_action::linked_to_battlefield || e.action == effect_action::linked_to_graveyard;
    });
    const bool counts_linked = std::any_of(c.statics.begin(), c.statics.end(),
                                           [](const static_ability& each) {
                                               return each.condition == static_condition::linked_card_types ||
                                                      each.effect == static_effect::lend_exiled_abilities;
                                           });
    const int readers = (returns_linked ? 1 : 0) + (sizes_linked ? 1 : 0) + (moves_linked ? 1 : 0) +
                        (counts_linked ? 1 : 0);
    if ((imprints && (moves_linked || counts_linked)) || (!imprints && ((readers > 0) != marks_linked || readers > 1)))
        fail("link 'exiled_with_source' goes with one reader: return_linked, create_linked_token, "
             "linked_to_battlefield or linked_to_graveyard, or condition 'linked_card_types'");
    for (const effect& e : c.effects) {
        if (e.link != exile_link::none) {
            const bool exiles = (e.action == effect_action::exile &&
                                 (e.target == target_kind::permanent || e.target == target_kind::creature)) ||
                                e.action == effect_action::exile_chosen || e.action == effect_action::exile_hand;
            const bool from_graveyard = e.action == effect_action::exile_graveyard_card ||
                                        e.action == effect_action::exile_it_from_graveyard;
            if (!exiles && !(from_graveyard && e.link == exile_link::exiled_with_source))
                fail("link needs an exile of a chosen permanent, exile_chosen or exile_hand (or 'exiled_with_source' "
                     "on exile_graveyard_card or exile_it_from_graveyard)");
            if (e.link == exile_link::until_opponent_monarch && e.action != effect_action::exile)
                fail("link 'until_opponent_monarch' is for an exile of a chosen permanent");
            if (e.event == effect_event::cast || e.event == effect_event::delayed)
                fail("link needs a permanent's triggered or activated ability");
            if (e.then_delayed) fail("a linked exile has no delayed triggers");
        }
        if (e.action == effect_action::schedule) {
            if (e.event == effect_event::delayed) fail("schedule can't be in a 'delayed' row");
            if (std::none_of(c.effects.begin(), c.effects.end(), [&e](const effect& other) {
                    return other.event == effect_event::delayed && other.ability_index == e.ability_index;
                }))
                fail("schedule needs 'delayed' rows with the same ability index");
        }
    }
}

static void validate_target_mana_value(const card& c, const effect& e) {
    const auto fail = [&c](const std::string& why) { throw std::runtime_error(c.card_name + ": " + why); };
    if (e.condition == effect_condition::target_card_matches &&
        std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
            return &earlier < &e &&
                   (is_graveyard_card_target(earlier.target) || earlier.action == effect_action::linked_to_graveyard) &&
                   earlier.event == e.event && earlier.ability_index == e.ability_index;
        }))
        fail("target_card_matches needs an earlier instruction of the same ability targeting a graveyard card "
             "(or a linked_to_graveyard)");
    if (e.amount_is_moved_mana_value) {
        if (e.action != effect_action::lose_life && e.action != effect_action::gain_life)
            fail("amount_from 'moved_mana_value' needs lose_life or gain_life");
        if (std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                return &earlier < &e && earlier.action == effect_action::top_to_hand && earlier.event == e.event &&
                       earlier.ability_index == e.ability_index;
            }))
            fail("amount_from 'moved_mana_value' needs an earlier top_to_hand in the same ability");
        return;
    }
    if (!e.amount_is_target_mana_value && !e.amount_is_target_power) return;
    if (e.amount_is_target_mana_value && e.action != effect_action::lose_life && e.action != effect_action::schedule &&
        e.action != effect_action::create_token)
        fail("amount_from 'target_mana_value' needs lose_life, create_token or schedule");
    if (e.amount_is_target_power && e.action != effect_action::gain_life)
        fail("amount_from 'target_power' needs gain_life");
    for (const effect& other : c.effects) {
        if (other.event != e.event || other.ability_index != e.ability_index) continue;
        const target_kind t = other.target;
        if (t == target_kind::any || t == target_kind::player) break;
        if (e.amount_is_target_power && t != target_kind::creature) break;
        if (t == target_kind::creature || t == target_kind::permanent || t == target_kind::spell ||
            t == target_kind::exile_card || is_graveyard_card_target(t))
            return;
    }
    fail(e.amount_is_target_power ? "amount_from 'target_power' needs a creature as the first target"
                                  : "amount_from needs a card or permanent as the first target");
}

static void validate_ability_modes(const card& c);
static void validate_modes(const card& c) {
    validate_ability_modes(c);
    const bool modal_effects = std::any_of(c.effects.begin(), c.effects.end(), [](const effect& e) {
        return e.mode > 0 && e.event == effect_event::cast;
    });
    if (!c.modes) {
        if (modal_effects) throw std::runtime_error(c.card_name + ": modal effects need a card_modes row");
        return;
    }
    const auto fail = [&](const std::string& why) { throw std::runtime_error(c.card_name + ": " + why); };
    const auto& rule = *c.modes;
    if (rule.count < 2) fail("a modal spell has two or more modes");
    for (int mode = 1; mode <= rule.count; ++mode)
        if (std::none_of(c.effects.begin(), c.effects.end(), [mode](const effect& e) {
                return e.mode == mode && e.event == effect_event::cast;
            }))
            fail("mode " + std::to_string(mode) + " has no instructions");
    for (const effect& e : c.effects)
        if (e.event == effect_event::cast && e.mode == 0) fail("every instruction of a modal spell belongs to a mode");
    if (rule.choose_max < rule.choose_min) fail("choose_max is below choose_min");
    if (!rule.repeatable && rule.choose_max > rule.count) fail("more modes chosen than there are, without repeats");
    if (rule.repeatable && rule.choose_max < 2) fail("repeatable modes need two or more choices");
    if (rule.escalate_discard > 0 && (rule.choose_max < 2 || rule.repeatable))
        fail("escalate pays for each mode after the first, of different modes");
    if (rule.kicker_picks &&
        (rule.count != 2 || rule.choose_min != 1 || rule.choose_max != 1 || rule.repeatable ||
         rule.escalate_discard != 0 ||
         std::none_of(c.cost_options.begin(), c.cost_options.end(),
                      [](const cost_option& each) { return each.kind == cost_option_kind::kicker; })))
        fail("kicker_picks is a kicker spell's choice of one of two modes");
}

static void validate_ability_modes(const card& c) {
    const auto fail = [&](const std::string& why) { throw std::runtime_error(c.card_name + ": " + why); };
    for (std::size_t i = 0; i < c.ability_modes.size(); ++i) {
        const auto& modal = c.ability_modes[i];
        const bool counted = modal.event == effect_event::reflexive && modal.rule.max_is_x &&
            std::any_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                return e.action == effect_action::pay_one_repeatedly;
            });
        const bool ability = counted || modal.event == effect_event::activated || modal.event == effect_event::triggered ||
                             preset_trigger(modal.event) != nullptr;
        if (!ability) fail("card_ability_modes is for a triggered or activated ability");
        for (std::size_t j = 0; j < i; ++j)
            if (c.ability_modes[j].event == modal.event && c.ability_modes[j].ability_index == modal.ability_index)
                fail("one card_ability_modes row per ability");
        const auto belongs = [&](const effect& e) {
            return e.event == modal.event && e.ability_index == modal.ability_index;
        };
        if (std::none_of(c.effects.begin(), c.effects.end(), belongs)) fail("card_ability_modes names no ability");
        if (modal.event == effect_event::triggered &&
            std::any_of(c.triggers.begin(), c.triggers.end(), [&](const triggered_ability& ability) {
                return ability.ability_index == modal.ability_index && ability.granted;
            }))
            fail("a modal triggered ability is the card's own, not granted");
        const auto& rule = modal.rule;
        if (rule.count < 2) fail("a modal ability has two or more modes");
        for (int mode = 1; mode <= rule.count; ++mode)
            if (std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                    return belongs(e) && e.mode == mode;
                }))
                fail("mode " + std::to_string(mode) + " has no instructions");
        for (const effect& e : c.effects)
            if (belongs(e) && e.mode == 0) fail("every instruction of a modal ability belongs to a mode");
        if (rule.max_is_x &&
            (rule.choose_min != 0 || rule.choose_max != rule.count ||
             (!counted && (modal.event != effect_event::triggered || !permanent_has_x(c)))))
            fail("max_x is a permanent with X's triggered ability, choosing 0 up to every mode");
        if (rule.choose_min < 1 && !rule.max_is_x && (modal.event != effect_event::triggered || rule.choose_max != 1))
            fail("choose_min 0 without max_x is a triggered ability's 'choose up to one'");
        if (rule.choose_max < rule.choose_min || rule.choose_max < 1) fail("choose_max is below choose_min");
        if (rule.choose_max > rule.count) fail("more modes chosen than there are");
    }
    for (const effect& e : c.effects) {
        if (e.mode == 0 || e.event == effect_event::cast) continue;
        if (std::none_of(c.ability_modes.begin(), c.ability_modes.end(), [&](const card::ability_mode_rule& modal) {
                return modal.event == e.event && modal.ability_index == e.ability_index;
            }))
            fail("an ability's modal effects need a card_ability_modes row");
        if ((e.amount_is_discarded || e.amount_is_discarded_nonland) &&
            std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                return &earlier < &e && earlier.event == e.event && earlier.ability_index == e.ability_index &&
                       earlier.mode == e.mode &&
                       (earlier.action == effect_action::discard || earlier.action == effect_action::discard_chosen);
            }))
            fail("a modal amount_from 'discarded' reads a discard in the same mode");
        if (e.target == target_kind::target_controller) {
            const effect* previous = nullptr;
            for (const effect& earlier : c.effects)
                if (&earlier < &e && earlier.event == e.event && earlier.ability_index == e.ability_index)
                    previous = &earlier;
            if (!previous || previous->mode != e.mode || !is_chosen_target_kind(previous->target))
                fail("a modal 'target_controller' follows a chosen target in the same mode");
        }
    }
}

static void validate_converge_and_exile_if_dies(const card& c, const effect& e, bool is_spell) {
    const auto fail = [&c](const char* why) { throw std::runtime_error(c.card_name + ": " + why); };
    const bool spell_instruction = is_spell && e.event == effect_event::cast;
    if (e.amount_is_colors_spent &&
        (!spell_instruction || (e.action != effect_action::damage && e.action != effect_action::draw &&
                                e.action != effect_action::gain_life && e.action != effect_action::lose_life)))
        fail("amount_from 'colors_spent' is a spell's own damage, draw or life instruction");
    if (e.condition == effect_condition::target_mv_at_most_colors_spent &&
        (!spell_instruction || (e.target != target_kind::creature && e.target != target_kind::permanent)))
        fail("target_mv_at_most_colors_spent is for a spell's own instruction with a creature or permanent target");
    if (e.exile_if_dies && ((e.action != effect_action::damage && e.action != effect_action::fight) ||
                            e.target != target_kind::creature))
        fail("exile_if_dies follows the target creature of a damage or fight instruction");
}

static void validate_card(const card& c) {
    const bool is_spell = c.has_type(card_type::instant) || c.has_type(card_type::sorcery);
    const bool is_land = c.has_type(card_type::land);
    validate_card_shape(c, is_spell, is_land);
    if (!c.cost_options.empty() && is_land) throw std::runtime_error(c.card_name + ": a land has no cost options");
    if (std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::kicker;
        }) > 1)
        throw std::runtime_error(c.card_name + ": one kicker at most");
    if (std::any_of(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::kicker && option.mana.x_count > 0;
        }) && (c.cost.x_count > 0 || c.x_life_cost || !c.is_permanent()))
        throw std::runtime_error(c.card_name + ": kicker {X} is a permanent spell's without X in its cost");
    const auto multiple = std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
        return option.kind == cost_option_kind::multikicker || option.kind == cost_option_kind::squad;
    });
    if (multiple > 0 &&
        (multiple > 1 || c.cost.x_count > 0 || c.x_life_cost || !c.is_permanent() ||
         std::any_of(c.cost_options.begin(), c.cost_options.end(),
                     [](const cost_option& option) { return option.kind == cost_option_kind::kicker; })))
        throw std::runtime_error(c.card_name + ": multikicker or squad is a permanent spell's, once, without X in its "
                                 "cost or a kicker");
    if (std::any_of(c.cost_options.begin(), c.cost_options.end(),
                    [](const cost_option& option) { return option.kind == cost_option_kind::splice; }) &&
        (c.is_permanent() || c.modes || !c.additional_sacrifices.empty() || !c.additional_costs.empty() ||
         !c.additional_choices.empty() || c.cost.x_count > 0 || c.x_life_cost))
        throw std::runtime_error(c.card_name + ": splice is for an instant or sorcery with no modes, additional costs or X");
    for (const auto kind : {cost_option_kind::delve, cost_option_kind::buyback, cost_option_kind::splice})
        if (std::count_if(c.cost_options.begin(), c.cost_options.end(),
                          [kind](const cost_option& option) { return option.kind == kind; }) > 1)
            throw std::runtime_error(c.card_name + ": one delve and one buyback at most");
    if (c.additional_choices.size() == 1)
        throw std::runtime_error(c.card_name + ": a choice of additional costs has two or more rows");
    for (const auto& option : c.cost_options)
        if (option.kind == cost_option_kind::buyback && c.is_permanent())
            throw std::runtime_error(c.card_name + ": buyback belongs to an instant or sorcery");
    if (std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::replicate;
        }) > (is_spell ? 1 : 0))
        throw std::runtime_error(c.card_name + ": replicate belongs to an instant or sorcery, once");
    if (c.has_keyword(keyword::storm) && !is_spell)
        throw std::runtime_error(c.card_name + ": storm belongs to an instant or sorcery");
    if (c.has_keyword(keyword::infect) && !c.has_type(card_type::creature))
        throw std::runtime_error(c.card_name + ": infect belongs to a creature");
    if (c.has_keyword(keyword::cant_be_countered) && is_land)
        throw std::runtime_error(c.card_name + ": only a spell can't be countered");
    if (!c.protections.empty() && !c.is_permanent())
        throw std::runtime_error(c.card_name + ": protection belongs to a permanent");
    if (c.cast_from_graveyard && (c.cast_from_graveyard->escape_exiles > 0 || c.cast_from_graveyard->escape_types > 0) && !c.is_permanent())
        throw std::runtime_error(c.card_name + ": escape here is for permanent spells");
    for (const effect& e : c.effects)
        if (e.condition == effect_condition::not_escaped &&
            (e.event != effect_event::triggered || !c.cast_from_graveyard || c.cast_from_graveyard->escape_exiles == 0))
            throw std::runtime_error(c.card_name + ": not_escaped is for a triggered ability of a card with escape");
    for (const auto& option : c.cost_options)
        if (option.kind == cost_option_kind::evoke && !c.is_permanent())
            throw std::runtime_error(c.card_name + ": evoke belongs to a permanent spell");
    if (std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::dash;
        }) > (c.has_type(card_type::creature) ? 1 : 0))
        throw std::runtime_error(c.card_name + ": dash belongs to a creature spell, once");
    if (std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::warp;
        }) > (c.is_permanent() && !c.has_type(card_type::land) ? 1 : 0))
        throw std::runtime_error(c.card_name + ": warp belongs to a permanent spell, once");
    if (std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::impending;
        }) > (c.has_type(card_type::enchantment) && c.has_type(card_type::creature) ? 1 : 0))
        throw std::runtime_error(c.card_name + ": impending belongs to an enchantment creature, once");
    if (std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::foretell;
        }) > (c.has_type(card_type::land) ? 0 : 1))
        throw std::runtime_error(c.card_name + ": foretell belongs to a nonland card, once");
    if (std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::plot;
        }) > (c.has_type(card_type::land) || c.has_type(card_type::instant) || c.has_keyword(keyword::flash) ? 0 : 1))
        throw std::runtime_error(c.card_name + ": plot belongs to a sorcery or a permanent card without flash, once");
    {
        const bool has_kicker = std::any_of(c.cost_options.begin(), c.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::kicker; });
        for (const effect& e : c.effects)
            if ((e.condition == effect_condition::kicked || e.condition == effect_condition::not_kicked ||
                 e.amount_kicked > 0) &&
                (!has_kicker || e.event != effect_event::cast))
                throw std::runtime_error(c.card_name + ": 'kicked' conditions are for a kicked spell's own effects");
        for (const effect& e : c.effects)
            if (e.amount_kicked > 0 && e.condition != effect_condition::none)
                throw std::runtime_error(c.card_name + ": amount_kicked is for an instruction that always happens");
    }
    validate_modes(c);
    if (c.has_type(card_type::planeswalker) != (c.loyalty > 0))
        throw std::runtime_error(c.card_name + ": a planeswalker, and only a planeswalker, has loyalty");
    for (const auto& ability : c.activated_abilities)
        if (ability.loyalty && !c.has_type(card_type::planeswalker))
            throw std::runtime_error(c.card_name + ": loyalty abilities belong to planeswalkers");
    for (const auto& ability : c.activated_abilities)
        if (ability.level_up > 0 &&
            (!c.has_subtype("Class") || std::count_if(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                 return e.event == effect_event::activated && e.ability_index == ability.index;
             }) != 1 || std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
                 return e.event == effect_event::activated && e.ability_index == ability.index &&
                        e.action == effect_action::gain_level && e.amount == ability.level_up;
             })))
            throw std::runtime_error(c.card_name + ": level_up is a Class's ability with one gain_level row of that level");
    if (!c.statics.empty() && !c.is_permanent() && !is_land)
        throw std::runtime_error(c.card_name + ": static abilities belong to permanents");
    for (const auto& ability : c.statics)
        if (ability.affects_self && ability.effect == static_effect::attacks_each_combat &&
            !c.has_type(card_type::creature))
            throw std::runtime_error(c.card_name + ": only a creature attacks");
    for (const auto& ability : c.statics) {
        if (ability.effect == static_effect::stats_equal_domain && !c.has_type(card_type::creature))
            throw std::runtime_error(c.card_name + ": stats_equal_domain defines a creature's power and toughness");
        if (ability.effect == static_effect::stats_equal_graveyard_types &&
            (!c.has_type(card_type::creature) || ability.condition != static_condition::none))
            throw std::runtime_error(c.card_name + ": stats_equal_graveyard_types defines a creature's power and "
                                                   "toughness, with no condition");
        if (ability.effect == static_effect::domain_cost_reduction &&
            (is_land || c.cost.generic_cost == 0 || ability.condition != static_condition::none))
            throw std::runtime_error(c.card_name + ": domain_cost_reduction reduces a spell's generic mana, "
                                                   "with no condition");
    }
    for (const auto& ability : c.statics)
        if (ability.effect == static_effect::instant_speed_loyalty &&
            std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(),
                         [](const activated_ability& each) { return each.loyalty.has_value(); }))
            throw std::runtime_error(c.card_name + ": instant_speed_loyalty needs loyalty abilities");
    const bool attaches_itself = std::any_of(c.effects.begin(), c.effects.end(), [](const effect& e) {
        return e.action == effect_action::return_and_attach;
    }) || std::any_of(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
        return option.kind == cost_option_kind::bestow;
    });
    for (const auto& ability : c.statics)
        if (ability.affects_attached && !c.has_subtype("Equipment") && !c.has_subtype("Aura") && !attaches_itself)
            throw std::runtime_error(c.card_name + ": only an Equipment or Aura affects 'attached'");
    if (c.has_subtype("Aura") != (std::count_if(c.effects.begin(), c.effects.end(), [](const effect& e) {
                                      return e.action == effect_action::enchant;
                                  }) == 1) ||
        std::count_if(c.effects.begin(), c.effects.end(), [](const effect& e) {
            return e.action == effect_action::enchant;
        }) > 1)
        throw std::runtime_error(c.card_name + ": an Aura, and only an Aura, has exactly one 'enchant' row");
    if (c.has_subtype("Aura") && std::any_of(c.effects.begin(), c.effects.end(), [](const effect& e) {
            return e.event == effect_event::cast && e.action != effect_action::enchant;
        }))
        throw std::runtime_error(c.card_name + ": an Aura's only 'cast' row is its enchant row");
    if (c.has_keyword(keyword::flash_sacrifice) && (c.has_keyword(keyword::flash) || !c.is_permanent()))
        throw std::runtime_error(c.card_name + ": flash_sacrifice is a permanent spell's, instead of flash");
    if (c.has_keyword(keyword::reconfigure) && (!c.has_subtype("Equipment") || !c.has_type(card_type::creature)))
        throw std::runtime_error(c.card_name + ": reconfigure is an Equipment creature's");
    const auto gained_somewhere = [&](int key) {
        return key == 0 || std::any_of(c.effects.begin(), c.effects.end(), [key](const effect& e) {
                   return e.action == effect_action::gain_ability && e.amount == key;
               });
    };
    for (const auto& ability : c.activated_abilities)
        if (!gained_somewhere(ability.gained)) throw std::runtime_error(c.card_name + ": a gained ability needs its gain_ability");
    for (const auto& ability : c.mana_abilities)
        if (!gained_somewhere(ability.gained)) throw std::runtime_error(c.card_name + ": a gained ability needs its gain_ability");
    for (const auto& ability : c.statics)
        if (ability.condition == static_condition::gained && !gained_somewhere(ability.condition_count))
            throw std::runtime_error(c.card_name + ": a gained ability needs its gain_ability");
    for (const auto& ability : c.triggers)
        if (!gained_somewhere(ability.gained)) throw std::runtime_error(c.card_name + ": a gained ability needs its gain_ability");
    for (const auto& ability : c.activated_abilities)
        if (ability.crew > 0 && !ability.saddle && !c.has_subtype("Vehicle"))
            throw std::runtime_error(c.card_name + ": only a Vehicle has crew");
    for (const auto& ability : c.activated_abilities)
        if (ability.saddle && !c.has_subtype("Mount"))
            throw std::runtime_error(c.card_name + ": only a Mount has saddle");
    bool has_cast_effect = false;
    for (const effect& e : c.effects) {
        has_cast_effect |= e.event == effect_event::cast;
        validate_effect_event(c, e, is_spell, is_land);
        validate_target_filter(c, e);
        validate_effect_action(c, e);
        validate_target_mana_value(c, e);
        validate_converge_and_exile_if_dies(c, e, is_spell);
        if (e.target == target_kind::target_controller &&
            std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& earlier) {
                return &earlier < &e && earlier.event == e.event && earlier.ability_index == e.ability_index &&
                       is_chosen_target_kind(earlier.target);
            }))
            throw std::runtime_error(c.card_name + ": target_controller needs an earlier chosen target");
        if (e.target == target_kind::previous_target) {
            const effect* earlier = nullptr;
            for (const effect& each : c.effects)
                if (&each < &e && each.event == e.event && each.ability_index == e.ability_index &&
                    is_chosen_target_kind(each.target))
                    earlier = &each;
            const bool permanent_target = earlier && (earlier->target == target_kind::creature ||
                                                      earlier->target == target_kind::permanent);
            const bool player_target = e.action == effect_action::exile_chosen || e.action == effect_action::draw;
            if (player_target ? !earlier || !one_player(earlier->target)
                              : !permanent_target && !(earlier && earlier->target == target_kind::any && (e.action == effect_action::damage ||
                                                                                    e.action == effect_action::no_life_gain)))
                throw std::runtime_error(c.card_name + ": previous_target needs an earlier creature or permanent "
                                                       "target (or any target, for damage) in the same ability");
        }
        if ((e.condition == effect_condition::delirium || e.condition == effect_condition::no_delirium ||
             e.condition == effect_condition::alternative_paid) && e.event != effect_event::cast &&
            (e.condition == effect_condition::alternative_paid || e.event != effect_event::triggered))
            throw std::runtime_error(c.card_name + ": delirium conditions are for a spell's own effects or a trigger's, "
                                                   "and alternative_paid for a spell's own effects");
        if (e.condition == effect_condition::alternative_paid &&
            std::none_of(c.cost_options.begin(), c.cost_options.end(),
                         [](const cost_option& option) { return option.kind == cost_option_kind::alternative; }))
            throw std::runtime_error(c.card_name + ": alternative_paid needs an alternative cost");
    }
    if (is_spell && !has_cast_effect)
        throw std::runtime_error(c.card_name + ": instant/sorcery has no 'cast' effect in card_effects");
    validate_follow_ups(c);
    validate_triggers(c, is_spell, is_land);
}

card load_card(const std::string& database_path,
               const std::string& card_name) {
    const auto cards = load_all_cards(database_path);
    for (const card& c : cards) {
        if (c.card_name == card_name && !c.is_face) return c;
    }
    for (const auto& entry : load_cube_catalog(database_path)) {
        if (entry.list_name != card_name && entry.canonical_name != card_name) continue;
        for (const card& c : cards)
            if (entry.gameplay_card_id == c.id) return c;
        throw std::runtime_error("Cube card has no gameplay definition: " + card_name);
    }
    throw std::runtime_error("Card not found: " + card_name);
}

std::vector<cube_catalog_entry> load_cube_catalog(const std::string& database_path) {
    auto db = open_database(database_path);
    auto registry = prepare(db.get(), "SELECT 1 FROM sqlite_schema WHERE type = 'view' AND name = 'cube_catalog';");
    if (!next_row(db.get(), registry.get())) return {};
    auto rows = prepare(db.get(),
        "SELECT source_line, list_name, oracle_id, canonical_name, layout, reference_url, gameplay_card_id "
        "FROM cube_catalog ORDER BY source_line;");
    std::vector<cube_catalog_entry> entries;
    while (next_row(db.get(), rows.get())) {
        auto* row = rows.get();
        entries.push_back({sqlite3_column_int(row, 0), column_string(row, 1), column_string(row, 2),
                           column_string(row, 3), column_string(row, 4), column_string(row, 5),
                           column_optional_int(row, 6)});
    }
    return entries;
}

static void resolve_token_definitions(std::vector<card>& cards, const std::unordered_map<int, std::size_t>& index_by_id) {
    std::unordered_map<int, std::shared_ptr<const card>> built;
    std::vector<int> building;
    std::function<std::shared_ptr<const card>(const card&, int)> definition = [&](const card& user, int id) {
        const auto found = index_by_id.find(id);
        if (found == index_by_id.end() || !cards[found->second].token)
            throw std::runtime_error(user.card_name + ": token_card_id " + std::to_string(id) + " isn't a token card");
        if (const auto done = built.find(id); done != built.end()) return done->second;
        if (std::find(building.begin(), building.end(), id) != building.end())
            throw std::runtime_error(cards[found->second].card_name + ": tokens create each other in a loop");
        building.push_back(id);
        card copy = cards[found->second];
        for (effect& e : copy.effects)
            if (e.action == effect_action::create_token || e.action == effect_action::create_linked_token ||
                e.action == effect_action::create_token_attach ||
                e.action == effect_action::endure || e.action == effect_action::amass ||
                e.action == effect_action::incubate || e.action == effect_action::nantuko_landfall)
                e.token = definition(copy, e.token_card_id);
        if (copy.face_card_id > 0)
            copy.face_card = std::make_shared<const card>(cards[index_by_id.at(copy.face_card_id)]);
        building.pop_back();
        return built[id] = std::make_shared<const card>(std::move(copy));
    };
    for (card& c : cards) {
        for (effect& e : c.effects)
            if (e.action == effect_action::create_token || e.action == effect_action::create_linked_token ||
                e.action == effect_action::create_token_attach ||
                e.action == effect_action::endure || e.action == effect_action::amass ||
                e.action == effect_action::incubate || e.action == effect_action::nantuko_landfall)
                e.token = definition(c, e.token_card_id);
        for (draw_rule& rule : c.draw_replacements)
            if (rule.kind == draw_rule_kind::create_token) rule.token = definition(c, rule.token_card_id);
    }
}

card battlefield_form(const card& definition) {
    card result = definition;
    result.creature_elsewhere = false;
    result.types.erase(std::remove(result.types.begin(), result.types.end(), card_type::creature), result.types.end());
    result.subtypes.erase(std::remove(result.subtypes.begin(), result.subtypes.end(), "Insect"), result.subtypes.end());
    result.power.reset();
    result.toughness.reset();
    return result;
}

card bestowed_definition(const card& definition) {
    card result = definition;
    result.types.erase(std::remove(result.types.begin(), result.types.end(), card_type::creature), result.types.end());
    result.subtypes = {"Aura"};
    result.power.reset();
    result.toughness.reset();
    result.effects.insert(result.effects.begin(), effect(effect_event::cast, effect_action::enchant, 0, target_kind::creature));
    result.bestowed = true;
    return result;
}

card overloaded_definition(const card& definition) {
    card result = definition;
    result.effects = std::exchange(result.overload_effects, {});
    result.overloaded = true;
    return result;
}

std::vector<card> load_all_cards(const std::string& database_path) {
    database_handle db = open_database(database_path);

    std::vector<card> cards;
    std::unordered_map<int, std::size_t> index_by_id;

    std::unordered_map<std::string, int> id_by_name;
    statement_handle card_query = prepare(db.get(), card_select + " ORDER BY id;");
    const named_row card_row(card_query.get());
    while (next_row(db.get(), card_query.get())) {
        card c = read_card_row(card_row);
        index_by_id[c.id] = cards.size();
        cards.push_back(c);
    }

    statement_handle type_query = prepare(db.get(),
        "SELECT card_id, type FROM card_types;");
    while (next_row(db.get(), type_query.get())) {
        const int card_id = sqlite3_column_int(type_query.get(), 0);
        card& c = card_for_id(cards, index_by_id, card_id, "card_types");
        add_type(c, column_string(type_query.get(), 1));
    }

    if (require_table(db.get(), "card_supertypes")) {
        auto rows = prepare(db.get(), "SELECT card_id, supertype FROM card_supertypes ORDER BY card_id, supertype;");
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), 0), "card_supertypes");
            try {
                c.supertypes.push_back(parse_supertype(column_string(rows.get(), 1)));
            } catch (const std::exception& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }
    if (require_table(db.get(), "card_subtypes")) {
        auto rows = prepare(db.get(), "SELECT card_id, subtype FROM card_subtypes ORDER BY card_id, subtype;");
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), 0), "card_subtypes");
            try {
                c.subtypes.push_back(read_subtype(rows.get(), 1));
            } catch (const std::exception& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }
    if (require_table(db.get(), "card_activated_abilities")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_activated_abilities ORDER BY card_id, ability_index;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            const int card_id = sqlite3_column_int(rows.get(), row.index("card_id"));
            card& c = card_for_id(cards, index_by_id, card_id, "card_activated_abilities");
            c.activated_abilities.push_back(read_activation_row(row, c.card_name));
        }
    }
    if (require_table(db.get(), "card_mana_abilities")) {
        auto rows = prepare(db.get(),
            "SELECT * FROM card_mana_abilities ORDER BY card_id, ability_index;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            card& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")), "card_mana_abilities");
            c.mana_abilities.push_back(read_mana_ability_row(row, c.card_name));
        }
    }
    if (require_table(db.get(), "card_additional_costs")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_additional_costs ORDER BY card_id, position;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")),
                                  "card_additional_costs");
            try {
                const auto kind = row.text("kind");
                if (kind != "sacrifice" && kind != "x_life" && kind != "discard" && kind != "exile_graveyard" &&
                    kind != "life")
                    throw std::runtime_error("unknown additional cost: " + kind);
                if (c.has_type(card_type::land) || (c.is_permanent() && kind != "exile_graveyard"))
                    throw std::runtime_error("additional costs are only for instants and sorceries so far, "
                                             "except exile_graveyard");
                const int amount = row.integer("amount");
                const bool choice = row.flag("choice");
                if (amount <= 0) throw std::runtime_error("an additional cost's amount is positive");
                if ((kind == "sacrifice" || kind == "x_life") && amount != 1)
                    throw std::runtime_error("one sacrifice or X life cost per row: amount 1");
                if (row.supplied("filter") && kind != "sacrifice")
                    throw std::runtime_error("only a sacrifice has a filter");
                if (kind == "x_life") {
                    if (c.x_life_cost || c.cost.x_count > 0 || choice)
                        throw std::runtime_error("an X life cost is the spell's only X, once, never a choice");
                    c.x_life_cost = true;
                } else if (kind == "sacrifice" && !choice) {
                    c.additional_sacrifices.push_back({row.supplied("filter") ? read_sacrifice_filter(row.text("filter"))
                                                                             : target_filter{}, false});
                } else {
                    additional_cost cost;
                    cost.position = row.integer("position");
                    cost.amount = amount;
                    cost.kind = kind == "sacrifice" ? additional_cost_kind::sacrifice
                              : kind == "discard"   ? additional_cost_kind::discard
                              : kind == "life"      ? additional_cost_kind::life
                                                    : additional_cost_kind::exile_graveyard;
                    if (row.supplied("filter")) cost.filter = read_sacrifice_filter(row.text("filter"));
                    (choice ? c.additional_choices : c.additional_costs).push_back(cost);
                }
            } catch (const std::runtime_error& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }
    if (require_table(db.get(), "card_graveyard_casting")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_graveyard_casting;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")), "card_graveyard_casting");
            c.cast_from_graveyard = read_graveyard_casting(row, c.card_name);
        }
    }

    if (require_table(db.get(), "card_cost_options")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_cost_options ORDER BY card_id, position;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")),
                                  "card_cost_options");
            try {
                c.cost_options.push_back(read_cost_option_row(row));
            } catch (const std::runtime_error& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }

    if (require_table(db.get(), "card_modes")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_modes ORDER BY card_id;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")), "card_modes");
            card::mode_rule rule;
            rule.choose_min = row.integer("choose_min");
            rule.choose_max = row.integer("choose_max");
            rule.repeatable = row.flag("repeatable");
            rule.escalate_discard = row.integer("escalate_discard");
            rule.kicker_picks = row.flag("kicker_picks");
            if (row.supplied("more_if_controls")) {
                rule.more_if_controls = parse_target_filter(row.text("more_if_controls"));
                if (rule.choose_max <= rule.choose_min || rule.kicker_picks)
                    throw std::runtime_error(c.card_name + ": more_if_controls needs choose_max above choose_min");
            }
            c.modes = rule;
        }
    }
    if (require_table(db.get(), "card_ability_modes")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_ability_modes ORDER BY card_id, event, ability_index;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")),
                                  "card_ability_modes");
            try {
                card::ability_mode_rule modal;
                modal.event = parse_event(row.text("event"));
                modal.ability_index = read_ability_index(row.statement(), row.index("ability_index"));
                modal.rule.choose_min = row.integer("choose_min");
                modal.rule.choose_max = row.integer("choose_max");
                if (row.supplied("max_x")) modal.rule.max_is_x = row.flag("max_x");
                c.ability_modes.push_back(modal);
            } catch (const std::runtime_error& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }

    if (require_table(db.get(), "card_zone_replacements")) {
        auto rows = prepare(db.get(),
            "SELECT card_id, kind, life, subtype, exile_counter FROM card_zone_replacements ORDER BY card_id, position;");
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), 0), "card_zone_replacements");
            const auto kind = column_string(rows.get(), 1);
            const int life = read_int_value(rows.get(), 2, "replacement life");
            const bool has_subtype = sqlite3_column_type(rows.get(), 3) != SQLITE_NULL;
            const std::string subtype = has_subtype ? column_string(rows.get(), 3) : std::string{};
            const auto parse = [&]() {
                if (kind == "enter_tapped") return zone_replacement_kind::enter_tapped;
                if (kind == "enter_tapped_unless_two_or_fewer_other_lands")
                    return zone_replacement_kind::enter_tapped_unless_two_or_fewer_other_lands;
                if (kind == "enter_tapped_unless_one_or_fewer_other_lands")
                    return zone_replacement_kind::enter_tapped_unless_one_or_fewer_other_lands;
                if (kind == "enter_tapped_unless_first_three_turns")
                    return zone_replacement_kind::enter_tapped_unless_first_three_turns;
                if (kind == "enter_tapped_unless_control_basic")
                    return zone_replacement_kind::enter_tapped_unless_control_basic;
                if (kind == "pay_life_or_enter_tapped") return zone_replacement_kind::pay_life_or_enter_tapped;
                if (kind == "permanents_enter_tapped") return zone_replacement_kind::permanents_enter_tapped;
                if (kind == "opponents_creatures_enter_tapped")
                    return zone_replacement_kind::opponents_creatures_enter_tapped;
                if (kind == "exile_uncast_creature") return zone_replacement_kind::exile_uncast_creature;
                if (kind == "exile_opponents_graveyard_cards")
                    return zone_replacement_kind::exile_opponents_graveyard_cards;
                if (kind == "discard_land_or_graveyard") return zone_replacement_kind::discard_land_or_graveyard;
                if (kind == "shuffle_into_library_instead") return zone_replacement_kind::shuffle_into_library_instead;
                if (kind == "enter_tapped_unless_control_subtype")
                    return zone_replacement_kind::enter_tapped_unless_control_subtype;
                throw std::runtime_error(c.card_name + ": unknown zone replacement " + kind);
            };
            const auto replacement = parse();
            if (replacement == zone_replacement_kind::pay_life_or_enter_tapped ? life <= 0 : life != 0)
                throw std::runtime_error(c.card_name + ": invalid life for zone replacement");
            const bool needs_subtype = replacement == zone_replacement_kind::enter_tapped_unless_control_subtype;
            if (needs_subtype != has_subtype || (needs_subtype && (subtype.empty() || subtype.find(' ') != std::string::npos ||
                                                                   subtype.front() == '|' || subtype.back() == '|' ||
                                                                   subtype.find("||") != std::string::npos)))
                throw std::runtime_error(c.card_name + ": enter_tapped_unless_control_subtype (and only it) needs a "
                                         "subtype such as 'Forest' or 'Island|Swamp'");
            const bool has_counter = sqlite3_column_type(rows.get(), 4) != SQLITE_NULL;
            const std::string counter = has_counter ? column_string(rows.get(), 4) : std::string{};
            if (has_counter && (replacement != zone_replacement_kind::exile_opponents_graveyard_cards || counter.empty() ||
                                counter.find(' ') != std::string::npos))
                throw std::runtime_error(c.card_name + ": exile_counter is a counter kind ('void') on "
                                         "exile_opponents_graveyard_cards");
            c.zone_replacements.push_back({replacement, life, subtype, counter});
        }
    }
    if (require_table(db.get(), "card_copy_entries")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_copy_entries ORDER BY card_id;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")),
                                  "card_copy_entries");
            try {
                card::copy_entry_rule rule;
                const auto from = row.text("copy_from");
                if (from == "graveyard") rule.from_graveyard = true;
                else if (from != "battlefield") throw std::runtime_error("copy_from is 'battlefield' or 'graveyard'");
                rule.filter = parse_target_filter(row.text("filter"), true);
                if (rule.filter.empty() || rule.filter.another)
                    throw std::runtime_error("an enter-as-copy filter names what may be copied, without 'another'");
                if (row.supplied("add_type")) rule.add_type = parse_card_type(row.text("add_type"));
                rule.keep_name = row.flag("keep_name");
                rule.keep_stats = row.flag("keep_stats");
                rule.add_own_subtypes = row.flag("add_own_subtypes");
                rule.exile_copied = row.flag("exile_copied");
                rule.add_own_keywords = row.flag("add_own_keywords");
                if (rule.exile_copied && !rule.from_graveyard)
                    throw std::runtime_error("exile_copied exiles a copied card from a graveyard");
                if (rule.keep_stats && (!c.power || !c.toughness))
                    throw std::runtime_error("keep_stats needs printed power and toughness");
                if (!c.is_permanent() || c.token)
                    throw std::runtime_error("only a permanent card may enter as a copy");
                c.enters_as_copy = rule;
                c.zone_replacements.push_back({zone_replacement_kind::enter_as_copy});
                if (rule.exile_copied)
                    c.effects.push_back(effect(effect_event::reflexive, effect_action::exile_it, 0, target_kind::none,
                                               copy_exile_ability_index));
            } catch (const std::runtime_error& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }
    if (require_table(db.get(), "card_companions")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_companions ORDER BY card_id;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")), "card_companions");
            const auto condition = row.text("condition");
            if (condition == "permanents_mv_at_most") c.companion = card::companion_condition::permanents_mv_at_most;
            else if (condition == "nonland_names_differ") c.companion = card::companion_condition::nonland_names_differ;
            else if (condition == "permanents_have_activated_abilities") c.companion = card::companion_condition::permanents_have_activated_abilities;
            else throw std::runtime_error(c.card_name + ": unknown companion condition " + condition);
            c.companion_amount = sqlite3_column_int(rows.get(), row.index("amount"));
        }
    }
    if (require_table(db.get(), "card_entry_choices")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_entry_choices ORDER BY card_id;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")),
                                  "card_entry_choices");
            try {
                card::entry_choice_rule rule;
                const auto kind = row.text("kind");
                if (kind == "player") rule.kind = entry_choice_kind::player;
                else if (kind == "card_name") rule.kind = entry_choice_kind::card_name;
                else if (kind == "basic_land_type") rule.kind = entry_choice_kind::basic_land_type;
                else if (kind == "color") rule.kind = entry_choice_kind::color;
                else throw std::runtime_error("an entry choice is of a 'player', 'card_name', 'basic_land_type' or 'color'");
                if (row.supplied("name_filter")) {
                    if (rule.kind != entry_choice_kind::card_name)
                        throw std::runtime_error("name_filter is for a card_name entry choice");
                    rule.name_filter = parse_target_filter(row.text("name_filter"));
                    for (const auto& alternative : rule.name_filter.alternatives)
                        if (alternative.tapped || alternative.attacking ||
                            alternative.controller != filter_controller::any)
                            throw std::runtime_error("a name_filter names cards: no tapped, attacking or controller terms");
                    if (rule.name_filter.uses_x() || rule.name_filter.another)
                        throw std::runtime_error("a name_filter has no X or 'another'");
                }
                rule.look_opponent_hand = row.flag("look_opponent_hand");
                if (rule.look_opponent_hand && rule.kind != entry_choice_kind::card_name)
                    throw std::runtime_error("look_opponent_hand comes before choosing a card name");
                if (c.token || std::none_of(c.types.begin(), c.types.end(), is_battlefield_type))
                    throw std::runtime_error("only a permanent card chooses as it enters");
                c.entry_choice = rule;
            } catch (const std::runtime_error& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }
    if (require_table(db.get(), "card_draw_replacements")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_draw_replacements ORDER BY card_id, position;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")), "card_draw_replacements");
            try {
                c.draw_replacements.push_back(read_draw_rule(row));
            } catch (const std::runtime_error& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }
    auto effect_query = prepare(db.get(), "SELECT * FROM card_effects ORDER BY card_id, event, ability_index, position;");
    const named_row effect_row(effect_query.get());
    while (next_row(db.get(), effect_query.get())) {
        const int card_id = sqlite3_column_int(effect_query.get(), effect_row.index("card_id"));
        card& c = card_for_id(cards, index_by_id, card_id, "card_effects");
        const bool overloaded = effect_row.text("event") == "overloaded";
        (overloaded ? c.overload_effects : c.effects).push_back(read_effect_row(effect_row, c.card_name));
    }
    if (require_table(db.get(), "card_triggers")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_triggers ORDER BY card_id, ability_index;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")),
                                  "card_triggers");
            try {
                c.triggers.push_back(read_trigger_row(row));
            } catch (const std::runtime_error& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }

    if (require_table(db.get(), "card_static_abilities")) {
        auto rows = prepare(db.get(), "SELECT * FROM card_static_abilities ORDER BY card_id, position;");
        const named_row row(rows.get());
        while (next_row(db.get(), rows.get())) {
            auto& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), row.index("card_id")),
                                  "card_static_abilities");
            try {
                if (row.text("effect") == "insect_off_battlefield") {
                    if (!c.is_permanent() || c.has_type(card_type::creature)) throw std::runtime_error("insect_off_battlefield is for a noncreature permanent");
                    c.types.push_back(card_type::creature);
                    c.subtypes.push_back("Insect");
                    c.power = c.toughness = 1;
                    c.creature_elsewhere = true;
                    continue;
                }
                c.statics.push_back(read_static_row(row));
                if (c.statics.back().effect == static_effect::doesnt_untap) c.doesnt_untap = true;
            } catch (const std::runtime_error& error) {
                throw std::runtime_error(c.card_name + ": " + error.what());
            }
        }
    }

    statement_handle keyword_query = prepare(db.get(),
        "SELECT card_id, keyword FROM card_keywords;");
    while (next_row(db.get(), keyword_query.get())) {
        const int card_id = sqlite3_column_int(keyword_query.get(), 0);
        card& c = card_for_id(cards, index_by_id, card_id, "card_keywords");
        add_keyword(c, column_string(keyword_query.get(), 1));
    }
    for (card& c : cards) {
        if (c.has_keyword(keyword::prowess)) add_prowess(c);
        if (std::any_of(c.cost_options.begin(), c.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::evoke; }))
            add_evoke_sacrifice(c);
        if (std::any_of(c.cost_options.begin(), c.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::dash; }))
            add_dash_return(c);
        if (std::any_of(c.cost_options.begin(), c.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::warp; }))
            add_warp_exile(c);
        if (std::any_of(c.cost_options.begin(), c.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::impending; }))
            add_impending_trigger(c);
        if (c.has_keyword(keyword::battle_cry)) add_battle_cry(c);
        for (const auto each : c.keywords)
            if (each == keyword::exalted) add_exalted(c);
        if (c.has_keyword(keyword::ravenous)) add_ravenous(c);
        if (c.has_keyword(keyword::storm)) add_cast_copy_trigger(c, true);
        if (c.has_keyword(keyword::cascade)) add_cascade(c);
        if (std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
                return option.kind == cost_option_kind::miracle;
            }) > 1)
            throw std::runtime_error(c.card_name + ": one miracle cost");
        if (std::any_of(c.cost_options.begin(), c.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::miracle; }))
            add_miracle_trigger(c);
        if (c.has_keyword(keyword::improvise) && (c.has_type(card_type::land) || c.cost.generic_cost + c.cost.x_count == 0))
            throw std::runtime_error(c.card_name + ": improvise pays for a spell's generic mana");
        if (c.has_keyword(keyword::persist)) add_persist(c);
        if (c.has_keyword(keyword::flash_sacrifice)) add_cleanup_sacrifice(c);
        for (const auto& ability : c.statics) {
            const auto needs = [&](entry_choice_kind kind, const char* what) {
                if (!c.entry_choice || c.entry_choice->kind != kind)
                    throw std::runtime_error(c.card_name + ": " + what);
            };
            if (ability.change.shield.from_chosen_player) needs(entry_choice_kind::player, "protection from the chosen player needs a player entry choice");
            if (ability.change.chosen_subtype) needs(entry_choice_kind::basic_land_type, "'chosen_type' needs a basic_land_type entry choice");
            if (ability.effect == static_effect::paint_everything) needs(entry_choice_kind::color, "paint_everything needs a color entry choice");
            if (ability.chosen_name || ability.effect == static_effect::cant_activate_named)
                needs(entry_choice_kind::card_name, "the chosen name needs a card_name entry choice");
        }
        if (std::any_of(c.cost_options.begin(), c.cost_options.end(),
                        [](const cost_option& option) { return option.kind == cost_option_kind::replicate; }))
            add_cast_copy_trigger(c, false);
    }
    if (require_table(db.get(), "card_entering_counters")) {
        auto rows = prepare(db.get(), "SELECT card_id, counter_kind, amount, per_x, per_color_spent, per_delved_spell "
                                      "FROM card_entering_counters ORDER BY card_id, counter_kind;");
        while (next_row(db.get(), rows.get())) {
            card& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), 0), "card_entering_counters");
            if (std::none_of(c.types.begin(), c.types.end(), is_battlefield_type))
                throw std::runtime_error(c.card_name + ": only permanents enter with counters");
            const bool per_x = sqlite3_column_int(rows.get(), 3) != 0;
            const bool per_color = sqlite3_column_int(rows.get(), 4) != 0;
            const bool has_amount = sqlite3_column_type(rows.get(), 2) != SQLITE_NULL;
            const bool per_delved = sqlite3_column_int(rows.get(), 5) != 0;
            if (static_cast<int>(per_x) + static_cast<int>(per_color) + static_cast<int>(has_amount) +
                    static_cast<int>(per_delved) != 1)
                throw std::runtime_error(c.card_name + ": entering counters have one of an amount, per_x and "
                                                       "per_color_spent");
            if (per_x && !permanent_has_x(c))
                throw std::runtime_error(c.card_name + ": per_x entering counters need X (in the mana cost, or a kicker)");
            const auto kind = parse_counter_kind(column_string(rows.get(), 1));
            if (per_color && (!c.is_permanent() || kind != (c.has_type(card_type::creature) ? "+1/+1" : "charge")))
                throw std::runtime_error(c.card_name + ": sunburst gives a creature +1/+1 counters and another "
                                                       "permanent spell charge counters");
            if (per_delved) c.entering_counters_per_delved.push_back(kind);
            else if (per_x) c.entering_counters_x.push_back(kind);
            else if (per_color) c.entering_counters_per_color.push_back(kind);
            else c.entering_counters.emplace_back(kind, sqlite3_column_int(rows.get(), 2));
        }
    }

    if (require_table(db.get(), "token_cards")) {
        auto rows = prepare(db.get(), "SELECT card_id, colors FROM token_cards ORDER BY card_id;");
        while (next_row(db.get(), rows.get())) {
            card& c = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), 0), "token_cards");
            c.token = true;
            c.color_indicator = parse_colors(column_string(rows.get(), 1));
            if (c.cost.mana_value() != 0 || c.cost.x_count != 0)
                throw std::runtime_error(c.card_name + ": a token has no mana cost");
            if (!c.is_permanent() && !c.has_type(card_type::land))
                throw std::runtime_error(c.card_name + ": a token is a permanent");
        }
    }

    if (require_table(db.get(), "card_faces")) {
        auto rows = prepare(db.get(),
            "SELECT card_id, face_card_id, kind, enters_prepared, face_colors FROM card_faces ORDER BY card_id;");
        while (next_row(db.get(), rows.get())) {
            card& front = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), 0), "card_faces");
            card& face = card_for_id(cards, index_by_id, sqlite3_column_int(rows.get(), 1), "card_faces");
            const std::string kind = column_string(rows.get(), 2);
            front.face = kind == "adventure" ? face_kind::adventure : kind == "prepare" ? face_kind::prepare
                       : kind == "transform" ? face_kind::transform : kind == "split" ? face_kind::split : face_kind::modal;
            face.face_of = front.face;
            front.face_card_id = face.id;
            front.enters_prepared = sqlite3_column_int(rows.get(), 3) != 0;
            const auto fail = [&](const std::string& why) { throw std::runtime_error(front.card_name + ": " + why); };
            if (!face.is_face) fail(face.card_name + " is a face: its cards row needs is_face 1");
            if (front.id == face.id) fail("a card isn't its own face");
            if (face.token || (front.token && front.face != face_kind::transform)) fail("a token's face is a transforming one's");
            const bool double_faced = front.face == face_kind::transform || front.face == face_kind::modal;
            const bool colored = sqlite3_column_type(rows.get(), 4) != SQLITE_NULL;
            if (colored != (front.face == face_kind::transform))
                fail("face_colors is for (and needed by) a transforming card's back face");
            if (colored) face.color_indicator = parse_colors(column_string(rows.get(), 4));
            if (double_faced) {
                const bool land_back = front.face == face_kind::modal && face.has_type(card_type::land);
                if (!front.is_permanent() && !land_back) fail("a double-faced card's front is a permanent");
                if (front.has_type(card_type::land)) fail("a double-faced card's front isn't a land");
                if ((!face.is_permanent() && !land_back) || face.has_type(card_type::instant) || face.has_type(card_type::sorcery))
                    fail("a double-faced card's back face is a permanent");
                const bool has_cost = face.cost.mana_value() > 0 || face.cost.x_count > 0;
                if (has_cost != (front.face == face_kind::modal && !land_back))
                    fail("an MDFC's back face has a mana cost; a transforming card's back face has none");
                if (front.face == face_kind::transform) face.front_mana_value = front.cost.mana_value();
                if (face.has_subtype("Adventure")) fail("only an adventure face has the subtype Adventure");
                if (front.enters_prepared) fail("enters_prepared is for prepare faces");
                face.token = front.token;
                continue;
            }
            if (front.face == face_kind::split) {
                for (const card* half : {&front, &face})
                    if ((!half->has_type(card_type::instant) && !half->has_type(card_type::sorcery)) ||
                        half->cost.mana_value() == 0 || half->cost.x_count > 0)
                        fail("a split card's halves are instants or sorceries with a mana cost and no {X}");
                if (front.enters_prepared) fail("enters_prepared is for prepare faces");
                front.front_mana_value = front.cost.mana_value() + face.cost.mana_value();
                front.color_indicator = printed_colors(face);
                continue;
            }
            if (!front.has_type(card_type::creature)) fail("adventurer and preparation cards are creatures");
            if (!face.has_type(card_type::instant) && !face.has_type(card_type::sorcery))
                fail("an adventure or prepare face is an instant or sorcery");
            if (face.has_type(card_type::creature) || face.has_type(card_type::land))
                fail("an adventure or prepare face is only an instant or sorcery");
            if ((front.face == face_kind::adventure) != face.has_subtype("Adventure"))
                fail("an adventure face, and only it, has the subtype Adventure");
            if (front.enters_prepared && front.face != face_kind::prepare) fail("enters_prepared is for prepare faces");
            if (face.cast_from_graveyard || !face.cost_options.empty() || !face.activated_abilities.empty() ||
                !face.triggers.empty() || !face.statics.empty())
                fail("a face has only its spell instructions");
        }
    }
    for (const card& c : cards)
        if (c.is_face && std::none_of(cards.begin(), cards.end(), [&](const card& front) {
                return front.face_card_id == c.id;
            }))
            throw std::runtime_error(c.card_name + ": is_face 1, but no card_faces row names it");
    for (const card& c : cards) {
        if (c.is_face) continue;
        const auto [existing, inserted] = id_by_name.emplace(c.card_name, c.id);
        if (!inserted)
            throw std::runtime_error("Two cards are named " + c.card_name + " (ids " +
                                     std::to_string(existing->second) + " and " + std::to_string(c.id) + ")");
    }
    for (const card& c : cards)
        if (c.is_face && std::any_of(cards.begin(), cards.end(), [&](const card& other) {
                return &other != &c && other.is_face && other.card_name == c.card_name;
            }))
            throw std::runtime_error("Two faces are named " + c.card_name);

    for (card& c : cards) {
        if (c.modes)
            for (const effect& e : c.effects)
                if (e.event == effect_event::cast) c.modes->count = std::max(c.modes->count, e.mode);
        for (auto& modal : c.ability_modes)
            for (const effect& e : c.effects)
                if (e.event == modal.event && e.ability_index == modal.ability_index)
                    modal.rule.count = std::max(modal.rule.count, e.mode);
        if (c.has_type(card_type::planeswalker) && c.loyalty > 0) c.entering_counters.emplace_back("loyalty", c.loyalty);
        for (const auto& ability : c.triggers) c.final_chapter = std::max(c.final_chapter, ability.condition.chapter);
        if (c.final_chapter > 0) c.entering_counters.emplace_back("lore", 1);
    }
    std::string problems;
    for (const card& c : cards) try {
        validate_card(c);
        const auto overload = std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::overload;
        });
        if (overload > 1 || (overload == 1) == c.overload_effects.empty() ||
            (overload == 1 && !c.has_type(card_type::instant) && !c.has_type(card_type::sorcery)))
            throw std::runtime_error(c.card_name + ": an instant or sorcery's one overload cost and its 'overloaded' "
                                                   "effect rows go together");
        if (overload == 1) validate_card(overloaded_definition(c));
        const auto bestow = std::count_if(c.cost_options.begin(), c.cost_options.end(), [](const cost_option& option) {
            return option.kind == cost_option_kind::bestow;
        });
        if (bestow > 1 || (bestow == 1 && (!c.has_type(card_type::enchantment) || !c.has_type(card_type::creature))))
            throw std::runtime_error(c.card_name + ": bestow is an enchantment creature's one alternative cost");
        if (bestow == 1) validate_card(bestowed_definition(c));
    } catch (const std::exception& error) {
        problems += (problems.empty() ? "" : "\n") + std::string(error.what());
    }
    if (!problems.empty()) throw std::runtime_error(problems);
    resolve_token_definitions(cards, index_by_id);
    if (require_table(db.get(), "card_faces")) {
        auto rows = prepare(db.get(), "SELECT card_id, face_card_id FROM card_faces;");
        while (next_row(db.get(), rows.get())) {
            card& front = cards[index_by_id.at(sqlite3_column_int(rows.get(), 0))];
            front.face_card = std::make_shared<const card>(cards[index_by_id.at(sqlite3_column_int(rows.get(), 1))]);
        }
    }
    std::set<int> nightbound_backs;
    for (const card& c : cards)
        if (c.has_keyword(keyword::daybound)) {
            if (!c.transforms() || c.face != face_kind::transform || !c.face_card->has_keyword(keyword::nightbound))
                throw std::runtime_error(c.card_name + ": daybound is the front face of a card with a nightbound back face");
            nightbound_backs.insert(c.face_card_id);
        }
    for (const card& c : cards)
        if (c.has_keyword(keyword::nightbound) && !nightbound_backs.count(c.id))
            throw std::runtime_error(c.card_name + ": nightbound is the back face of a daybound card");
    return cards;
}

std::vector<card> load_deck(const std::string& database_path, const std::string& deck_name){
    std::unordered_map<int, card> card_by_id;
    for (const card& c : load_all_cards(database_path)) {
        card_by_id.emplace(c.id, c);
    }

    database_handle db = open_database(database_path);

    statement_handle deck_query = prepare(db.get(), "SELECT id FROM decks WHERE name = ?;");
    check(db.get(), sqlite3_bind_text(deck_query.get(), 1, deck_name.c_str(), -1, SQLITE_TRANSIENT));
    if (!next_row(db.get(), deck_query.get())) {
        throw std::runtime_error("Deck not found: " + deck_name);
    }
    const int deck_id = sqlite3_column_int(deck_query.get(), 0);

    statement_handle list_query = prepare(db.get(),
        "SELECT card_id, count FROM decks_cards WHERE deck_id = ? ORDER BY card_id;");
    check(db.get(), sqlite3_bind_int(list_query.get(), 1, deck_id));

    std::vector<card> deck;
    while (next_row(db.get(), list_query.get())) {
        const int card_id = sqlite3_column_int(list_query.get(), 0);
        const int count   = sqlite3_column_int(list_query.get(), 1);

        const auto found = card_by_id.find(card_id);
        if (found == card_by_id.end()) {
            throw std::runtime_error(deck_name + ": lists card_id " + std::to_string(card_id)
                                     + ", but no card has that id");
        }
        if (found->second.token) throw std::runtime_error(deck_name + ": lists the token " + found->second.card_name);
        if (found->second.is_face)
            throw std::runtime_error(deck_name + ": lists " + found->second.card_name + ", another card's face");
        for (int i = 0; i < count; ++i) {
            deck.push_back(found->second);
        }
    }

    if (deck.empty()) {
        throw std::runtime_error(deck_name + ": deck has no cards");
    }
    return deck;
}
