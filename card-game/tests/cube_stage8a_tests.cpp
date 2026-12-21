// Behaviour tests for the Stage 7 part 6 (lane X) cube cards: one-off pieces.
#include "abilities.h"
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage8a_cards_with_tests = {
    "Impractical Joke"};

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    const permanent* object(int id) const { return find_permanent(b, id); }
    permanent* find(int id) { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    std::size_t hand(int player) const { return b.players[player].hand.size(); }
    bool activate(int player, int source, int index, std::vector<target> targets, const mana_pool& pool = {}) {
        engine_detail::grant_priority(b, player);
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{source, index, std::move(targets), {}}});
    }
    // Passes priority until `who` has a trigger to put on the stack.
    bool until_trigger(int who) {
        for (int i = 0; i < 6; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (b.priority.stack.empty() || !pass_pair(b)) break;
        }
        return trigger_choice_player(b) == who;
    }
};

void test_impractical_joke(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Impractical Joke";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        report(f.cast("Watchlight Screen", pool_of(0, 0, 0, 0, 1, 0), {at(bear)}), name, "a damage shield first");
        report(f.cast(name, pool_of(0, 0, 0, 1, 0, 0), {at(bear)}), name, "cast for {R} at a creature");
        report(f.object(bear) == nullptr, name, "3 damage that can't be prevented");
        // The rest of the turn too.
        const int other = f.field(1, "Grizzly Bear");
        report(f.cast("Watchlight Screen", pool_of(0, 0, 0, 0, 1, 0), {at(other)}), name, "another shield");
        report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(other)}), name, "Lightning Bolt");
        report(f.object(other) == nullptr, name, "damage can't be prevented this turn");
    }
    {
        fixture f(deck, all);
        report(f.cast(name, pool_of(0, 0, 0, 1, 0, 0), {target{}}), name, "up to one target: none");
        report(f.b.players[1].life == 20, name, "not a player");
        const int land = f.field(1, "Forest");
        report(!f.start(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(land)}), name, "not a land");
    }
}
}

void run_cube_stage8a_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_impractical_joke(deck, all);
}
