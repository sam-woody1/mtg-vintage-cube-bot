// Behaviour tests for the implemented cube cards (cube_cards.sql + cube_abilities.sql).
// Every card in cube_implemented.txt must appear in cube_cards_with_tests and have a scenario here;
// cube_catalog_tests checks that list against the cards linked in the database.
#include "abilities.h"
#include "game_actions.h"
#include "library_search.h"
#include "test_support.h"

#include <optional>
#include <map>
#include <regex>
#include <sstream>

const std::vector<std::string> cube_cards_with_tests = {
    "Ancestral Recall", "Counterspell", "Night's Whisper", "Flametongue Kavu", "Lightning Bolt",
    "Flame Slash", "Pyrite Spellbomb", "Avacyn's Pilgrim", "Elvish Mystic", "Llanowar Elves",
    "Mox Emerald", "Mox Jet", "Mox Pearl", "Mox Ruby", "Mox Sapphire", "Expedition Map", "Sol Ring",
    "Soul-Guide Lantern", "Mind Stone", "Baleful Strix", "Vindicate",
};

namespace {
// One ability's cost, as printed or as loaded.
struct ability_cost {
    bool from_hand = false;   // cycling
    bool tap = false;
    mana_cost mana{};
    int life = 0;
    bool sacrifice_source = false;
    int sacrifices = 0;            // "Sacrifice a/an/another ..."
    bool return_to_hand = false;   // "Return this ... to its owner's hand"
    std::optional<int> loyalty{};  // "+1:", "0:", "−2:"
    bool loyalty_x = false;        // "−X:"
    int crew = 0;                  // "Crew N"
    bool operator==(const ability_cost& other) const {
        return from_hand == other.from_hand && tap == other.tap && mana == other.mana && life == other.life &&
            sacrifice_source == other.sacrifice_source && sacrifices == other.sacrifices &&
            return_to_hand == other.return_to_hand && loyalty == other.loyalty && loyalty_x == other.loyalty_x &&
            crew == other.crew;
    }
};

std::string describe(const ability_cost& cost) {
    std::ostringstream text;
    text << (cost.from_hand ? "from hand " : "") << (cost.tap ? "{T} " : "") << "mana value "
         << cost.mana.mana_value() << " life " << cost.life << (cost.sacrifice_source ? " sacrifice" : "")
         << " sacrifices " << cost.sacrifices << (cost.return_to_hand ? " return to hand" : "");
    if (cost.loyalty) text << " loyalty " << *cost.loyalty << (cost.loyalty_x ? " (X)" : "");
    if (cost.crew) text << " crew " << cost.crew;
    return text.str();
}

// The costs of every "cost: effect" line (and cycling keyword) in the oracle text.
std::vector<ability_cost> printed_costs(const card& c) {
    static const std::regex reminder(R"(\([^)]*\))");
    static const std::regex symbol(R"(\{[^}]+\})");
    static const std::regex cycling(R"(^\w*[Cc]ycling ((\{[^}]+\})+)$)");
    static const std::regex pay_life(R"(Pay (\d+) life)");
    const auto mana_in = [&](const std::string& text) {
        std::string symbols;
        for (auto it = std::sregex_iterator(text.begin(), text.end(), symbol); it != std::sregex_iterator(); ++it)
            if (it->str() != "{T}" && it->str() != "{Q}") symbols += it->str();
        return parse_mana_cost(symbols);
    };
    std::vector<ability_cost> costs;
    std::optional<ability_cost> modal_cost;
    std::istringstream lines(std::regex_replace(c.rules_text, reminder, ""));
    for (std::string line; std::getline(lines, line);) {
        while (!line.empty() && (line.back() == ' ' || line.back() == '\r')) line.pop_back();
        while (!line.empty() && line.front() == ' ') line.erase(line.begin());
        // An ability word ("Metalcraft — {T}: ...") isn't part of the cost.
        const auto dash = line.find(" \xE2\x80\x94 ");
        if (dash != std::string::npos && line.find_first_of("{:") > dash) line = line.substr(dash + 5);
        // A modal activated ability ("cost: Choose one —" and a bullet for each mode) is written as
        // one ability for each mode, all with that cost (Umezawa's Jitte).
        if (line.rfind("\xE2\x80\xA2", 0) == 0) {
            if (modal_cost) costs.push_back(*modal_cost);
            continue;
        }
        modal_cost.reset();
        std::smatch match;
        // Loyalty abilities: "+N:", "0:", "−N:" or "−X:" (a Unicode minus sign).
        static const std::regex loyalty_cost("^(\\+|\xE2\x88\x92)?(\\d+|X): ");
        if (std::regex_search(line, match, loyalty_cost)) {
            ability_cost printed;
            const bool minus = match[1].str() == "\xE2\x88\x92";
            printed.loyalty_x = match[2].str() == "X";
            printed.loyalty = printed.loyalty_x ? 0 : (minus ? -1 : 1) * std::stoi(match[2].str());
            costs.push_back(printed);
            continue;
        }
        // Keyword costs: "Equip {N}" is that mana; "Crew N" taps creatures.
        static const std::regex equip(R"(^Equip ((\{[^}]+\})+)$)");
        static const std::regex crew(R"(^(?:Crew|Saddle) (\d+)$)");   // lane T: saddle is crew-like
        if (std::regex_match(line, match, equip)) {
            ability_cost printed;
            printed.mana = mana_in(match[1].str());
            costs.push_back(printed);
            continue;
        }
        // Lane T: "Eternalize {2}{G}{G}" is an ability activated from the graveyard for that mana.
        static const std::regex eternalize(R"(^(?:Eternalize|Embalm|Unearth) ((\{[^}]+\})+)( \(.*\))?$)");
        if (std::regex_match(line, match, eternalize)) {
            ability_cost printed;
            printed.mana = mana_in(match[1].str());
            costs.push_back(printed);
            continue;
        }
        // Lane Y: "Ninjutsu {2}{U}{B} (...)" is an ability activated from hand for that mana.
        static const std::regex ninjutsu(R"(^Ninjutsu ((\{[^}]+\})+)( \(.*\))?$)");
        if (std::regex_match(line, match, ninjutsu)) {
            costs.push_back({true, false, mana_in(match[1].str())});
            continue;
        }
        // Lane U: "Level up {1} (...)" is an ability for that mana.
        static const std::regex level_up(R"(^Level up ((\{[^}]+\})+)( \(.*\))?$)");
        if (std::regex_match(line, match, level_up)) {
            ability_cost printed;
            printed.mana = mana_in(match[1].str());
            costs.push_back(printed);
            continue;
        }
        // Lane R: "Reconfigure {N}" is two abilities with that mana cost: attach, and unattach.
        static const std::regex reconfigure(R"(^Reconfigure ((\{[^}]+\})+)$)");
        if (std::regex_match(line, match, reconfigure)) {
            ability_cost printed;
            printed.mana = mana_in(match[1].str());
            costs.push_back(printed);
            costs.push_back(printed);
            continue;
        }
        // Lane R: "This Saga gains \"{T}: Add {C}.\"": the gained ability's cost.
        static const std::regex gains(R"(gains "(\{[^"]*?: .*)$)");
        if (std::regex_search(line, match, gains)) line = match[1].str();
        if (std::regex_match(line, match, crew)) {
            ability_cost printed;
            printed.crew = std::stoi(match[1].str());
            costs.push_back(printed);
            continue;
        }
        if (std::regex_match(line, match, cycling)) {
            costs.push_back({true, false, mana_in(match[1].str())});
            continue;
        }
        const auto colon = line.find(':');
        if (colon == std::string::npos) continue;
        const std::string cost = line.substr(0, colon);
        if (cost.find('.') != std::string::npos) continue;
        static const std::regex starts(R"(^(\{|Waterbend |Pay |Sacrifice |Discard |Exile |Remove |Tap |Return an? ))");
        if (!std::regex_search(cost, starts)) continue;
        ability_cost printed{false, cost.find("{T}") != std::string::npos, mana_in(cost)};
        if (std::regex_search(cost, match, pay_life)) printed.life = std::stoi(match[1].str());
        printed.sacrifice_source = cost.find("Sacrifice this") != std::string::npos ||
            cost.find("Sacrifice " + c.card_name) != std::string::npos;
        static const std::regex sacrifice_other(R"(Sacrifice (a|an|another) )");
        printed.sacrifices = static_cast<int>(std::distance(
            std::sregex_iterator(cost.begin(), cost.end(), sacrifice_other), std::sregex_iterator()));
        // Lane Y: "Sacrifice ten nonland permanents".
        static const std::regex sacrifice_several(R"(Sacrifice (two|three|four|five|ten) )");
        static const std::map<std::string, int> number_words{{"two", 2}, {"three", 3}, {"four", 4}, {"five", 5}, {"ten", 10}};
        if (std::regex_search(cost, match, sacrifice_several)) printed.sacrifices += number_words.at(match[1].str());
        printed.return_to_hand = cost.find("Return this") != std::string::npos;
        printed.from_hand = cost.find("Discard this card") != std::string::npos ||   // channel (lane O)
                            line.find("Put this card from your hand onto the battlefield") != std::string::npos;
        if (line.find(": Choose one") != std::string::npos) modal_cost = printed;   // its bullets follow
        else costs.push_back(printed);
    }
    // "As an additional cost to cast this spell, sacrifice a ...": one entry for the spell itself.
    static const std::regex additional(R"(As an additional cost to cast this spell, sacrifice (a|an) )");
    if (std::regex_search(c.rules_text, additional)) {
        ability_cost spell;
        spell.sacrifices = 1;
        costs.push_back(spell);
    }
    return costs;
}

std::vector<ability_cost> loaded_costs(const card& c) {
    std::vector<ability_cost> costs;
    if (!(c.produces == mana_cost{})) costs.push_back({false, true});
    for (const auto& ability : c.activated_abilities)
        if (!ability.from_exile)   // what another card gains (Q, Stacking the Deck) is printed in quotes
        costs.push_back({ability.from_hand, ability.tap_source, ability.mana, ability.life,
                         ability.sacrifice_source, static_cast<int>(ability.sacrifices.size()),
                         ability.return_source_to_hand, ability.loyalty, ability.loyalty_x, ability.crew});
    for (const auto& ability : c.mana_abilities)
        costs.push_back({false, ability.tap_source, ability.cost, ability.life, ability.sacrifice_source,
                         static_cast<int>(ability.sacrifices.size())});
    // A sacrifice that is one choice of an additional cost ("sacrifice a creature or discard a card")
    // is printed the same way.
    const int chosen_sacrifices = static_cast<int>(std::count_if(
        c.additional_choices.begin(), c.additional_choices.end(),
        [](const additional_cost& each) { return each.kind == additional_cost_kind::sacrifice; }));
    if (!c.additional_sacrifices.empty() || chosen_sacrifices > 0) {
        ability_cost spell;
        spell.sacrifices = static_cast<int>(c.additional_sacrifices.size()) + chosen_sacrifices;
        costs.push_back(spell);
    }
    return costs;
}

// Every cube card's ability costs must be exactly the printed ones: the ability rows are written by
// hand, the oracle text comes from Scryfall, so a typo in either shows up here.
void test_ability_costs_match_oracle(const std::vector<card>& all) {
    int checked = 0;
    for (const auto& c : all) {
        if (c.id < 1000) continue;
        auto printed = printed_costs(c);
        const auto loaded = loaded_costs(c);
        checked += !loaded.empty();
        bool same = printed.size() == loaded.size();
        for (const auto& cost : loaded) {
            const auto found = std::find(printed.begin(), printed.end(), cost);
            if (found == printed.end()) {
                same = false;
                std::cerr << "  " << c.card_name << ": loaded cost not printed: " << describe(cost) << '\n';
            } else {
                printed.erase(found);
            }
        }
        for (const auto& cost : printed)
            std::cerr << "  " << c.card_name << ": printed cost not loaded: " << describe(cost) << '\n';
        CHECK(same);
    }
    CHECK(checked >= 90);   // the check really ran over the cube's abilities
}

// A 2/5 stand-in creature, to tell 4 damage from more.
card tough_bear(const std::vector<card>& all) {
    card c = find_card(all, "Grizzly Bear");
    c.card_name = "Tough Bear";
    c.toughness = 5;
    return c;
}

struct cube_fixture {
    Battle b;
    const std::vector<card>& all;
    cube_fixture(const std::vector<card>& deck, const std::vector<card>& all_cards) : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int hand(int player, const std::string& name) { return put_in_hand(b, player, get(name)); }
    int field(int player, const std::string& name) { return put_on_battlefield(b, player, get(name)); }
    int field_id(int player, int index) const { return b.players[player].battlefield[index].id; }
    int graveyard(int player, const std::string& name) {
        const int index = hand(player, name);
        const auto id = engine_detail::move_card(b, b.players[player].hand[index].id, {zone::graveyard});
        if (!id) throw std::runtime_error("test setup: could not put " + name + " in a graveyard");
        return *id;
    }
};

bool in_zone(const std::vector<card_instance>& objects, const std::string& name) {
    return std::any_of(objects.begin(), objects.end(), [&](const auto& object) {
        return object.source->card_name == name;
    });
}

bool on_battlefield(const Player& player, const std::string& name) {
    return std::any_of(player.battlefield.begin(), player.battlefield.end(), [&](const permanent& object) {
        return object.source->card_name == name;
    });
}

void test_ancestral_recall(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int recall = f.hand(0, "Ancestral Recall");
    const int bear = f.field(1, "Grizzly Bear");
    f.b.players[0].mana.blue = 1;
    CHECK(!play_card(f.b, 0, recall, {{1, bear}}));   // a player, not a creature
    const auto hand = f.b.players[1].hand.size();
    const auto library = f.b.players[1].library.size();
    CHECK(cast_and_resolve(f.b, 0, recall, {{1, -1}}));
    CHECK(f.b.players[1].hand.size() == hand + 3 && f.b.players[1].library.size() == library - 3);
    CHECK(in_zone(f.b.players[0].graveyard, "Ancestral Recall") && f.b.players[0].mana.total() == 0);
}

void test_counterspell(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int bolt = f.hand(0, "Lightning Bolt");
    const int counter = f.hand(1, "Counterspell");
    f.b.players[0].mana.red = 1;
    f.b.players[1].mana.blue = 2;
    CHECK(play_card(f.b, 0, bolt, {{1, -1}}));
    const int spell = f.b.priority.stack.back().id;
    CHECK(pass_priority(f.b, 0));
    CHECK(!play_card(f.b, 1, counter, {{0, -1}}));   // only a spell can be targeted
    CHECK(play_card(f.b, 1, counter, {{-1, -1, spell}}));
    CHECK(pass_pair(f.b));
    CHECK(f.b.priority.stack.empty() && f.b.players[1].life == 20);
    CHECK(in_zone(f.b.players[0].graveyard, "Lightning Bolt") && in_zone(f.b.players[1].graveyard, "Counterspell"));
}

void test_nights_whisper(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int whisper = f.hand(0, "Night's Whisper");
    f.b.players[0].mana.black = 1;
    CHECK(!play_card(f.b, 0, whisper));   // {1}{B}
    f.b.players[0].mana.colorless = 1;
    const auto hand = f.b.players[0].hand.size();
    CHECK(cast_and_resolve(f.b, 0, whisper));
    CHECK(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].life == 18);
}

void test_flametongue_kavu(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        cube_fixture f(deck, all);
        const int kavu = f.hand(0, "Flametongue Kavu");
        f.field(1, "Grizzly Bear");
        f.b.players[0].mana.red = 1;
        f.b.players[0].mana.colorless = 3;
        CHECK(play_card(f.b, 0, kavu) && pass_pair(f.b));
        CHECK(trigger_choice_player(f.b) == 0);
        CHECK(!choose_trigger(f.b, 0, 0, {{1, -1}}));   // creature only
        CHECK(choose_trigger(f.b, 0, 0, {{1, 0}}) && pass_pair(f.b));
        CHECK(f.b.players[1].battlefield.empty() && in_zone(f.b.players[1].graveyard, "Grizzly Bear"));
        CHECK(on_battlefield(f.b.players[0], "Flametongue Kavu"));
    }
    {
        // Exactly 4 damage: a 5-toughness creature survives with 4 marked.
        cube_fixture f(deck, all);
        const int kavu = f.hand(0, "Flametongue Kavu");
        put_on_battlefield(f.b, 1, tough_bear(all));
        f.b.players[0].mana.red = 1;
        f.b.players[0].mana.colorless = 3;
        CHECK(play_card(f.b, 0, kavu) && pass_pair(f.b));
        CHECK(choose_trigger(f.b, 0, 0, {{1, 0}}) && pass_pair(f.b));
        CHECK(f.b.players[1].battlefield.size() == 1 && f.b.players[1].battlefield[0].damage_marked == 4);
    }
    {
        // With no other creature, the mandatory trigger must target the Kavu itself.
        cube_fixture f(deck, all);
        const int kavu = f.hand(0, "Flametongue Kavu");
        f.b.players[0].mana.red = 1;
        f.b.players[0].mana.colorless = 3;
        CHECK(play_card(f.b, 0, kavu) && pass_pair(f.b));
        CHECK(trigger_choice_player(f.b) == 0);
        CHECK(choose_trigger(f.b, 0, 0, {{0, 0}}) && pass_pair(f.b));
        CHECK(f.b.players[0].battlefield.empty() && in_zone(f.b.players[0].graveyard, "Flametongue Kavu"));
    }
}

void test_lightning_bolt(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int to_face = f.hand(0, "Lightning Bolt");
    f.b.players[0].mana.red = 1;
    CHECK(cast_and_resolve(f.b, 0, to_face, {{1, -1}}));
    CHECK(f.b.players[1].life == 17);
    const int bear = f.field(1, "Grizzly Bear");
    const int to_creature = f.hand(0, "Lightning Bolt");
    f.b.players[0].mana.red = 1;
    CHECK(cast_and_resolve(f.b, 0, to_creature, {{1, bear}}));
    CHECK(f.b.players[1].battlefield.empty() && f.b.players[1].life == 17);
}

void test_flame_slash(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int slash = f.hand(0, "Flame Slash");
    const int bolt = f.hand(0, "Lightning Bolt");
    f.b.players[0].mana.red = 2;
    CHECK(!play_card(f.b, 0, slash, {{1, -1}}));   // creature only
    CHECK(play_card(f.b, 0, bolt, {{1, -1}}));
    CHECK(!play_card(f.b, 0, slash, {{1, bear}}));   // sorcery: not while the stack is nonempty
    CHECK(pass_pair(f.b));
    const int index = static_cast<int>(f.b.players[0].hand.size()) - 1;
    CHECK(f.b.players[0].hand[index].source->card_name == "Flame Slash");
    CHECK(cast_and_resolve(f.b, 0, index, {{1, bear}}));
    CHECK(f.b.players[1].battlefield.empty() && f.b.players[1].life == 17);

    // Exactly 4 damage: a 5-toughness creature survives with 4 marked.
    cube_fixture g(deck, all);
    const int tough = put_on_battlefield(g.b, 1, tough_bear(all));
    g.b.players[0].mana.red = 1;
    CHECK(cast_and_resolve(g.b, 0, g.hand(0, "Flame Slash"), {{1, tough}}));
    CHECK(g.b.players[1].battlefield.size() == 1 && g.b.players[1].battlefield[0].damage_marked == 4);
}

// Game actions name cards and permanents by object ID; a battlefield position is refused.
void test_actions_use_object_ids(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    f.field(1, "Grizzly Bear");
    const int bear = f.b.players[1].battlefield.back().id;
    const int mountain = f.field_id(0, f.field(0, "Mountain"));
    const int slash = f.b.players[0].hand[f.hand(0, "Flame Slash")].id;
    const int theirs = f.b.players[1].hand[f.hand(1, "Lightning Bolt")].id;
    const int bear_index = static_cast<int>(f.b.players[1].battlefield.size()) - 1;
    CHECK(!apply_game_action(f.b, {0, tap_action{mountain + 1000}}));
    CHECK(apply_game_action(f.b, {0, tap_action{mountain}}) && f.b.players[0].mana.red == 1);
    CHECK(!apply_game_action(f.b, {0, play_action{slash, {target{1, bear_index}}}}));   // a position
    CHECK(!apply_game_action(f.b, {0, play_action{theirs, {}}}));                     // not in your hand
    target by_id;
    by_id.permanent_id = bear;
    CHECK(!apply_game_action(f.b, {0, play_action{slash, {target{1, -1, 0, 0, 0, bear}}}}));   // both
    CHECK(apply_game_action(f.b, {0, play_action{slash, {by_id}}}));
    CHECK(pass_pair(f.b) && f.b.players[1].battlefield.size() == static_cast<std::size_t>(bear_index));
}

void test_pyrite_spellbomb(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int first = f.field_id(0, f.field(0, "Pyrite Spellbomb"));
    const int second = f.field_id(0, f.field(0, "Pyrite Spellbomb"));
    f.b.players[0].mana.green = 1;
    CHECK(!activate_ability(f.b, 0, first, 1, {{1, -1}}));   // needs {R}
    f.b.players[0].mana = {};
    f.b.players[0].mana.red = 1;
    CHECK(activate_ability(f.b, 0, first, 1, {{1, -1}}));
    CHECK(f.b.players[0].graveyard.size() == 1 && f.b.players[0].battlefield.size() == 1);
    CHECK(pass_pair(f.b) && f.b.players[1].life == 18);
    const auto hand = f.b.players[0].hand.size();
    f.b.players[0].mana.colorless = 1;
    CHECK(activate_ability(f.b, 0, second, 2) && pass_pair(f.b));
    CHECK(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].battlefield.empty());
}

void test_fixed_mana_sources(const std::vector<card>& deck, const std::vector<card>& all) {
    const struct { const char* name; mana_pool produced; bool creature; } sources[] = {
        {"Avacyn's Pilgrim", {1, 0, 0, 0, 0, 0}, true}, {"Elvish Mystic", {0, 0, 0, 0, 1, 0}, true},
        {"Llanowar Elves", {0, 0, 0, 0, 1, 0}, true}, {"Mox Emerald", {0, 0, 0, 0, 1, 0}, false},
        {"Mox Jet", {0, 0, 1, 0, 0, 0}, false}, {"Mox Pearl", {1, 0, 0, 0, 0, 0}, false},
        {"Mox Ruby", {0, 0, 0, 1, 0, 0}, false}, {"Mox Sapphire", {0, 1, 0, 0, 0, 0}, false},
        {"Sol Ring", {0, 0, 0, 0, 0, 2}, false}, {"Mind Stone", {0, 0, 0, 0, 0, 1}, false},
    };
    for (const auto& source : sources) {
        cube_fixture f(deck, all);
        const int index = f.field(0, source.name);
        if (source.creature) {
            f.b.players[0].battlefield[index].summoning_sick = true;
            CHECK(!tap_for_mana(f.b, 0, index));
            f.b.players[0].battlefield[index].summoning_sick = false;
        }
        CHECK(tap_for_mana(f.b, 0, index));
        const auto& pool = f.b.players[0].mana;
        const auto& want = source.produced;
        const bool exact = pool.white == want.white && pool.blue == want.blue && pool.black == want.black &&
                           pool.red == want.red && pool.green == want.green && pool.colorless == want.colorless;
        if (!exact) std::cout << "  wrong mana from " << source.name << "\n";
        CHECK(exact);
        CHECK(!tap_for_mana(f.b, 0, index));   // already tapped
    }
    // A zero-cost Mox is cast like any artifact and can be tapped right away.
    cube_fixture f(deck, all);
    const int mox = f.hand(0, "Mox Ruby");
    CHECK(cast_and_resolve(f.b, 0, mox));
    CHECK(f.b.players[0].battlefield.size() == 1 && tap_for_mana(f.b, 0, 0) && f.b.players[0].mana.red == 1);
}

void test_expedition_map(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int map = f.field_id(0, f.field(0, "Expedition Map"));
    f.b.players[0].mana.colorless = 1;
    CHECK(!activate_ability(f.b, 0, map, 1));   // {2}
    f.b.players[0].mana.colorless = 2;
    const auto hand = f.b.players[0].hand.size();
    CHECK(activate_ability(f.b, 0, map, 1) && in_zone(f.b.players[0].graveyard, "Expedition Map"));
    CHECK(pass_pair(f.b) && library_search_player(f.b) == 0);
    const auto view = library_search_for(f.b, 0);
    CHECK(view && !view->options.empty());
    if (!view || view->options.empty()) return;
    for (const auto& option : view->options) CHECK(option.name == "Forest" || option.name == "Mountain");
    CHECK(choose_library_card(f.b, 0, view->request_id, view->options.front().object_id));
    CHECK(f.b.players[0].hand.size() == hand + 1);
    const card& found = f.b.players[0].hand.back().source;
    CHECK(found.has_type(card_type::land));
}

void test_soul_guide_lantern(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        cube_fixture f(deck, all);
        const int mine = f.graveyard(0, "Grizzly Bear");
        const int theirs = f.graveyard(1, "Lightning Bolt");
        f.graveyard(1, "Grizzly Bear");
        const int lantern = f.hand(0, "Soul-Guide Lantern");
        f.b.players[0].mana.colorless = 1;
        CHECK(play_card(f.b, 0, lantern) && pass_pair(f.b));
        CHECK(trigger_choice_player(f.b) == 0);
        CHECK(choose_trigger(f.b, 0, 0, {{-1, -1, 0, theirs}}) && pass_pair(f.b));
        CHECK(f.b.exile.size() == 1 && f.b.players[1].graveyard.size() == 1);
        const int source = f.b.players[0].battlefield.back().id;
        CHECK(activate_ability(f.b, 0, source, 1) && pass_pair(f.b));
        CHECK(f.b.players[1].graveyard.empty() && f.b.exile.size() == 2);
        // Your own graveyard keeps its cards; the Lantern was sacrificed into it.
        CHECK(engine_detail::locate_card(f.b, mine) && in_zone(f.b.players[0].graveyard, "Soul-Guide Lantern"));
    }
    {
        cube_fixture f(deck, all);
        const int lantern = f.hand(0, "Soul-Guide Lantern");
        f.b.players[0].mana.colorless = 1;
        CHECK(play_card(f.b, 0, lantern) && pass_pair(f.b));
        CHECK(trigger_choice_player(f.b) == -1 && f.b.priority.stack.empty());   // no legal target
        const int source = f.b.players[0].battlefield.back().id;
        CHECK(!activate_ability(f.b, 0, source, 2));   // {1}
        f.b.players[0].mana.colorless = 1;
        const auto hand = f.b.players[0].hand.size();
        CHECK(activate_ability(f.b, 0, source, 2) && pass_pair(f.b));
        CHECK(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].battlefield.empty());
    }
}

void test_mind_stone(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int index = f.field(0, "Mind Stone");
    const int stone = f.field_id(0, index);
    CHECK(tap_for_mana(f.b, 0, index));
    CHECK(!activate_ability(f.b, 0, stone, 1));   // {T} is part of the cost
    f.b.players[0].battlefield[index].tapped = false;
    const auto hand = f.b.players[0].hand.size();
    CHECK(activate_ability(f.b, 0, stone, 1) && pass_pair(f.b));   // the floating {C} pays {1}
    CHECK(f.b.players[0].hand.size() == hand + 1 && in_zone(f.b.players[0].graveyard, "Mind Stone"));
}

void test_baleful_strix(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const card strix = f.get("Baleful Strix");
    CHECK(strix.has_type(card_type::artifact) && strix.has_type(card_type::creature));
    CHECK(strix.has_keyword(keyword::flying) && strix.has_keyword(keyword::deathtouch));
    CHECK(strix.power == 1 && strix.toughness == 1 && strix.has_subtype("Bird"));
    const int index = f.hand(0, "Baleful Strix");
    f.b.players[0].mana.blue = f.b.players[0].mana.black = 1;
    const auto hand = f.b.players[0].hand.size();
    CHECK(cast_and_resolve(f.b, 0, index));
    CHECK(on_battlefield(f.b.players[0], "Baleful Strix") && f.b.players[0].hand.size() == hand);
}

void test_vindicate(const std::vector<card>& deck, const std::vector<card>& all) {
    cube_fixture f(deck, all);
    const int land = f.field(1, "Forest");
    const int first = f.hand(0, "Vindicate");
    f.b.players[0].mana.white = f.b.players[0].mana.black = 1;
    f.b.players[0].mana.colorless = 1;
    CHECK(!play_card(f.b, 0, first, {{1, -1}}));   // a permanent, not a player
    CHECK(cast_and_resolve(f.b, 0, first, {{1, land}}));
    CHECK(f.b.players[1].battlefield.empty() && in_zone(f.b.players[1].graveyard, "Forest"));
    const int bear = f.field(1, "Grizzly Bear");
    const int second = f.hand(0, "Vindicate");
    f.b.players[0].mana.white = f.b.players[0].mana.black = 1;
    f.b.players[0].mana.green = 1;
    CHECK(cast_and_resolve(f.b, 0, second, {{1, bear}}));
    CHECK(f.b.players[1].battlefield.empty() && in_zone(f.b.players[1].graveyard, "Grizzly Bear"));
}
}

void run_cube_card_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards\n";
    test_ancestral_recall(deck, all);
    test_counterspell(deck, all);
    test_nights_whisper(deck, all);
    test_flametongue_kavu(deck, all);
    test_lightning_bolt(deck, all);
    test_flame_slash(deck, all);
    test_pyrite_spellbomb(deck, all);
    test_fixed_mana_sources(deck, all);
    test_ability_costs_match_oracle(all);
    test_actions_use_object_ids(deck, all);
    test_expedition_map(deck, all);
    test_soul_guide_lantern(deck, all);
    test_mind_stone(deck, all);
    test_baleful_strix(deck, all);
    test_vindicate(deck, all);
}
