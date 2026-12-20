// Engine tests for divided damage (rule 601.2d) and copies of spells (rule 707.10): storm,
// replicate, "that player may copy this spell" (with a cost), "cast or copy" triggers and the
// copy's new targets. Original fixture cards 340-349 only.
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "spell_copies.h"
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

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // `who` casts a card from hand with this choice; returns the stack item's ID (0 if refused).
    int cast(int who, const std::string& name, const mana_pool& pool, std::vector<target> targets,
             cost_choice choice = {}) {
        const int index = put_in_hand(b, who, get(name));
        b.players[who].mana = pool;
        engine_detail::grant_priority(b, who);
        if (!apply_game_action(b, {who, play_action{b.players[who].hand[index].id, std::move(targets), choice}}))
            return 0;
        for (auto it = b.priority.stack.rbegin(); it != b.priority.stack.rend(); ++it)
            if (it->kind == stack_entry_kind::spell) return it->id;
        return -1;   // a permanent spell that has already resolved
    }
    int damage(int id) const { return find_permanent(b, id) ? find_permanent(b, id)->damage_marked : -1; }
    int life(int who) const { return b.players[who].life; }
    bool on_stack(int id) const {
        return std::any_of(b.priority.stack.begin(), b.priority.stack.end(),
                           [&](const stack_entry& entry) { return entry.id == id; });
    }
    int copies_on_stack() const {
        return static_cast<int>(std::count_if(b.priority.stack.begin(), b.priority.stack.end(),
                                              [](const stack_entry& entry) { return entry.copy; }));
    }
    // Both players pass until the stack is empty or a choice is needed.
    void resolve_all() {
        for (int i = 0; i < 40 && !b.priority.stack.empty() && pass_pair(b); ++i) {}
    }
    // Keeps or changes the targets of the copy now waiting; false if none is waiting for `who`.
    bool copy_targets(int who, std::vector<target> targets) {
        const auto view = copy_targets_for(b, who);
        if (!view) return false;
        if (targets.empty()) targets.resize(view->specs.size());
        return apply_game_action(b, {who, copy_action{view->request_id, std::move(targets)}});
    }
    // Player 0 puts a pending trigger on the stack with these targets and division.
    bool place(std::size_t index, std::vector<target> targets, std::vector<int> division = {}) {
        return apply_game_action(b, {0, trigger_action{index, std::move(targets), std::move(division)}});
    }
    bool answer(int who, bool yes) {
        const auto view = optional_choice_for(b, who);
        return view && choose_optional(b, who, view->request_id, yes);
    }
    bool pay(int who, bool yes) {
        const auto view = mana_payment_for(b, who);
        return view && choose_mana_payment(b, who, view->request_id, yes);
    }
};

cost_choice divided(std::vector<int> shares, int x = 0) {
    cost_choice choice;
    choice.division = std::move(shares);
    choice.x = x;
    return choice;
}

void test_divided_spell(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Spark Fan";
    {   // 2 and 1 to two creatures.
        fixture f(deck, all);
        const int big = f.field(1, "Tusked Charger");
        const int other = f.field(1, "Tusked Charger");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 1), {at(big), at(other)}, divided({2, 1})) > 0, name,
               "cast dividing 2 and 1");
        report(f.b.priority.stack.back().division == std::vector<int>({2, 1}), name, "the division is on the stack");
        f.resolve_all();
        report(f.damage(big) == 2 && f.damage(other) == 1, name, "each target gets its share");
    }
    {   // Divisions that don't fit are refused.
        fixture f(deck, all);
        const int big = f.field(1, "Tusked Charger");
        const int other = f.field(1, "Tusked Charger");
        const mana_pool pool = pool_of(0, 0, 0, 1, 0, 1);
        report(f.cast(0, name, pool, {at(big), at(other)}, divided({2, 2})) == 0, name, "not more than 3 in all");
        report(f.cast(0, name, pool, {at(big), at(other)}, divided({1, 1})) == 0, name, "not less than 3 in all");
        report(f.cast(0, name, pool, {at(big), at(other)}, divided({3, 0})) == 0, name, "each target gets at least 1");
        report(f.cast(0, name, pool, {at(big), at(big)}, divided({2, 1})) == 0, name, "different targets");
        report(f.cast(0, name, pool, {at(big), at(other)}, divided({1, 1, 1})) == 0, name, "a share for each target");
        report(f.cast(0, name, pool, {player(1), at(other)}, divided({2, 1})) == 0, name, "creatures only");
        report(f.cast(0, name, pool, {at(big), at(other), target{}}, divided({1, 1, 1})) == 0, name,
               "every share has a target");
        report(f.cast(0, name, pool, {at(big), at(other)}) == 0, name, "two targets need a division");
        report(f.cast(0, "Storm Pellet", pool_of(0, 0, 0, 1, 0, 0), {player(1)}, divided({1})) == 0, name,
               "no division for a spell that isn't divided");
    }
    {   // No division: one target takes everything, or no target at all.
        fixture f(deck, all);
        const int big = f.field(1, "Tusked Charger");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 1), {at(big)}) > 0, name, "one target");
        f.resolve_all();
        report(f.damage(big) == 3, name, "one target gets all 3");
        const int id = f.cast(0, name, pool_of(0, 0, 0, 1, 0, 1), {target{}});
        report(id > 0, name, "any number of targets: none");
        f.resolve_all();
        report(f.damage(big) == 3 && f.b.players[0].graveyard.size() == 2, name, "no target: it resolves doing nothing");
        const int fresh = f.field(1, "Tusked Charger");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 1), {at(fresh)}, divided({3})) > 0, name,
               "an explicit division with one target");
        f.resolve_all();
        report(f.damage(fresh) == 3, name, "that target gets it");
    }
    {   // An illegal target's share isn't dealt to the others (608.2b).
        fixture f(deck, all);
        const int big = f.field(1, "Tusked Charger");
        const int bear = f.field(1, "Grizzly Bear");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 1), {at(bear), at(big)}, divided({2, 1})) > 0, name,
               "2 to the bear, 1 to the charger");
        engine_detail::move_card(f.b, bear, zone_destination{zone::hand});
        f.resolve_all();
        report(f.damage(big) == 1, name, "the charger still gets only 1");
        // A target still on the battlefield but no longer legal (hexproof): its share isn't dealt.
        const int shy = f.field(1, "Grizzly Bear");
        const int fresh = f.field(1, "Tusked Charger");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 1), {at(shy), at(fresh)}, divided({2, 1})) > 0, name,
               "2 to another bear, 1 to another charger");
        continuous_effect hexproof;
        hexproof.target_id = shy;
        hexproof.change.operation = continuous_operation::grant_keyword;
        hexproof.change.ability = keyword::hexproof;
        report(add_continuous_effect(f.b, hexproof), name, "the bear gains hexproof");
        f.resolve_all();
        report(f.damage(shy) == 0 && f.damage(fresh) == 1, name, "the hexproof bear is dealt nothing");
        // Every target illegal: it doesn't resolve.
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 1), {at(big)}) > 0, name, "cast at the charger");
        engine_detail::move_card(f.b, big, zone_destination{zone::hand});
        f.resolve_all();
        report(f.b.players[0].graveyard.size() == 3, name, "fizzled into the graveyard");
    }
}

void test_divided_x(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ember Spray";
    fixture f(deck, all);
    const int big = f.field(1, "Tusked Charger");
    report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 3), {player(1), at(big)}, divided({1, 2}, 3)) > 0, name,
           "X = 3: 1 to the player, 2 to a creature");
    f.resolve_all();
    report(f.life(1) == 19 && f.damage(big) == 2, name, "players and creatures are any targets");
    report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 2), {player(1), at(big)}, divided({1, 2}, 2)) == 0, name,
           "the shares add up to X");
    report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {player(1)}, divided({}, 0)) == 0, name,
           "X = 0: a target would get nothing");
    report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {target{}}, divided({}, 0)) > 0, name, "X = 0 with no target");
    f.resolve_all();
    report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 2), {player(1)}, divided({}, 2)) > 0, name,
           "one target gets X");
    f.resolve_all();
    report(f.life(1) == 17, name, "the player takes 2");
}

void test_divided_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Shard Hurler";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int walker = f.field(1, "Ashen Tactician");
    find_permanent(f.b, walker)->counters["loyalty"] = 3;
    report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 2), {}) > 0, name, "cast");
    f.resolve_all();
    report(trigger_choice_player(f.b) == 0, name, "the enters trigger waits for targets");
    report(!f.place(0, {at(bear), at(walker)}, {1, 2}), name, "2 in all, not 3");
    report(!f.place(0, {at(bear), player(1)}, {1, 1}), name, "not a player");
    report(!f.place(0, {at(bear), at(walker)}), name, "two targets need a division");
    report(!f.place(0, {at(bear)}, {2, 0}), name, "a target for each share");
    report(!f.place(0, {at(bear), at(walker), at(walker)}, {1, 1}), name, "a share for each target");
    report(f.place(0, {at(bear), at(walker)}, {1, 1}), name,
           "1 to a creature, 1 to a planeswalker");
    report(f.b.priority.stack.back().division == std::vector<int>({1, 1}), name, "the division goes with it");
    f.resolve_all();
    const permanent* pw = find_permanent(f.b, walker);
    report(f.damage(bear) == 1 && pw && pw->counter_count("loyalty") == 2, name,
           "the creature is dealt 1 and the planeswalker loses 1 loyalty");
}

// Storm: a copy for each spell cast before it this turn, by either player; spells cast later
// don't count; the copies are made even if the spell has left the stack.
void test_storm(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Storm Pellet";
    {
        fixture f(deck, all);
        f.b.players[0].spells_cast_this_turn = 1;
        f.b.players[1].spells_cast_this_turn = 1;
        const int pellet = f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {player(1)});
        report(pellet > 0, name, "cast at the opponent");
        f.b.priority.stack.front().uncounterable = true;   // as if paid with mana that makes it so
        report(f.b.priority.stack.size() == 2 && f.b.priority.stack.back().kind == stack_entry_kind::trigger, name,
               "its storm trigger goes on the stack");
        // A spell cast in response doesn't count: it was cast after.
        report(f.cast(1, "Spark Fan", pool_of(0, 0, 0, 1, 0, 1), {target{}}) > 0, name, "a spell in response");
        f.resolve_all();   // Spark Fan resolves; then the storm trigger asks about the first copy
        report(current_decision(f.b).kind == decision_kind::copy_targets, name, "the copy's targets are asked for");
        const auto view = copy_targets_for(f.b, 0);
        report(view && view->copies_left == 2 && view->spell_name == name && view->targets.size() == 1 &&
                   view->targets[0].player_index == 1,
               name, "two copies, each starting with the original's target");
        report(!copy_targets_for(f.b, 1), name, "only the copy's controller sees it");
        report(view && !choose_copy_targets(f.b, 1, view->request_id, {target{}}), name,
               "only the copy's controller answers");
        report(!f.copy_targets(0, {at(99999)}), name, "a missing permanent is refused");
        report(f.copy_targets(0, {}), name, "keep the first copy's target");
        report(f.copy_targets(0, {player(0)}), name, "change the second copy's target to yourself");
        report(f.copies_on_stack() == 2 && f.on_stack(pellet) && f.b.priority.stack.back().copy, name,
               "both copies are on the stack above the original");
        report(f.b.players[0].spells_cast_this_turn == 2, name, "copies aren't cast");
        report(std::none_of(f.b.priority.stack.begin(), f.b.priority.stack.end(),
                            [](const stack_entry& entry) { return entry.copy && entry.uncounterable; }),
               name, "a copy wasn't paid for: it can be countered");
        f.resolve_all();
        report(f.life(1) == 18 && f.life(0) == 19, name, "the original and one copy hit the opponent, one copy you");
        const auto& yard = f.b.players[0].graveyard;
        report(std::count_if(yard.begin(), yard.end(), [&](const card_instance& each) {
                   return each.source->card_name == name;
               }) == 1, name, "the copies cease to exist");
    }
    {   // Countered in response to the storm trigger: the copies are still made (last known information).
        fixture f(deck, all);
        f.b.players[0].spells_cast_this_turn = 1;
        const int pellet = f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {player(1)});
        engine_detail::counter_spell(f.b, pellet);
        report(!f.on_stack(pellet), name, "the original is countered");
        f.resolve_all();
        report(f.copy_targets(0, {}), name, "the copy is still made");
        f.resolve_all();
        report(f.life(1) == 19, name, "the copy deals its damage");
    }
    {   // The first spell of the turn: no copies.
        fixture f(deck, all);
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "cast first");
        f.resolve_all();
        report(f.life(1) == 19 && f.copies_on_stack() == 0 && f.b.priority.stack.empty(), name,
               "storm 0: no copies");
    }
}

// Replicate: paid any number of times, a copy each time; not paid, no trigger. A copy keeps the
// division and may change its targets, which must be legal and different.
void test_replicate(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Twin Spark";
    {
        fixture f(deck, all);
        const int a = f.field(1, "Tusked Charger");
        const int c = f.field(1, "Tusked Charger");
        cost_choice choice = divided({1, 1});
        choice.replicate = 2;
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 1), {at(a), at(c)}, choice) == 0, name,
               "replicate twice costs {R}{1}{1}");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 2), {at(a), at(c)}, choice) > 0, name, "replicated twice");
        report(f.b.priority.stack.back().kind == stack_entry_kind::trigger, name, "the replicate trigger");
        f.resolve_all();
        const auto view = copy_targets_for(f.b, 0);
        report(view && view->copies_left == 2 && view->specs.size() == 2, name, "two copies with two targets each");
        report(!f.copy_targets(0, {player(1), target{}}), name, "a new target must be legal");
        report(!f.copy_targets(0, {at(c), target{}}), name, "a new target can't repeat a kept one");
        report(!f.copy_targets(0, {target{}}), name, "one entry for each target");
        const int bear = f.field(1, "Grizzly Bear");
        report(f.copy_targets(0, {at(bear), target{}}), name, "change the first target");
        report(f.copy_targets(0, {}), name, "keep both");
        report(f.b.priority.stack.back().division == std::vector<int>({1, 1}), name, "a copy keeps the division");
        f.resolve_all();
        report(f.damage(a) == 2 && f.damage(c) == 3 && f.damage(bear) == 1, name, "three spells' worth of damage");
    }
    {
        fixture f(deck, all);
        const int a = f.field(1, "Tusked Charger");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(a)}) > 0, name, "not replicated");
        report(f.b.priority.stack.size() == 1 && f.b.priority.pending.empty(), name, "no replicate trigger");
        cost_choice negative;
        negative.replicate = -1;
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(a)}, negative) == 0, name, "not a negative count");
        cost_choice instead;
        instead.option = 1;
        report(f.cast(0, name, pool_of(0, 0, 0, 0, 0, 1), {at(a)}, instead) == 0, name,
               "the replicate cost isn't an alternative cost");
        cost_choice other;
        other.replicate = 1;
        report(f.cast(0, "Spark Fan", pool_of(0, 0, 0, 1, 0, 2), {at(a)}, other) == 0, name,
               "only a card with replicate");
    }
}

// "That player may copy this spell": the target's controller decides and controls the copy.
void test_chain_copy(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Echo Jolt";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0, name, "cast at the opponent's bear");
        f.resolve_all();
        report(current_decision(f.b).kind == decision_kind::optional_choice &&
                   current_decision(f.b).player == 1,
               name, "the bear's controller may copy it");
        report(f.answer(1, true), name, "they copy it");
        report(f.copy_targets(1, {}), name, "and keep its target, their own bear");
        f.resolve_all();
        report(f.damage(bear) == 2, name, "the bear is dealt 1 twice");
        report(current_decision(f.b).kind == decision_kind::optional_choice && current_decision(f.b).player == 1, name,
               "the copy's target is theirs again: they may copy the copy");
        report(f.answer(1, false), name, "they stop");
        f.resolve_all();
        report(f.b.players[1].graveyard.size() == 1, name, "the bear has died");
    }
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0, name, "cast again");
        f.resolve_all();
        report(f.answer(1, true), name, "they copy it");
        report(f.copy_targets(1, {player(0)}), name, "the copy's controller picks a new target");
        const auto& top = f.b.priority.stack.back();
        report(top.copy && top.controller == 1 && top.targets.size() == 1 && top.targets[0].player_index == 0, name,
               "the copy is theirs and targets you");
        f.resolve_all();
        report(f.life(0) == 19 && f.damage(bear) == 1, name, "each is dealt 1");
        report(f.answer(0, false), name, "you may copy the copy back, and decline");
        f.resolve_all();
        report(f.b.priority.stack.empty(), name, "done");
    }
    {   // Declining: no copy. An illegal target: it doesn't resolve, nothing is asked.
        fixture f(deck, all);
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "cast at the opponent");
        f.resolve_all();
        report(f.answer(1, false), name, "they decline");
        report(f.b.priority.stack.empty() && f.life(1) == 19, name, "no copy");
        const int bear = f.field(1, "Grizzly Bear");
        report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0, name, "cast at the bear");
        engine_detail::move_card(f.b, bear, zone_destination{zone::hand});
        f.resolve_all();
        report(f.b.priority.stack.empty() && current_decision(f.b).kind == decision_kind::priority, name,
               "its target gone: no question");
    }
}

// "That player may pay {1}. If they do, they may copy this spell."
void test_paid_copy(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Toll Echo";
    fixture f(deck, all);
    report(f.cast(0, name, pool_of(0, 0, 1, 0, 0, 0), {player(1)}) > 0, name, "cast at the opponent");
    f.resolve_all();
    report(current_decision(f.b).kind == decision_kind::mana_payment && current_decision(f.b).player == 1, name,
           "the target player is asked to pay");
    report(!f.pay(1, true), name, "they can't pay with an empty pool");
    report(f.pay(1, false), name, "they decline");
    report(f.b.priority.stack.empty() && f.life(1) == 19, name, "no copy");
    report(f.cast(0, name, pool_of(0, 0, 1, 0, 0, 0), {player(1)}) > 0, name, "cast again");
    f.resolve_all();
    f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(f.pay(1, true), name, "they pay {1}");
    report(f.b.players[1].mana.total() == 0, name, "the mana is spent");
    report(current_decision(f.b).kind == decision_kind::optional_choice, name, "then they may copy");
    report(f.answer(1, true), name, "they copy it");
    report(f.copy_targets(1, {player(0)}), name, "at you");
    f.resolve_all();
    report(f.life(0) == 19 && f.life(1) == 18, name, "each loses 1");
    report(current_decision(f.b).kind == decision_kind::mana_payment && current_decision(f.b).player == 0, name,
           "you may pay for a copy back");
    report(f.pay(0, false), name, "you decline");
    report(f.b.priority.stack.empty(), name, "done");
    // Paying and then not copying is allowed.
    report(f.cast(0, name, pool_of(0, 0, 1, 0, 0, 0), {player(1)}) > 0, name, "a third time");
    f.resolve_all();
    f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(f.pay(1, true) && f.answer(1, false), name, "pay, then don't copy");
    report(f.b.priority.stack.empty() && f.b.players[1].mana.total() == 0, name, "paid for nothing");
}

// A spell without targets: the copy goes straight onto the stack. "Cast or copy" triggers see the
// copy; "cast" triggers don't.
void test_untargeted_copy_and_watchers(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mirror Lesson";
    fixture f(deck, all);
    f.field(0, "Copy Watcher");
    f.field(0, "Cast Watcher");
    const int hand = static_cast<int>(f.b.players[0].hand.size());
    report(f.cast(0, name, pool_of(0, 1, 0, 0, 0, 2), {}) > 0, name, "cast");
    resolve_pending(f.b);   // both watchers' triggers resolve
    report(f.life(0) == 22, name, "casting it: both watchers");
    report(current_decision(f.b).kind == decision_kind::optional_choice, name, "you may copy it");
    report(f.answer(0, true), name, "copy it");
    report(current_decision(f.b).kind != decision_kind::copy_targets && f.copies_on_stack() == 1, name,
           "no targets: no question, the copy is on the stack");
    const auto from = [&](const std::string& watcher) {
        return std::count_if(f.b.priority.stack.begin(), f.b.priority.stack.end(),
                             [&](const stack_entry& entry) { return entry.source->card_name == watcher; });
    };
    report(from("Copy Watcher") == 1 && from("Cast Watcher") == 0, name, "only Copy Watcher sees the copy");
    resolve_pending(f.b);
    report(f.life(0) == 23, name, "Copy Watcher gains 1");
    report(current_decision(f.b).kind == decision_kind::optional_choice, name, "the copy may copy itself");
    report(f.answer(0, false), name, "decline");
    f.resolve_all();
    report(static_cast<int>(f.b.players[0].hand.size()) == hand + 2, name, "the spell and its copy each drew");
}

void test_legal_actions(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "divided and copy actions";
    {
        fixture f(deck, all);
        const int a = f.field(1, "Tusked Charger");
        const int c = f.field(1, "Grizzly Bear");
        put_in_hand(f.b, 0, f.get("Spark Fan"));
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 1);
        engine_detail::grant_priority(f.b, 0);
        const auto actions = legal_game_actions(f.b);
        std::vector<std::vector<int>> divisions;
        bool all_legal = true;
        for (const auto& action : actions) {
            const auto* play = std::get_if<play_action>(&action.payload);
            if (!play || f.b.players[0].hand.back().id != play->object_id) continue;
            all_legal = all_legal && is_legal_game_action(f.b, action);
            divisions.push_back(play->choice.division);
            const auto parsed = parse_game_action(format_game_action(action));
            all_legal = all_legal && parsed && format_game_action(*parsed) == format_game_action(action);
        }
        // No target, each creature alone; then both, in one order, split 1+2 and 2+1.
        report(divisions.size() == 5 && all_legal, name, "five ways to cast Spark Fan, each legal and as text");
        report(std::count(divisions.begin(), divisions.end(), std::vector<int>{1, 2}) == 1 &&
                   std::count(divisions.begin(), divisions.end(), std::vector<int>{2, 1}) == 1 &&
                   std::count(divisions.begin(), divisions.end(), std::vector<int>{}) == 3,
               name, "the splits over two creatures");
        (void)a;
        (void)c;
    }
    {   // The trigger's divisions.
        fixture f(deck, all);
        f.field(1, "Tusked Charger");
        f.field(1, "Grizzly Bear");
        report(f.cast(0, "Shard Hurler", pool_of(0, 0, 0, 1, 0, 2), {}) > 0, name, "cast Shard Hurler");
        f.resolve_all();
        const auto actions = legal_game_actions(f.b);
        int split = 0;
        for (const auto& action : actions)
            if (const auto* trigger = std::get_if<trigger_action>(&action.payload))
                split += trigger->division == std::vector<int>({1, 1}) && trigger->targets.size() == 2 &&
                         is_legal_game_action(f.b, action);
        // Two creatures and Shard Hurler itself: three pairs.
        report(split == 3, name, "1 and 1 over each pair of creatures");
        const auto parsed = parse_game_action(format_game_action(actions.back()));
        report(parsed && format_game_action(*parsed) == format_game_action(actions.back()), name,
               "a trigger with a division as text");
    }
    {   // Copy targets: keeping comes first; every change is legal.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        f.b.players[0].spells_cast_this_turn = 1;
        report(f.cast(0, "Storm Pellet", pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "storm");
        f.resolve_all();
        const auto actions = legal_game_actions(f.b);
        const auto* first = actions.empty() ? nullptr : std::get_if<copy_action>(&actions.front().payload);
        report(first && first->targets.size() == 1 && engine_detail::no_target(first->targets[0]), name,
               "keeping the target comes first");
        bool legal = !actions.empty();
        bool to_bear = false;
        for (const auto& action : actions) {
            legal = legal && std::holds_alternative<copy_action>(action.payload) && is_legal_game_action(f.b, action);
            const auto parsed = parse_game_action(format_game_action(action));
            legal = legal && parsed && format_game_action(*parsed) == format_game_action(action);
            const auto& copy = std::get<copy_action>(action.payload);
            to_bear = to_bear || (!copy.targets.empty() && copy.targets[0].permanent_id == bear);
        }
        // Keep, both players, and the bear.
        report(legal && actions.size() == 4 && to_bear, name, "every new target is listed and legal");
        report(legal_game_actions(f.b, 1).empty(), name, "nothing for the other player");
    }
    {   // Replicate counts are listed up to what the pool can pay.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        put_in_hand(f.b, 0, f.get("Twin Spark"));
        f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 2);
        engine_detail::grant_priority(f.b, 0);
        int most = -1;
        for (const auto& action : legal_game_actions(f.b))
            if (const auto* play = std::get_if<play_action>(&action.payload))
                if (!play->targets.empty() && play->targets[0].permanent_id == bear)
                    most = std::max(most, play->choice.replicate);
        report(most == 2, name, "replicate up to twice with {R}{2}");
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET action = 'draw', target = 'you' WHERE card_id = 340", "divided draw"},
        {"UPDATE card_effects SET target_optional = 1 WHERE card_id = 340", "divided with up-to targets"},
        {"UPDATE card_effects SET target_group = 1 WHERE card_id = 340", "divided with a target group"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 340", "divided among players only"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 340", "a divided 'may'"},
        {"UPDATE card_effects SET condition = 'threshold' WHERE card_id = 340", "a divided condition"},
        {"UPDATE card_effects SET amount_multiplier = 2 WHERE card_id = 341", "a divided multiplier"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 340", "divided nothing"},
        {"UPDATE card_effects SET amount = 0, amount_from = 'count', count_filter = 'creature' WHERE card_id = 340",
         "a divided count"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, divided) "
         "VALUES (340, 2, 'cast', 'damage', 1, 'creature', 1)", "two divided instructions"},
        {"INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (342, 1, '{1}'); "
         "INSERT INTO card_effects (card_id, position, event, action, amount, target, divided, ability_index) "
         "VALUES (342, 1, 'activated', 'damage', 2, 'creature', 1, 1)", "a divided activated ability", true},
        {"UPDATE card_effects SET amount = 0, amount_from = 'storm' WHERE card_id = 345", "storm amount on damage"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 343 AND position = 2", "a copy for the opponent"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 343 AND position = 2", "no copies"},
        {"UPDATE card_effects SET amount = 0, amount_from = 'storm' WHERE card_id = 343 AND position = 2",
         "storm on the spell itself"},
        {"UPDATE card_effects SET amount_x = 1, amount = 0 WHERE card_id = 343 AND position = 2", "X copies"},
        {"UPDATE card_effects SET condition = 'threshold' WHERE card_id = 343 AND position = 2", "a conditional copy"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target) "
         "VALUES (342, 2, 'enters', 'copy_spell', 1, 'you')", "a creature's copy"},
        {"UPDATE card_effects SET unless_pays = '{1}' WHERE card_id = 347 AND position = 1", "a cost on a draw"},
        {"UPDATE card_effects SET unless_pays = '{X}' WHERE card_id = 344 AND position = 2", "an X cost to copy"},
        {"UPDATE card_triggers SET event = 'enters', player = 'any', filter = NULL WHERE card_id = 348",
         "or_copy on an enters trigger"},
        {"UPDATE card_cost_options SET kind = 'replicate' WHERE card_id = 160 AND position = 1",
         "replicate with no mana"},
        {"UPDATE card_cost_options SET mana_cost = '' WHERE card_id = 346", "a free replicate"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (346, 2, 'replicate', '{2}')",
         "two replicate costs"},
        {"INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (342, 1, 'replicate', '{2}')",
         "replicate on a creature"},
        {"INSERT INTO card_keywords VALUES (342, 'storm')", "storm on a creature"},
    };
    expect_rejected_rows(cases, "divided damage and copies");
}
}

void run_divided_copy_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Divided damage and copies of spells\n";
    test_divided_spell(deck, all);
    test_divided_x(deck, all);
    test_divided_trigger(deck, all);
    test_storm(deck, all);
    test_replicate(deck, all);
    test_chain_copy(deck, all);
    test_paid_copy(deck, all);
    test_untargeted_copy_and_watchers(deck, all);
    test_legal_actions(deck, all);
    test_rejected_rows();
}
