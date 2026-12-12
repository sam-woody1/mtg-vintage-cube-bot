// Behaviour tests for the Stage 2 cube cards. Target filters: Strip Mine, Wasteland, Cut Down,
// Exorcise, Stern Scolding, Unearth, Haywire Mite and Auriok Salvagers. Firebolt needed only
// flashback, which graveyard casting already supported.
#include "abilities.h"
#include "effects.h"
#include "test_support.h"

const std::vector<std::string> cube_stage2_cards_with_tests = {
    "Strip Mine", "Wasteland", "Cut Down", "Exorcise", "Stern Scolding", "Unearth", "Haywire Mite",
    "Auriok Salvagers", "Firebolt",
};

namespace {
struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    target field(int player, const std::string& name) { return {player, put_on_battlefield(b, player, get(name))}; }
    int id(const target& t) const { return b.players[t.player_index].battlefield[t.permanent_index].id; }
    int hand(int player, const std::string& name) { return put_in_hand(b, player, get(name)); }
    int graveyard(int player, const std::string& name) {
        const int index = hand(player, name);
        const auto moved = engine_detail::move_card(b, b.players[player].hand[index].id, {zone::graveyard});
        if (!moved) throw std::runtime_error("test setup: could not put " + name + " in a graveyard");
        return *moved;
    }
    bool in(const std::vector<card_instance>& objects, const std::string& name) const {
        return std::any_of(objects.begin(), objects.end(), [&](const auto& object) {
            return object.source->card_name == name;
        });
    }
    bool on_battlefield(int player, const std::string& name) const {
        const auto& field = b.players[player].battlefield;
        return std::any_of(field.begin(), field.end(), [&](const auto& object) { return object.source->card_name == name; });
    }
};


// Strip Mine destroys any land; Wasteland only a nonbasic one. Both tap for {C}.
void test_land_destruction(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool any_land : {true, false}) {
        const std::string name = any_land ? "Strip Mine" : "Wasteland";
        fixture f(deck, all);
        const target source = f.field(0, name);
        CHECK(tap_for_mana(f.b, 0, source.permanent_index) && f.b.players[0].mana.colorless == 1);
        f.b.players[0].battlefield[source.permanent_index].tapped = false;

        const target basic = f.field(1, "Mountain");
        const target nonbasic = f.field(1, "Cinderbank Road");
        const target creature = f.field(1, "Grizzly Bear");
        const int source_id = f.id(source);
        report(!activate_ability(f.b, 0, source_id, 1, {creature}), name, "only lands are legal targets");
        report(activate_ability(f.b, 0, source_id, 1, {basic}) == any_land, name, "basic land target");
        if (!any_land) CHECK(activate_ability(f.b, 0, source_id, 1, {nonbasic}));
        resolve_pending(f.b);
        report(f.in(f.b.players[0].graveyard, name) && !find_permanent(f.b, source_id), name, "is sacrificed");
        report(f.on_battlefield(1, "Mountain") != any_land, name, "destroys the basic only if it may");
        report(f.on_battlefield(1, "Cinderbank Road") == any_land, name, "destroys the nonbasic");
        CHECK(f.on_battlefield(1, "Grizzly Bear"));
    }
}

void test_cut_down(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const target charger = f.field(1, "Tusked Charger");   // 5/4
    const target boar = f.field(1, "Raging Boar");         // 3/2: exactly 5
    const target brute = f.field(1, "Venomhide Brute");    // 3/3: one too many
    const int index = f.hand(0, "Cut Down");
    f.b.players[0].mana.black = 1;
    CHECK(!play_card(f.b, 0, index, {charger}));
    CHECK(!play_card(f.b, 0, index, {brute}));
    CHECK(!play_card(f.b, 0, index, {{1, -1}}));
    CHECK(cast_and_resolve(f.b, 0, index, {boar}));
    CHECK(!f.on_battlefield(1, "Raging Boar") && f.on_battlefield(1, "Tusked Charger"));
    CHECK(f.in(f.b.players[1].graveyard, "Raging Boar"));
}

void test_exorcise(const std::vector<card>& deck, const std::vector<card>& all) {
    struct exorcise_case { const char* name; bool legal; };
    for (const auto& [name, legal] : {exorcise_case{"Ruin Ledger", true}, exorcise_case{"Tusked Charger", true},
                                      exorcise_case{"Quiet Lantern Ward", true},
                                      exorcise_case{"Grizzly Bear", false},
                                      exorcise_case{"Raging Boar", false}, exorcise_case{"Cinderbank Road", false}}) {
        fixture f(deck, all);
        const target object = f.field(1, name);
        const int index = f.hand(0, "Exorcise");
        f.b.players[0].mana.white = 1;
        f.b.players[0].mana.colorless = 1;
        const bool cast = cast_and_resolve(f.b, 0, index, {object});
        report(cast == legal, name, "Exorcise legality");
        if (legal) report(!f.on_battlefield(1, name) && f.in(f.b.exile, name), name, "is exiled");
    }
}

void test_stern_scolding(const std::vector<card>& deck, const std::vector<card>& all) {
    struct scold_case { const char* creature; bool legal; };
    for (const auto& [creature, legal] : {scold_case{"Silt Compass", true}, scold_case{"Raging Boar", true},
                                          scold_case{"Tusked Charger", false}, scold_case{"Divination", false}}) {
        fixture f(deck, all);
        const int index = f.hand(0, creature);
        f.b.players[0].mana.colorless = 10;
        f.b.players[0].mana.green = f.b.players[0].mana.red = 2;
        f.b.players[0].mana.blue = 1;
        CHECK(play_card(f.b, 0, index));
        const int stack_id = f.b.priority.stack.back().id;
        CHECK(pass_priority(f.b, 0));
        const int scolding = f.hand(1, "Stern Scolding");
        f.b.players[1].mana.blue = 1;
        const bool cast = play_card(f.b, 1, scolding, {{-1, -1, stack_id}});
        report(cast == legal, creature, "Stern Scolding legality");
        if (!cast) continue;
        resolve_pending(f.b);
        report(f.in(f.b.players[0].graveyard, creature) && !f.on_battlefield(0, creature), creature, "is countered");
    }
}

void test_unearth(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int boar = f.graveyard(0, "Raging Boar");          // mana value 3
    const int charger = f.graveyard(0, "Tusked Charger");    // mana value 5
    const int brute = f.graveyard(0, "Venomhide Brute");     // mana value 4, just over the limit
    const int theirs = f.graveyard(1, "Grizzly Bear");
    const int spell = f.graveyard(0, "Divination");
    const int index = f.hand(0, "Unearth");
    f.b.players[0].mana.black = 1;
    CHECK(!play_card(f.b, 0, index, {{-1, -1, 0, charger}}));
    CHECK(!play_card(f.b, 0, index, {{-1, -1, 0, brute}}));
    CHECK(!play_card(f.b, 0, index, {{-1, -1, 0, theirs}}));
    CHECK(!play_card(f.b, 0, index, {{-1, -1, 0, spell}}));
    CHECK(cast_and_resolve(f.b, 0, index, {{-1, -1, 0, boar}}));
    CHECK(f.on_battlefield(0, "Raging Boar") && f.in(f.b.players[0].graveyard, "Unearth"));

    // Cycling {2}: discard it from hand to draw a card.
    const int cycled = f.hand(0, "Unearth");
    const int card_id = f.b.players[0].hand[cycled].id;
    const auto hand_size = f.b.players[0].hand.size();
    CHECK(!activate_ability(f.b, 0, card_id, 1));
    f.b.players[0].mana.colorless = 2;
    CHECK(activate_ability(f.b, 0, card_id, 1));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == hand_size && f.b.players[0].mana.total() == 0);
}

void test_haywire_mite(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const target mite = f.field(0, "Haywire Mite");
    const target artifact = f.field(1, "Ruin Ledger");
    const target creature = f.field(1, "Grizzly Bear");
    const int mite_id = f.id(mite);
    f.b.players[0].mana.green = 1;
    CHECK(!activate_ability(f.b, 0, mite_id, 1, {creature}));
    CHECK(!activate_ability(f.b, 0, mite_id, 1, {mite}));   // an artifact creature is not noncreature
    CHECK(activate_ability(f.b, 0, mite_id, 1, {artifact}));
    CHECK(!find_permanent(f.b, mite_id) && f.in(f.b.players[0].graveyard, "Haywire Mite"));
    const int life = f.b.players[0].life;
    resolve_pending(f.b);
    CHECK(f.b.players[0].life == life + 2);   // the dies trigger
    CHECK(f.in(f.b.exile, "Ruin Ledger") && f.on_battlefield(1, "Grizzly Bear"));
}

void test_auriok_salvagers(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int salvagers = f.id(f.field(0, "Auriok Salvagers"));
    const int cheap = f.graveyard(0, "Ruin Ledger");          // {1}
    const int costly = f.graveyard(0, "Echo Reservoir");      // {3}
    const int two = f.graveyard(0, "Mind Stone");             // {2}, just over the limit
    const int theirs = f.graveyard(1, "Ruin Ledger");
    f.b.players[0].mana.white = 2;
    f.b.players[0].mana.colorless = 2;
    CHECK(!activate_ability(f.b, 0, salvagers, 1, {{-1, -1, 0, costly}}));
    CHECK(!activate_ability(f.b, 0, salvagers, 1, {{-1, -1, 0, two}}));
    CHECK(!activate_ability(f.b, 0, salvagers, 1, {{-1, -1, 0, theirs}}));
    CHECK(activate_ability(f.b, 0, salvagers, 1, {{-1, -1, 0, cheap}}));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.back().source->card_name == "Ruin Ledger");
    CHECK(f.b.players[0].mana.white == 1 && f.b.players[0].mana.colorless == 1);
    CHECK(f.in(f.b.players[1].graveyard, "Ruin Ledger") && f.in(f.b.players[0].graveyard, "Echo Reservoir"));
}

void test_firebolt(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int index = f.hand(0, "Firebolt");
    f.b.players[0].mana.red = 1;
    CHECK(cast_and_resolve(f.b, 0, index, {{1, -1}}));
    CHECK(f.b.players[1].life == 18 && f.in(f.b.players[0].graveyard, "Firebolt"));
    const int bolt = f.b.players[0].graveyard.back().id;

    f.b.players[0].mana.red = 1;
    f.b.players[0].mana.colorless = 3;
    CHECK(!cast_from_graveyard(f.b, 0, bolt, {{1, -1}}));     // flashback costs {4}{R}
    f.b.players[0].mana.colorless = 4;
    const target bear = f.field(1, "Grizzly Bear");
    const int bear_id = f.id(bear);
    CHECK(cast_from_graveyard(f.b, 0, bolt, {bear}));
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, bear_id) && f.in(f.b.exile, "Firebolt") && !f.in(f.b.players[0].graveyard, "Firebolt"));

    // A sorcery: no flashback while a spell is on the stack.
    fixture g(deck, all);
    const int gy = g.graveyard(0, "Firebolt");
    const int divination = g.hand(0, "Divination");
    g.b.players[0].mana.blue = 1;
    g.b.players[0].mana.colorless = 2;
    CHECK(play_card(g.b, 0, divination));
    g.b.players[0].mana.red = 1;
    g.b.players[0].mana.colorless = 4;
    CHECK(!cast_from_graveyard(g.b, 0, gy, {{1, -1}}));
}
}

void run_cube_stage2_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube Stage 2 cards\n";
    test_land_destruction(deck, all);
    test_cut_down(deck, all);
    test_exorcise(deck, all);
    test_stern_scolding(deck, all);
    test_unearth(deck, all);
    test_haywire_mite(deck, all);
    test_auriok_salvagers(deck, all);
    test_firebolt(deck, all);
}
