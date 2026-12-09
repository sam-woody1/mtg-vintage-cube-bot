#include "cards.h"
#include "sqlite3.h"
#include <charconv>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <unordered_map>
#include <vector>


struct database_closer {
    void operator()(sqlite3* db) const { sqlite3_close(db); }
};

struct statement_finalizer {
    void operator()(sqlite3_stmt* statement) const { sqlite3_finalize(statement); }
};

using database_handle  = std::unique_ptr<sqlite3, database_closer>;
using statement_handle = std::unique_ptr<sqlite3_stmt, statement_finalizer>;



// helpers
static database_handle open_database(const std::string& path) {
    sqlite3* raw = nullptr;
    const int status = sqlite3_open_v2(path.c_str(), &raw, SQLITE_OPEN_READONLY, nullptr);
    database_handle db(raw); // closes even if opening failed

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

// Moves to the next row. true = got a row, false = no more rows.
static bool next_row(sqlite3* db, sqlite3_stmt* statement) {
    const int status = sqlite3_step(statement);
    if (status == SQLITE_ROW)  return true;
    if (status == SQLITE_DONE) return false;
    throw std::runtime_error(sqlite3_errmsg(db));
}

// NULL text becomes "" instead of crashing.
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


static card_type parse_card_type(std::string_view text) {
    if (text == "Creature")    return card_type::creature;
    if (text == "Instant")     return card_type::instant;
    if (text == "Sorcery")     return card_type::sorcery;
    if (text == "Land")        return card_type::land;
    if (text == "Artifact")    return card_type::artifact;
    if (text == "Enchantment") return card_type::enchantment;

    throw std::runtime_error("Unknown card type: " + std::string(text));
}

// The text used in card_effects / card_keywords. Unknown text throws, so a typo
// in the database stops the game at startup instead of silently doing nothing.
static effect_event parse_event(std::string_view text) {
    if (text == "cast")    return effect_event::cast;
    if (text == "enters")  return effect_event::enters;
    if (text == "dies")    return effect_event::dies;
    if (text == "upkeep")  return effect_event::upkeep;
    if (text == "attacks") return effect_event::attacks;
    if (text == "activated") return effect_event::activated;

    throw std::runtime_error("Unknown effect event: " + std::string(text));
}

static effect_action parse_action(std::string_view text) {
    if (text == "damage")    return effect_action::damage;
    if (text == "draw")      return effect_action::draw;
    if (text == "gain_life") return effect_action::gain_life;
    if (text == "destroy")   return effect_action::destroy;
    if (text == "adjust_stats") return effect_action::adjust_stats;
    if (text == "counter") return effect_action::counter;
    if (text == "search_library") return effect_action::search_library;

    throw std::runtime_error("Unknown effect action: " + std::string(text));
}

static target_kind parse_target(std::string_view text) {
    if (text == "none")          return target_kind::none;
    if (text == "any")           return target_kind::any;
    if (text == "creature")      return target_kind::creature;
    if (text == "player")        return target_kind::player;
    if (text == "you")           return target_kind::you;
    if (text == "opponent")      return target_kind::opponent;
    if (text == "each_creature") return target_kind::each_creature;
    if (text == "each_opponent") return target_kind::each_opponent;
    if (text == "spell") return target_kind::spell;

    throw std::runtime_error("Unknown effect target: " + std::string(text));
}

static keyword parse_keyword(std::string_view text) {
    if (text == "flying")     return keyword::flying;
    if (text == "haste")      return keyword::haste;
    if (text == "trample")    return keyword::trample;
    if (text == "vigilance")  return keyword::vigilance;
    if (text == "deathtouch") return keyword::deathtouch;

    throw std::runtime_error("Unknown keyword: " + std::string(text));
}

static sacrifice_cost parse_sacrifice_cost(std::string_view text) {
    if (text == "none") return sacrifice_cost::none;
    if (text == "source") return sacrifice_cost::source;
    if (text == "creature") return sacrifice_cost::creature;
    if (text == "another_creature") return sacrifice_cost::another_creature;
    throw std::runtime_error("Unknown sacrifice cost: " + std::string(text));
}

// Parses text like "{2}{G}{G}". An empty string is a cost of 0.
// Also used for what a land produces, e.g. "{G}".
static mana_cost parse_mana_cost(std::string_view text) {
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
    "SELECT id, name, mana_cost, rules_text, power, toughness, produces "
    "FROM cards";

static card read_card_row(sqlite3_stmt* statement) {
    card result;
    result.id         = sqlite3_column_int(statement, 0);
    result.card_name  = column_string(statement, 1);
    result.rules_text = column_string(statement, 3);
    result.power      = column_optional_int(statement, 4);
    result.toughness  = column_optional_int(statement, 5);

    try {
        result.cost     = parse_mana_cost(column_string(statement, 2));
        result.produces = parse_mana_cost(column_string(statement, 6));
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

static void add_keyword(card& target, const std::string& keyword_text) {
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

// Reads one effect instruction and its ability index.
static effect read_effect_row(sqlite3_stmt* statement, const std::string& card_name) {
    effect e;
    try {
        e.event  = parse_event (column_string(statement, 1));
        e.action = parse_action(column_string(statement, 2));
        e.amount = sqlite3_column_int(statement, 3);
        e.target = parse_target(column_string(statement, 4));
        e.ability_index = read_ability_index(statement, 5);
        if (sqlite3_column_type(statement, 6) != SQLITE_NULL)
            e.search_type = parse_card_type(column_string(statement, 6));
    } catch (const std::exception& error) {
        throw std::runtime_error(card_name + ": " + error.what());
    }
    return e;
}

static activated_ability read_activation_row(sqlite3_stmt* statement, const std::string& card_name) {
    try {
        const auto tap = sqlite3_column_int64(statement, 3);
        if (sqlite3_column_type(statement, 3) != SQLITE_INTEGER || (tap != 0 && tap != 1))
            throw std::runtime_error("tap_source must be 0 or 1");
        return {read_ability_index(statement, 1), parse_mana_cost(column_string(statement, 2)),
                tap == 1, parse_sacrifice_cost(column_string(statement, 4))};
    } catch (const std::exception& error) {
        throw std::runtime_error(card_name + ": " + error.what());
    }
}

// Finds the card a type/effect/keyword row belongs to.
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

// Rules every card must follow, checked once it is fully loaded.
static void validate_card(const card& c) {
    if (c.types.empty()) {
        throw std::runtime_error(c.card_name + ": has no types in card_types");
    }
    if (c.has_type(card_type::creature) && (!c.power || !c.toughness)) {
        throw std::runtime_error(c.card_name + ": creature is missing power or toughness");
    }

    const bool is_spell = c.has_type(card_type::instant) || c.has_type(card_type::sorcery);
    const bool is_land  = c.has_type(card_type::land);

    if (!c.activated_abilities.empty() && (is_spell || (!is_land && !c.is_permanent())))
        throw std::runtime_error(c.card_name + ": activated abilities require a battlefield source");
    for (const auto& ability : c.activated_abilities) {
        if (std::none_of(c.effects.begin(), c.effects.end(), [&](const effect& e) {
            return e.event == effect_event::activated && e.ability_index == ability.index;
        })) throw std::runtime_error(c.card_name + ": activated ability has no effect rows");
    }

    bool has_cast_effect = false;
    for (const effect& e : c.effects) {
        if (e.event == effect_event::cast) has_cast_effect = true;
        if (e.ability_index < 1 || (e.event == effect_event::cast && e.ability_index != 1))
            throw std::runtime_error(c.card_name + ": invalid ability index");
        if (e.event == effect_event::activated &&
            std::none_of(c.activated_abilities.begin(), c.activated_abilities.end(), [&](const activated_ability& ability) {
                return ability.index == e.ability_index;
            })) throw std::runtime_error(c.card_name + ": activated effect has no cost definition");
        if (e.action == effect_action::search_library) {
            if (!e.search_type || e.target != target_kind::you || e.amount != 0)
                throw std::runtime_error(c.card_name + ": search_library requires a card type, target 'you', and amount 0");
        } else if (e.search_type) {
            throw std::runtime_error(c.card_name + ": search_type is only valid on search_library");
        }

        // 'cast' effects only run for instants/sorceries; 'enters' only for things that enter.
        if (c.is_permanent() && e.event == effect_event::cast)
            throw std::runtime_error(c.card_name + ": permanents use 'enters', not 'cast'");
        if (is_spell && e.event == effect_event::enters)
            throw std::runtime_error(c.card_name + ": instants/sorceries never enter the battlefield, use 'cast'");
        if (is_land && e.event == effect_event::cast)
            throw std::runtime_error(c.card_name + ": a land cannot have a spell effect");

        // every action we have so far needs something to act on
        if (e.target == target_kind::none) {
            throw std::runtime_error(c.card_name + ": effect has no target (use 'you', 'any', ...)");
        }
        const bool needs_amount = e.action == effect_action::damage ||
                                  e.action == effect_action::draw ||
                                  e.action == effect_action::gain_life;
        if (needs_amount && e.amount <= 0) {
            throw std::runtime_error(c.card_name + ": effect needs an amount greater than 0");
        }
        const bool hits_players = e.target == target_kind::player || e.target == target_kind::you ||
                          e.target == target_kind::opponent || e.target == target_kind::each_opponent;
        const bool hits_creatures = e.target == target_kind::creature || e.target == target_kind::each_creature;

        if ((e.action == effect_action::draw || e.action == effect_action::gain_life) && !hits_players)
            throw std::runtime_error(c.card_name + ": draw/gain_life must target a player (you, opponent, player)");
        if (e.action == effect_action::destroy && !hits_creatures)
            throw std::runtime_error(c.card_name + ": destroy must target a creature (creature, each_creature)");
        if (e.action == effect_action::adjust_stats && (!hits_creatures || e.amount == 0))
            throw std::runtime_error(c.card_name + ": adjust_stats requires a creature and a nonzero amount");
        if ((e.action == effect_action::counter) != (e.target == target_kind::spell))
            throw std::runtime_error(c.card_name + ": counter requires a spell target");
    }

    if (is_spell && !has_cast_effect) {
        throw std::runtime_error(c.card_name + ": instant/sorcery has no 'cast' effect in card_effects");
    }
}

// ---------------------------------------------------------------------------
// Public functions (declared in cards.h).
// ---------------------------------------------------------------------------
// Reuses load_all_cards so there is only one loader to keep up to date.
// Loading a few hundred cards takes milliseconds; to get many cards, call
// load_all_cards once and look them up yourself.
card load_card(const std::string& database_path,
               const std::string& card_name) {
    for (card& c : load_all_cards(database_path)) {
        if (c.card_name == card_name) return c;
    }
    throw std::runtime_error("Card not found: " + card_name);
}

std::vector<card> load_all_cards(const std::string& database_path) {
    database_handle db = open_database(database_path);

    std::vector<card> cards;
    std::unordered_map<int, std::size_t> index_by_id; // card id -> position in cards

    // 1. Every card row.
    std::unordered_map<std::string, int> id_by_name;   // to catch duplicate names
    statement_handle card_query = prepare(db.get(), card_select + " ORDER BY id;");
    while (next_row(db.get(), card_query.get())) {
        card c = read_card_row(card_query.get());
        const auto [existing, inserted] = id_by_name.emplace(c.card_name, c.id);
        if (!inserted) {
            throw std::runtime_error("Two cards are named " + c.card_name + " (ids "
                                     + std::to_string(existing->second) + " and "
                                     + std::to_string(c.id) + ")");
        }
        index_by_id[c.id] = cards.size();
        cards.push_back(c);
    }

    // 2. Every type row, attached to its card.
    statement_handle type_query = prepare(db.get(),
        "SELECT card_id, type FROM card_types;");
    while (next_row(db.get(), type_query.get())) {
        const int card_id = sqlite3_column_int(type_query.get(), 0);
        card& c = card_for_id(cards, index_by_id, card_id, "card_types");
        add_type(c, column_string(type_query.get(), 1));
    }

    // Keep databases built before activation and library search readable.
    auto activation_table = prepare(db.get(), "SELECT 1 FROM sqlite_schema WHERE type = 'table' "
                                            "AND name = 'card_activated_abilities';");
    if (next_row(db.get(), activation_table.get())) {
        auto rows = prepare(db.get(), "SELECT card_id, ability_index, mana_cost, tap_source, sacrifice "
                                     "FROM card_activated_abilities ORDER BY card_id, ability_index;");
        while (next_row(db.get(), rows.get())) {
            const int card_id = sqlite3_column_int(rows.get(), 0);
            card& c = card_for_id(cards, index_by_id, card_id, "card_activated_abilities");
            c.activated_abilities.push_back(read_activation_row(rows.get(), c.card_name));
        }
    }
    auto columns = prepare(db.get(), "SELECT name FROM pragma_table_info('card_effects');");
    bool grouped = false;
    bool has_search_type = false;
    while (next_row(db.get(), columns.get())) {
        const auto column = column_string(columns.get(), 0);
        grouped = grouped || column == "ability_index";
        has_search_type = has_search_type || column == "search_type";
    }
    const std::string ability_column = grouped ? "ability_index" : "1 AS ability_index";
    const std::string search_column = has_search_type ? "search_type" : "NULL AS search_type";
    statement_handle effect_query = prepare(db.get(),
        "SELECT card_id, event, action, amount, target, " + ability_column + ", " + search_column +
        " FROM card_effects ORDER BY card_id, event, ability_index, position;");
    while (next_row(db.get(), effect_query.get())) {
        const int card_id = sqlite3_column_int(effect_query.get(), 0);
        card& c = card_for_id(cards, index_by_id, card_id, "card_effects");
        c.effects.push_back(read_effect_row(effect_query.get(), c.card_name));
    }

    // 4. Every keyword row, attached to its card.
    statement_handle keyword_query = prepare(db.get(),
        "SELECT card_id, keyword FROM card_keywords;");
    while (next_row(db.get(), keyword_query.get())) {
        const int card_id = sqlite3_column_int(keyword_query.get(), 0);
        card& c = card_for_id(cards, index_by_id, card_id, "card_keywords");
        add_keyword(c, column_string(keyword_query.get(), 1));
    }

    for (const card& c : cards) {
        validate_card(c);
    }
    return cards;
}


std::vector<card> load_deck(const std::string& database_path, const std::string& deck_name){
    // 1. Load (and validate) every card once, then index them by id.
    std::unordered_map<int, card> card_by_id;
    for (const card& c : load_all_cards(database_path)) {
        card_by_id.emplace(c.id, c);
    }

    // 2. Open the database.
    database_handle db = open_database(database_path);

    // 3. Turn the deck's name into its id. The '?' is filled in by
    //    sqlite3_bind_text, so a name with a quote in it can't break the SQL.
    statement_handle deck_query = prepare(db.get(), "SELECT id FROM decks WHERE name = ?;");
    check(db.get(), sqlite3_bind_text(deck_query.get(), 1, deck_name.c_str(), -1, SQLITE_TRANSIENT));
    if (!next_row(db.get(), deck_query.get())) {
        throw std::runtime_error("Deck not found: " + deck_name);
    }
    const int deck_id = sqlite3_column_int(deck_query.get(), 0);

    // 4. Read the deck list: one row per card, with how many copies.
    statement_handle list_query = prepare(db.get(),
        "SELECT card_id, count FROM decks_cards WHERE deck_id = ? ORDER BY card_id;");
    check(db.get(), sqlite3_bind_int(list_query.get(), 1, deck_id));

    // 5. Add 'count' copies of each card.
    std::vector<card> deck;
    while (next_row(db.get(), list_query.get())) {
        const int card_id = sqlite3_column_int(list_query.get(), 0);
        const int count   = sqlite3_column_int(list_query.get(), 1);

        const auto found = card_by_id.find(card_id);
        if (found == card_by_id.end()) {
            throw std::runtime_error(deck_name + ": lists card_id " + std::to_string(card_id)
                                     + ", but no card has that id");
        }
        for (int i = 0; i < count; ++i) {
            deck.push_back(found->second);
        }
    }

    // 6. A deck with no cards is a mistake in cards.sql.
    if (deck.empty()) {
        throw std::runtime_error(deck_name + ": deck has no cards");
    }
    return deck;
}
