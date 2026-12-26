// Engine tests for converge and sunburst (colors of mana spent to cast a spell), mana abilities
// that remove counters, explore, fight and "if that creature would die this turn, exile it
// instead". Fixture cards 240-248.
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_look.h"
#include "mana_abilities.h"
#include "test_support.h"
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

cost_choice with_x(int x) {
    cost_choice choice;
    choice.x = x;
    return choice;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Casts a card from player 0's hand with this pool; returns the stack ID (0 if refused).
    int cast_with(const std::string& name, const mana_pool& pool, std::vector<target> targets = {},
                  const cost_choice& choice = {}, std::optional<mana_pool> allocation = std::nullopt) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice,
                                                  allocation}}))
            return 0;
        return b.priority.stack.empty() ? -1 : b.priority.stack.back().id;
    }
    bool activate(int who, int source, int index, std::vector<target> targets = {}) {
        engine_detail::grant_priority(b, who);
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), {}}});
    }
    int in(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const card_instance& each) { return each.source->card_name == name; }));
    }
    int damage(int id) const { return find_permanent(b, id) ? find_permanent(b, id)->damage_marked : -1; }
    bool tapped(int id) const { return find_permanent(b, id) && find_permanent(b, id)->tapped; }
    void untap(int id) {
        if (permanent* object = find_permanent(b, id)) object->tapped = false;
    }
    // Puts a card onto the battlefield from player 0's hand without casting it.
    int put_from_hand(const std::string& name) {
        const int index = put_in_hand(b, 0, get(name));
        const auto id = engine_detail::move_card(b, b.players[0].hand[index].id, {zone::battlefield});
        return id ? *id : 0;
    }
};

void test_converge_amounts(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // White, blue and black plus two colorless: X is 3.
        fixture f(deck, all);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with("Chromatic Torrent", pool_of(1, 1, 1, 0, 0, 2), {player(1)}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 17 && f.b.players[0].life == 17);
        CHECK(f.b.players[0].hand.size() == hand + 3);
    }
    {   // A color spent twice counts once, and colorless mana has no color: X is 2.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with("Chromatic Torrent", pool_of(2, 0, 0, 0, 1, 2), {at(bear)}) > 0);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, bear) && f.in(f.b.players[1].graveyard, "Grizzly Bear") == 1);
        CHECK(f.b.players[0].life == 18 && f.b.players[0].hand.size() == hand + 2);
    }
    {   // Only colorless mana: X is 0, so nothing happens.
        fixture f(deck, all);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast_with("Chromatic Torrent", pool_of(0, 0, 0, 0, 0, 5), {player(1)}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 20 && f.b.players[0].life == 20 && f.b.players[0].hand.size() == hand);
    }
    {   // With no allocation, the generic cost is paid with as many colors as there are: X is 5.
        fixture f(deck, all);
        CHECK(f.cast_with("Chromatic Torrent", pool_of(3, 1, 2, 1, 1, 4), {player(1)}) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 15 && f.b.players[0].life == 15);
        CHECK(f.b.players[0].mana.white == 2 && f.b.players[0].mana.black == 1 && f.b.players[0].mana.colorless == 4);
    }
    {   // The mana that pays the generic cost is what counts: an exact allocation spends one color.
        fixture f(deck, all);
        CHECK(f.cast_with("Chromatic Torrent", pool_of(1, 1, 1, 1, 1, 4), {player(1)}, {},
                          pool_of(0, 0, 0, 1, 0, 4)) > 0);
        resolve_pending(f.b);
        CHECK(f.b.players[1].life == 19 && f.b.players[0].life == 19);
        CHECK(f.b.players[0].mana.white == 1 && f.b.players[0].mana.green == 1 && f.b.players[0].mana.red == 0);
    }
}

void test_converge_condition(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // X = 2 paid with three colors: a mana value 3 permanent is exiled.
        fixture f(deck, all);
        const int brute = f.field(1, "Arena Brute");
        CHECK(f.cast_with("Spectral Cleansing", pool_of(1, 1, 1, 0, 0, 0), {at(brute)}, with_x(2)) > 0);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, brute) && f.in(f.b.exile, "Arena Brute") == 1);
    }
    {   // One more than the colors spent: it stays.
        fixture f(deck, all);
        const int grappler = f.field(1, "Pit Grappler");
        CHECK(f.cast_with("Spectral Cleansing", pool_of(1, 1, 1, 0, 0, 0), {at(grappler)}, with_x(2)) > 0);
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, grappler) && f.b.exile.empty());
        CHECK(f.in(f.b.players[0].graveyard, "Spectral Cleansing") == 1);
    }
    {   // The same X paid with one color: too few colors for mana value 3.
        fixture f(deck, all);
        const int brute = f.field(1, "Arena Brute");
        CHECK(f.cast_with("Spectral Cleansing", pool_of(3, 0, 0, 0, 0, 0), {at(brute)}, with_x(2)) > 0);
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, brute) && f.b.exile.empty());
    }
    {   // X = 0: one color exiles a mana value 1 artifact. A land can't be targeted.
        fixture f(deck, all);
        const int compass = f.field(1, "Wayfinder Compass");
        const int forest = f.field(1, "Forest");
        CHECK(!f.cast_with("Spectral Cleansing", pool_of(1, 0, 0, 0, 0, 0), {at(forest)}, with_x(0)));
        f.b.players[0].hand.clear();
        CHECK(f.cast_with("Spectral Cleansing", pool_of(1, 0, 0, 0, 0, 0), {at(compass)}, with_x(0)) > 0);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, compass) && find_permanent(f.b, forest));
    }
}

void test_sunburst(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Two colors: two charge counters.
        fixture f(deck, all);
        CHECK(f.cast_with("Prism Lattice", pool_of(1, 1, 0, 0, 0, 1)) > 0);
        resolve_pending(f.b);
        const int lattice = f.first(0, "Prism Lattice");
        CHECK(lattice > 0 && f.counters(lattice, "charge") == 2);
    }
    {   // Colorless mana only: none.
        fixture f(deck, all);
        CHECK(f.cast_with("Prism Lattice", pool_of(0, 0, 0, 0, 0, 3)) > 0);
        resolve_pending(f.b);
        const int lattice = f.first(0, "Prism Lattice");
        CHECK(lattice > 0 && f.counters(lattice, "charge") == 0);
    }
    {   // Not cast: no mana was spent on it.
        fixture f(deck, all);
        const int lattice = f.put_from_hand("Prism Lattice");
        CHECK(lattice > 0 && f.counters(lattice, "charge") == 0);
    }
    {   // A creature gets +1/+1 counters: four colors make a 4/4.
        fixture f(deck, all);
        CHECK(f.cast_with("Chroma Golem", pool_of(1, 1, 1, 1, 0, 0)) > 0);
        resolve_pending(f.b);
        const int golem = f.first(0, "Chroma Golem");
        CHECK(golem > 0 && f.counters(golem, "+1/+1") == 4 && f.counters(golem, "charge") == 0);
        CHECK(golem > 0 && current_power(f.b, *find_permanent(f.b, golem)) == 4);
    }
    {   // With no colors it is a 0/0 and dies.
        fixture f(deck, all);
        CHECK(f.cast_with("Chroma Golem", pool_of(0, 0, 0, 0, 0, 4)) > 0);
        resolve_pending(f.b);
        CHECK(f.count(0, "Chroma Golem") == 0 && f.in(f.b.players[0].graveyard, "Chroma Golem") == 1);
    }
}

void test_counter_mana_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // {T}, Remove a charge counter: Add {C}{C}. With none left it can't be activated.
        fixture f(deck, all);
        CHECK(f.cast_with("Prism Lattice", pool_of(1, 1, 0, 0, 0, 1)) > 0);
        resolve_pending(f.b);
        const int lattice = f.first(0, "Prism Lattice");
        engine_detail::grant_priority(f.b, 0);
        CHECK(activate_mana_ability(f.b, 0, lattice, 1));
        CHECK(f.b.players[0].mana.colorless == 2 && f.counters(lattice, "charge") == 1);
        CHECK(f.tapped(lattice));
        CHECK(!activate_mana_ability(f.b, 0, lattice, 1));   // tapped
        f.untap(lattice);
        CHECK(activate_mana_ability(f.b, 0, lattice, 1));
        CHECK(f.b.players[0].mana.colorless == 4 && f.counters(lattice, "charge") == 0);
        CHECK(find_permanent(f.b, lattice) && find_permanent(f.b, lattice)->counters.count("charge") == 0);   // no empty entry left behind
        // No "sacrifice it" on this one: it stays with no counters.
        CHECK(find_permanent(f.b, lattice) != nullptr);
        f.untap(lattice);
        CHECK(!activate_mana_ability(f.b, 0, lattice, 1));
        CHECK(f.b.players[0].mana.colorless == 4 && !f.tapped(lattice));
    }
    {   // A land entering with two counters, sacrificed once the last one is removed.
        fixture f(deck, all);
        const int index = put_in_hand(f.b, 0, f.get("Ore Vein"));
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}));
        const int vein = f.first(0, "Ore Vein");
        CHECK(vein > 0 && f.counters(vein, "ore") == 2);
        CHECK(activate_mana_ability(f.b, 0, vein, 1));
        CHECK(f.b.players[0].mana.red == 1 && f.counters(vein, "ore") == 1 && find_permanent(f.b, vein));
        f.untap(vein);
        CHECK(activate_mana_ability(f.b, 0, vein, 1));
        CHECK(f.b.players[0].mana.red == 2 && !find_permanent(f.b, vein));
        CHECK(f.in(f.b.players[0].graveyard, "Ore Vein") == 1);
    }
    {   // One with no counters can't pay, so it isn't sacrificed either.
        fixture f(deck, all);
        const int vein = f.field(0, "Ore Vein");
        CHECK(!activate_mana_ability(f.b, 0, vein, 1));
        CHECK(find_permanent(f.b, vein) && !f.tapped(vein) && f.b.players[0].mana.total() == 0);
    }
}

void test_explore(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // A land is revealed: it goes to hand, and the creature gets no counter.
        fixture f(deck, all);
        const int compass = f.field(0, "Wayfinder Compass");
        const int bear = f.field(0, "Grizzly Bear");
        put_on_library_top(f.b, 0, f.get("Forest"));
        const auto library = f.b.players[0].library.size();
        const int forests = f.in(f.b.players[0].hand, "Forest");
        f.b.players[0].mana.colorless = 1;
        CHECK(!f.activate(0, compass, 1, {at(f.field(1, "Grizzly Bear"))}));   // a creature you control
        CHECK(f.activate(0, compass, 1, {at(bear)}));
        resolve_pending(f.b);
        CHECK(f.counters(bear, "+1/+1") == 0 && f.in(f.b.players[0].hand, "Forest") == forests + 1);
        CHECK(f.b.players[0].library.size() == library - 1 && !library_look_for(f.b, 0));
        // It was revealed: the opponent knows that hand card.
        CHECK(f.b.players[0].hand_seen_by_opponent.size() == 1 &&
              f.b.players[0].hand_seen_by_opponent.front() == f.b.players[0].hand.back().id);
    }
    for (const bool keep : {false, true}) {   // A nonland card: a +1/+1 counter, then top or graveyard.
        fixture f(deck, all);
        const int compass = f.field(0, "Wayfinder Compass");
        const int bear = f.field(0, "Grizzly Bear");
        const int top = put_on_library_top(f.b, 0, f.get("Searing Hold"));
        const auto library = f.b.players[0].library.size();
        f.b.players[0].mana.colorless = 1;
        CHECK(f.activate(0, compass, 1, {at(bear)}));
        resolve_pending(f.b);
        CHECK(f.counters(bear, "+1/+1") == 1);
        const auto view = library_look_for(f.b, 0);
        CHECK(view && view->cards.size() == 1 && view->cards.front().object_id == top &&
              view->spec.mode == look_mode::surveil);
        if (!view) continue;
        // Revealed: the opponent has seen it.
        const auto& seen = f.b.players[0].library_seen_by[1];
        CHECK(std::count(seen.begin(), seen.end(), top) == 1);
        library_look_choice choice;
        (keep ? choice.top : choice.graveyard).push_back(top);
        CHECK(apply_game_action(f.b, {0, look_action{view->request_id, choice}}));
        resolve_pending(f.b);
        CHECK(f.in(f.b.players[0].graveyard, "Searing Hold") == (keep ? 0 : 1));
        CHECK(f.b.players[0].library.size() == (keep ? library : library - 1));
        CHECK(!keep || f.b.players[0].library.back().id == top);
    }
    {   // An empty library reveals nothing: the counter, and no choice.
        fixture f(deck, all);
        const int compass = f.field(0, "Wayfinder Compass");
        const int bear = f.field(0, "Grizzly Bear");
        f.b.players[0].library.clear();
        f.b.players[0].mana.colorless = 1;
        CHECK(f.activate(0, compass, 1, {at(bear)}));
        resolve_pending(f.b);
        CHECK(f.counters(bear, "+1/+1") == 1 && !library_look_for(f.b, 0) && f.b.players[0].hand.size() == 7);
    }
}

void test_fight(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Each deals damage equal to its power to the other.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int mine = f.field(0, "Grizzly Bear");
        CHECK(f.cast_with("Arena Brute", pool_of(0, 0, 0, 1, 0, 2)) > 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(pass_pair(f.b));
        CHECK(trigger_choice_player(f.b) == 0);
        CHECK(!apply_game_action(f.b, {0, trigger_action{0, {at(mine)}}}));   // a creature an opponent controls
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        resolve_pending(f.b);
        const int brute = f.first(0, "Arena Brute");
        CHECK(!find_permanent(f.b, bear) && f.in(f.b.players[1].graveyard, "Grizzly Bear") == 1);
        CHECK(f.damage(brute) == 2 && f.damage(mine) == 0);
    }
    {   // "Up to one": with no target nothing happens.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with("Arena Brute", pool_of(0, 0, 0, 1, 0, 2)) > 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(pass_pair(f.b));
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {target{}}}}));
        resolve_pending(f.b);
        CHECK(f.damage(bear) == 0 && f.damage(f.first(0, "Arena Brute")) == 0);
    }
    {   // The fighter has left: no damage either way.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with("Arena Brute", pool_of(0, 0, 0, 1, 0, 2)) > 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(pass_pair(f.b));
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        engine_detail::move_card(f.b, f.first(0, "Arena Brute"), {zone::hand});
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, bear) && f.damage(bear) == 0);
    }
    {   // An activated fight whose loser is exiled instead of dying. Damage is power, not toughness.
        fixture f(deck, all);
        const int grappler = f.field(0, "Pit Grappler");
        const int warden = f.field(1, "Hearth Warden");
        f.b.players[0].mana.colorless = 2;
        CHECK(f.activate(0, grappler, 1, {at(warden)}));
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, warden) && f.in(f.b.exile, "Hearth Warden") == 1);
        CHECK(f.in(f.b.players[1].graveyard, "Hearth Warden") == 0 && f.damage(grappler) == 2);
    }
    {   // The fighter is no longer a creature: no damage either way (rule 701.14b).
        fixture f(deck, all);
        const int grappler = f.field(0, "Pit Grappler");
        const int bear = f.field(1, "Grizzly Bear");
        f.b.players[0].mana.colorless = 2;
        CHECK(f.activate(0, grappler, 1, {at(bear)}));
        find_permanent(f.b, grappler)->source = card_ref{f.get("Wayfinder Compass")};
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, bear) && f.damage(bear) == 0 && f.damage(grappler) == 0);
        // The exile-instead effect was still set up as the ability resolved.
        engine_detail::move_card(f.b, bear, engine_detail::sacrifice_destination());
        CHECK(f.in(f.b.exile, "Grizzly Bear") == 1);
    }
}

void test_exile_if_dies(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Lethal damage: exiled instead of put into the graveyard.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with("Searing Hold", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0);
        resolve_pending(f.b);
        CHECK(!find_permanent(f.b, bear) && f.in(f.b.exile, "Grizzly Bear") == 1);
        CHECK(f.in(f.b.players[1].graveyard, "Grizzly Bear") == 0);
    }
    {   // It survives, then dies another way the same turn: still exiled.
        fixture f(deck, all);
        const int brute = f.field(1, "Arena Brute");
        const int other = f.field(1, "Grizzly Bear");
        CHECK(f.cast_with("Searing Hold", pool_of(0, 0, 0, 1, 0, 0), {at(brute)}) > 0);
        resolve_pending(f.b);
        CHECK(f.damage(brute) == 2);
        engine_detail::move_card(f.b, other, engine_detail::sacrifice_destination());
        engine_detail::move_card(f.b, brute, engine_detail::sacrifice_destination());
        CHECK(f.in(f.b.exile, "Arena Brute") == 1 && f.in(f.b.players[1].graveyard, "Arena Brute") == 0);
        // Only that creature.
        CHECK(f.in(f.b.players[1].graveyard, "Grizzly Bear") == 1);
    }
    {   // "This turn": from the next turn it dies as usual.
        fixture f(deck, all);
        const int brute = f.field(1, "Arena Brute");
        CHECK(f.cast_with("Searing Hold", pool_of(0, 0, 0, 1, 0, 0), {at(brute)}) > 0);
        resolve_pending(f.b);
        f.next_upkeep_of(1);
        CHECK(find_permanent(f.b, brute) && f.damage(brute) == 0);
        engine_detail::move_card(f.b, brute, engine_detail::sacrifice_destination());
        CHECK(f.in(f.b.players[1].graveyard, "Arena Brute") == 1 && f.b.exile.empty());
    }
    {   // No longer a creature: going to the graveyard isn't that creature dying.
        fixture f(deck, all);
        const int brute = f.field(1, "Arena Brute");
        CHECK(f.cast_with("Searing Hold", pool_of(0, 0, 0, 1, 0, 0), {at(brute)}) > 0);
        resolve_pending(f.b);
        find_permanent(f.b, brute)->source = card_ref{f.get("Wayfinder Compass")};
        engine_detail::move_card(f.b, brute, engine_detail::sacrifice_destination());
        CHECK(f.in(f.b.players[1].graveyard, "Wayfinder Compass") == 1 && f.b.exile.empty());
    }
    {   // Leaving the battlefield another way isn't dying.
        fixture f(deck, all);
        const int brute = f.field(1, "Arena Brute");
        CHECK(f.cast_with("Searing Hold", pool_of(0, 0, 0, 1, 0, 0), {at(brute)}) > 0);
        resolve_pending(f.b);
        engine_detail::move_card(f.b, brute, {zone::hand});
        CHECK(f.in(f.b.players[1].hand, "Arena Brute") == 1 && f.b.exile.empty());
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'player', target_filter = NULL WHERE card_id = 245", "explore a player"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 245", "explore amount"},
        {"UPDATE card_effects SET target = 'any', target_filter = NULL WHERE card_id = 246", "fight any target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 246", "fight amount"},
        {"UPDATE card_effects SET action = 'fight', amount = 0 WHERE card_id = 247", "fight on an instant"},
        {"UPDATE card_effects SET action = 'fight' WHERE card_id = 245", "fight on a noncreature"},
        {"UPDATE card_effects SET exile_if_dies = 1 WHERE card_id = 240 AND position = 2", "exile_if_dies on a draw"},
        {"UPDATE card_effects SET exile_if_dies = 1 WHERE card_id = 240 AND position = 1",
         "exile_if_dies on damage to any target"},
        {"UPDATE card_effects SET exile_if_dies = 1 WHERE card_id = 241", "exile_if_dies on an exile"},
        {"UPDATE card_effects SET exile_if_dies = 1 WHERE card_id = 245", "exile_if_dies on an explore"},
        {"UPDATE card_effects SET action = 'damage', amount_from = 'colors_spent' WHERE card_id = 246",
         "colors_spent on a permanent's trigger"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 240 AND position = 1", "colors_spent with an amount"},
        {"UPDATE card_effects SET amount_from = 'colors_spent' WHERE card_id = 241", "colors_spent on an exile"},
        {"UPDATE card_effects SET condition = 'target_mv_at_most_colors_spent' WHERE card_id = 246",
         "converge condition on a trigger"},
        {"UPDATE card_effects SET condition = 'target_mv_at_most_colors_spent' WHERE card_id = 240 AND position = 1",
         "converge condition on any target"},
        {"UPDATE card_mana_abilities SET remove_counter_kind = NULL WHERE card_id = 242",
         "a counter count without a kind"},
        {"UPDATE card_mana_abilities SET remove_counter_count = 0 WHERE card_id = 242", "a counter kind without a count"},
        {"UPDATE card_mana_abilities SET remove_counter_kind = 'any' WHERE card_id = 242", "any counter kind"},
        {"UPDATE card_mana_abilities SET sacrifice_if_no_counters = 1, remove_counter_kind = NULL, "
         "remove_counter_count = 0 WHERE card_id = 242",
         "sacrifice_if_no_counters without counters"},
        {"UPDATE card_mana_abilities SET sacrifice_source = 1 WHERE card_id = 244",
         "removing counters from a sacrificed source"},
        {"UPDATE card_entering_counters SET amount = 2 WHERE card_id = 242", "sunburst with an amount"},
        {"UPDATE card_entering_counters SET per_x = 1 WHERE card_id = 242", "sunburst and per_x"},
        {"UPDATE card_entering_counters SET counter_kind = '+1/+1' WHERE card_id = 242",
         "sunburst +1/+1 counters on a noncreature"},
        {"UPDATE card_entering_counters SET counter_kind = 'charge' WHERE card_id = 243",
         "sunburst charge counters on a creature"},
        {"UPDATE card_entering_counters SET per_color_spent = 1, amount = NULL, counter_kind = 'charge' "
         "WHERE card_id = 244",
         "sunburst on a land"},
        {"INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (247, 'charge', 1)",
         "entering counters on an instant"},
    };
    expect_rejected_rows(cases, "converge, explore and fight rows");
}
}

void run_converge_explore_fight_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Converge, sunburst, counter mana costs, explore and fight\n";
    test_converge_amounts(deck, all);
    test_converge_condition(deck, all);
    test_sunburst(deck, all);
    test_counter_mana_costs(deck, all);
    test_explore(deck, all);
    test_fight(deck, all);
    test_exile_if_dies(deck, all);
    test_rejected_rows();
}
