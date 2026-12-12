// Behaviour tests for the Stage 3 part 6 cube cards: exalted, entering tapped unless you control
// a basic land, "into its owner's library", and cards the engine already supported.
#include "combat.h"
#include "continuous_effects.h"
#include "event_choice.h"
#include "game_actions.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage3f_cards_with_tests = {
    "Selfless Spirit", "Loran of the Third Path", "Oust", "Sheoldred, the Apocalypse", "Ignoble Hierarch",
    "Noble Hierarch", "Sylvan Safekeeper", "Lotus Cobra", "Eternal Witness", "Abandoned Air Temple"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        const int id = b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
        find_permanent(b, id)->summoning_sick = false;
        return id;
    }
    bool cast(const std::string& name, const mana_pool& pool, std::vector<target> targets = {}, int player = 0) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        return apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), {}}});
    }
    int first(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    bool activate(int id, int index, const mana_pool& pool, std::vector<target> targets = {},
                  std::vector<int> sacrifices = {}) {
        activation_payment payment;
        payment.choice.sacrifice_ids = std::move(sacrifices);
        b.players[0].mana = pool;
        return apply_game_action(b, {0, activate_action{id, index, std::move(targets), payment}});
    }
    bool has(int id, keyword word) { return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), word); }
    int power(int id) { return current_power(b, *find_permanent(b, id)); }
    int index_of(int player, int id) const {
        const auto& objects = b.players[player].battlefield;
        for (std::size_t i = 0; i < objects.size(); ++i)
            if (objects[i].id == id) return static_cast<int>(i);
        return -1;
    }
    bool hand_has(int player, const std::string& name) const {
        const auto& hand = b.players[player].hand;
        return std::any_of(hand.begin(), hand.end(), [&](const card_instance& each) { return each.source->card_name == name; });
    }
};

void test_selfless_spirit(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Selfless Spirit";
    fixture f(deck, all);
    const int spirit = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    report(f.has(spirit, keyword::flying) && f.power(spirit) == 2, name, "a 2/1 flier");
    report(f.activate(spirit, 1, {}) && !find_permanent(f.b, spirit), name, "sacrifice it");
    resolve_pending(f.b);
    report(f.has(bear, keyword::indestructible) && !f.has(theirs, keyword::indestructible), name,
           "creatures you control gain indestructible");
    report(f.cast("Infernal Grasp", pool_of(0, 0, 1, 0, 0, 1), {at(bear)}), name, "a destroy spell");
    resolve_pending(f.b);
    report(find_permanent(f.b, bear) != nullptr, name, "indestructible: not destroyed");
    advance_to(f.b, turn_step::cleanup);
    report(!f.has(bear, keyword::indestructible), name, "until end of turn");
}

void test_loran(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Loran of the Third Path";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    const int bear = f.field(1, "Grizzly Bear");
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 2)), name, "costs {2}{W}");
    resolve_pending(f.b);   // the creature resolves; its enters trigger waits for a target
    report(!apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "artifact or enchantment only");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(ring)}}}), name, "destroy target artifact");
    resolve_pending(f.b);
    report(!find_permanent(f.b, ring), name, "destroyed");
    const int loran = f.first(0, name);
    report(f.has(loran, keyword::vigilance), name, "vigilance");
    // Up to one: none.
    fixture g(deck, all);
    g.cast(name, pool_of(1, 0, 0, 0, 0, 2));
    resolve_pending(g.b);
    report(apply_game_action(g.b, {0, trigger_action{0, {{}}}}), name, "up to one target");
    resolve_pending(g.b);
    // {T}: You and target opponent each draw a card.
    find_permanent(f.b, loran)->summoning_sick = false;
    const auto mine = f.b.players[0].hand.size(), theirs = f.b.players[1].hand.size();
    report(!f.activate(loran, 1, {}, {{0, -1}}), name, "target opponent");
    report(f.activate(loran, 1, {}, {{1, -1}}) && find_permanent(f.b, loran)->tapped, name, "{T}");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == mine + 1 && f.b.players[1].hand.size() == theirs + 1, name, "each draws a card");
}

void test_oust(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Oust";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int card = find_permanent(f.b, bear)->identity.id;
    report(!f.cast(name, pool_of(0, 0, 0, 0, 0, 1), {at(bear)}), name, "costs {W}");
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {at(bear)}), name, "target creature");
    resolve_pending(f.b);
    const auto& library = f.b.players[1].library;
    report(!find_permanent(f.b, bear) && library.size() >= 2 && library[library.size() - 2].identity.id == card, name,
           "second from the top of its owner's library");
    report(f.b.players[1].life == 23 && f.b.players[0].life == 20, name, "its controller gains 3 life");
    // A sorcery.
    pass_priority(f.b, 0);
    const int other = f.field(1, "Grizzly Bear");
    report(!f.cast(name, pool_of(1, 0, 0, 0, 0, 0), {at(other)}, 1) || f.b.active_player == 1, name, "sorcery timing");
}

void test_sheoldred(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sheoldred, the Apocalypse";
    fixture f(deck, all);
    const int sheoldred = f.field(0, name);
    report(f.has(sheoldred, keyword::deathtouch) && f.power(sheoldred) == 4, name, "a 4/5 with deathtouch");
    engine_detail::draw_cards(f.b, 0, 2);
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.b.players[0].life == 24 && f.b.players[1].life == 20, name, "whenever you draw a card, you gain 2 life");
    engine_detail::draw_cards(f.b, 1, 1);
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.b.players[1].life == 18 && f.b.players[0].life == 24, name, "whenever an opponent draws, they lose 2 life");
}

void test_hierarch(const std::vector<card>& deck, const std::vector<card>& all, const std::string& name,
                   const std::string& colors) {
    fixture f(deck, all);
    const int hierarch = f.field(0, name);
    report(f.power(hierarch) == 0 && current_toughness(f.b, *find_permanent(f.b, hierarch)) == 1, name, "a 0/1");
    for (int option = 0; option < 3; ++option) {
        f.b.players[0].mana = {};
        find_permanent(f.b, hierarch)->tapped = false;
        const bool made = activate_mana_ability(f.b, 0, hierarch, 1, option);
        const auto& pool = f.b.players[0].mana;
        const char color = colors[option];
        const int amount = color == 'W' ? pool.white : color == 'U' ? pool.blue : color == 'B' ? pool.black
                         : color == 'R' ? pool.red : pool.green;
        report(made && amount == 1 && find_permanent(f.b, hierarch)->tapped, name, "{T}: add one of three colors");
    }
    report(!activate_mana_ability(f.b, 0, hierarch, 1, 3), name, "only those three");
    // Exalted.
    find_permanent(f.b, hierarch)->tapped = false;
    const int bear = f.field(0, "Grizzly Bear");
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, bear)}));
    resolve_pending(f.b);
    report(f.power(bear) == 3 && current_toughness(f.b, *find_permanent(f.b, bear)) == 3, name,
           "exalted: a creature attacking alone gets +1/+1");
}

void test_sylvan_safekeeper(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sylvan Safekeeper";
    fixture f(deck, all);
    const int keeper = f.field(0, name);
    const int land = f.field(0, "Forest");
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    report(!f.activate(keeper, 1, {}, {at(bear)}, {bear}), name, "sacrifice a land, not a creature");
    report(!f.activate(keeper, 1, {}, {at(theirs)}, {land}), name, "target creature you control");
    report(f.activate(keeper, 1, {}, {at(bear)}, {land}) && !find_permanent(f.b, land), name, "sacrifice a land");
    resolve_pending(f.b);
    report(f.has(bear, keyword::shroud) && !f.has(keeper, keyword::shroud), name, "it gains shroud");
    advance_to(f.b, turn_step::cleanup);
    report(!f.has(bear, keyword::shroud), name, "until end of turn");
}

void test_lotus_cobra(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lotus Cobra";
    for (int option = 0; option < 5; ++option) {
        fixture f(deck, all);
        f.field(0, name);
        const int index = put_in_hand(f.b, 0, f.get("Forest"));
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
        resolve_pending(f.b);   // stops at the choice
        const auto choice = event_choice_for(f.b, 0);
        report(choice && choice->kind == event_choice_kind::mana && choice->options.size() == 5, name,
               "landfall: one mana of any color");
        if (!choice) continue;
        CHECK(apply_game_action(f.b, {0, game_event_action{choice->id, option}}));
        const auto& pool = f.b.players[0].mana;
        const int amounts[] = {pool.white, pool.blue, pool.black, pool.red, pool.green};
        report(amounts[option] == 1 && pool.white + pool.blue + pool.black + pool.red + pool.green == 1, name,
               "the chosen color");
    }
    // An opponent's land, or a nonland permanent, doesn't trigger it.
    fixture f(deck, all);
    f.field(0, name);
    const int theirs = set_hand(f.b, 1, {f.get("Forest")}).front();
    engine_detail::move_card(f.b, theirs, {zone::battlefield});   // enters, raising its event
    engine_detail::grant_priority(f.b, 0);
    report(f.b.players[1].battlefield.back().source->card_name == "Forest", name, "an opponent's land enters");
    f.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1));
    resolve_pending(f.b);
    report(f.b.priority.stack.empty() && !event_choice_for(f.b, 0) && f.b.players[0].mana.colorless == 0, name,
           "only lands you control");
}

void test_eternal_witness(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Eternal Witness";
    for (const bool accept : {true, false}) {
        fixture f(deck, all);
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        target theirs;
        theirs.graveyard_id = add_to_graveyard(f.b, 1, f.get("Sol Ring"));
        report(f.cast(name, pool_of(0, 0, 0, 0, 2, 1)), name, "costs {1}{G}{G}");
        resolve_pending(f.b);
        report(!apply_game_action(f.b, {0, trigger_action{0, {theirs}}}), name, "a card from your graveyard");
        target mine;
        mine.graveyard_id = bolt;
        report(apply_game_action(f.b, {0, trigger_action{0, {mine}}}), name, "when it enters: target card");
        resolve_pending(f.b);
        const auto ask = optional_choice_for(f.b, 0);
        report(ask.has_value(), name, "you may");
        if (ask) CHECK(choose_optional(f.b, 0, ask->request_id, accept));
        resolve_pending(f.b);
        report(f.hand_has(0, "Lightning Bolt") == accept && (f.b.players[0].graveyard.size() == (accept ? 0u : 1u)),
               name, accept ? "returns it to your hand" : "declined: it stays");
    }
}

void test_abandoned_air_temple(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Abandoned Air Temple";
    for (const bool basic : {false, true}) {
        fixture f(deck, all);
        f.b.players[0].battlefield.clear();
        if (basic) f.field(0, "Forest");
        const int index = put_in_hand(f.b, 0, f.get(name));
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
        report(f.b.players[0].battlefield.back().tapped != basic, name,
               basic ? "untapped with a basic land" : "enters tapped without a basic land");
    }
    fixture f(deck, all);
    const int temple = f.field(0, name);
    report(activate_mana_ability(f.b, 0, temple, 1, 0) && f.b.players[0].mana.white == 1, name, "{T}: Add {W}");
    find_permanent(f.b, temple)->tapped = false;
    const int mine = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    report(!f.activate(temple, 1, pool_of(0, 0, 0, 0, 0, 4)), name, "costs {3}{W}");
    report(f.activate(temple, 1, pool_of(1, 0, 0, 0, 0, 3)) && find_permanent(f.b, temple)->tapped, name, "{T}");
    resolve_pending(f.b);
    report(find_permanent(f.b, mine)->counter_count("+1/+1") == 1 && find_permanent(f.b, theirs)->counters.empty(),
           name, "a +1/+1 counter on each creature you control");
}
}

void run_cube_stage3f_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 3 exalted, basic-land entry, into library, and more\n";
    test_selfless_spirit(deck, all);
    test_loran(deck, all);
    test_oust(deck, all);
    test_sheoldred(deck, all);
    test_hierarch(deck, all, "Ignoble Hierarch", "BRG");
    test_hierarch(deck, all, "Noble Hierarch", "GWU");
    test_sylvan_safekeeper(deck, all);
    test_lotus_cobra(deck, all);
    test_eternal_witness(deck, all);
    test_abandoned_air_temple(deck, all);
}
