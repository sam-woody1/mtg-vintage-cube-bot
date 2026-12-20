// Behaviour tests for the Stage 7 part 5 (lane M) cube cards: Auras and "For Mirrodin!".
// Animate Dead, Necromancy and Glimmer Lens.
#include "abilities.h"
#include "auras.h"
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "stack.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7p_cards_with_tests = {"Animate Dead", "Necromancy", "Glimmer Lens"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int attached(int id) const {
        const auto* object = find_permanent(b, id);
        return object ? object->attached_to : -1;
    }
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    bool in_graveyard_named(int player, const std::string& name) const {
        const auto& cards = b.players[player].graveyard;
        return std::any_of(cards.begin(), cards.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
};

void test_animate_dead(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Animate Dead";
    fixture f(deck, all);
    const int strix = add_to_graveyard(f.b, 1, f.get("Baleful Strix"));
    const int land = add_to_graveyard(f.b, 1, f.get("Forest"));
    const mana_pool cost = pool_of(0, 0, 1, 0, 0, 1);
    report(f.start(0, name, cost, {in_graveyard(land)}) == 0, name, "enchant creature card in a graveyard");
    f.b.players[0].hand.clear();
    const std::size_t hand = f.b.players[0].hand.size();
    report(f.cast(name, cost, {in_graveyard(strix)}), name, "casts on a creature card in an opponent's graveyard");
    const int aura = f.first(0, name);
    const int returned = f.first(0, "Baleful Strix");
    report(aura != 0 && returned != 0 && f.attached(aura) == returned, name,
           "returns it under your control, enchanted");
    report(f.power(returned) == 0, name, "enchanted creature gets -1/-0");
    report(f.b.players[0].hand.size() == hand + 1, name, "the creature's own enters trigger (Baleful Strix draws)");
    // Animate Dead leaves: that creature's controller sacrifices it; it goes to its owner's graveyard.
    f.b.players[0].hand.clear();
    report(f.cast("Vindicate", pool_of(1, 0, 1, 0, 0, 1), {at(aura)}), name, "Vindicate it");
    report(!find_permanent(f.b, aura) && !find_permanent(f.b, returned) && f.in_graveyard_named(1, "Baleful Strix"),
           name, "the creature is sacrificed when it leaves");
    // The creature dies first: Animate Dead goes to the graveyard (704.5m).
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    f.b.players[0].hand.clear();
    report(f.cast(name, cost, {in_graveyard(bear)}), name, "casts on your own creature card");
    const int second = f.first(0, name);
    const int creature = f.first(0, "Grizzly Bear");
    f.b.players[0].hand.clear();
    report(f.cast("Vindicate", pool_of(1, 0, 1, 0, 0, 1), {at(creature)}), name, "Vindicate the creature");
    report(!find_permanent(f.b, second) && f.in_graveyard_named(0, name), name, "the Aura goes when it does");
}

void test_necromancy(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Necromancy";
    const mana_pool cost = pool_of(0, 0, 1, 0, 0, 2);
    // At sorcery speed: it stays.
    {
        fixture f(deck, all);
        const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        report(f.start(0, name, cost) > 0 && pass_pair(f.b), name, "resolves");
        report(choose_trigger(f.b, 0, 0, {in_graveyard(bear)}), name, "targets a creature card in a graveyard");
        resolve_pending(f.b);
        const int aura = f.first(0, name);
        const int returned = f.first(0, "Grizzly Bear");
        report(aura != 0 && returned != 0 && f.attached(aura) == returned && is_aura(f.b, *find_permanent(f.b, aura)),
               name, "becomes an Aura attached to the creature it returned");
        report(f.power(returned) == 2, name, "no -1/-0");
        f.next_upkeep_of(1);
        report(find_permanent(f.b, aura) && find_permanent(f.b, returned), name, "cast at sorcery speed, it stays");
        // It leaves: the creature is sacrificed.
        engine_detail::move_card(f.b, aura, {zone::graveyard});
        engine_detail::grant_priority(f.b, f.b.active_player);
        resolve_pending(f.b);
        report(!find_permanent(f.b, returned) && f.in_graveyard_named(1, "Grizzly Bear"), name,
               "the creature is sacrificed when it leaves");
    }
    // As though it had flash, on the opponent's turn: sacrificed at that turn's cleanup step.
    {
        fixture f(deck, all);
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        f.next_upkeep_of(1);
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, cost) > 0, name, "cast on an opponent's upkeep");
        resolve_pending(f.b);
        report(choose_trigger(f.b, 0, 0, {in_graveyard(bear)}), name, "targets");
        resolve_pending(f.b);
        const int aura = f.first(0, name);
        const int returned = f.first(0, "Grizzly Bear");
        report(aura != 0 && returned != 0, name, "returns the creature");
        advance_to(f.b, turn_step::end);
        report(find_permanent(f.b, aura) && find_permanent(f.b, returned), name, "still there in the end step");
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::upkeep);
        report(!find_permanent(f.b, aura) && !find_permanent(f.b, returned) && f.in_graveyard_named(0, name),
               name, "sacrificed at the next cleanup step, with the creature");
    }
}

void test_glimmer_lens(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Glimmer Lens";
    fixture f(deck, all);
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 1)), name, "casts");
    const int lens = f.first(0, name);
    const int rebel = f.first(0, "Rebel");
    report(lens != 0 && rebel != 0 && f.attached(lens) == rebel, name,
           "For Mirrodin!: a Rebel token, with the Lens attached");
    report(f.power(rebel) == 2 && find_permanent(f.b, rebel)->source->token, name, "a 2/2 token");
    const int bear = f.field(0, "Grizzly Bear");
    report(!f.activate(0, lens, 1, {at(bear)}, pool_of(0, 0, 0, 0, 0, 2)), name, "Equip {1}{W}");
    report(f.activate(0, lens, 1, {at(bear)}, pool_of(1, 0, 0, 0, 0, 1)), name, "equips");
    resolve_pending(f.b);
    report(f.attached(lens) == bear, name, "moves to the creature");
    find_permanent(f.b, rebel)->summoning_sick = false;
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::declare_attackers);
    std::size_t hand = f.b.players[0].hand.size();
    report(declare_attackers(f.b, {f.index_of(0, bear)}), name, "attacks alone");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand, name, "no card when it attacks alone");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::declare_attackers);
    hand = f.b.players[0].hand.size();
    report(declare_attackers(f.b, {f.index_of(0, bear), f.index_of(0, rebel)}), name, "attacks with another");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 1, name, "draws a card");
}
}

void run_cube_stage7p_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 5 (lane M)\n";
    test_animate_dead(deck, all);
    test_necromancy(deck, all);
    test_glimmer_lens(deck, all);
}
