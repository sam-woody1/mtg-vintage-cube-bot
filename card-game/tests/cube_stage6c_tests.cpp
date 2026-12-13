// Behaviour tests for the Stage 6 part 3 cube cards: adventures and prepare.
#include "casting_permissions.h"
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "test_support.h"

#include <algorithm>

const std::vector<std::string> cube_stage6c_cards_with_tests = {
    "Brazen Borrower // Petty Theft", "Embereth Shieldbreaker // Battle Display",
    "Emeritus of Conflict // Lightning Bolt", "Emeritus of Abundance // Regrowth"};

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

target graveyard_card(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Puts the card in `player`'s hand and casts it as its adventure; returns the stack item's ID.
    int adventure(int player_index, const std::string& name, const mana_pool& pool, std::vector<target> targets) {
        const int index = put_in_hand(b, player_index, get(name));
        b.players[player_index].mana = pool;
        cost_choice choice;
        choice.adventure = true;
        const int id = b.players[player_index].hand[index].id;
        if (!apply_game_action(b, {player_index, play_action{id, std::move(targets), choice}})) return 0;
        return b.priority.stack.back().id;
    }
    // Casts the exiled card's creature with its cast permission.
    bool cast_from_exile(const std::string& name, const mana_pool& pool) {
        for (const auto& each : b.exile) {
            if (each.source->card_name != name) continue;
            const auto options = temporary_cast_options(b, 0, each.id);
            if (options.empty()) return false;
            b.players[0].mana = pool;
            if (!apply_game_action(b, {0, permitted_cast_action{each.id, options.front().id, {}, std::nullopt, {}}}))
                return false;
            resolve_pending(b);
            return true;
        }
        return false;
    }
    bool prepared_cast(int source, const mana_pool& pool, std::vector<target> targets = {}) {
        b.players[0].mana = pool;
        return apply_game_action(b, {0, prepared_cast_action{source, std::move(targets)}});
    }
    bool prepared(int id) const {
        const auto* object = find_permanent(b, id);
        return object && object->prepared;
    }
    bool exiled(const std::string& name) const {
        return std::any_of(b.exile.begin(), b.exile.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    bool in(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    int power(int id) const { return current_power(b, *find_permanent(b, id)); }
    int toughness(int id) const { return current_toughness(b, *find_permanent(b, id)); }
    bool has(int id, keyword ability) const { return current_has_keyword(b, *find_permanent(b, id), ability); }
};

void test_brazen_borrower(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Brazen Borrower";
    {   // Petty Theft: an instant, even in the opponent's turn; only an opponent's nonland permanent.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int land = f.field(1, "Mountain");
        const int mine = f.field(0, "Grizzly Bear");
        f.next_upkeep_of(1);
        engine_detail::grant_priority(f.b, 0);
        report(f.adventure(0, name, pool_of(0, 1, 0, 0, 0, 1), {at(land)}) == 0, name, "Petty Theft: not a land");
        f.b.players[0].hand.clear();
        report(f.adventure(0, name, pool_of(0, 1, 0, 0, 0, 1), {at(mine)}) == 0, name,
               "Petty Theft: not your own permanent");
        f.b.players[0].hand.clear();
        report(f.adventure(0, name, pool_of(0, 0, 0, 0, 0, 2), {at(bear)}) == 0, name, "Petty Theft costs {1}{U}");
        f.b.players[0].hand.clear();
        report(f.adventure(0, name, pool_of(0, 1, 0, 0, 0, 1), {at(bear)}) > 0, name,
               "Petty Theft cast in the opponent's upkeep");
        report(f.b.players[0].mana.total() == 0, name, "Petty Theft used all of {1}{U}");
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && f.in(f.b.players[1].hand, "Grizzly Bear"), name,
               "Petty Theft returns the permanent to its owner's hand");
        report(f.exiled(name) && !f.in(f.b.players[0].graveyard, name), name, "then the card is exiled");
        // Later, the creature from exile: Flash, so in the opponent's turn too.
        engine_detail::grant_priority(f.b, 0);
        report(f.cast_from_exile(name, pool_of(0, 2, 0, 0, 0, 1)), name, "cast from exile with flash");
        const int borrower = f.first(0, name);
        report(borrower > 0 && f.power(borrower) == 3 && f.toughness(borrower) == 1 && f.has(borrower, keyword::flying),
               name, "a 3/1 flier");
    }
    {   // Flash from hand; it can block only creatures with flying.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int flier = f.field(1, "Thornwick Courier");
        f.next_upkeep_of(1);
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, pool_of(0, 2, 0, 0, 0, 1)) > 0, name, "flash: cast in the opponent's upkeep");
        resolve_pending(f.b);
        const int borrower = f.first(0, name);
        advance_to(f.b, turn_step::declare_attackers);
        report(apply_game_action(f.b, {1, attack_action{{bear, flier}}}), name, "opponent attacks");
        advance_to(f.b, turn_step::declare_blockers);
        report(!is_legal_game_action(f.b, {0, block_action{{{borrower, bear}}}}), name, "can't block a ground creature");
        report(is_legal_game_action(f.b, {0, block_action{{{borrower, flier}}}}), name, "blocks a flier");
    }
}

void test_embereth_shieldbreaker(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Embereth Shieldbreaker";
    fixture f(deck, all);
    const int battery = f.field(1, "Charge Battery");
    const int bear = f.field(1, "Grizzly Bear");
    report(f.adventure(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) == 0, name, "Battle Display: only an artifact");
    f.b.players[0].hand.clear();
    // A sorcery: not while a spell is on the stack.
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "a spell on the stack");
    report(f.adventure(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(battery)}) == 0, name, "Battle Display is a sorcery");
    f.b.players[0].hand.clear();
    resolve_pending(f.b);
    report(f.adventure(0, name, pool_of(0, 0, 0, 0, 0, 1), {at(battery)}) == 0, name, "Battle Display needs {R}");
    f.b.players[0].hand.clear();
    report(f.adventure(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(battery)}) > 0, name, "Battle Display costs {R}");
    resolve_pending(f.b);
    report(!find_permanent(f.b, battery) && f.in(f.b.players[1].graveyard, "Charge Battery"), name,
           "destroys the artifact");
    report(f.exiled(name), name, "then the card is exiled");
    report(f.cast_from_exile(name, pool_of(0, 0, 0, 1, 0, 1)), name, "the creature cast from exile for {1}{R}");
    const int shieldbreaker = f.first(0, name);
    report(shieldbreaker > 0 && f.power(shieldbreaker) == 2 && f.toughness(shieldbreaker) == 1, name, "a 2/1");
}

void test_emeritus_of_conflict(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Emeritus of Conflict";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 1, 0, 1)), name, "cast for {1}{R}");
    const int emeritus = f.first(0, name);
    report(emeritus > 0 && f.power(emeritus) == 2 && f.has(emeritus, keyword::first_strike), name,
           "a 2/2 first striker");
    report(!f.prepared(emeritus), name, "doesn't enter prepared");
    // The opponent's spells don't count: their third this turn doesn't prepare it.
    for (int i = 0; i < 3; ++i) {
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "an opponent's spell");
        resolve_pending(f.b);
    }
    f.b.players[1].life = 20;
    report(!f.prepared(emeritus), name, "the opponent's third spell: not prepared");
    // It was the first spell this turn; the second doesn't prepare it, the third does.
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) && !f.prepared(emeritus), name,
           "the second spell: not prepared");
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) && f.prepared(emeritus), name,
           "the third spell: prepared");
    report(!f.prepared_cast(emeritus, pool_of(0, 0, 0, 0, 0, 1), {player(1)}), name, "the copy costs {R}");
    // An instant: in response to a spell of its own.
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "a fourth spell");
    report(f.prepared_cast(emeritus, pool_of(0, 0, 0, 1, 0, 0), {player(1)}) && !f.prepared(emeritus), name,
           "casting Lightning Bolt (an instant, with a spell on the stack) unprepares it");
    resolve_pending(f.b);
    f.b.players[1].life += 3;   // the extra Bolt
    report(f.b.players[1].life == 20 - 3 * 3, name, "the copy deals 3 damage");
    report(!f.prepared(emeritus), name, "the fourth spell doesn't prepare it");
    // The count starts again each turn.
    f.b.players[1].life = 20;
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) &&
           f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) && !f.prepared(emeritus), name,
           "two spells in a later turn: not prepared");
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) && f.prepared(emeritus), name,
           "the third spell of a later turn");
    // Another turn: the copy cast as the third spell prepares it again.
    f.b.players[1].life = 20;
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) &&
           f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}), name, "two spells");
    report(f.prepared_cast(emeritus, pool_of(0, 0, 0, 1, 0, 0), {player(1)}), name, "the copy as the third spell");
    resolve_pending(f.b);
    report(f.prepared(emeritus), name, "the copy is a cast spell: prepared again");
}

void test_emeritus_of_abundance(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Emeritus of Abundance";
    fixture f(deck, all);
    report(f.cast(name, pool_of(0, 0, 0, 0, 1, 2)), name, "cast for {2}{G}");
    const int emeritus = f.first(0, name);
    report(emeritus > 0 && f.power(emeritus) == 3 && f.toughness(emeritus) == 4, name, "a 3/4");
    report(f.prepared(emeritus), name, "enters prepared");
    const int bolt = add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    const int theirs = add_to_graveyard(f.b, 1, f.get("Lightning Bolt"));
    // Regrowth: a sorcery, a card from your own graveyard.
    report(!f.prepared_cast(emeritus, pool_of(0, 0, 0, 0, 2, 0), {graveyard_card(theirs)}), name,
           "Regrowth: only your graveyard");
    report(!f.prepared_cast(emeritus, pool_of(0, 0, 0, 0, 1, 0), {graveyard_card(bolt)}), name, "Regrowth needs {1}{G}");
    // A sorcery: not with a spell on the stack.
    report(f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "a spell on the stack");
    report(!f.prepared_cast(emeritus, pool_of(0, 0, 0, 0, 1, 1), {graveyard_card(bolt)}), name, "Regrowth is a sorcery");
    resolve_pending(f.b);
    report(f.prepared_cast(emeritus, pool_of(0, 0, 0, 0, 1, 1), {graveyard_card(bolt)}), name, "Regrowth costs {1}{G}");
    resolve_pending(f.b);
    report(f.in(f.b.players[0].hand, "Lightning Bolt") && !f.prepared(emeritus), name, "returns the card to hand");
    // Attacking with seven lands: no trigger. Vigilance: it doesn't tap.
    for (int i = 0; i < 7; ++i) f.field(0, "Forest");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::declare_attackers);
    report(apply_game_action(f.b, {0, attack_action{{emeritus}}}), name, "attacks");
    report(!find_permanent(f.b, emeritus)->tapped, name, "vigilance");
    report(f.b.priority.pending.empty() && f.b.priority.stack.empty(), name, "seven lands: no trigger");
    resolve_pending(f.b);
    report(!f.prepared(emeritus), name, "seven lands: not prepared");
    // With eight lands it becomes prepared.
    f.field(0, "Forest");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::declare_attackers);
    report(apply_game_action(f.b, {0, attack_action{{emeritus}}}), name, "attacks again");
    resolve_pending(f.b);
    report(f.prepared(emeritus), name, "eight lands: prepared");
    // Checked again on resolution: a land gone by then means it stays unprepared.
    advance_to(f.b, turn_step::main2);
    report(f.prepared_cast(emeritus, pool_of(0, 0, 0, 0, 2, 0), {graveyard_card(add_to_graveyard(f.b, 0,
               f.get("Lightning Bolt")))}), name, "Regrowth again");
    resolve_pending(f.b);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::declare_attackers);
    report(apply_game_action(f.b, {0, attack_action{{emeritus}}}), name, "attacks a third time");
    report(!f.b.priority.pending.empty() || !f.b.priority.stack.empty(), name, "eight lands: it triggers");
    engine_detail::move_card(f.b, f.first(0, "Forest"), {zone::graveyard});
    resolve_pending(f.b);
    report(!f.prepared(emeritus), name, "a land gone before it resolves: not prepared");
}
}

void run_cube_stage6c_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 6 part 3\n";
    test_brazen_borrower(deck, all);
    test_embereth_shieldbreaker(deck, all);
    test_emeritus_of_conflict(deck, all);
    test_emeritus_of_abundance(deck, all);
}
