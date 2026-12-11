// Behaviour tests for the implemented cube cards (cube_cards.sql + cube_abilities.sql).
// Every card in cube_implemented.txt must appear in cube_cards_with_tests and have a scenario here;
// cube_catalog_tests checks that list against the cards linked in the database.
#include "abilities.h"
#include "library_search.h"
#include "test_support.h"

const std::vector<std::string> cube_cards_with_tests = {
    "Ancestral Recall", "Counterspell", "Night's Whisper", "Flametongue Kavu", "Lightning Bolt",
    "Flame Slash", "Pyrite Spellbomb", "Avacyn's Pilgrim", "Elvish Mystic", "Llanowar Elves",
    "Mox Emerald", "Mox Jet", "Mox Pearl", "Mox Ruby", "Mox Sapphire", "Expedition Map", "Sol Ring",
    "Soul-Guide Lantern", "Mind Stone", "Baleful Strix", "Vindicate",
};

namespace {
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
        return object.source.card_name == name;
    });
}

bool on_battlefield(const Player& player, const std::string& name) {
    return std::any_of(player.battlefield.begin(), player.battlefield.end(), [&](const permanent& object) {
        return object.source.card_name == name;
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
    CHECK(f.b.players[0].hand[index].source.card_name == "Flame Slash");
    CHECK(cast_and_resolve(f.b, 0, index, {{1, bear}}));
    CHECK(f.b.players[1].battlefield.empty() && f.b.players[1].life == 17);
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
    const auto& found = f.b.players[0].hand.back().source;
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
    test_expedition_map(deck, all);
    test_soul_guide_lantern(deck, all);
    test_mind_stone(deck, all);
    test_baleful_strix(deck, all);
    test_vindicate(deck, all);
}
