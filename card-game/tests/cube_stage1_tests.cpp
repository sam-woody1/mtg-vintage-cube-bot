// Behaviour tests for the Stage 1 cube cards: mana abilities with choices, life costs,
// activation conditions, enters-tapped rules, fetch lands and mana-producing spells.
#include "game_actions.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "test_support.h"

#include <set>

const std::vector<std::string> cube_stage1_cards_with_tests = {
    "Tundra", "Underground Sea", "Badlands", "Taiga", "Savannah", "Scrubland", "Volcanic Island", "Bayou",
    "Plateau", "Tropical Island", "Hallowed Fountain", "Watery Grave", "Blood Crypt", "Stomping Ground",
    "Temple Garden", "Godless Shrine", "Steam Vents", "Overgrown Tomb", "Sacred Foundry", "Breeding Pool",
    "Talisman of Conviction", "Talisman of Creativity", "Talisman of Curiosity", "Talisman of Dominance",
    "Talisman of Indulgence", "Talisman of Progress", "Horizon Canopy", "Silent Clearing", "Fiery Islet",
    "Nurturing Peatland", "Sunbaked Canyon", "Waterlogged Grove", "Mana Confluence", "Birds of Paradise",
    "Black Lotus", "Lotus Petal", "Blazemire Verge", "Thornspire Verge", "Bleachbone Verge", "Sunbillow Verge",
    "Gleaming Bastion", "Hidden Lair", "Dark Fortress", "Training Compound", "Gathering Place", "Ancient Tomb",
    "Library of Alexandria", "Simian Spirit Guide", "Elvish Spirit Guide", "Seachrome Coast", "Darkslick Shores",
    "Blackcleave Cliffs", "Copperline Gorge", "Razorverge Thicket", "Concealed Courtyard", "Spirebluff Canal",
    "Blooming Marsh", "Inspiring Vantage", "Botanical Sanctum", "Starting Town", "Arid Mesa", "Bloodstained Mire",
    "Flooded Strand", "Marsh Flats", "Misty Rainforest", "Polluted Delta", "Prismatic Vista", "Scalding Tarn",
    "Verdant Catacombs", "Windswept Heath", "Wooded Foothills", "Dark Ritual",
};

namespace {
// "WU" -> one mana_cost per color: {W}, {U}.
mana_cost colors(const std::string& symbols, int each = 1) {
    mana_cost result;
    for (char symbol : symbols) {
        switch (symbol) {
            case 'W': result.w_cost += each; break;
            case 'U': result.u_cost += each; break;
            case 'B': result.b_cost += each; break;
            case 'R': result.r_cost += each; break;
            case 'G': result.g_cost += each; break;
            case 'C': result.colorless_cost += each; break;
        }
    }
    return result;
}

bool pool_is(const mana_pool& pool, const mana_cost& expected) {
    return pool.white == expected.w_cost && pool.blue == expected.u_cost && pool.black == expected.b_cost &&
           pool.red == expected.r_cost && pool.green == expected.g_cost && pool.colorless == expected.colorless_cost;
}

struct stage1_fixture {
    Battle b;
    const std::vector<card>& all;
    stage1_fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    int hand(int player, const std::string& name) { return put_in_hand(b, player, get(name)); }
    const permanent* object(int id) { return find_permanent(b, id); }
    std::vector<mana_ability> abilities(int id) { return mana_abilities_of(b, *object(id)); }
    // Activates and checks that exactly `expected` was added to an empty pool.
    bool produces(int id, int ability, int option, const mana_cost& expected) {
        b.players[0].mana = {};
        if (!activate_mana_ability(b, 0, id, ability, option)) return false;
        const bool exact = pool_is(b.players[0].mana, expected);
        b.players[0].mana = {};
        return exact;
    }
    void untap(int id) { find_permanent(b, id)->tapped = false; }
};

void report(bool ok, const std::string& name, const char* what) {
    if (!ok) std::cout << "  " << name << ": " << what << "\n";
    CHECK(ok);
}

// The ability's two options make exactly the two colors in `pair` (in either order), one mana
// each, and the ability is spent until the source untaps.
void check_two_colors(stage1_fixture& f, const std::string& name, int id, int ability, const std::string& pair) {
    const bool first_is_first = f.produces(id, ability, 0, colors(pair.substr(0, 1)));
    f.untap(id);
    const auto expected_first = first_is_first ? pair.substr(0, 1) : pair.substr(1, 1);
    const auto expected_second = first_is_first ? pair.substr(1, 1) : pair.substr(0, 1);
    if (!first_is_first) report(f.produces(id, ability, 0, colors(expected_first)), name, "first option");
    else ++passed;
    f.untap(id);
    report(f.produces(id, ability, 1, colors(expected_second)), name, "second option");
    report(!activate_mana_ability(f.b, 0, id, ability, 0), name, "taps as a cost");
    f.untap(id);
    report(!activate_mana_ability(f.b, 0, id, ability, 2), name, "no third option");
}

void test_dual_lands(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> duals[] = {
        {"Tundra", "WU"}, {"Underground Sea", "UB"}, {"Badlands", "BR"}, {"Taiga", "RG"}, {"Savannah", "GW"},
        {"Scrubland", "WB"}, {"Volcanic Island", "UR"}, {"Bayou", "BG"}, {"Plateau", "RW"}, {"Tropical Island", "GU"},
    };
    for (const auto& [name, pair] : duals) {
        stage1_fixture f(deck, all);
        const int id = f.field(0, name);
        const auto abilities = f.abilities(id);
        report(abilities.size() == 1 && abilities.front().index == 0 && abilities.front().options.size() == 2,
               name, "one built-in ability with two options");
        report(!tap_for_mana(f.b, 0, 0), name, "an ambiguous ability needs a choice");
        check_two_colors(f, name, id, 0, pair);
    }
}

void test_shock_lands(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> shocks[] = {
        {"Hallowed Fountain", "WU"}, {"Watery Grave", "UB"}, {"Blood Crypt", "BR"}, {"Stomping Ground", "RG"},
        {"Temple Garden", "GW"}, {"Godless Shrine", "WB"}, {"Steam Vents", "UR"}, {"Overgrown Tomb", "BG"},
        {"Sacred Foundry", "RW"}, {"Breeding Pool", "GU"},
    };
    for (const auto& [name, pair] : shocks) {
        for (int pay = 0; pay < 2; ++pay) {
            stage1_fixture f(deck, all);
            const int index = f.hand(0, name);
            CHECK(play_card(f.b, 0, index));
            const auto choice = zone_choice_for(f.b, 0);
            report(choice && choice->kind == zone_choice_kind::pay_life && choice->life_cost == 2, name, "offers 2 life");
            if (!choice) continue;
            CHECK(choose_zone_replacement(f.b, 0, choice->id, pay));
            const auto& field = f.b.players[0].battlefield;
            report(field.size() == 1 && field.front().tapped == (pay == 0), name, "tapped only when life isn't paid");
            report(f.b.players[0].life == (pay ? 18 : 20), name, "life paid");
            if (field.empty()) continue;
            const int id = field.front().id;
            f.untap(id);
            check_two_colors(f, name, id, 0, pair);
        }
    }
}

void test_talismans(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> talismans[] = {
        {"Talisman of Conviction", "RW"}, {"Talisman of Creativity", "UR"}, {"Talisman of Curiosity", "GU"},
        {"Talisman of Dominance", "UB"}, {"Talisman of Indulgence", "BR"}, {"Talisman of Progress", "WU"},
    };
    for (const auto& [name, pair] : talismans) {
        stage1_fixture f(deck, all);
        const int id = f.field(0, name);
        report(f.produces(id, 0, 0, colors("C")) && f.b.players[0].life == 20, name, "{C} without damage");
        f.untap(id);
        check_two_colors(f, name, id, 1, pair);
        report(f.b.players[0].life == 18, name, "1 damage per colored activation");
    }
}

void test_horizon_lands(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> lands[] = {
        {"Horizon Canopy", "GW"}, {"Silent Clearing", "WB"}, {"Fiery Islet", "UR"},
        {"Nurturing Peatland", "BG"}, {"Sunbaked Canyon", "RW"}, {"Waterlogged Grove", "GU"},
    };
    for (const auto& [name, pair] : lands) {
        stage1_fixture f(deck, all);
        const int id = f.field(0, name);
        report(!tap_for_mana(f.b, 0, 0), name, "no free mana ability");
        check_two_colors(f, name, id, 1, pair);
        report(f.b.players[0].life == 18, name, "1 life per activation");
        f.untap(id);
        const auto hand = f.b.players[0].hand.size();
        report(!activate_ability(f.b, 0, id, 1), name, "draw costs {1}");
        f.b.players[0].mana.green = 1;
        CHECK(activate_ability(f.b, 0, id, 1) && pass_pair(f.b));
        report(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].battlefield.empty(), name, "sacrifice to draw");
    }
}

void test_any_color_sources(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string five = "WUBRG";
    {
        stage1_fixture f(deck, all);
        const int id = f.field(0, "Mana Confluence");
        for (int option = 0; option < 5; ++option) {
            report(f.produces(id, 1, option, colors(five.substr(option, 1))), "Mana Confluence", "any color");
            f.untap(id);
        }
        CHECK(f.b.players[0].life == 15);
        f.b.players[0].life = 1;   // Paying your last life is allowed, and then you lose.
        CHECK(activate_mana_ability(f.b, 0, id, 1, 0));
        CHECK(f.b.step == turn_step::game_over && f.b.winner == 1);
    }
    {
        stage1_fixture f(deck, all);
        const int id = f.field(0, "Birds of Paradise");
        CHECK(f.get("Birds of Paradise").has_keyword(keyword::flying));
        find_permanent(f.b, id)->summoning_sick = true;
        CHECK(!activate_mana_ability(f.b, 0, id, 1, 0));
        find_permanent(f.b, id)->summoning_sick = false;
        for (int option = 0; option < 5; ++option) {
            report(f.produces(id, 1, option, colors(five.substr(option, 1))), "Birds of Paradise", "any color");
            f.untap(id);
        }
    }
    for (int option = 0; option < 5; ++option) {
        stage1_fixture f(deck, all);
        const int lotus = f.hand(0, "Black Lotus");
        CHECK(cast_and_resolve(f.b, 0, lotus));   // {0}
        const int id = f.b.players[0].battlefield.back().id;
        report(f.produces(id, 1, option, colors(five.substr(option, 1), 3)), "Black Lotus", "three of one color");
        CHECK(f.b.players[0].battlefield.empty() && f.b.players[0].graveyard.back().source.card_name == "Black Lotus");
        const int petal = f.field(0, "Lotus Petal");
        report(f.produces(petal, 1, option, colors(five.substr(option, 1))), "Lotus Petal", "one of any color");
        CHECK(f.b.players[0].battlefield.empty() && !activate_mana_ability(f.b, 0, petal, 1, option));
    }
}

void test_verges(const std::vector<card>& deck, const std::vector<card>& all) {
    // name, unconditional color, conditional color, a land that enables it, one that doesn't
    const struct { const char* name; const char* free; const char* conditional; const char* enabler; const char* other; } verges[] = {
        {"Blazemire Verge", "B", "R", "Mountain", "Forest"},
        {"Thornspire Verge", "R", "G", "Forest", "Sablemere Hollow"},
        {"Bleachbone Verge", "B", "W", "Sablemere Hollow", "Mountain"},
        {"Sunbillow Verge", "W", "R", "Tundra", "Forest"},   // Tundra is a Plains
    };
    for (const auto& verge : verges) {
        stage1_fixture f(deck, all);
        const int id = f.field(0, verge.name);
        report(f.produces(id, 0, 0, colors(verge.free)), verge.name, "unconditional color");
        f.untap(id);
        f.field(0, verge.other);
        report(!activate_mana_ability(f.b, 0, id, 1, 0), verge.name, "conditional color needs the land type");
        f.field(0, verge.enabler);
        report(f.produces(id, 1, 0, colors(verge.conditional)), verge.name, "conditional color");
    }
}

void test_basic_land_conditions(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> lands[] = {
        {"Gleaming Bastion", "WU"}, {"Hidden Lair", "UB"}, {"Dark Fortress", "BR"},
        {"Training Compound", "RG"}, {"Gathering Place", "GW"},
    };
    for (const auto& [name, pair] : lands) {
        {
            stage1_fixture f(deck, all);
            const int id = f.field(0, name);   // already on the battlefield: it didn't enter this turn
            find_permanent(f.b, id)->entered_turn = 0;
            report(f.produces(id, 0, 0, colors("C")), name, "{C}");
            f.untap(id);
            f.field(0, "Tundra");   // a nonbasic land doesn't help
            report(!activate_mana_ability(f.b, 0, id, 1, 0), name, "needs a basic land or to have just entered");
            f.field(0, "Forest");
            check_two_colors(f, name, id, 1, pair);
        }
        {
            stage1_fixture f(deck, all);
            CHECK(play_card(f.b, 0, f.hand(0, name)));
            const int id = f.b.players[0].battlefield.back().id;
            report(f.produces(id, 1, 1, colors(std::string(1, pair[1]))), name, "works the turn it enters");
        }
    }
}

void test_ancient_tomb_and_library(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        stage1_fixture f(deck, all);
        const int id = f.field(0, "Ancient Tomb");
        CHECK(!tap_for_mana(f.b, 0, 0));
        CHECK(f.produces(id, 1, 0, colors("CC")) && f.b.players[0].life == 18);
    }
    stage1_fixture f(deck, all);
    const int id = f.field(0, "Library of Alexandria");
    auto& hand = f.b.players[0].hand;
    CHECK(hand.size() == 7);
    CHECK(tap_for_mana(f.b, 0, 0) && pool_is(f.b.players[0].mana, colors("C")));
    CHECK(!activate_ability(f.b, 0, id, 1));   // tapped
    f.untap(id);
    const auto spare = hand.back();
    hand.pop_back();
    CHECK(!activate_ability(f.b, 0, id, 1));   // six cards
    hand.push_back(spare);
    CHECK(activate_ability(f.b, 0, id, 1) && pass_pair(f.b) && hand.size() == 8);
}

void test_spirit_guides(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> guides[] = {{"Simian Spirit Guide", "R"}, {"Elvish Spirit Guide", "G"}};
    for (const auto& [name, color] : guides) {
        stage1_fixture f(deck, all);
        const int on_field = f.field(0, name);
        report(!activate_mana_ability(f.b, 0, on_field, 1, 0), name, "not from the battlefield");
        const int index = f.hand(0, name);
        const int id = f.b.players[0].hand[index].id;
        report(!activate_mana_ability(f.b, 1, id, 1, 0), name, "only its owner, with priority");
        report(f.produces(id, 1, 0, colors(color)), name, "adds its color");
        report(f.b.exile.size() == 1 && f.b.exile.back().source.card_name == name, name, "exiled as the cost");
        // A legal game action, with the same result.
        const int second = f.b.players[0].hand[f.hand(0, name)].id;
        CHECK(is_legal_game_action(f.b, {0, mana_action{second, 1, 0}}));
        CHECK(apply_game_action(f.b, {0, mana_action{second, 1, 0}}) && pool_is(f.b.players[0].mana, colors(color)));
    }
}

void test_fast_lands(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::pair<const char*, const char*> lands[] = {
        {"Seachrome Coast", "WU"}, {"Darkslick Shores", "UB"}, {"Blackcleave Cliffs", "BR"}, {"Copperline Gorge", "RG"},
        {"Razorverge Thicket", "GW"}, {"Concealed Courtyard", "WB"}, {"Spirebluff Canal", "UR"},
        {"Blooming Marsh", "BG"}, {"Inspiring Vantage", "RW"}, {"Botanical Sanctum", "GU"},
    };
    for (const auto& [name, pair] : lands) {
        for (int others = 2; others <= 3; ++others) {
            stage1_fixture f(deck, all);
            for (int i = 0; i < others; ++i) f.field(0, "Forest");
            f.field(0, "Grizzly Bear");   // not a land
            CHECK(play_card(f.b, 0, f.hand(0, name)));
            const auto& entered = f.b.players[0].battlefield.back();
            report(entered.source.card_name == name && entered.tapped == (others == 3), name, "tapped with three other lands");
            if (others == 2) check_two_colors(f, name, entered.id, 1, pair);
        }
    }
}

void test_starting_town(const std::vector<card>& deck, const std::vector<card>& all) {
    {
        stage1_fixture f(deck, all);
        CHECK(f.b.players[0].turns_started == 1);
        CHECK(play_card(f.b, 0, f.hand(0, "Starting Town")));
        const int id = f.b.players[0].battlefield.back().id;
        CHECK(!f.b.players[0].battlefield.back().tapped);
        CHECK(f.produces(id, 0, 0, colors("C")));
        f.untap(id);
        CHECK(f.produces(id, 1, 3, colors("R")) && f.b.players[0].life == 19);
    }
    {
        stage1_fixture f(deck, all);
        f.b.players[0].turns_started = 4;
        CHECK(play_card(f.b, 0, f.hand(0, "Starting Town")));
        CHECK(f.b.players[0].battlefield.back().tapped);
    }
    {
        // Entering on another player's turn: it isn't "your" turn.
        stage1_fixture f(deck, all);
        const int index = f.hand(1, "Starting Town");
        CHECK(engine_detail::move_card(f.b, f.b.players[1].hand[index].id, {zone::battlefield}));
        CHECK(f.b.players[1].battlefield.back().tapped);
    }
}

void test_fetch_lands(const std::vector<card>& deck, const std::vector<card>& all) {
    const struct { const char* name; const char* first; const char* second; const char* found; const char* missed; } fetches[] = {
        {"Arid Mesa", "Mountain", "Plains", "Plateau", "Bayou"},
        {"Bloodstained Mire", "Swamp", "Mountain", "Badlands", "Savannah"},
        {"Flooded Strand", "Plains", "Island", "Tundra", "Bayou"},
        {"Marsh Flats", "Plains", "Swamp", "Scrubland", "Taiga"},
        {"Misty Rainforest", "Forest", "Island", "Tropical Island", "Badlands"},
        {"Polluted Delta", "Island", "Swamp", "Underground Sea", "Taiga"},
        {"Scalding Tarn", "Island", "Mountain", "Volcanic Island", "Savannah"},
        {"Verdant Catacombs", "Swamp", "Forest", "Bayou", "Plateau"},
        {"Windswept Heath", "Forest", "Plains", "Savannah", "Underground Sea"},
        {"Wooded Foothills", "Mountain", "Forest", "Taiga", "Scrubland"},
        {"Prismatic Vista", nullptr, nullptr, "Forest", "Tundra"},
    };
    const char* stocked[] = {"Tundra", "Underground Sea", "Badlands", "Taiga", "Savannah", "Scrubland",
                             "Volcanic Island", "Bayou", "Plateau", "Tropical Island"};
    for (const auto& fetch : fetches) {
        const std::string name = fetch.name;
        stage1_fixture f(deck, all);
        auto& library = f.b.players[0].library;
        for (const char* land : stocked)
            library.push_back(engine_detail::make_card_instance(f.b, 0, f.get(land)));
        const int id = f.field(0, fetch.name);
        CHECK(!tap_for_mana(f.b, 0, 0));
        CHECK(activate_ability(f.b, 0, id, 1));
        report(f.b.players[0].life == 19 && f.b.players[0].battlefield.empty(), name, "pay 1 life and sacrifice");
        CHECK(pass_pair(f.b) && library_search_player(f.b) == 0);
        const auto view = library_search_for(f.b, 0);
        if (!view) continue;
        std::set<std::string> offered;
        for (const auto& option : view->options) offered.insert(option.name);
        // Count matching cards independently of the search implementation.
        std::size_t matching = 0;
        for (const auto& object : library) {
            const auto& source = object.source;
            const bool fits = fetch.first ? source.has_subtype(fetch.first) || source.has_subtype(fetch.second)
                                          : source.has_type(card_type::land) && source.has_supertype(card_supertype::basic);
            if (fits) ++matching;
        }
        report(view->options.size() == matching && matching > 0, name, "offers exactly the matching cards");
        report(offered.count(fetch.found) == 1 && offered.count(fetch.missed) == 0, name, "subtype filter");
        report(offered.count("Grizzly Bear") == 0 && offered.count("Lightning Bolt") == 0, name, "lands only");
        int chosen = 0;
        for (const auto& option : view->options)
            if (option.name == fetch.found) chosen = option.object_id;
        CHECK(choose_library_card(f.b, 0, view->request_id, chosen));
        const auto& field = f.b.players[0].battlefield;
        report(field.size() == 1 && field.front().source.card_name == fetch.found && !field.front().tapped,
               name, "puts it onto the battlefield untapped");
    }
}

void test_dark_ritual(const std::vector<card>& deck, const std::vector<card>& all) {
    stage1_fixture f(deck, all);
    const int ritual = f.hand(0, "Dark Ritual");
    CHECK(!play_card(f.b, 0, ritual));
    f.b.players[0].mana.black = 1;
    CHECK(play_card(f.b, 0, ritual));
    CHECK(f.b.players[0].mana.total() == 0);   // the mana arrives on resolution
    CHECK(pass_pair(f.b) && pool_is(f.b.players[0].mana, colors("BBB")));
    // The mana pays for a spell, and empties when the step ends.
    const int whisper = f.hand(0, "Night's Whisper");
    CHECK(cast_and_resolve(f.b, 0, whisper) && f.b.players[0].mana.black == 1);
    advance_to(f.b, turn_step::begin_combat);
    CHECK(f.b.players[0].mana.total() == 0);
}
}

void run_cube_stage1_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: mana and costs\n";
    test_dual_lands(deck, all);
    test_shock_lands(deck, all);
    test_talismans(deck, all);
    test_horizon_lands(deck, all);
    test_any_color_sources(deck, all);
    test_verges(deck, all);
    test_basic_land_conditions(deck, all);
    test_ancient_tomb_and_library(deck, all);
    test_spirit_guides(deck, all);
    test_fast_lands(deck, all);
    test_starting_town(deck, all);
    test_fetch_lands(deck, all);
    test_dark_ritual(deck, all);
}
