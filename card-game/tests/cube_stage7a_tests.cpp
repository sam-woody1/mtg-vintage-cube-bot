// Behaviour tests for the Stage 7 part 1 (batch a) cube cards: Containment Priest, Deathrite
// Shaman, Path to Exile and Cogwork Librarian.
#include "continuous_effects.h"
#include "effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "library_search.h"
#include "optional_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7a_cards_with_tests = {"Containment Priest", "Deathrite Shaman",
                                                                "Path to Exile", "Cogwork Librarian"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

target card_in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    bool in_graveyard(int who, int id) const {
        const auto& zone = b.players[who].graveyard;
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.id == id; });
    }
};

void test_containment_priest(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Containment Priest";
    {   // Flash: cast in response to a spell, which a creature without flash can't be.
        fixture f(deck, all);
        report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "a spell on the stack");
        report(f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) == 0, name, "no flash: the Bear waits");
        report(f.start(0, name, pool_of(1, 0, 0, 0, 0, 1)) > 0, name, "flash: cast for {1}{W} in response");
        resolve_pending(f.b);
        const int priest = f.first(0, name);
        report(priest > 0 && f.power(priest) == 2 && f.toughness(priest) == 2, name, "a 2/2 that was cast enters");
        report(priest > 0 && current_has_keyword(f.b, *find_permanent(f.b, priest), keyword::flash), name, "has flash");
    }
    {   // A creature put onto the battlefield without being cast is exiled instead, whoever's it is.
        fixture f(deck, all);
        f.field(1, name);
        const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        report(f.cast("Reanimate", pool_of(0, 0, 1, 0, 0, 0), {card_in_graveyard(bear)}), name, "Reanimate resolves");
        report(!f.first(0, "Grizzly Bear") && !f.first(1, "Grizzly Bear") &&
               f.in_zone(f.b.exile, "Grizzly Bear") && !f.in_zone(f.b.players[1].graveyard, "Grizzly Bear"),
               name, "the reanimated creature is exiled instead");
        // A cast creature still enters.
        report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) && f.first(0, "Grizzly Bear") > 0, name,
               "a cast creature enters");
        // Tokens aren't affected.
        engine_detail::create_tokens(f.b, 0, card_ref(f.get("Cat Warrior")), 1);
        report(f.first(0, "Cat Warrior") > 0, name, "a creature token enters");
    }
    {   // A noncreature card put onto the battlefield enters normally.
        fixture f(deck, all);
        f.field(0, name);
        const int ring = add_to_graveyard(f.b, 0, f.get("Sol Ring"));
        report(engine_detail::request_card_move(f.b, ring, {zone::battlefield, 0}) && f.first(0, "Sol Ring") > 0, name,
               "a noncreature permanent enters");
    }
    {   // Without the Priest the same creature returns.
        fixture f(deck, all);
        const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        report(f.cast("Reanimate", pool_of(0, 0, 1, 0, 0, 0), {card_in_graveyard(bear)}) &&
               f.first(0, "Grizzly Bear") > 0, name, "control: Reanimate works without the Priest");
    }
}

void test_deathrite_shaman(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Deathrite Shaman";
    for (const bool green : {false, true}) {   // {B/G}: either color pays
        fixture f(deck, all);
        report(f.cast(name, green ? pool_of(0, 0, 0, 0, 1, 0) : pool_of(0, 0, 1, 0, 0, 0)), name,
               green ? "cast for {G}" : "cast for {B}");
        const int shaman = f.first(0, name);
        report(shaman > 0 && f.power(shaman) == 1 && f.toughness(shaman) == 2, name, "a 1/2");
        const int land = add_to_graveyard(f.b, 1, f.get("Forest"));
        report(!f.activate(0, shaman, 1, {card_in_graveyard(land)}), name, "summoning sick: no {T} ability");
    }
    {   // {T}: exile target land card from a graveyard, then add one mana of any color.
        fixture f(deck, all);
        const int shaman = f.field(0, name);
        const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        const int land = add_to_graveyard(f.b, 1, f.get("Forest"));
        report(!f.activate(0, shaman, 1, {card_in_graveyard(bear)}), name, "{T}: a land card only");
        report(f.activate(0, shaman, 1, {card_in_graveyard(land)}), name, "{T}: target a land in a graveyard");
        report(f.b.priority.stack.size() == 1 && f.in_graveyard(1, land), name,
               "it has a target, so it uses the stack");
        resolve_pending(f.b);
        report(!f.in_graveyard(1, land) && f.in_zone(f.b.exile, "Forest"), name, "the land is exiled");
        const auto choice = event_choice_for(f.b, 0);
        report(choice && choice->kind == event_choice_kind::mana && choice->options.size() == 5, name,
               "one mana of any color");
        if (choice) {
            CHECK(apply_game_action(f.b, {0, game_event_action{choice->id, 1}}));
            report(f.b.players[0].mana.blue == 1 && f.b.players[0].mana.total() == 1, name, "adds the chosen color");
        }
        report(find_permanent(f.b, shaman)->tapped, name, "tapped");
    }
    {   // The land leaves the graveyard first: the ability does nothing, so no mana.
        fixture f(deck, all);
        const int shaman = f.field(0, name);
        const int land = add_to_graveyard(f.b, 0, f.get("Forest"));
        report(f.activate(0, shaman, 1, {card_in_graveyard(land)}), name, "{T} on your own land");
        f.b.players[0].graveyard.clear();
        resolve_pending(f.b);
        report(!event_choice_for(f.b, 0) && f.b.players[0].mana.total() == 0, name, "illegal target: no mana");
    }
    {   // {B}, {T}: exile target instant or sorcery card from a graveyard; each opponent loses 2.
        fixture f(deck, all);
        const int shaman = f.field(0, name);
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 0);
        report(!f.activate(0, shaman, 2, {card_in_graveyard(bolt)}), name, "{B}: green mana doesn't pay");
        f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 0);
        report(!f.activate(0, shaman, 2, {card_in_graveyard(bear)}), name, "{B}: an instant or sorcery only");
        report(f.activate(0, shaman, 2, {card_in_graveyard(bolt)}), name, "{B}, {T}: target an instant");
        resolve_pending(f.b);
        report(!f.in_graveyard(0, bolt) && f.in_zone(f.b.exile, "Lightning Bolt"), name,
               "the instant is exiled");
        report(f.b.players[1].life == 18 && f.b.players[0].life == 20, name, "each opponent loses 2 life");
        report(f.in_graveyard(0, bear), name, "the creature card stays");
    }
    {   // A sorcery is a legal target too.
        fixture f(deck, all);
        const int shaman = f.field(0, name);
        const int sorcery = add_to_graveyard(f.b, 1, f.get("Reanimate"));
        f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 0);
        report(f.activate(0, shaman, 2, {card_in_graveyard(sorcery)}), name, "{B}, {T}: target a sorcery");
        resolve_pending(f.b);
        report(!f.in_graveyard(1, sorcery) && f.b.players[1].life == 18, name, "sorcery exiled, 2 life lost");
    }
    {   // {G}, {T}: exile target creature card from a graveyard; you gain 2 life.
        fixture f(deck, all);
        const int shaman = f.field(0, name);
        const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        const int land = add_to_graveyard(f.b, 1, f.get("Forest"));
        f.b.players[0].mana = pool_of(0, 0, 1, 0, 0, 0);
        report(!f.activate(0, shaman, 3, {card_in_graveyard(bear)}), name, "{G}: black mana doesn't pay");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 0);
        report(!f.activate(0, shaman, 3, {card_in_graveyard(land)}), name, "{G}: a creature card only");
        report(f.activate(0, shaman, 3, {card_in_graveyard(bear)}), name, "{G}, {T}: target a creature card");
        resolve_pending(f.b);
        report(!f.in_graveyard(1, bear) && f.in_zone(f.b.exile, "Grizzly Bear"), name,
               "the creature card is exiled");
        report(f.b.players[0].life == 22 && f.b.players[1].life == 20, name, "you gain 2 life");
        report(f.in_graveyard(1, land), name, "the land stays");
    }
    {   // The creature card is gone before it resolves: no life.
        fixture f(deck, all);
        const int shaman = f.field(0, name);
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 0);
        report(f.activate(0, shaman, 3, {card_in_graveyard(bear)}), name, "{G}, {T}");
        f.b.players[0].graveyard.clear();
        resolve_pending(f.b);
        report(f.b.players[0].life == 20, name, "illegal target: no life gained");
    }
}

void test_path_to_exile(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Path to Exile";
    for (const bool accept : {true, false}) {   // the opponent's creature: the opponent decides and searches
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int forest = put_on_library_top(f.b, 1, f.get("Forest"));
        const int strip = put_on_library_top(f.b, 1, f.get("Strip Mine"));
        const int my_forest = put_on_library_top(f.b, 0, f.get("Forest"));
        const auto lands = f.count(1, "Forest");
        report(f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {at(bear)}), name, "cast for {W}");
        report(!find_permanent(f.b, bear) && f.in_zone(f.b.exile, "Grizzly Bear"), name,
               "exiles the creature");
        const auto ask = optional_choice_for(f.b, 1);
        report(ask && !optional_choice_for(f.b, 0), name, "its controller may search, not the caster");
        if (!ask) continue;
        CHECK(apply_game_action(f.b, {1, optional_action{ask->request_id, accept}}));
        if (!accept) {
            report(!library_search_for(f.b, 1) && f.count(1, "Forest") == lands && f.b.priority.stack.empty(), name,
                   "declined: no land");
            continue;
        }
        const auto view = library_search_for(f.b, 1);
        report(view && !library_search_for(f.b, 0), name, "the opponent searches their library");
        if (!view) continue;
        const auto offered = [&](int id) {
            return std::any_of(view->options.begin(), view->options.end(), [&](const auto& o) { return o.object_id == id; });
        };
        report(offered(forest) && !offered(strip) && !offered(my_forest), name, "a basic land card from their library");
        CHECK(apply_game_action(f.b, {1, search_action{view->request_id, forest}}));
        const permanent* land = f.b.players[1].battlefield.empty() ? nullptr : &f.b.players[1].battlefield.back();
        report(land && land->source->card_name == "Forest" && !engine_detail::locate_card(f.b, forest), name,
               "the chosen Forest left the library");
        report(land && land->controller == 1 && land->tapped, name, "onto the battlefield tapped, under their control");
        report(f.b.priority.stack.empty() && f.in_zone(f.b.players[0].graveyard, name), name, "Path is in the graveyard");
    }
    {   // Your own creature: you decide and search your own library.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        const int forest = put_on_library_top(f.b, 0, f.get("Forest"));
        report(f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {at(bear)}), name, "targets your own creature");
        const auto ask = optional_choice_for(f.b, 0);
        report(ask && !optional_choice_for(f.b, 1), name, "you may search");
        if (!ask) return;
        CHECK(apply_game_action(f.b, {0, optional_action{ask->request_id, true}}));
        const auto view = library_search_for(f.b, 0);
        report(view && !library_search_for(f.b, 1), name, "you search");
        if (!view) return;
        CHECK(apply_game_action(f.b, {0, search_action{view->request_id, forest}}));
        const permanent* land = f.b.players[0].battlefield.empty() ? nullptr : &f.b.players[0].battlefield.back();
        report(land && land->source->card_name == "Forest" && !engine_detail::locate_card(f.b, forest), name,
               "the chosen Forest left the library");
        report(land && land->controller == 0 && land->tapped, name, "your land, tapped");
    }
    {   // Only a creature can be targeted.
        fixture f(deck, all);
        const int ring = f.field(1, "Sol Ring");
        report(!f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {at(ring)}), name, "a noncreature can't be targeted");
    }
}

void test_cogwork_librarian(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Cogwork Librarian";
    fixture f(deck, all);
    report(!f.cast(name, pool_of(0, 0, 0, 0, 0, 3)), name, "costs {4}");
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 4)), name, "cast for {4}");
    const int librarian = f.first(0, name);
    const permanent* object = find_permanent(f.b, librarian);
    report(object && f.power(librarian) == 3 && f.toughness(librarian) == 3, name, "a 3/3");
    report(object && object->source->has_type(card_type::artifact) && object->source->has_type(card_type::creature),
           name, "an artifact creature");
    report(object && object->source->activated_abilities.empty() && object->source->effects.empty() &&
           object->source->triggers.empty(), name, "no game abilities (its draft text is draft-only)");
}
}

void run_cube_stage7a_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 1 (batch a)\n";
    test_containment_priest(deck, all);
    test_deathrite_shaman(deck, all);
    test_path_to_exile(deck, all);
    test_cogwork_librarian(deck, all);
}
