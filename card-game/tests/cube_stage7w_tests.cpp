// Behaviour tests for the Stage 7 part 6 (lane T) cube cards: creatures with counters, triggers and
// small statics.
#include "casting_permissions.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "library_look.h"
#include "library_search.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "static_abilities.h"
#include "test_support.h"
#include "triggers.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7w_cards_with_tests = {
    "The Wondrous Wasp", "Headliner Scarlett", "Sowing Mycospawn", "Death-Greeter's Champion",
    "Thundertrap Trainer"};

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
    int life(int who) const { return b.players[who].life; }
    int in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    const permanent* object(int id) const { return find_permanent(b, id); }
    int power(int id) const { return object(id) ? current_power(b, *object(id)) : -100; }
    int toughness(int id) const { return object(id) ? current_toughness(b, *object(id)) : -100; }
    bool has(int id, keyword ability) const { return object(id) && current_has_keyword(b, *object(id), ability); }
    void empty_graveyards() { b.players[0].graveyard.clear(); b.players[1].graveyard.clear(); }
    // Casts a card from player 0's hand with this cost choice; true if the cast was accepted.
    bool cast_with(const std::string& name, const mana_pool& pool, const cost_choice& choice,
                   std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), choice}});
    }
    // Passes priority until a trigger of `who` waits to be put on the stack, or nothing is left.
    bool until_trigger(int who = 0) {
        for (int i = 0; i < 20; ++i) {
            if (trigger_choice_player(b) == who) return true;
            if (trigger_choice_player(b) >= 0) {
                if (!choose_trigger(b, trigger_choice_player(b), 0)) return false;
                continue;
            }
            if (b.priority.stack.empty() || !pass_pair(b)) return false;
        }
        return false;
    }
    bool activate(int who, int source, int index, std::vector<target> targets, const mana_pool& pool,
                  activation_payment payment = {}) {
        engine_detail::grant_priority(b, who);
        b.players[who].mana = pool;
        return apply_game_action(b, {who, activate_action{source, index, std::move(targets), std::move(payment)}});
    }
    // Attacks the opponent with these creatures.
    void attack(const std::vector<int>& attackers) {
        advance_to(b, turn_step::declare_attackers);
        std::vector<int> indexes;
        for (int id : attackers) indexes.push_back(index_of(0, id));
        CHECK(declare_attackers(b, indexes, {}));
    }
};

void test_wondrous_wasp(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Wondrous Wasp";
    fixture f(deck, all);
    const int skyhunter = f.field(1, "Baleful Strix");   // flying, deathtouch
    report(f.start(0, name, pool_of(0, 1, 0, 0, 0, 1)) > 0, name, "casts for {1}{U}");
    report(f.until_trigger(), name, "the enters trigger");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(skyhunter)}}}), name, "targets a creature");
    resolve_pending(f.b);
    const int wasp = f.first(0, name);
    report(f.object(skyhunter)->tapped && !f.has(skyhunter, keyword::flying) && !f.has(skyhunter, keyword::deathtouch),
           name, "tapped; it loses all abilities");
    report(f.has(wasp, keyword::flying) && f.has(wasp, keyword::flash), name, "the Wasp has flash and flying");
    advance_to(f.b, turn_step::cleanup);
    report(!f.has(skyhunter, keyword::flying), name, "still without abilities next turn");
    engine_detail::move_battlefield_to_graveyard(f.b, {wasp});
    resolve_pending(f.b);
    report(f.has(skyhunter, keyword::flying), name, "its abilities return once the Wasp leaves");
}

void test_headliner_scarlett(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Headliner Scarlett";
    fixture f(deck, all);
    const int blocker = f.field(1, "Grizzly Bear");
    report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 3)) > 0, name, "casts for {3}{R}");
    report(f.until_trigger(), name, "the enters trigger");
    report(apply_game_action(f.b, {0, trigger_action{0, {player(1)}}}), name, "targets a player");
    resolve_pending(f.b);
    const int scarlett = f.first(0, name);
    report(f.has(scarlett, keyword::haste), name, "haste");
    f.attack({scarlett});
    resolve_pending(f.b);
    advance_to(f.b, turn_step::declare_blockers);
    report(!declare_blockers(f.b, {{f.index_of(1, blocker), 0}}), name, "the opponent's creatures can't block");
    // Upkeep: exile the top card; it may be played this turn.
    fixture g(deck, all);
    g.field(0, name);
    g.next_upkeep_of(0);
    const auto exiled = std::find_if(g.b.exile.begin(), g.b.exile.end(),
                                     [](const card_instance& each) { return each.identity.owner == 0; });
    report(exiled != g.b.exile.end() && !temporary_cast_options(g.b, 0, exiled->id).empty() &&
               temporary_cast_options(g.b, 0, exiled->id).front().terms.lands,
           name, "upkeep: the top card is exiled and may be played this turn");
}

void test_sowing_mycospawn(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sowing Mycospawn";
    report(printed_colors(find_card(all, name)) == 0, name, "devoid: colorless");
    {   // Kicked: a land from the library, and exile target land.
        fixture f(deck, all);
        const int land = f.field(1, "Forest");
        put_on_library_top(f.b, 0, f.get("Mountain"));
        cost_choice kicked;
        kicked.kicked = true;
        report(f.cast_with(name, pool_of(0, 0, 0, 0, 1, 5), kicked), name, "casts kicked for {3}{G}{1}{C}");
        report(f.until_trigger(), name, "cast triggers");
        // Two triggers wait; the exile one needs its target.
        for (int i = 0; i < 2 && trigger_choice_player(f.b) == 0; ++i) {
            const auto& pending = f.b.priority.pending.front();
            const bool exiles = pending.ability_index == 2;
            CHECK(apply_game_action(f.b, {0, trigger_action{0, exiles ? std::vector<target>{at(land)}
                                                                          : std::vector<target>{}}}));
        }
        for (int i = 0; i < 10 && !library_search_for(f.b, 0); ++i)
            if (!pass_pair(f.b)) break;
        const auto search = library_search_for(f.b, 0);
        report(search && !search->options.empty(), name, "searches for a land card");
        if (search) {
            const auto island = std::find_if(search->options.begin(), search->options.end(),
                                             [](const library_search_option& o) { return o.name == "Mountain"; });
            CHECK(island != search->options.end());
            if (island != search->options.end())
                CHECK(choose_library_card(f.b, 0, search->request_id, island->object_id));
        }
        resolve_pending(f.b);
        report(f.first(0, "Mountain") != 0, name, "the Mountain enters");
        report(f.in_zone(f.b.exile, "Forest") != 0 && !f.object(land), name, "kicked: the target land is exiled");
        report(f.first(0, name) != 0, name, "the creature resolves");
    }
    {   // Not kicked: only the search.
        fixture f(deck, all);
        const int land = f.field(1, "Forest");
        report(f.cast_with(name, pool_of(0, 0, 0, 0, 1, 3), {}), name, "casts for {3}{G}");
        int stacked = 0;
        for (const auto& each : f.b.priority.pending) stacked += each.source->card_name == name;
        for (const auto& each : f.b.priority.stack) stacked += each.kind == stack_entry_kind::trigger;
        report(stacked == 1, name, "unkicked: one cast trigger");
        for (int i = 0; i < 10; ++i) {
            if (const auto search = library_search_for(f.b, 0)) CHECK(choose_library_card(f.b, 0, search->request_id, {}));
            else if (trigger_choice_player(f.b) >= 0) CHECK(choose_trigger(f.b, trigger_choice_player(f.b), 0));
            else if (f.b.priority.stack.empty() || !pass_pair(f.b)) break;
        }
        report(f.object(land) && f.first(0, name) != 0, name, "nothing is exiled");
    }
}

void test_death_greeters_champion(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Death-Greeter's Champion";
    {   // Backup on another creature: a counter and double strike until end of turn.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        report(f.start(0, name, pool_of(0, 0, 0, 1, 0, 2)) > 0, name, "casts for {2}{R}");
        report(f.until_trigger(), name, "backup trigger");
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}));
        resolve_pending(f.b);
        const int champion = f.first(0, name);
        report(f.counters(bear, "+1/+1") == 1 && f.has(bear, keyword::double_strike), name,
               "another creature: +1/+1 counter and double strike");
        report(f.has(champion, keyword::double_strike) && !f.has(champion, keyword::haste), name,
               "double strike; no haste when cast normally");
        advance_to(f.b, turn_step::cleanup);
        report(!f.has(bear, keyword::double_strike), name, "the granted double strike ends");
    }
    {   // Dashed, backup on itself: a 3/2 with haste, back to hand at the end step.
        fixture f(deck, all);
        cost_choice dash;
        dash.option = 1;
        report(f.cast_with(name, pool_of(0, 0, 0, 1, 0, 3), dash), name, "dash for {3}{R}");
        report(f.until_trigger(), name, "backup trigger");
        const int champion = f.first(0, name);
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(champion)}}}));
        resolve_pending(f.b);
        report(f.power(champion) == 3 && f.has(champion, keyword::haste), name, "itself: 3/2 with haste");
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].hand, name) != 0, name, "returns to hand at the end step");
    }
}

void test_thundertrap_trainer(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Thundertrap Trainer";
    fixture f(deck, all);
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 0, f.get("Sol Ring"));
    put_on_library_top(f.b, 0, f.get("Forest"));
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    cost_choice offspring;
    offspring.kicked = true;
    report(f.cast_with(name, pool_of(0, 1, 0, 0, 0, 5), offspring), name, "casts with offspring for {1}{U}+{4}");
    report(f.until_trigger() && f.b.priority.pending.size() == 2, name, "two enters triggers");
    resolve_pending(f.b);
    int looks = 0;
    for (int i = 0; i < 2; ++i) {   // the original's look, and the token's (not kicked: no token of its own)
        const auto look = library_look_for(f.b, 0);
        if (!look) break;
        ++looks;
        if (i == 0) {
            report(look->cards.size() == 4 && look->cards[0].can_take && !look->cards[1].can_take &&
                       look->cards[2].can_take && !look->cards[3].can_take,
                   name, "looks at four: only noncreature, nonland cards may be taken");
        }
        CHECK(choose_library_look(f.b, 0, look->request_id, default_library_look(*look)));
        resolve_pending(f.b);
    }
    report(looks == 2, name, "the 1/1 token copy has the enters trigger too");
    int token = 0, original = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == name) (each.source->token ? token : original) = each.id;
    report(original && token && f.power(token) == 1 && f.toughness(token) == 1 && f.power(original) == 1 &&
               f.toughness(original) == 2,
           name, "a 1/1 token copy");
    report(f.count(0, name) == 2, name, "the token, not kicked, makes no further copy");
}
}

void run_cube_stage7w_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_wondrous_wasp(deck, all);
    test_headliner_scarlett(deck, all);
    test_sowing_mycospawn(deck, all);
    test_death_greeters_champion(deck, all);
    test_thundertrap_trainer(deck, all);
}
