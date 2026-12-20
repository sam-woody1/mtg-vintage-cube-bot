// Engine tests for graveyard recursion and finishers: escape and "unless it escaped", persist,
// "shuffle it into its owner's library" (as a trigger and as a replacement), "its owner shuffles
// their graveyard into their library", infect and poison counters, "can't be countered",
// protection from colored spells, amount_from 'discarded_nonland', abilities activated from the
// graveyard, and playing from the graveyard for a turn with exile instead of the graveyard.
// Fixture cards 400-412.
#include "abilities.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "stack.h"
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

target spell(int stack_id) {
    target t;
    t.stack_id = stack_id;
    return t;
}

target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    int id_in(const std::vector<card_instance>& zone, const std::string& name) const {
        for (const auto& each : zone)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    // State-based actions and waiting triggers after a direct move, then everything resolves.
    target spot(int id) const {
        for (int who = 0; who < 2; ++who)
            if (const int index = index_of(who, id); index >= 0) return target{who, index};
        return {};
    }
    void settle() {
        engine_detail::grant_priority(b, b.active_player);
        resolve_pending(b);
    }
    // A permanent is put into its owner's graveyard (it dies if it is a creature).
    void bury(int id) {
        engine_detail::move_card(b, id, {zone::graveyard});
        settle();
    }
    void to_attack(int who) {
        if (b.active_player != who || b.step > turn_step::declare_attackers) next_upkeep_of(who);
        advance_to(b, turn_step::declare_attackers);
    }
    bool attack(int who, const std::vector<int>& ids) {
        std::vector<int> indexes;
        for (int id : ids) indexes.push_back(index_of(who, id));
        return declare_attackers(b, indexes, {});
    }
    void to_blocks() {
        resolve_pending(b);
        pass_pair(b);
    }
    bool blocks(const std::vector<std::pair<int, int>>& pairs) {
        std::vector<block> chosen;
        for (const auto& [blocker, attacker] : pairs) chosen.push_back({index_of(1 - b.active_player, blocker), attacker});
        return declare_blockers(b, chosen);
    }
    bool graveyard_cast(int who, int id, const mana_pool& pool, const cost_choice& choice = {},
                        std::vector<target> targets = {}) {
        b.players[who].mana = pool;
        return apply_game_action(b, {who, graveyard_cast_action{id, std::move(targets), std::nullopt, choice}});
    }
    bool discard_picks(int who, const std::vector<int>& ids) {
        const auto ask = hand_choice_for(b, who);
        return ask && choose_hand_cards(b, who, ask->request_id, ids);
    }
    std::vector<int> library_order(int who) const {
        std::vector<int> cards;
        for (const auto& each : b.players[who].library) cards.push_back(each.identity.id);
        return cards;
    }
};

cost_choice exiling(std::vector<int> ids) {
    cost_choice choice;
    choice.exile_ids = std::move(ids);
    return choice;
}

void test_escape(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "escape";
    {   // Cast from hand: it didn't escape, so it is sacrificed. Its other enters trigger still happens.
        fixture f(deck, all);
        report(f.cast("Tide Returner", pool_of(0, 2, 0, 0, 0, 0)), name, "cast from hand");
        report(f.count(0, "Tide Returner") == 0 && f.in_zone(f.b.players[0].graveyard, "Tide Returner"), name,
               "not escaped: sacrificed");
        report(f.b.players[0].life == 21, name, "the other enters trigger gains 1 life");
    }
    {   // Escaped: two other cards are exiled, it stays, and attacking gains life again.
        fixture f(deck, all);
        const int returner = add_to_graveyard(f.b, 0, f.get("Tide Returner"));
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        const int forest = add_to_graveyard(f.b, 0, f.get("Forest"));
        const int third = add_to_graveyard(f.b, 0, f.get("Forest"));
        const int theirs = add_to_graveyard(f.b, 1, f.get("Forest"));
        const mana_pool blue = pool_of(0, 2, 0, 0, 0, 0);
        report(!f.graveyard_cast(0, returner, blue), name, "no cards exiled: refused");
        report(!f.graveyard_cast(0, returner, blue, exiling({bear})), name, "one card exiled: refused");
        report(!f.graveyard_cast(0, returner, blue, exiling({bear, forest, third})), name, "three cards exiled: refused");
        report(!f.graveyard_cast(0, returner, blue, exiling({bear, returner})), name, "it can't exile itself");
        report(!f.graveyard_cast(0, returner, blue, exiling({bear, bear})), name, "the same card twice: refused");
        report(!f.graveyard_cast(0, returner, blue, exiling({bear, theirs})), name, "an opponent's card: refused");
        report(!f.graveyard_cast(0, returner, pool_of(0, 1, 0, 0, 1, 0), exiling({bear, forest})), name,
               "the escape cost is {U}{U}, not the mana cost");
        report(!f.graveyard_cast(1, returner, blue, exiling({bear, forest})), name, "only its owner");
        const auto listed = legal_game_actions(f.b, 0);
        f.b.players[0].mana = blue;
        const auto with_mana = legal_game_actions(f.b, 0);
        const auto escapes = [&](const std::vector<game_action>& actions) {
            return std::count_if(actions.begin(), actions.end(), [&](const game_action& each) {
                const auto* cast = std::get_if<graveyard_cast_action>(&each.payload);
                return cast && cast->object_id == returner && cast->choice.exile_ids.size() == 2;
            });
        };
        report(escapes(listed) == 0 && escapes(with_mana) == 3, name, "legal actions list each pair of other cards");
        report(f.graveyard_cast(0, returner, blue, exiling({bear, forest})), name, "escape with two other cards");
        report(f.b.priority.stack.back().escaped, name, "the spell escaped");
        report(f.b.exile.size() == 2 && f.b.players[0].graveyard.size() == 1 && f.b.players[0].mana.blue == 0, name,
               "the two cards are exiled and the mana is paid");
        resolve_pending(f.b);
        const int id = f.first(0, "Tide Returner");
        report(id != 0 && find_permanent(f.b, id)->escaped, name, "escaped: it stays");
        report(f.b.players[0].life == 21, name, "gain 1 life as it enters");
        find_permanent(f.b, id)->summoning_sick = false;
        f.to_attack(0);
        const int life = f.b.players[0].life;
        CHECK(f.attack(0, {id}));
        resolve_pending(f.b);
        report(f.b.players[0].life == life + 1, name, "gain 1 life as it attacks");
        // Back in the graveyard, it is a new object: cast from hand again it isn't escaped.
        f.bury(id);
        report(f.in_zone(f.b.players[0].graveyard, "Tide Returner"), name, "an escaped creature dies normally");
    }
    {   // With only one other card there is nothing to list, and a countered escape goes to the graveyard.
        fixture f(deck, all);
        const int returner = add_to_graveyard(f.b, 0, f.get("Tide Returner"));
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        f.b.players[0].mana = pool_of(0, 2, 0, 0, 0, 0);
        const auto actions = legal_game_actions(f.b, 0);
        report(std::none_of(actions.begin(), actions.end(), [](const game_action& each) {
                   return std::holds_alternative<graveyard_cast_action>(each.payload);
               }), name, "too few other cards: no escape listed");
        const int forest = add_to_graveyard(f.b, 0, f.get("Forest"));
        CHECK(f.graveyard_cast(0, returner, pool_of(0, 2, 0, 0, 0, 0), exiling({bear, forest})));
        const int stack_id = f.b.priority.stack.back().id;
        CHECK(pass_priority(f.b, 0));
        report(f.start(1, "Tidal Denial", pool_of(0, 4, 0, 0, 0, 0), {spell(stack_id)}) > 0, name, "countered");
        resolve_pending(f.b);
        report(f.in_zone(f.b.players[0].graveyard, "Tide Returner") && f.count(0, "Tide Returner") == 0, name,
               "a countered escape spell goes to the graveyard");
    }
}

void test_persist(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "persist";
    {
        fixture f(deck, all);
        const int mite = f.field(0, "Stubborn Mite");
        f.bury(mite);
        const int back = f.first(0, "Stubborn Mite");
        report(back != 0 && back != mite, name, "it returns as a new object");
        report(f.counters(back, "-1/-1") == 1 && f.power(back) == 1, name, "with a -1/-1 counter");
        report(f.b.players[0].graveyard.empty(), name, "it left the graveyard");
        f.bury(back);
        report(f.count(0, "Stubborn Mite") == 0 && f.in_zone(f.b.players[0].graveyard, "Stubborn Mite"), name,
               "with a -1/-1 counter on it, it stays dead");
    }
    {   // Under its owner's control, whoever controlled it.
        fixture f(deck, all);
        const int mite = f.field(0, "Stubborn Mite");
        CHECK(engine_detail::change_control(f.b, mite, 1));
        f.bury(mite);
        report(f.count(0, "Stubborn Mite") == 1 && f.count(1, "Stubborn Mite") == 0, name,
               "it returns under its owner's control");
    }
    {   // Exiled, or gone from the graveyard before the trigger resolves: nothing returns.
        fixture f(deck, all);
        const int mite = f.field(0, "Stubborn Mite");
        engine_detail::move_card(f.b, mite, {zone::exile});
        f.settle();
        report(f.count(0, "Stubborn Mite") == 0 && f.b.exile.size() == 1, name, "exiled: no trigger");
        const int second = f.field(0, "Stubborn Mite");
        engine_detail::move_card(f.b, second, {zone::graveyard});
        engine_detail::grant_priority(f.b, 0);
        report(f.b.priority.stack.size() == 1, name, "the trigger is on the stack");
        const int card = f.id_in(f.b.players[0].graveyard, "Stubborn Mite");
        report(f.start(0, "Ashvault Seal", pool_of(0, 0, 0, 1, 0, 0), {in_graveyard(card)}) > 0, name,
               "exile it from the graveyard in response");
        resolve_pending(f.b);
        report(f.count(0, "Stubborn Mite") == 0 && f.b.exile.size() == 2, name, "it left the graveyard: it stays exiled");
    }
    {   // A token with persist-like death is no card; a fresh Mite with a counter from elsewhere doesn't return.
        fixture f(deck, all);
        const int mite = f.field(0, "Stubborn Mite");
        find_permanent(f.b, mite)->counters["-1/-1"] = 1;
        f.bury(mite);
        report(f.count(0, "Stubborn Mite") == 0, name, "a -1/-1 counter from anywhere stops it");
    }
}

void test_shuffle_into_library(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "shuffle it into its owner's library";
    {   // It dies: both triggers; the card ends up in the library and the library is shuffled.
        fixture f(deck, all);
        const int giant = f.field(0, "Rooted Giant");
        const auto size = f.b.players[0].library.size();
        const auto before = f.library_order(0);
        f.bury(giant);
        report(f.b.players[0].life == 22, name, "dies: 2 life");
        report(f.b.players[0].graveyard.empty() && f.b.players[0].library.size() == size + 1 &&
                   f.in_zone(f.b.players[0].library, "Rooted Giant"), name, "shuffled into the library");
        auto after = f.library_order(0);
        after.erase(std::remove_if(after.begin(), after.end(), [&](int id) {
                        return std::find(before.begin(), before.end(), id) == before.end();
                    }), after.end());
        report(after != before, name, "the library was shuffled");
    }
    {   // Discarded: from anywhere. No "dies" trigger.
        fixture f(deck, all);
        const auto ids = set_hand(f.b, 0, {f.get("Rooted Giant")});
        engine_detail::discard_cards(f.b, ids);
        f.settle();
        report(f.b.players[0].life == 20 && f.b.players[0].graveyard.empty() &&
                   f.in_zone(f.b.players[0].library, "Rooted Giant"), name, "discarded: shuffled in, no life");
    }
    {   // Owned by the opponent: its owner's library.
        fixture f(deck, all);
        const int giant = f.field(1, "Rooted Giant");
        CHECK(engine_detail::change_control(f.b, giant, 0));
        f.bury(giant);
        report(f.in_zone(f.b.players[1].library, "Rooted Giant") && !f.in_zone(f.b.players[0].library, "Rooted Giant"),
               name, "its owner's library");
        report(f.b.players[0].life == 22 && f.b.players[1].life == 20, name, "its controller gains the life");
    }
    {   // Gone from the graveyard in response: it stays where it is, but the library is still shuffled.
        fixture f(deck, all);
        const auto ids = set_hand(f.b, 0, {f.get("Rooted Giant")});
        engine_detail::discard_cards(f.b, ids);
        engine_detail::grant_priority(f.b, 0);
        report(f.b.priority.stack.size() == 1, name, "the trigger is on the stack");
        const auto before = f.library_order(0);
        const int card = f.id_in(f.b.players[0].graveyard, "Rooted Giant");
        CHECK(f.start(0, "Ashvault Seal", pool_of(0, 0, 0, 1, 0, 0), {in_graveyard(card)}) > 0);
        resolve_pending(f.b);
        report(f.b.exile.size() == 1 && !f.in_zone(f.b.players[0].library, "Rooted Giant"), name,
               "exiled in response: it stays in exile");
        report(f.library_order(0) != before, name, "the library is shuffled anyway");
    }
}

void test_shuffle_replacement(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "shuffle into library instead";
    {
        fixture f(deck, all);
        const int golem = f.field(0, "Iron Returner");
        const auto before = f.library_order(0);
        f.bury(golem);
        report(f.b.players[0].graveyard.empty() && f.in_zone(f.b.players[0].library, "Iron Returner"), name,
               "from the battlefield: into the library, never the graveyard");
        auto after = f.library_order(0);
        after.erase(std::remove_if(after.begin(), after.end(), [&](int id) {
                        return std::find(before.begin(), before.end(), id) == before.end();
                    }), after.end());
        report(after != before, name, "the library was shuffled");
    }
    {   // From the hand, and from the library.
        fixture f(deck, all);
        const auto ids = set_hand(f.b, 0, {f.get("Iron Returner"), f.get("Grizzly Bear")});
        engine_detail::discard_cards(f.b, ids);
        f.settle();
        report(f.b.players[0].graveyard.size() == 1 && f.in_zone(f.b.players[0].graveyard, "Grizzly Bear") &&
                   f.in_zone(f.b.players[0].library, "Iron Returner"), name, "discarded: only the other card is in the graveyard");
        const int top = put_on_library_top(f.b, 0, f.get("Iron Returner"));
        engine_detail::move_card(f.b, top, {zone::graveyard});   // milled
        f.settle();
        report(f.b.players[0].graveyard.size() == 1, name, "milled: back into the library");
    }
    {   // Countered on the stack.
        fixture f(deck, all);
        const int stack_id = f.start(0, "Iron Returner", pool_of(0, 0, 0, 0, 0, 4));
        CHECK(stack_id > 0);
        CHECK(pass_priority(f.b, 0));
        CHECK(f.start(1, "Tidal Denial", pool_of(0, 4, 0, 0, 0, 0), {spell(stack_id)}) > 0);
        resolve_pending(f.b);
        report(f.b.players[0].graveyard.empty() && f.in_zone(f.b.players[0].library, "Iron Returner"), name,
               "countered: into the library");
    }
    {   // Without its abilities on the battlefield, it goes to the graveyard like anything else.
        fixture f(deck, all);
        const int golem = f.field(0, "Iron Returner");
        continuous_effect blank;
        blank.target_id = golem;
        blank.change.operation = continuous_operation::remove_abilities;
        CHECK(add_continuous_effect(f.b, blank));
        f.bury(golem);
        report(f.in_zone(f.b.players[0].graveyard, "Iron Returner"), name, "no abilities: the graveyard");
    }
    {   // The opponent's card goes to the opponent's library.
        fixture f(deck, all);
        const int golem = f.field(1, "Iron Returner");
        CHECK(engine_detail::change_control(f.b, golem, 0));
        f.bury(golem);
        report(f.in_zone(f.b.players[1].library, "Iron Returner") && f.b.players[1].graveyard.empty(), name,
               "its owner's library");
    }
}

void test_owner_shuffles_graveyard(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "owner shuffles their graveyard";
    {
        fixture f(deck, all);
        add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        add_to_graveyard(f.b, 0, f.get("Forest"));
        add_to_graveyard(f.b, 1, f.get("Forest"));
        const auto size = f.b.players[0].library.size();
        const auto before = f.library_order(0);
        const auto ids = set_hand(f.b, 0, {f.get("Memory Keeper")});
        engine_detail::discard_cards(f.b, ids);
        f.settle();
        report(f.b.players[0].graveyard.empty() && f.b.players[0].library.size() == size + 3, name,
               "the whole graveyard, the card too, goes into the library");
        report(f.b.players[1].graveyard.size() == 1, name, "the other graveyard is untouched");
        auto after = f.library_order(0);
        after.erase(std::remove_if(after.begin(), after.end(), [&](int id) {
                        return std::find(before.begin(), before.end(), id) == before.end();
                    }), after.end());
        report(after != before, name, "the library was shuffled");
    }
    {   // Dying under another player's control: still its owner's graveyard.
        fixture f(deck, all);
        add_to_graveyard(f.b, 0, f.get("Forest"));
        add_to_graveyard(f.b, 1, f.get("Forest"));
        const int keeper = f.field(1, "Memory Keeper");
        CHECK(engine_detail::change_control(f.b, keeper, 0));
        f.bury(keeper);
        report(f.b.players[1].graveyard.empty() && f.b.players[0].graveyard.size() == 1, name,
               "its owner's graveyard, not its controller's");
    }
}

void test_infect(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "infect";
    {   // To a player: poison counters, no life lost.
        fixture f(deck, all);
        const int fang = f.field(0, "Plague Fang");
        f.to_attack(0);
        CHECK(f.attack(0, {fang}));
        f.to_blocks();
        CHECK(f.blocks({}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].poison == 2 && f.b.players[1].life == 20, name, "2 poison counters, no life lost");
        report(f.b.players[0].poison == 0 && f.b.step != turn_step::game_over, name, "the game goes on");
    }
    {   // To a creature: -1/-1 counters and no marked damage. Damage to it is normal.
        fixture f(deck, all);
        const int fang = f.field(0, "Plague Fang");
        const int wall = f.field(1, "Rooted Giant");
        f.to_attack(0);
        CHECK(f.attack(0, {fang}));
        f.to_blocks();
        CHECK(f.blocks({{wall, fang}}));
        advance_to(f.b, turn_step::end_combat);
        report(f.counters(wall, "-1/-1") == 2 && find_permanent(f.b, wall)->damage_marked == 0, name,
               "two -1/-1 counters instead of damage");
        report(f.count(0, "Plague Fang") == 0 && f.b.players[1].poison == 0, name, "it takes damage as usual");
    }
    {   // Nine poison counters: still in. Ten: that player loses.
        fixture f(deck, all);
        const int fang = f.field(0, "Plague Fang");
        f.b.players[1].poison = 7;
        f.to_attack(0);
        CHECK(f.attack(0, {fang}));
        f.to_blocks();
        CHECK(f.blocks({}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].poison == 9 && f.b.step != turn_step::game_over, name, "nine poison counters: not out");
        f.b.players[1].poison = 10;
        check_state_based_actions(f.b);
        report(f.b.step == turn_step::game_over && f.b.winner == 0, name, "ten poison counters: that player loses");
    }
    {   // An ability of a creature with infect is a source with infect.
        fixture f(deck, all);
        const int bear = f.field(1, "Rooted Giant");
        CHECK(f.start(0, "Venom Whelp", pool_of(0, 0, 3, 0, 0, 0)) > 0);
        resolve_pending(f.b);
        CHECK(choose_trigger(f.b, 0, 0, {f.spot(bear)}));
        resolve_pending(f.b);
        report(f.counters(bear, "-1/-1") == 1 && find_permanent(f.b, bear)->damage_marked == 0, name,
               "its ability's damage is a -1/-1 counter");
        CHECK(f.start(0, "Venom Whelp", pool_of(0, 0, 3, 0, 0, 0)) > 0);
        resolve_pending(f.b);
        CHECK(choose_trigger(f.b, 0, 0, {player(1)}));
        resolve_pending(f.b);
        report(f.b.players[1].poison == 1 && f.b.players[1].life == 20, name, "its ability's damage is a poison counter");
    }
    {   // Without infect nothing changes.
        fixture f(deck, all);
        const int bear = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        f.to_blocks();
        CHECK(f.blocks({}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].poison == 0 && f.b.players[1].life == 18, name, "ordinary damage: life, no poison");
    }
}

void test_cant_be_countered(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "can't be countered";
    fixture f(deck, all);
    const int ogre = f.start(0, "Unstoppable Ogre", pool_of(0, 0, 0, 3, 0, 0));
    CHECK(ogre > 0);
    report(f.b.priority.stack.back().uncounterable, name, "the spell can't be countered");
    CHECK(pass_priority(f.b, 0));
    report(f.start(1, "Tidal Denial", pool_of(0, 4, 0, 0, 0, 0), {spell(ogre)}) > 0, name, "it can be targeted");
    resolve_pending(f.b);
    report(f.count(0, "Unstoppable Ogre") == 1 && f.b.players[0].graveyard.empty(), name, "it resolves anyway");
    const int bear = f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 2, 0));
    CHECK(bear > 0);
    report(!f.b.priority.stack.back().uncounterable, name, "other spells can be countered");
}

void test_protection_from_colored_spells(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "protection from colored spells";
    {
        fixture f(deck, all);
        const int sentry = f.field(1, "Spellproof Sentry");
        const int bear = f.field(1, "Grizzly Bear");
        report(f.start(0, "Thorn Dart", pool_of(0, 0, 0, 0, 1, 0), {at(sentry)}) == 0, name,
               "a green spell can't target it");
        report(f.start(0, "Thorn Dart", pool_of(0, 0, 0, 0, 1, 0), {at(bear)}) > 0, name, "it can target another");
        resolve_pending(f.b);
        // A colored spell's damage that doesn't target is prevented.
        report(f.cast("Wide Flare", pool_of(0, 0, 0, 2, 0, 0)), name, "a red spell damages each creature");
        report(find_permanent(f.b, sentry) && find_permanent(f.b, sentry)->damage_marked == 0, name,
               "its damage to the Sentry is prevented");
        // A colorless spell targets and damages it.
        report(f.cast("Blank Dart", pool_of(0, 0, 0, 0, 0, 2), {at(sentry)}), name, "a colorless spell can target it");
        report(f.count(1, "Spellproof Sentry") == 0, name, "and its damage is dealt");
    }
    {   // A colored creature's ability isn't a spell; neither is a colored creature in combat.
        fixture f(deck, all);
        const int sentry = f.field(1, "Spellproof Sentry");
        CHECK(f.start(0, "Ember Whelp", pool_of(0, 0, 0, 3, 0, 0)) > 0);
        resolve_pending(f.b);
        report(choose_trigger(f.b, 0, 0, {f.spot(sentry)}), name, "a red creature's ability can target it");
        resolve_pending(f.b);
        report(f.count(1, "Spellproof Sentry") == 0, name, "and damages it");
        const int second = f.field(1, "Spellproof Sentry");
        const int bear = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {bear}));
        f.to_blocks();
        report(f.blocks({{second, bear}}), name, "it can block a colored creature");
        advance_to(f.b, turn_step::end_combat);
        report(f.count(1, "Spellproof Sentry") == 0 && f.count(0, "Grizzly Bear") == 0, name,
               "combat damage from a colored creature is dealt");
    }
    {   // An ability whose source has left the battlefield is still not a spell.
        fixture f(deck, all);
        const int sentry = f.field(1, "Spellproof Sentry");
        CHECK(f.start(0, "Ember Whelp", pool_of(0, 0, 0, 3, 0, 0)) > 0);
        resolve_pending(f.b);
        const int whelp = f.first(0, "Ember Whelp");
        CHECK(whelp > 0 && engine_detail::move_card(f.b, whelp, zone_destination{zone::hand}).has_value());
        report(choose_trigger(f.b, 0, 0, {f.spot(sentry)}), name,
               "the trigger of a creature that has left can target it");
        resolve_pending(f.b);
        report(f.count(1, "Spellproof Sentry") == 0, name, "and its damage is dealt");
    }
}

void test_discarded_nonland(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "discarded_nonland";
    const auto run = [&](const std::vector<std::string>& hand, int squires, const char* what) {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        const int stack_id = f.start(0, "Scrap Sifter", pool_of(0, 0, 0, 2, 0, 0));
        CHECK(stack_id > 0);
        std::vector<card> cards;
        for (const auto& each : hand) cards.push_back(f.get(each));
        const auto ids = set_hand(f.b, 0, cards);
        const auto library = f.b.players[0].library.size();
        resolve_pending(f.b);
        if (hand_choice_for(f.b, 0)) CHECK(f.discard_picks(0, {ids[0], ids[1]}));
        resolve_pending(f.b);
        report(f.count(0, "Squire") == squires, name, what);
        report(f.b.players[0].library.size() == library - 2 && f.b.players[0].hand.size() == hand.size(), name,
               "two cards drawn");
    };
    run({"Grizzly Bear", "Forest"}, 1, "one nonland card discarded: one token");
    run({"Grizzly Bear", "Grizzly Bear"}, 2, "two nonland cards: two tokens");
    run({"Forest", "Forest"}, 0, "two lands: no tokens");
    run({"Forest", "Grizzly Bear", "Forest"}, 1, "choosing a land and a nonland card of three: one token");
}

void test_graveyard_ability(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "activated from the graveyard";
    fixture f(deck, all);
    const int sifter = add_to_graveyard(f.b, 0, f.get("Scrap Sifter"));
    const int theirs = add_to_graveyard(f.b, 1, f.get("Scrap Sifter"));
    const int fielded = f.field(0, "Scrap Sifter");
    const mana_pool cost = pool_of(0, 0, 0, 3, 0, 0);
    report(!activate_ability(f.b, 0, sifter, 1, {}, {}), name, "no mana: refused");
    f.b.players[0].mana = cost;
    report(!activate_ability(f.b, 0, fielded, 1, {}, {}), name, "not from the battlefield");
    report(!activate_ability(f.b, 0, theirs, 1, {}, {}), name, "not from another player's graveyard");
    const int in_hand = f.b.players[0].hand[put_in_hand(f.b, 0, f.get("Scrap Sifter"))].id;
    report(!activate_ability(f.b, 0, in_hand, 1, {}, {}), name, "not from the hand");
    const auto actions = legal_game_actions(f.b, 0);
    const auto listed = std::count_if(actions.begin(), actions.end(), [&](const game_action& each) {
        return std::holds_alternative<activate_action>(each.payload);
    });
    report(listed == 1 && std::get<activate_action>(std::find_if(actions.begin(), actions.end(), [](const game_action& each) {
               return std::holds_alternative<activate_action>(each.payload);
           })->payload).object_id == sifter, name, "legal actions list it once, from the graveyard");
    report(activate_ability(f.b, 0, sifter, 1, {}, {}), name, "activated from the graveyard");
    report(f.b.players[0].graveyard.empty() && f.b.exile.size() == 1 && f.b.players[0].mana.red == 0, name,
           "the card is exiled and the mana paid as costs");
    resolve_pending(f.b);
    report(f.count(0, "Squire") == 1, name, "a token is created");
}

void test_play_from_graveyard(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "play from graveyard";
    {
        fixture f(deck, all);
        const int errand = add_to_graveyard(f.b, 0, f.get("Thorn Dart"));
        const int land = add_to_graveyard(f.b, 0, f.get("Forest"));
        const int echo = add_to_graveyard(f.b, 0, f.get("Emberline Echo"));
        const int echo2 = add_to_graveyard(f.b, 0, f.get("Emberline Echo"));
        const int theirs = add_to_graveyard(f.b, 1, f.get("Thorn Dart"));
        const int bear = f.field(1, "Grizzly Bear");
        const int mine = f.field(0, "Grizzly Bear");
        const mana_pool green = pool_of(0, 0, 0, 0, 1, 0);
        report(!f.graveyard_cast(0, errand, green, {}, {at(bear)}), name, "not before the effect");
        report(!f.graveyard_cast(0, land, {}), name, "no land from the graveyard before it");
        report(f.cast("Grave Opening", pool_of(0, 0, 2, 0, 0, 0)), name, "cast");
        report(f.b.players[0].graveyard.size() == 4 && f.in_zone(f.b.exile, "Grave Opening"), name,
               "the spell itself is exiled instead of going to the graveyard");
        report(may_play_from_graveyard(f.b, 0) && !may_play_from_graveyard(f.b, 1), name, "only its controller");
        report(!f.graveyard_cast(1, theirs, green, {}, {at(bear)}), name, "the opponent can't");
        const auto actions = legal_game_actions(f.b, 0);
        const auto casts = [&](int id, bool printed) {
            return std::count_if(actions.begin(), actions.end(), [&](const game_action& each) {
                const auto* cast = std::get_if<graveyard_cast_action>(&each.payload);
                return cast && cast->object_id == id && cast->choice.graveyard_play == printed;
            });
        };
        report(casts(land, false) == 1, name, "legal actions list the land");
        f.b.players[0].mana = pool_of(0, 0, 0, 3, 1, 0);
        const auto with_mana = legal_game_actions(f.b, 0);
        const auto count = [&](int id, bool printed) {
            return std::count_if(with_mana.begin(), with_mana.end(), [&](const game_action& each) {
                const auto* cast = std::get_if<graveyard_cast_action>(&each.payload);
                return cast && cast->object_id == id && cast->choice.graveyard_play == printed;
            });
        };
        report(count(errand, false) > 0 && count(echo, false) > 0 && count(echo, true) > 0, name,
               "legal actions list the spell, and the flashback card both ways");
        report(!f.graveyard_cast(0, errand, pool_of(0, 0, 0, 1, 0, 0), {}, {at(bear)}), name, "its own mana cost is paid");
        report(f.graveyard_cast(0, errand, green, {}, {at(bear)}), name, "cast a spell from the graveyard");
        resolve_pending(f.b);
        report(f.count(1, "Grizzly Bear") == 0 && f.in_zone(f.b.players[1].graveyard, "Grizzly Bear"), name,
               "it resolves; the opponent's creature goes to their graveyard");
        report(f.in_zone(f.b.exile, "Thorn Dart") && !f.in_zone(f.b.players[0].graveyard, "Thorn Dart"), name,
               "the spell is exiled instead of returning to the graveyard");
        report(f.graveyard_cast(0, land, {}), name, "play a land from the graveyard");
        report(f.count(0, "Forest") == 1, name, "the land is on the battlefield");
        // A card with flashback: its own cost unless the player says the mana cost.
        cost_choice printed;
        printed.graveyard_play = true;
        report(!f.graveyard_cast(0, echo, pool_of(0, 0, 0, 2, 0, 0), printed, {player(1)}), name,
               "the mana cost {2}{R} isn't paid by {R}{R}");
        report(f.graveyard_cast(0, echo, pool_of(0, 0, 0, 3, 0, 0), printed, {player(1)}), name, "for its mana cost");
        report(f.b.players[0].mana.red == 0, name, "three mana paid");
        resolve_pending(f.b);
        report(f.graveyard_cast(0, echo2, pool_of(0, 0, 0, 2, 0, 0), {}, {player(1)}), name, "or for its flashback cost");
        resolve_pending(f.b);
        report(f.b.players[1].life == 16, name, "both resolve");
        // Its own creature dying this turn is exiled; so is a discarded card.
        f.bury(mine);
        report(f.b.players[0].graveyard.empty() && f.in_zone(f.b.exile, "Grizzly Bear"), name,
               "a creature that dies is exiled instead");
        const auto ids = set_hand(f.b, 0, {f.get("Forest")});
        engine_detail::discard_cards(f.b, ids);
        f.settle();
        report(f.b.players[0].graveyard.empty(), name, "a discarded card is exiled instead");
        // Next turn everything is back to normal.
        const int later = add_to_graveyard(f.b, 0, f.get("Thorn Dart"));
        f.next_upkeep_of(1);
        f.next_upkeep_of(0);
        advance_to(f.b, turn_step::main1);
        const int target_bear = f.field(1, "Grizzly Bear");
        report(!may_play_from_graveyard(f.b, 0) && !f.graveyard_cast(0, later, green, {}, {at(target_bear)}), name,
               "the permission ends with the turn");
        const int another = f.field(0, "Grizzly Bear");
        f.bury(another);
        report(f.in_zone(f.b.players[0].graveyard, "Grizzly Bear"), name, "and so does the replacement");
    }
    {   // Persist doesn't return a creature that is exiled instead; a token just ceases to exist.
        fixture f(deck, all);
        CHECK(f.cast("Grave Opening", pool_of(0, 0, 2, 0, 0, 0)));
        const int mite = f.field(0, "Stubborn Mite");
        f.bury(mite);
        report(f.count(0, "Stubborn Mite") == 0 && f.in_zone(f.b.exile, "Stubborn Mite"), name,
               "exiled instead of dying: no persist");
        const auto exiled = f.b.exile.size();
        const int squire = f.field(0, "Squire");
        f.bury(squire);
        report(f.b.exile.size() == exiled, name, "a token isn't a card");
        // An opponent's card under its controller's control still goes to its owner's graveyard.
        const int theirs = f.field(1, "Grizzly Bear");
        f.bury(theirs);
        report(f.in_zone(f.b.players[1].graveyard, "Grizzly Bear"), name, "only cards headed to its controller's graveyard");
    }
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"INSERT INTO card_keywords VALUES (409, 'persist')", "persist on a sorcery"},
        {"INSERT INTO card_keywords VALUES (409, 'infect')", "infect on a sorcery"},
        {"INSERT INTO card_keywords VALUES (409, 'protection_from_colored_spells')", "protection on a sorcery"},
        {"UPDATE card_graveyard_casting SET exile_on_leave_stack = 1 WHERE card_id = 400",
         "escape that exiles the spell"},
        {"UPDATE card_graveyard_casting SET escape_exiles = 0 WHERE card_id = 400", "not_escaped without escape"},
        {"UPDATE card_graveyard_casting SET escape_exiles = 1, exile_on_leave_stack = 0 WHERE card_id = 22",
         "escape on an instant"},
        {"UPDATE card_effects SET event = 'activated' WHERE card_id = 400 AND ability_index = 1",
         "not_escaped outside a trigger"},
        {"UPDATE card_triggers SET event = 'enters' WHERE card_id = 402 AND ability_index = 2",
         "shuffle_it_into_library on an enters trigger"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 402 AND ability_index = 2",
         "shuffle_it_into_library for another card"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 402 AND ability_index = 2",
         "shuffle_it_into_library with an amount"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 402 AND ability_index = 2",
         "shuffle_it_into_library with a target"},
        {"UPDATE card_effects SET action = 'return_it_from_graveyard', amount = 1 WHERE card_id = 402 AND ability_index = 2",
         "return_it_from_graveyard with an amount and no counter_kind"},
        {"UPDATE card_effects SET action = 'return_it_from_graveyard', target = 'you' WHERE card_id = 402 AND ability_index = 2",
         "return_it_from_graveyard with a target"},
        {"UPDATE card_effects SET action = 'owner_shuffles_graveyard', target = 'none' WHERE card_id = 409 AND position = 1",
         "owner_shuffles_graveyard in a spell"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 407", "owner_shuffles_graveyard with an amount"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 409 AND position = 1",
         "play_from_graveyard for another player"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 409 AND position = 2",
         "exile_instead_of_graveyard with an amount"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 408 AND position = 3 AND event = 'triggered'",
         "discarded_nonland with an amount"},
        {"UPDATE card_effects SET amount_from = 'discarded_nonland', amount = 0 WHERE card_id = 408 AND event = 'activated'",
         "discarded_nonland without a discard"},
        {"UPDATE card_effects SET amount_from = 'discarded_nonland', amount = 0 WHERE card_id = 408 AND position = 2",
         "discarded_nonland on a draw"},
        {"UPDATE card_activated_abilities SET tap_source = 1 WHERE card_id = 408", "a graveyard ability that taps"},
        {"UPDATE card_activated_abilities SET from_hand = 1 WHERE card_id = 408", "from the hand and the graveyard"},
        {"UPDATE card_activated_abilities SET exile_graveyard_cost = 1 WHERE card_id = 408",
         "a graveyard ability with another exile cost"},
    };
    expect_rejected_rows(rows, "graveyard finisher rows");
}
}

void run_graveyard_finisher_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Graveyard recursion and finishers\n";
    test_escape(deck, all);
    test_persist(deck, all);
    test_shuffle_into_library(deck, all);
    test_shuffle_replacement(deck, all);
    test_owner_shuffles_graveyard(deck, all);
    test_infect(deck, all);
    test_cant_be_countered(deck, all);
    test_protection_from_colored_spells(deck, all);
    test_discarded_nonland(deck, all);
    test_graveyard_ability(deck, all);
    test_play_from_graveyard(deck, all);
    test_rejected_rows();
}
