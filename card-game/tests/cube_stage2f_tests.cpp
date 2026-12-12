// Behaviour tests for the Stage 2 sacrifice-cost cube cards: Tinker, Natural Order, Goblin
// Bombardment, Zuran Orb, Recurring Nightmare and Orcish Lumberjack.
#include "game_actions.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "test_support.h"

const std::vector<std::string> cube_stage2f_cards_with_tests = {
    "Tinker", "Natural Order", "Goblin Bombardment", "Zuran Orb", "Recurring Nightmare", "Orcish Lumberjack",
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
    int field(int player, const std::string& name) {
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    bool on_battlefield(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return true;
        return false;
    }
    bool cast(const std::string& name, const mana_pool& pool, std::vector<int> sacrifices,
              std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        cost_choice choice;
        choice.sacrifice_ids = std::move(sacrifices);
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, targets, choice}});
    }
    activation_payment sacrificing(int id) const {
        activation_payment payment;
        payment.choice.sacrifice_ids = {id};
        return payment;
    }
    // Picks the first offered card named `name` in the pending search.
    bool pick(const std::string& name) {
        const auto view = library_search_for(b, 0);
        if (!view) return false;
        for (const auto& option : view->options)
            if (option.name == name) return choose_library_card(b, 0, view->request_id, option.object_id);
        return false;
    }
};

void test_tinker(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const mana_pool pool = pool_of(0, 1, 0, 0, 0, 2);
    report(!f.cast("Tinker", pool, {}), "Tinker", "needs an artifact to sacrifice");
    const int bear = f.field(0, "Grizzly Bear");
    report(!f.cast("Tinker", pool, {bear}), "Tinker", "only an artifact");
    const int stone = f.field(0, "Mind Stone");
    put_on_library_top(f.b, 0, f.get("Sol Ring"));
    report(f.cast("Tinker", pool, {stone}) && !f.on_battlefield(0, "Mind Stone"), "Tinker", "sacrifices an artifact");
    report(pass_pair(f.b) && f.pick("Sol Ring"), "Tinker", "searches for an artifact");
    resolve_pending(f.b);
    report(f.on_battlefield(0, "Sol Ring") && f.on_battlefield(0, "Grizzly Bear"), "Tinker",
           "puts it onto the battlefield");
}

void test_natural_order(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const mana_pool pool = pool_of(0, 0, 0, 0, 2, 2);
    const int hound = f.field(0, "Ashen Hound");
    report(!f.cast("Natural Order", pool, {hound}), "Natural Order", "only a green creature");
    const int elf = f.field(0, "Llanowar Elves");
    put_on_library_top(f.b, 0, f.get("Elvish Mystic"));
    put_on_library_top(f.b, 0, f.get("Ashen Hound"));
    report(f.cast("Natural Order", pool, {elf}) && !f.on_battlefield(0, "Llanowar Elves"), "Natural Order",
           "sacrifices a green creature");
    report(pass_pair(f.b) && !f.pick("Ashen Hound") && f.pick("Elvish Mystic"), "Natural Order",
           "finds only a green creature");
    resolve_pending(f.b);
    report(f.on_battlefield(0, "Elvish Mystic") && f.on_battlefield(0, "Ashen Hound"), "Natural Order",
           "puts it onto the battlefield");
}

void test_goblin_bombardment(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bombardment = f.field(0, "Goblin Bombardment");
    const int land = f.field(0, "Forest");
    report(!activate_ability(f.b, 0, bombardment, 1, {target{1, -1}}, f.sacrificing(land)), "Goblin Bombardment",
           "only a creature");
    report(!activate_ability(f.b, 0, bombardment, 1, {target{1, -1}}, f.sacrificing(bombardment)),
           "Goblin Bombardment", "not itself");
    const int first = f.field(0, "Grizzly Bear");
    const int second = f.field(0, "Ashen Hound");
    report(activate_ability(f.b, 0, bombardment, 1, {target{1, -1}}, f.sacrificing(first)) &&
           activate_ability(f.b, 0, bombardment, 1, {target{1, -1}}, f.sacrificing(second)),
           "Goblin Bombardment", "free and repeatable");
    resolve_pending(f.b);
    report(f.b.players[1].life == 17 && f.b.players[0].battlefield.size() == 2, "Goblin Bombardment",
           "1 damage per creature (plus the Hound's own)");
}

void test_zuran_orb(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int orb = f.field(0, "Zuran Orb");
    const int bear = f.field(0, "Grizzly Bear");
    report(!activate_ability(f.b, 0, orb, 1, {}, f.sacrificing(bear)), "Zuran Orb", "only a land");
    const int land = f.field(0, "Forest");
    report(activate_ability(f.b, 0, orb, 1, {}, f.sacrificing(land)), "Zuran Orb", "sacrifices a land");
    resolve_pending(f.b);
    report(f.b.players[0].life == 22 && !f.on_battlefield(0, "Forest"), "Zuran Orb", "gains 2 life");
}

void test_recurring_nightmare(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int nightmare = f.field(0, "Recurring Nightmare");
    const int bear = f.field(0, "Grizzly Bear");
    target dead;
    dead.graveyard_id = add_to_graveyard(f.b, 0, f.get("Flametongue Kavu"));
    report(!activate_ability(f.b, 0, nightmare, 1, {dead}, {}), "Recurring Nightmare", "needs a creature to sacrifice");
    const auto hand = f.b.players[0].hand.size();
    report(activate_ability(f.b, 0, nightmare, 1, {dead}, f.sacrificing(bear)), "Recurring Nightmare", "activates");
    report(!f.on_battlefield(0, "Recurring Nightmare") && f.b.players[0].hand.size() == hand + 1 &&
           !f.on_battlefield(0, "Grizzly Bear"), "Recurring Nightmare", "returns itself to hand as a cost");
    resolve_pending(f.b);
    report(f.on_battlefield(0, "Flametongue Kavu"), "Recurring Nightmare", "returns the creature card");
    // Only as a sorcery.
    fixture g(deck, all);
    const int theirs = g.field(1, "Recurring Nightmare");
    const int their_bear = g.field(1, "Grizzly Bear");
    target their_dead;
    their_dead.graveyard_id = add_to_graveyard(g.b, 1, g.get("Flametongue Kavu"));
    pass_priority(g.b, 0);
    report(!activate_ability(g.b, 1, theirs, 1, {their_dead}, g.sacrificing(their_bear)), "Recurring Nightmare",
           "only as a sorcery");
}

void test_orcish_lumberjack(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int jack = f.field(0, "Orcish Lumberjack");
    const int mountain = f.field(0, "Mountain");
    cost_choice choice;
    choice.sacrifice_ids = {mountain};
    report(!activate_mana_ability(f.b, 0, jack, 1, 0, std::nullopt, choice), "Orcish Lumberjack", "only a Forest");
    const int forest = f.field(0, "Forest");
    choice.sacrifice_ids = {forest};
    const auto abilities = mana_abilities_of(f.b, *find_permanent(f.b, jack));
    report(abilities.size() == 1 && abilities.front().options.size() == 4, "Orcish Lumberjack",
           "four combinations of R and G");
    report(activate_mana_ability(f.b, 0, jack, 1, 1, std::nullopt, choice) && f.b.players[0].mana.red == 2 &&
           f.b.players[0].mana.green == 1 && !f.on_battlefield(0, "Forest"), "Orcish Lumberjack",
           "sacrifices a Forest for three mana");
    find_permanent(f.b, jack)->tapped = false;
    find_permanent(f.b, jack)->summoning_sick = true;
    const int other = f.field(0, "Forest");
    choice.sacrifice_ids = {other};
    report(!activate_mana_ability(f.b, 0, jack, 1, 3, std::nullopt, choice), "Orcish Lumberjack",
           "taps, so not while summoning sick");
}
}

void run_cube_stage2f_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 2 sacrifice costs\n";
    test_tinker(deck, all);
    test_natural_order(deck, all);
    test_goblin_bombardment(deck, all);
    test_zuran_orb(deck, all);
    test_recurring_nightmare(deck, all);
    test_orcish_lumberjack(deck, all);
}
