// Behaviour tests for the Stage 7 part 2 (lane D) cube cards: Crucible of Worlds, Icetill
// Explorer, Narset, Parter of Veils, Teferi, Time Raveler and Leovold, Emissary of Trest.
#include "game_actions.h"
#include "library_look.h"
#include "optional_choice.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7g_cards_with_tests = {
    "Crucible of Worlds", "Icetill Explorer", "Narset, Parter of Veils", "Teferi, Time Raveler",
    "Leovold, Emissary of Trest"};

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
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int loyalty(int id) const { return counters(id, "loyalty"); }
    bool from_graveyard(int who, int id) {
        return apply_game_action(b, {who, graveyard_cast_action{id, {}, std::nullopt, {}}});
    }
    bool play_land(int who, const std::string& name) {
        const int index = put_in_hand(b, who, get(name));
        return apply_game_action(b, {who, play_action{b.players[who].hand[index].id}});
    }
    int start_with_priority(int who, const std::string& name, const mana_pool& pool, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return start(who, name, pool, std::move(targets));
    }
    bool in_hand(int who, const std::string& name) const {
        const auto& hand = b.players[who].hand;
        return std::any_of(hand.begin(), hand.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    bool in_graveyard(int who, int id) const {
        const auto& zone = b.players[who].graveyard;
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.id == id; });
    }
    // Replaces a library with these cards, listed from the bottom up. Returns their IDs in that order.
    std::vector<int> set_library(int who, const std::vector<std::string>& bottom_up) {
        b.players[who].library.clear();
        std::vector<int> ids;
        for (const auto& name : bottom_up) ids.push_back(put_on_library_top(b, who, get(name)));
        return ids;
    }
    // Triggered abilities waiting or on the stack.
    int triggers() const {
        const auto& stack = b.priority.stack;
        return static_cast<int>(b.priority.pending.size()) +
               static_cast<int>(std::count_if(stack.begin(), stack.end(), [](const stack_entry& each) {
                   return each.kind == stack_entry_kind::trigger;
               }));
    }
    // Answers the pending "you may" and lets everything resolve.
    bool answer(int who, bool accept) {
        resolve_pending(b);
        const auto view = optional_choice_for(b, who);
        if (!view || !choose_optional(b, who, view->request_id, accept)) return false;
        resolve_pending(b);
        return true;
    }
};

void test_crucible(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Crucible of Worlds";
    fixture f(deck, all);
    const card printed = f.get(name);
    report(printed.has_type(card_type::artifact) && printed.types.size() == 1 && printed.statics.size() == 1, name,
           "an artifact with one static ability");
    f.b.players[0].lands_played_this_turn = 0;
    const int forest = add_to_graveyard(f.b, 0, f.get("Forest"));
    const int mountain = add_to_graveyard(f.b, 0, f.get("Mountain"));
    report(!f.from_graveyard(0, forest), name, "no land from the graveyard without it");
    report(!f.cast(name, pool_of(0, 0, 0, 0, 0, 2)), name, "not for {2}");
    report(f.cast(name, pool_of(0, 0, 0, 0, 0, 3)), name, "cast for {3}");
    report(f.from_graveyard(0, forest) && f.first(0, "Forest") != 0 && !f.in_graveyard(0, forest), name,
           "plays a land from the graveyard");
    report(!f.from_graveyard(0, mountain), name, "it is the turn's land play");
    // An opponent's Crucible doesn't let you.
    fixture g(deck, all);
    g.field(1, name);
    g.b.players[0].lands_played_this_turn = 0;
    const int land = add_to_graveyard(g.b, 0, g.get("Mountain"));
    report(!g.from_graveyard(0, land), name, "only its controller");
}

void test_icetill_explorer(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Icetill Explorer";
    fixture f(deck, all);
    const card printed = f.get(name);
    report(printed.power == 2 && printed.toughness == 4 && printed.has_subtype("Insect") &&
           printed.has_subtype("Scout"), name, "a 2/4 Insect Scout");
    report(!f.cast(name, pool_of(0, 0, 0, 0, 1, 2)), name, "not without {G}{G}");
    const auto library = f.b.players[0].library.size();
    report(f.cast(name, pool_of(0, 0, 0, 0, 2, 2)), name, "cast for {2}{G}{G}");
    report(f.b.players[0].library.size() == library, name, "a creature entering isn't landfall");
    f.b.players[0].lands_played_this_turn = 0;
    f.set_library(0, {"Divination", "Grizzly Bear", "Lightning Bolt", "Forest"});
    const auto graveyard = f.b.players[0].graveyard.size();
    report(f.play_land(0, "Mountain"), name, "a land from hand");
    resolve_pending(f.b);
    report(f.b.players[0].library.size() == 3 && f.b.players[0].graveyard.size() == graveyard + 1 &&
           f.b.players[0].graveyard.back().source->card_name == "Forest", name, "landfall: mill the top card");
    const int from_yard = add_to_graveyard(f.b, 0, f.get("Forest"));
    report(f.from_graveyard(0, from_yard), name, "an additional land, from the graveyard");
    resolve_pending(f.b);
    report(f.b.players[0].library.size() == 2, name, "landfall again");
    report(!f.play_land(0, "Mountain"), name, "two land plays, not three");
    // An opponent's land doesn't trigger it.
    f.next_upkeep_of(1);
    advance_to(f.b, turn_step::main1);
    const auto mine = f.b.players[0].library.size();
    const auto theirs = f.b.players[1].library.size();
    report(f.play_land(1, "Forest"), name, "the opponent plays a land");
    resolve_pending(f.b);
    report(f.b.players[0].library.size() == mine && f.b.players[1].library.size() == theirs, name,
           "nobody mills for an opponent's land");
    report(f.b.players[1].lands_played_this_turn == 1 &&
           !f.play_land(1, "Mountain"), name, "the extra land play is only its controller's");
}

void test_narset(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Narset, Parter of Veils";
    {   // Each opponent can't draw more than one card each turn.
        fixture f(deck, all);
        const card printed = f.get(name);
        report(printed.loyalty == 5 && printed.has_type(card_type::planeswalker) &&
               printed.has_supertype(card_supertype::legendary), name, "a legendary planeswalker with loyalty 5");
        report(!f.cast(name, pool_of(0, 1, 0, 0, 0, 1)), name, "not without {U}{U}");
        report(f.cast(name, pool_of(0, 2, 0, 0, 0, 1)), name, "cast for {1}{U}{U}");
        report(f.loyalty(f.first(0, name)) == 5, name, "enters with 5 loyalty");
        f.b.players[0].cards_drawn_this_turn = f.b.players[1].cards_drawn_this_turn = 0;
        const auto theirs = f.b.players[1].hand.size();
        const auto mine = f.b.players[0].hand.size();
        engine_detail::draw_cards(f.b, 1, 2);
        engine_detail::draw_cards(f.b, 1, 1);
        report(f.b.players[1].hand.size() == theirs + 1, name, "the opponent draws one card this turn");
        engine_detail::draw_cards(f.b, 0, 2);
        report(f.b.players[0].hand.size() == mine + 2, name, "its controller draws both");
        f.next_upkeep_of(1);
        advance_to(f.b, turn_step::main1);
        report(f.b.players[1].hand.size() == 1, name, "the opponent's draw step still draws");
        engine_detail::draw_cards(f.b, 1, 1);
        report(f.b.players[1].hand.size() == 1, name, "but nothing after it");
    }
    {   // −2: the top four; a noncreature, nonland card may go to hand; the rest on the bottom.
        fixture f(deck, all);
        const int narset = f.field(0, name);
        find_permanent(f.b, narset)->counters["loyalty"] = 5;
        const auto ids = f.set_library(0, {"Healing Salve", "Grizzly Bear", "Forest", "Divination", "Lightning Bolt"});
        f.b.players[0].hand.clear();
        engine_detail::shuffle_library(f.b, 1);   // moves the random state on, so the order below isn't kept
        report(f.activate(0, narset, 1), name, "-2");
        resolve_pending(f.b);
        report(f.loyalty(narset) == 3, name, "loyalty 3");
        const auto view = library_look_for(f.b, 0);
        report(view && view->cards.size() == 4, name, "looks at the top four");
        if (view) {
            const auto can_take = [&](int id) {
                for (const auto& each : view->cards)
                    if (each.object_id == id) return each.can_take;
                return false;
            };
            report(can_take(ids[3]) && can_take(ids[4]) && !can_take(ids[1]) && !can_take(ids[2]), name,
                   "only a noncreature, nonland card");
            library_look_choice two;
            two.hand = {ids[3], ids[4]};
            two.bottom = {ids[1], ids[2]};
            report(!choose_library_look(f.b, 0, view->request_id, two), name, "not two");
            library_look_choice bear;
            bear.hand = {ids[1]};
            bear.bottom = {ids[2], ids[3], ids[4]};
            report(!choose_library_look(f.b, 0, view->request_id, bear), name, "not a creature");
            library_look_choice choice;
            choice.hand = {ids[4]};
            choice.bottom = {ids[1], ids[2], ids[3]};
            report(choose_library_look(f.b, 0, view->request_id, choice), name, "Lightning Bolt to hand");
        }
        resolve_pending(f.b);
        const auto& library = f.b.players[0].library;
        report(f.in_hand(0, "Lightning Bolt") && f.b.players[0].hand.size() == 1, name, "one card to hand");
        std::vector<int> bottom;
        for (std::size_t i = 0; i < 3 && i < library.size(); ++i) bottom.push_back(library[i].id);
        std::sort(bottom.begin(), bottom.end());
        std::vector<int> expected{ids[1], ids[2], ids[3]};
        std::sort(expected.begin(), expected.end());
        report(library.size() == 4 && bottom == expected && library.back().id == ids[0], name,
               "the rest on the bottom");
        // In a random order, not the order chosen (bottom.back() would be the bottom card).
        report(library.size() == 4 && !(library[0].id == ids[3] && library[1].id == ids[2] && library[2].id == ids[1]),
               name, "in a random order");
        // May take none.
        fixture g(deck, all);
        const int other = g.field(0, name);
        find_permanent(g.b, other)->counters["loyalty"] = 5;
        g.set_library(0, {"Grizzly Bear", "Divination"});
        g.b.players[0].hand.clear();
        report(g.activate(0, other, 1), name, "-2 again");
        resolve_pending(g.b);
        const auto small = library_look_for(g.b, 0);
        if (small) {
            library_look_choice none;
            for (const auto& each : small->cards) none.bottom.push_back(each.object_id);
            report(choose_library_look(g.b, 0, small->request_id, none), name, "may take nothing");
        } else {
            report(false, name, "a look at a short library");
        }
        report(g.b.players[0].hand.empty() && g.b.players[0].library.size() == 2, name, "nothing to hand");
    }
}

void test_teferi(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Teferi, Time Raveler";
    {   // Each opponent can cast spells only any time they could cast a sorcery.
        fixture f(deck, all);
        const card printed = f.get(name);
        report(printed.loyalty == 4 && printed.has_type(card_type::planeswalker) &&
               printed.has_supertype(card_supertype::legendary), name, "a legendary planeswalker with loyalty 4");
        report(!f.cast(name, pool_of(1, 0, 0, 0, 0, 2)), name, "not without {U}");
        report(f.cast(name, pool_of(1, 1, 0, 0, 0, 1)), name, "cast for {1}{W}{U}");
        report(f.loyalty(f.first(0, name)) == 4, name, "enters with 4 loyalty");
        report(!f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}), name,
               "the opponent can't cast an instant on your turn");
        report(f.start_with_priority(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name,
               "you can");
        report(!f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}), name,
               "nor in response");
        resolve_pending(f.b);
        f.next_upkeep_of(1);
        report(!f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}), name,
               "nor in their own upkeep");
        advance_to(f.b, turn_step::main1);
        report(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0, name,
               "in their main phase with an empty stack, yes");
        resolve_pending(f.b);
    }
    {   // +1: until your next turn, sorceries as though they had flash.
        fixture f(deck, all);
        const int teferi = f.field(0, name);
        find_permanent(f.b, teferi)->counters["loyalty"] = 4;
        f.next_upkeep_of(1);
        report(!f.start_with_priority(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)), name,
               "no sorcery on the opponent's turn before +1");
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        const auto hand = f.b.players[0].hand.size();
        report(f.activate(0, teferi, 1), name, "+1");
        resolve_pending(f.b);
        report(f.loyalty(teferi) == 5 && f.b.players[0].hand.size() == hand, name, "loyalty 5, no card drawn");
        report(f.start(0, "Healing Salve", pool_of(1, 0, 0, 0, 0, 0)) > 0 &&
               f.start(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)) > 0, name, "a sorcery in response");
        resolve_pending(f.b);
        f.next_upkeep_of(1);
        report(f.start_with_priority(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)) > 0, name,
               "a sorcery on the opponent's turn");
        resolve_pending(f.b);
        report(!f.start_with_priority(1, "Divination", pool_of(0, 1, 0, 0, 0, 2)), name,
               "the opponent's sorcery, not in your window");
        f.next_upkeep_of(0);
        report(!f.start_with_priority(0, "Divination", pool_of(0, 1, 0, 0, 0, 2)), name,
               "it ends as your next turn begins");
    }
    {   // −3: return up to one target artifact, creature, or enchantment to its owner's hand. Draw a card.
        fixture f(deck, all);
        const int teferi = f.field(0, name);
        find_permanent(f.b, teferi)->counters["loyalty"] = 4;
        const int bear = f.field(1, "Grizzly Bear");
        const int land = f.field(1, "Mountain");
        const auto hand = f.b.players[0].hand.size();
        report(!f.activate(0, teferi, 2, {at(land)}), name, "-3 can't target a land");
        report(!f.activate(0, teferi, 2, {at(teferi)}), name, "nor a planeswalker");
        report(f.activate(0, teferi, 2, {at(bear)}), name, "-3 on a creature");
        resolve_pending(f.b);
        report(f.loyalty(teferi) == 1 && !find_permanent(f.b, bear) && f.in_hand(1, "Grizzly Bear"), name,
               "the creature goes to its owner's hand");
        report(f.b.players[0].hand.size() == hand + 1, name, "draw a card");
        fixture g(deck, all);
        const int other = g.field(0, name);
        find_permanent(g.b, other)->counters["loyalty"] = 4;
        const int ring = g.field(1, "Sol Ring");
        report(g.activate(0, other, 2, {at(ring)}), name, "-3 on an artifact");
        resolve_pending(g.b);
        report(!find_permanent(g.b, ring) && g.in_hand(1, "Sol Ring"), name, "an artifact returns");
        fixture h(deck, all);
        const int third = h.field(0, name);
        find_permanent(h.b, third)->counters["loyalty"] = 4;
        const auto before = h.b.players[0].hand.size();
        report(h.activate(0, third, 2, {target{}}), name, "-3 with no target");
        resolve_pending(h.b);
        report(h.b.players[0].hand.size() == before + 1, name, "still draws a card");
        fixture e(deck, all);
        const int fourth = e.field(0, name);
        find_permanent(e.b, fourth)->counters["loyalty"] = 4;
        const int sigil = e.field(1, "Hushing Sigil");
        report(e.activate(0, fourth, 2, {at(sigil)}), name, "-3 on an enchantment");
        resolve_pending(e.b);
        report(!find_permanent(e.b, sigil) && e.in_hand(1, "Hushing Sigil"), name, "an enchantment returns");
    }
}

void test_leovold(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Leovold, Emissary of Trest";
    {   // Each opponent can't draw more than one card each turn.
        fixture f(deck, all);
        const card printed = f.get(name);
        report(printed.power == 3 && printed.toughness == 3 && printed.has_supertype(card_supertype::legendary) &&
               printed.has_subtype("Elf") && printed.has_subtype("Advisor"), name, "a legendary 3/3 Elf Advisor");
        report(!f.cast(name, pool_of(0, 1, 1, 0, 0, 1)), name, "not without {G}");
        report(f.cast(name, pool_of(0, 1, 1, 0, 1, 0)), name, "cast for {B}{G}{U}");
        f.b.players[0].cards_drawn_this_turn = f.b.players[1].cards_drawn_this_turn = 0;
        const auto theirs = f.b.players[1].hand.size();
        const auto mine = f.b.players[0].hand.size();
        engine_detail::draw_cards(f.b, 1, 3);
        engine_detail::draw_cards(f.b, 0, 3);
        report(f.b.players[1].hand.size() == theirs + 1 && f.b.players[0].hand.size() == mine + 3, name,
               "the opponent draws one; you draw all three");
    }
    {   // You become the target of an opponent's spell: you may draw a card.
        fixture f(deck, all);
        f.field(0, name);
        const auto hand = f.b.players[0].hand.size();
        report(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0 &&
               f.triggers() == 1, name, "an opponent's Bolt at you triggers it");
        report(f.answer(0, true), name, "you may draw");
        report(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].life == 17, name,
               "a card drawn, before the Bolt resolves");
        report(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0, name,
               "another Bolt");
        report(f.answer(0, false) && f.b.players[0].hand.size() == hand + 1, name, "declined: no card");
        report(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0 &&
               f.triggers() == 0, name, "not when the opponent targets themself");
        resolve_pending(f.b);
        report(f.start_with_priority(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)}) > 0 &&
               f.triggers() == 0, name, "not your own spell");
        resolve_pending(f.b);
    }
    {   // A permanent you control becomes the target of an opponent's spell or ability.
        fixture f(deck, all);
        const int leovold = f.field(0, name);
        const int bear = f.field(0, "Grizzly Bear");
        const int theirs = f.field(1, "Grizzly Bear");
        const auto hand = f.b.players[0].hand.size();
        report(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0 &&
               f.triggers() == 1, name, "your creature targeted: it triggers");
        report(f.answer(0, true) && f.b.players[0].hand.size() == hand + 1 && !find_permanent(f.b, bear), name,
               "draw, then the Bolt resolves");
        report(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(theirs)}) > 0 &&
               f.triggers() == 0, name, "not the opponent's own creature");
        resolve_pending(f.b);
        const int another = f.field(0, "Grizzly Bear");
        report(f.start_with_priority(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(another)}) > 0 &&
               f.triggers() == 0, name, "not your own spell at your creature");
        resolve_pending(f.b);
        report(f.start_with_priority(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(leovold)}) > 0 &&
               f.triggers() == 1, name, "Leovold itself targeted");
        report(f.answer(0, true) && f.b.players[0].hand.size() == hand + 2, name, "draw again");
        // An opponent's activated ability.
        fixture g(deck, all);
        const int mine = g.field(0, name);
        const int bombardment = g.field(1, "Goblin Bombardment");
        const int fodder = g.field(1, "Grizzly Bear");
        const auto before = g.b.players[0].hand.size();
        engine_detail::grant_priority(g.b, 1);
        activation_payment payment;
        payment.choice.sacrifice_ids = {fodder};
        report(apply_game_action(g.b, {1, activate_action{bombardment, 1, {at(mine)}, payment}}) &&
                   g.triggers() == 1, name, "an opponent's ability triggers it");
        report(g.answer(0, true) && g.b.players[0].hand.size() == before + 1, name, "draw a card");
        // A noncreature permanent: Strip Mine at your land.
        fixture h(deck, all);
        h.field(0, name);
        const int land = h.field(0, "Forest");
        const int mine_strip = h.field(1, "Strip Mine");
        const auto count = h.b.players[0].hand.size();
        engine_detail::grant_priority(h.b, 1);
        report(apply_game_action(h.b, {1, activate_action{mine_strip, 1, {at(land)}, {}}}) &&
                   h.triggers() == 1, name, "your land targeted: it triggers");
        report(h.answer(0, true) && h.b.players[0].hand.size() == count + 1 && !find_permanent(h.b, land), name,
               "draw a card; the land is destroyed");
    }
}
}

void run_cube_stage7g_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 2 (lane D)\n";
    test_crucible(deck, all);
    test_icetill_explorer(deck, all);
    test_narset(deck, all);
    test_teferi(deck, all);
    test_leovold(deck, all);
}
