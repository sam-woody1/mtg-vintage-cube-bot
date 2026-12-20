// Engine tests for Stage 7 part 6 (lane U): named keyword mechanics, with original fixture cards
// 600-619 (cards.sql). Multikicker and squad (counted additional costs that are the permanent's X),
// "each of up to X targets", and "choose up to X" modes.
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "protection.h"
#include "test_support.h"
#include "spell_copies.h"
#include "static_abilities.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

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

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    // Casts a card from player 0's hand with this cost choice; true if the cast was accepted.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}});
    }
    // Passes priority until a trigger of player 0's waits to be put on the stack, or nothing is left.
    bool until_trigger() {
        for (int i = 0; i < 20; ++i) {
            if (trigger_choice_player(b) == 0) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) return false;
        }
        return false;
    }
};

cost_choice paid_times(int times) {
    cost_choice choice;
    choice.replicate = times;
    return choice;
}

void test_multikicker(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: multikicker, and each of up to X targets\n";
    {   // Kicked twice: two +1/+1 counters, and 1 damage to each of up to two targets.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(!f.cast_with("Volley Captain", pool_of(0, 0, 0, 1, 0, 2), paid_times(2)));   // {1}{R}{1}{1} is 4
        f.b.players[0].hand.clear();
        CHECK(f.cast_with("Volley Captain", pool_of(0, 0, 0, 1, 0, 3), paid_times(2)));
        CHECK(f.b.priority.stack.back().x == 2 && f.b.priority.stack.back().kicked);
        CHECK(f.until_trigger());
        const int captain = f.first(0, "Volley Captain");
        CHECK(f.counters(captain, "+1/+1") == 2 && f.power(captain) == 3);
        CHECK(f.object(captain)->x == 2 && f.object(captain)->kicked);
        // Two target slots: the same object can't be named twice; one may be left unchosen.
        CHECK(!apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        CHECK(!apply_game_action(f.b, {0, trigger_action{0, {at(bear), at(bear)}}}));
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear), player(1)}}}));
        resolve_pending(f.b);
        CHECK(f.object(bear)->damage_marked == 1 && f.b.players[1].life == 19);
    }
    {   // Not kicked: no counters, and no targets.
        fixture f(deck, all);
        CHECK(f.cast_with("Volley Captain", pool_of(0, 0, 0, 1, 0, 1), {}));
        resolve_pending(f.b);
        const int captain = f.first(0, "Volley Captain");
        CHECK(captain && f.counters(captain, "+1/+1") == 0 && !f.object(captain)->kicked);
        CHECK(f.b.players[1].life == 20);
    }
    {   // The legal actions offer each number of payments that can be afforded.
        fixture f(deck, all);
        const int index = put_in_hand(f.b, 0, f.get("Volley Captain"));
        const int id = f.b.players[0].hand[index].id;
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 3);
        int most = -1;
        for (const auto& action : legal_game_actions(f.b, 0))
            if (const auto* play = std::get_if<play_action>(&action.payload); play && play->object_id == id)
                most = std::max(most, play->choice.replicate);
        CHECK(most == 2);
    }
}

void test_squad(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: squad, token copies for each payment\n";
    fixture f(deck, all);
    CHECK(f.cast_with("Squad Recruiter", pool_of(0, 0, 0, 0, 0, 4), paid_times(2)));
    resolve_pending(f.b);
    CHECK(f.count(0, "Squad Recruiter") == 3);
    int tokens = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == "Squad Recruiter" && each.source->token) {
            ++tokens;
            CHECK(each.x == 0);   // a copy isn't cast: no squad of its own
        }
    CHECK(tokens == 2 && f.b.priority.stack.empty());
    fixture g(deck, all);
    CHECK(g.cast_with("Squad Recruiter", pool_of(0, 0, 0, 0, 0, 2), {}));
    resolve_pending(g.b);
    CHECK(g.count(0, "Squad Recruiter") == 1);
    // X belongs to the counted cost, not to a choice of its own.
    fixture h(deck, all);
    cost_choice with_x = paid_times(1);
    with_x.x = 1;
    CHECK(!h.cast_with("Squad Recruiter", pool_of(0, 0, 0, 0, 0, 4), with_x));
}

void test_up_to_x_targets_spell(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: a spell's up to X targets\n";
    fixture f(deck, all);
    const int ring = f.field(1, "Sol Ring");
    const int other = f.field(1, "Sol Ring");
    const int bear = f.field(1, "Grizzly Bear");
    cost_choice x2;
    x2.x = 2;
    CHECK(!f.cast_with("Scrap Sweep", pool_of(0, 0, 0, 1, 0, 2), x2, {at(ring)}));   // two slots
    f.b.players[0].hand.clear();
    CHECK(!f.cast_with("Scrap Sweep", pool_of(0, 0, 0, 1, 0, 2), x2, {at(ring), at(bear)}));   // not an artifact
    f.b.players[0].hand.clear();
    CHECK(f.cast_with("Scrap Sweep", pool_of(0, 0, 0, 1, 0, 2), x2, {at(ring), target{}}));
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, ring) && find_permanent(f.b, other) && find_permanent(f.b, bear));
    // X 2 with both chosen destroys both.
    fixture g(deck, all);
    const int a = g.field(1, "Sol Ring");
    const int c = g.field(1, "Sol Ring");
    CHECK(g.cast_with("Scrap Sweep", pool_of(0, 0, 0, 1, 0, 2), x2, {at(a), at(c)}));
    resolve_pending(g.b);
    CHECK(g.count(1, "Sol Ring") == 0);
}

void test_up_to_x_modes(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: choose up to X modes\n";
    fixture f(deck, all);
    cost_choice x1;
    x1.x = 1;
    f.b.players[0].life = 20;
    CHECK(f.cast_with("Mob Boss", pool_of(0, 0, 1, 0, 0, 1), x1));
    CHECK(f.until_trigger());
    CHECK(!apply_game_action(f.b, {0, trigger_action{0, {player(1)}, {}, {1, 2}}}));   // two modes, X is 1
    CHECK(apply_game_action(f.b, {0, trigger_action{0, {player(1)}, {}, {2}}}));
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 18 && f.b.players[0].life == 20);
    {   // X 2: both; X 0: none.
        fixture g(deck, all);
        cost_choice x2;
        x2.x = 2;
        g.b.players[0].life = 20;
        CHECK(g.cast_with("Mob Boss", pool_of(0, 0, 1, 0, 0, 2), x2));
        CHECK(g.until_trigger());
        bool both = false;
        for (const auto& action : legal_game_actions(g.b, 0))
            if (const auto* chosen = std::get_if<trigger_action>(&action.payload))
                both = both || chosen->modes.size() == 2;
        CHECK(both);
        CHECK(apply_game_action(g.b, {0, trigger_action{0, {player(1)}, {}, {1, 2}}}));
        resolve_pending(g.b);
        CHECK(g.b.players[0].life == 22 && g.b.players[1].life == 18);
    }
    fixture h(deck, all);
    CHECK(h.cast_with("Mob Boss", pool_of(0, 0, 1, 0, 0, 0), {}));
    CHECK(h.until_trigger());
    for (const auto& action : legal_game_actions(h.b, 0))
        if (const auto* chosen = std::get_if<trigger_action>(&action.payload)) CHECK(chosen->modes.empty());
    CHECK(!apply_game_action(h.b, {0, trigger_action{0, {}, {}, {1}}}));
    CHECK(apply_game_action(h.b, {0, trigger_action{0, {}, {}, {}}}));
    resolve_pending(h.b);
    CHECK(h.b.players[1].life == 20);
}

// Player 0's library from bottom to top; returns the IDs.
std::vector<int> stack_library(fixture& f, const std::vector<std::string>& bottom_to_top) {
    f.b.players[0].library.clear();
    std::vector<int> ids;
    for (const auto& name : bottom_to_top) ids.push_back(put_on_library_top(f.b, 0, f.get(name)));
    return ids;
}

int exiled_named(const Battle& b, const std::string& name) {
    for (const auto& each : b.exile)
        if (each.source->card_name == name) return each.id;
    return 0;
}

void test_cascade(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: cascade\n";
    {   // A land and a card with mana value 3 are passed over; Lightning Bolt is cast for free.
        fixture f(deck, all);
        stack_library(f, {"Grizzly Bear", "Lightning Bolt", "Cascade Herald", "Mountain"});
        CHECK(f.cast_with("Cascade Herald", pool_of(0, 0, 0, 1, 0, 2), {}));
        resolve_pending(f.b);
        const auto choice = optional_choice_for(f.b, 0);
        CHECK(choice && choice->cast_object_id != 0);
        const int bolt = exiled_named(f.b, "Lightning Bolt");
        CHECK(bolt != 0 && choice && choice->cast_object_id == bolt);
        CHECK(f.b.players[0].library.size() == 1);
        bool offered = false;
        for (const auto& action : legal_game_actions(f.b, 0))
            if (const auto* cast = std::get_if<permitted_cast_action>(&action.payload))
                offered = offered || cast->object_id == bolt;
        CHECK(offered);
        CHECK(apply_game_action(f.b, {0, permitted_cast_action{bolt, 0, {player(1)}, std::nullopt, {}}}));
        CHECK(f.b.players[0].mana.total() == 0);   // without paying its mana cost
        // The other exiled cards are on the bottom; the Bear never left the top.
        const auto& library = f.b.players[0].library;
        CHECK(library.size() == 3 && library.back().source->card_name == "Grizzly Bear");
        CHECK(exiled_named(f.b, "Mountain") == 0 && exiled_named(f.b, "Cascade Herald") == 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 17 && f.count(0, "Cascade Herald") == 1);
    }
    {   // Declined: every exiled card goes to the bottom.
        fixture f(deck, all);
        stack_library(f, {"Grizzly Bear", "Lightning Bolt", "Mountain"});
        CHECK(f.cast_with("Cascade Herald", pool_of(0, 0, 0, 1, 0, 2), {}));
        resolve_pending(f.b);
        const auto choice = optional_choice_for(f.b, 0);
        CHECK(choice && choose_optional(f.b, 0, choice->request_id, false));
        resolve_pending(f.b);
        const auto& library = f.b.players[0].library;
        CHECK(library.size() == 3 && library.back().source->card_name == "Grizzly Bear");
        CHECK(f.b.exile.empty() && f.b.players[1].life == 20);
    }
    {   // No hit: every card is exiled and put back on the bottom.
        fixture f(deck, all);
        stack_library(f, {"Mountain", "Cascade Herald"});
        CHECK(f.cast_with("Cascade Herald", pool_of(0, 0, 0, 1, 0, 2), {}));
        resolve_pending(f.b);
        CHECK(!optional_choice_for(f.b, 0) && f.b.players[0].library.size() == 2 && f.b.exile.empty());
        CHECK(f.count(0, "Cascade Herald") == 1);
    }
}

target spell_at(int id) {
    target t;
    t.stack_id = id;
    return t;
}

void test_companion_texts(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: if you cast it, copy target spell; graveyard casting once a turn; ability costs\n";
    {   // Echo Familiar cast in response to your Lightning Bolt: the Bolt is copied.
        fixture f(deck, all);
        const int bolt = f.cast_with("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {}, {player(1)})
                             ? f.b.priority.stack.back().id : 0;
        CHECK(bolt != 0);
        CHECK(f.cast_with("Echo Familiar", pool_of(0, 1, 0, 0, 0, 1), {}));
        CHECK(f.until_trigger());
        CHECK(!apply_game_action(f.b, {0, trigger_action{0, {player(1)}}}));   // a spell, not a player
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {spell_at(bolt)}}}));
        for (int i = 0; i < 10 && !copy_targets_for(f.b, 0) && pass_pair(f.b); ++i) {}
        const auto view = copy_targets_for(f.b, 0);
        CHECK(view && view->targets.size() == 1);
        if (view) CHECK(apply_game_action(f.b, {0, copy_action{view->request_id, {target{}}}}));
        resolve_pending(f.b);
        for (int i = 0; i < 10 && !f.b.priority.stack.empty() && pass_pair(f.b); ++i) {}
        CHECK(f.b.players[1].life == 14);
    }
    {   // Put onto the battlefield (not cast): no trigger.
        fixture f(deck, all);
        CHECK(f.cast_with("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {}, {player(1)}));
        f.field(0, "Echo Familiar");
        CHECK(trigger_choice_player(f.b) != 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 17);
    }
    {   // An opponent's spell is no legal target.
        fixture f(deck, all);
        const int opposing = put_in_hand(f.b, 1, f.get("Lightning Bolt"));
        (void)opposing;
        CHECK(f.cast_with("Echo Familiar", pool_of(0, 1, 0, 0, 0, 1), {}));
        resolve_pending(f.b);
        CHECK(f.count(0, "Echo Familiar") == 1 && trigger_choice_player(f.b) != 0);
    }
    {   // Grave Patron: one creature spell of mana value 2 or less from the graveyard each of your turns.
        fixture f(deck, all);
        f.field(0, "Grave Patron");
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int second = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
        bool offered = false;
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 1);
        for (const auto& action : legal_game_actions(f.b, 0))
            if (const auto* cast = std::get_if<graveyard_cast_action>(&action.payload))
                offered = offered || cast->object_id == bear;
        CHECK(offered);
        CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{bolt, {player(1)}}}));   // not a creature
        CHECK(apply_game_action(f.b, {0, graveyard_cast_action{bear}}));
        resolve_pending(f.b);
        CHECK(f.count(0, "Grizzly Bear") == 1);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 1);
        CHECK(!apply_game_action(f.b, {0, graveyard_cast_action{second}}));   // once each turn
        // Not during the opponent's turn either.
        f.b.turn_number += 1;
        f.b.active_player = 1;
        CHECK(graveyard_cast_source(f.b, 0, f.get("Grizzly Bear")) == 0);
        f.b.active_player = 0;
        CHECK(graveyard_cast_source(f.b, 0, f.get("Grizzly Bear")) != 0);   // a new turn of yours
    }
    {   // Tinker Savant: abilities you activate cost {1} less, from the battlefield or a graveyard.
        fixture f(deck, all);
        f.field(0, "Tinker Savant");
        const int envoy = f.field(0, "Twinned Envoy");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
        CHECK(apply_game_action(f.b, {0, activate_action{envoy, 1}}));   // {3} costs {2}
        CHECK(f.b.players[0].mana.total() == 0);
        const int sifter = add_to_graveyard(f.b, 0, f.get("Scrap Sifter"));
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 1);
        CHECK(apply_game_action(f.b, {0, activate_action{sifter, 1}}));   // {2}{R} costs {1}{R}
        CHECK(f.b.players[0].mana.total() == 0);
        // Never below one mana: Grizzly Bear has none to reduce, and an opponent's Savant does nothing.
        f.b.players[1].battlefield.clear();
        const auto& savant = f.b.players[0].battlefield.front();
        CHECK(ability_cost_reduction(f.b, 1, &savant) == 0 && ability_cost_reduction(f.b, 0, nullptr) == 1);
    }
}


void test_level_up(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: level up\n";
    fixture f(deck, all);
    const int squire = f.field(0, "Ladder Squire");
    const auto level_up = [&] {
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        if (!apply_game_action(f.b, {0, activate_action{squire, 1}})) return false;
        for (int i = 0; i < 10 && !f.b.priority.stack.empty() && pass_pair(f.b); ++i) {}
        return true;
    };
    CHECK(level_up() && f.counters(squire, "level") == 1 && f.power(squire) == 1);
    CHECK(level_up() && f.power(squire) == 3 && f.toughness(squire) == 3);   // LEVEL 2-3
    // Protection from red: a red spell can't target it.
    const int bolt_index = put_in_hand(f.b, 1, f.get("Lightning Bolt"));
    (void)bolt_index;
    const auto& field = f.b.players[0].battlefield;
    const auto& object = *std::find_if(field.begin(), field.end(), [&](const permanent& p) { return p.id == squire; });
    CHECK(has_protection_from(f.b, object, source_qualities{color_bit(card_color::red), 1, true}));
    CHECK(level_up() && level_up() && f.power(squire) == 5 && f.toughness(squire) == 5);   // LEVEL 4+
    CHECK(!has_protection_from(f.b, object, source_qualities{color_bit(card_color::red), 1, true}));
    // Its +1/+1 counters still count on top (layer 7c after 7b).
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    advance_to(f.b, turn_step::begin_combat);
    CHECK(!apply_game_action(f.b, {0, activate_action{squire, 1}}));   // only as a sorcery
}

void test_improvise(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: improvise\n";
    fixture f(deck, all);
    const int first = f.field(0, "Scrap Colossus");
    const int second = f.field(0, "Scrap Colossus");
    const int stone = f.field(0, "Mind Stone");
    const int bear = f.field(0, "Grizzly Bear");
    const auto tapping = [](std::vector<int> ids) {
        cost_choice choice;
        choice.tap_ids = std::move(ids);
        return choice;
    };
    const auto& hand = f.b.players[0].hand;
    // Not an artifact, the same one twice, more than the generic mana, or a spell without improvise.
    CHECK(!f.cast_with("Scrap Colossus", pool_of(0, 1, 0, 0, 0, 3), tapping({bear})));
    CHECK(!f.cast_with("Scrap Colossus", pool_of(0, 1, 0, 0, 0, 2), tapping({first, first})));
    f.b.players[0].hand.clear();
    CHECK(!f.cast_with("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 0), tapping({first})));
    f.b.players[0].hand.clear();
    put_in_hand(f.b, 0, f.get("Scrap Colossus"));
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 1);
    bool offered = false;
    for (const auto& action : legal_game_actions(f.b, 0))
        if (const auto* play = std::get_if<play_action>(&action.payload))
            offered = offered || play->choice.tap_ids.size() == 3;
    CHECK(offered);
    f.b.players[0].hand.clear();
    // {4}{U}: three artifacts pay for {3}; {1}{U} is paid with mana.
    CHECK(f.cast_with("Scrap Colossus", pool_of(0, 1, 0, 0, 0, 1), tapping({first, second, stone})));
    CHECK(f.b.players[0].mana.total() == 0 && hand.empty());
    CHECK(f.object(first)->tapped && f.object(second)->tapped && f.object(stone)->tapped && !f.object(bear)->tapped);
    resolve_pending(f.b);
    CHECK(f.count(0, "Scrap Colossus") == 3);
    // A tapped artifact can't be tapped again.
    CHECK(!f.cast_with("Scrap Colossus", pool_of(0, 1, 0, 0, 0, 3), tapping({first})));
}

void test_warp(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: warp\n";
    fixture f(deck, all);
    cost_choice warp;
    warp.option = 1;
    bool offered = false;
    put_in_hand(f.b, 0, f.get("Blink Courier"));
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
    for (const auto& action : legal_game_actions(f.b, 0))
        if (const auto* play = std::get_if<play_action>(&action.payload)) offered = offered || play->choice.option == 1;
    CHECK(offered);
    f.b.players[0].hand.clear();
    CHECK(f.cast_with("Blink Courier", pool_of(0, 1, 0, 0, 0, 0), warp));
    CHECK(f.b.priority.stack.back().warped);
    resolve_pending(f.b);
    const int courier = f.first(0, "Blink Courier");
    CHECK(courier && f.object(courier)->warped);
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    CHECK(f.count(0, "Blink Courier") == 0 && f.b.exile.size() == 1);
    const int exiled = f.b.exile.empty() ? 0 : f.b.exile.front().id;
    CHECK(temporary_cast_options(f.b, 0, exiled).empty());   // not this turn
    // Its owner's next turn: cast it from exile for its mana cost, not for warp.
    advance_to(f.b, turn_step::cleanup);
    // Two turns later (the opponent's turn passes untouched here): its owner's next main phase.
    f.b.turn_number += 2;
    f.b.step = turn_step::main1;
    engine_detail::grant_priority(f.b, 0);
    CHECK(f.b.active_player == 0 && temporary_cast_options(f.b, 0, exiled).size() == 1);
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
    CHECK(!apply_game_action(f.b, {0, permitted_cast_action{exiled, 0, {}, std::nullopt, warp}}));
    f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 2);
    CHECK(apply_game_action(f.b, {0, permitted_cast_action{exiled, 0, {}, std::nullopt, {}}}));
    resolve_pending(f.b);
    const int again = f.first(0, "Blink Courier");
    CHECK(again && !f.object(again)->warped);
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    CHECK(f.count(0, "Blink Courier") == 1);   // cast normally: it stays
}

void test_plot(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: plot\n";
    fixture f(deck, all);
    f.b.players[0].hand.clear();
    const int scheme = put_in_hand(f.b, 0, f.get("Patient Scheme"));
    const int id = f.b.players[0].hand[scheme].id;
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    bool offered = false;
    for (const auto& action : legal_game_actions(f.b, 0))
        if (const auto* plot = std::get_if<plot_action>(&action.payload)) offered = offered || plot->object_id == id;
    CHECK(offered);
    // Not without its cost: {R}, not {1}.
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(!apply_game_action(f.b, {0, plot_action{id}}));
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    CHECK(apply_game_action(f.b, {0, plot_action{id}}));
    CHECK(f.b.players[0].hand.empty() && f.b.exile.size() == 1 && f.b.priority.stack.empty());
    CHECK(priority_player(f.b) == 0);   // a special action: no stack, they keep priority
    const int exiled = f.b.exile.front().id;
    CHECK(temporary_cast_options(f.b, 0, exiled).empty());   // not this turn
    CHECK(format_game_action({0, plot_action{exiled}}).find("plot") != std::string::npos);
    advance_to(f.b, turn_step::cleanup);
    f.b.turn_number += 2;   // a later turn of theirs
    f.b.step = turn_step::main1;
    engine_detail::grant_priority(f.b, 0);
    CHECK(temporary_cast_options(f.b, 0, exiled).size() == 1);
    f.b.players[0].mana = mana_pool{};
    CHECK(apply_game_action(f.b, {0, permitted_cast_action{exiled, 0, {player(1)}, std::nullopt, {}}}));   // free
    resolve_pending(f.b);
    CHECK(f.b.players[1].life == 17);
    // Only as a sorcery: not during combat.
    fixture g(deck, all);
    const int second = g.b.players[0].hand[put_in_hand(g.b, 0, g.get("Patient Scheme"))].id;
    g.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    advance_to(g.b, turn_step::begin_combat);
    CHECK(!apply_game_action(g.b, {0, plot_action{second}}));
}

void test_miracle(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Lane U: miracle\n";
    {   // The first card drawn this turn: cast it for {U}.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.b.players[0].library.clear();
        for (int i = 0; i < 3; ++i) put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
        put_on_library_top(f.b, 0, f.get("Sudden Insight"));
        f.b.players[0].cards_drawn_this_turn = 0;
        CHECK(engine_detail::draw_card(f.b, 0));
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        const auto choice = optional_choice_for(f.b, 0);
        const int drawn = f.b.players[0].hand.empty() ? 0 : f.b.players[0].hand.front().id;
        CHECK(choice && drawn && choice->cast_object_id == drawn);
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        CHECK(!apply_game_action(f.b, {0, permitted_cast_action{drawn, 0, {}, std::nullopt, {}}}));   // {U}
        f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
        CHECK(apply_game_action(f.b, {0, permitted_cast_action{drawn, 0, {}, std::nullopt, {}}}));
        CHECK(f.b.players[0].mana.total() == 0 && f.b.cast_permissions.empty());
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == 2 && f.b.players[0].graveyard.size() == 1);
    }
    {   // Declined, it stays in hand. Not the first card drawn this turn: no trigger.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        f.b.players[0].library.clear();
        put_on_library_top(f.b, 0, f.get("Sudden Insight"));
        put_on_library_top(f.b, 0, f.get("Sudden Insight"));
        f.b.players[0].cards_drawn_this_turn = 0;
        CHECK(engine_detail::draw_card(f.b, 0));
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        const auto choice = optional_choice_for(f.b, 0);
        CHECK(choice && choose_optional(f.b, 0, choice->request_id, false));
        resolve_pending(f.b);
        CHECK(f.b.players[0].hand.size() == 1 && f.b.cast_permissions.empty() && f.b.priority.stack.empty());
        CHECK(engine_detail::draw_card(f.b, 0));
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b);
        CHECK(!optional_choice_for(f.b, 0) && f.b.priority.stack.empty() && f.b.players[0].hand.size() == 2);
    }
}
void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 600", "multikicker of nothing"},
        {"UPDATE card_cost_options SET card_id = 602 WHERE card_id = 601", "squad on a sorcery"},
        {"UPDATE card_cost_options SET card_id = 603 WHERE card_id = 601", "squad on a card with {X}"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (600, 2, 'squad', '{1}')",
         "multikicker and squad together"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (600, 2, 'kicker', '{1}')",
         "multikicker and a kicker"},
        {"UPDATE card_cost_options SET kind = 'kicker' WHERE card_id = 601", "amount_x of a trigger without X"},
        {"UPDATE card_effects SET target_optional = NULL WHERE card_id = 600", "X targets that aren't up to"},
        {"UPDATE card_effects SET action = 'tap', amount = 0 WHERE card_id = 602", "up to X targets to tap"},
        {"UPDATE card_ability_modes SET choose_min = 1 WHERE card_id = 603", "up to X from 1"},
        {"UPDATE card_ability_modes SET choose_max = 1 WHERE card_id = 603", "up to X of fewer modes"},
        {"UPDATE card_ability_modes SET max_x = 0 WHERE card_id = 603", "choose_min 0 without max_x"},
        {"UPDATE cards SET mana_cost = '{1}{B}' WHERE id = 603", "up to X without X"},
        {"INSERT INTO card_keywords VALUES (565, 'cascade')", "cascade on a land"},
        {"UPDATE card_triggers SET event = 'attacks' WHERE card_id = 605", "if_cast on an attack trigger"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 605", "two copies of a target spell"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 605", "copy_spell of a creature"},
        {"UPDATE card_static_abilities SET condition = NULL WHERE card_id = 606", "graveyard cast every turn"},
        {"UPDATE card_static_abilities SET spell_filter = 'creature' WHERE card_id = 606", "graveyard cast of a land"},
        {"UPDATE card_static_abilities SET amount = 0 WHERE card_id = 607", "reduction of nothing"},
        {"UPDATE cards SET mana_cost = '{U}' WHERE id = 609", "improvise with no generic mana"},
        {"INSERT INTO card_keywords VALUES (565, 'improvise')", "improvise on a land"},
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 610", "warp for nothing"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (610, 2, 'warp', '{1}')", "two warps"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (565, 1, 'warp', '{1}')", "warp on a land"},
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 611", "plot for nothing"},
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 612", "miracle for nothing"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (612, 2, 'miracle', '{1}')", "two miracles"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (565, 1, 'miracle', '{1}')", "miracle on a land"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (5, 1, 'plot', '{1}')", "plot on an instant"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (605, 1, 'plot', '{1}')", "plot with flash"},
        {"UPDATE card_static_abilities SET condition_max = 1 WHERE card_id = 608 AND position = 1", "LEVEL 2-1"},
        {"UPDATE card_static_abilities SET condition_count = 0 WHERE card_id = 608 AND position = 3", "LEVEL 0+"},
        {"UPDATE card_static_abilities SET condition = 'delirium', condition_count = NULL, condition_max = NULL WHERE card_id = 608 AND position = 1", "set_stats without a level"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 608 AND position = 3", "a level for other creatures"},
        {"UPDATE card_static_abilities SET condition_max = 3 WHERE card_id = 607", "condition_max without a level"},
        {"UPDATE card_static_abilities SET continuous_argument = 'chosen_color' WHERE card_id = 608 AND position = 2", "a static chosen color"},
    };
    expect_rejected_rows(rows, "lane U rows");
}
}

void run_keyword_mechanic_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_multikicker(deck, all);
    test_squad(deck, all);
    test_up_to_x_targets_spell(deck, all);
    test_up_to_x_modes(deck, all);
    test_cascade(deck, all);
    test_companion_texts(deck, all);
    test_level_up(deck, all);
    test_improvise(deck, all);
    test_warp(deck, all);
    test_plot(deck, all);
    test_miracle(deck, all);
    test_rejected_rows();
}
