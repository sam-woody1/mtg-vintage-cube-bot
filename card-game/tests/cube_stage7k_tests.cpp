// Behaviour tests for the Stage 7 part 3 (lane H) cube cards: divided damage (Fury, Pyrokinesis,
// Fire Covenant) and copies of spells (Brain Freeze, Tendrils of Agony, Chain of Smog, Lose Focus,
// Chain Lightning), and magecraft seeing copies (Sedgemoor Witch, Witherbloom Apprentice).
#include "continuous_effects.h"
#include "game_actions.h"
#include "mana_payment.h"
#include "optional_choice.h"
#include "spell_copies.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7k_cards_with_tests = {
    "Fury", "Pyrokinesis", "Fire Covenant", "Brain Freeze", "Tendrils of Agony", "Chain of Smog", "Lose Focus",
    "Chain Lightning"};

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
    // `who` casts a card from hand; returns the spell's stack ID (-1 once resolved, 0 if refused).
    int cast(int who, const std::string& name, const mana_pool& pool, std::vector<target> targets,
             cost_choice choice = {}) {
        const int index = put_in_hand(b, who, get(name));
        b.players[who].mana = pool;
        engine_detail::grant_priority(b, who);
        if (!apply_game_action(b, {who, play_action{b.players[who].hand[index].id, std::move(targets), choice}}))
            return 0;
        for (auto it = b.priority.stack.rbegin(); it != b.priority.stack.rend(); ++it)
            if (it->kind == stack_entry_kind::spell) return it->id;
        return -1;
    }
    int hand_card(int who, const std::string& name) {
        return b.players[who].hand[put_in_hand(b, who, get(name))].id;
    }
    int damage(int id) const { return find_permanent(b, id) ? find_permanent(b, id)->damage_marked : -1; }
    int life(int who) const { return b.players[who].life; }
    void resolve_all() {
        for (int i = 0; i < 40 && !b.priority.stack.empty() && pass_pair(b); ++i) {}
    }
    bool copy_targets(int who, std::vector<target> targets = {}) {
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
    bool in(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const card_instance& each) { return each.source->card_name == name; });
    }
    void hand_of(int who, std::size_t size) {
        auto& hand = b.players[who].hand;
        while (hand.size() > size) hand.pop_back();
        while (hand.size() < size) put_in_hand(b, who, get("Grizzly Bear"));
    }
};

cost_choice divided(std::vector<int> shares, int x = 0) {
    cost_choice choice;
    choice.division = std::move(shares);
    choice.x = x;
    return choice;
}

void test_fury(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fury";
    {   // Evoked by exiling a red card: 4 damage divided among creatures and planeswalkers, then sacrificed.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int charger = f.field(1, "Tusked Charger");
        const int walker = f.field(1, "Ashen Tactician");
        find_permanent(f.b, walker)->counters["loyalty"] = 3;
        const int bolt = f.hand_card(0, "Lightning Bolt");
        const int growth = f.hand_card(0, "Grizzly Bear");
        cost_choice evoke;
        evoke.option = 1;
        evoke.pitch_ids = {growth};
        report(f.cast(0, name, {}, {}, evoke) == 0, name, "evoke needs a red card");
        evoke.pitch_ids = {bolt};
        report(f.cast(0, name, {}, {}, evoke) != 0, name, "evoked by exiling Lightning Bolt");
        report(f.in(f.b.exile, "Lightning Bolt"), name, "the Bolt is exiled");
        f.resolve_all();
        std::size_t damage_trigger = f.b.priority.pending.size();
        for (std::size_t i = 0; i < f.b.priority.pending.size(); ++i)
            if (f.b.priority.pending[i].event == effect_event::enters) damage_trigger = i;
        report(damage_trigger < f.b.priority.pending.size(), name, "its enters trigger waits for targets");
        report(!f.place(damage_trigger, {player(1), at(bear)}, {2, 2}), name, "not players");
        report(!f.place(damage_trigger, {at(bear), at(charger)}, {2, 1}), name, "all 4 is divided");
        report(f.place(damage_trigger, {at(bear), at(charger), at(walker)}, {2, 1, 1}), name,
               "2 to the bear, 1 to the charger, 1 to the planeswalker");
        resolve_pending(f.b);
        const permanent* pw = find_permanent(f.b, walker);
        report(!find_permanent(f.b, bear) && f.damage(charger) == 1 && pw && pw->counter_count("loyalty") == 2,
               name, "the bear dies, the charger has 1 damage, the planeswalker loses 1 loyalty");
        report(f.in(f.b.players[0].graveyard, name), name, "evoked: sacrificed");
    }
    {   // Cast for its mana cost: a 3/3 double striker that stays.
        fixture f(deck, all);
        const int charger = f.field(1, "Tusked Charger");
        report(f.cast(0, name, pool_of(0, 0, 0, 2, 0, 3), {}) != 0, name, "cast for {3}{R}{R}");
        f.resolve_all();
        report(f.place(0, {at(charger)}), name, "all 4 to one creature");
        resolve_pending(f.b);
        const int fury = f.b.players[0].battlefield.empty() ? 0 : f.b.players[0].battlefield.back().id;
        const permanent* object = find_permanent(f.b, fury);
        report(object && object->source->card_name == name && current_power(f.b, *object) == 3 &&
                   current_toughness(f.b, *object) == 3 && current_has_keyword(f.b, *object, keyword::double_strike),
               name, "a 3/3 with double strike stays");
        report(!find_permanent(f.b, charger), name, "4 damage kills the charger");
    }
}

void test_pyrokinesis(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Pyrokinesis";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int charger = f.field(1, "Tusked Charger");
        const int bolt = f.hand_card(0, "Lightning Bolt");
        cost_choice pitched = divided({2, 2});
        pitched.option = 1;
        pitched.pitch_ids = {bolt};
        report(f.cast(0, name, {}, {player(1), at(bear)}, pitched) == 0, name, "creatures only");
        report(f.cast(0, name, {}, {at(bear), at(charger)}, pitched) > 0, name, "exile a red card: 2 and 2");
        report(f.b.players[0].mana.total() == 0 && f.in(f.b.exile, "Lightning Bolt"), name, "no mana; Bolt exiled");
        f.resolve_all();
        report(!find_permanent(f.b, bear) && f.damage(charger) == 2, name, "the bear dies; the charger takes 2");
    }
    {
        fixture f(deck, all);
        const int charger = f.field(1, "Tusked Charger");
        report(f.cast(0, name, pool_of(0, 0, 0, 2, 0, 3), {at(charger)}) == 0, name, "{4}{R}{R}, not less");
        report(f.cast(0, name, pool_of(0, 0, 0, 2, 0, 4), {at(charger)}, divided({1, 3})) == 0, name,
               "a share for each target");
        report(f.cast(0, name, pool_of(0, 0, 0, 2, 0, 4), {at(charger)}) > 0, name, "cast for its mana cost");
        f.resolve_all();
        report(!find_permanent(f.b, charger), name, "all 4 to one creature");
    }
}

void test_fire_covenant(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Fire Covenant";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int charger = f.field(1, "Tusked Charger");
    report(f.cast(0, name, pool_of(0, 0, 1, 1, 0, 1), {at(bear), at(charger)}, divided({2, 3}, 4)) == 0, name,
           "the shares add up to X");
    report(f.cast(0, name, pool_of(0, 0, 1, 1, 0, 1), {at(bear), at(charger)}, divided({2, 4}, 6)) > 0, name,
           "pay 6 life: 2 and 4");
    report(f.life(0) == 14, name, "6 life paid");
    f.resolve_all();
    report(!find_permanent(f.b, bear) && !find_permanent(f.b, charger), name, "both die");
    f.b.players[0].life = 3;
    const int other = f.field(1, "Tusked Charger");
    report(f.cast(0, name, pool_of(0, 0, 1, 1, 0, 1), {at(other)}, divided({}, 4)) == 0, name,
           "not more life than you have");
}

void test_brain_freeze(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Brain Freeze";
    fixture f(deck, all);
    f.b.players[0].spells_cast_this_turn = 1;
    f.b.players[1].spells_cast_this_turn = 1;
    const auto library0 = f.b.players[0].library.size();
    const auto library1 = f.b.players[1].library.size();
    report(f.cast(0, name, pool_of(0, 1, 0, 0, 0, 1), {player(1)}) > 0, name, "cast after two other spells");
    f.resolve_all();
    report(f.copy_targets(0), name, "a copy at the opponent");
    report(f.copy_targets(0, {player(0)}), name, "a copy at yourself");
    f.resolve_all();
    report(f.b.players[1].library.size() == library1 - 6 && f.b.players[0].library.size() == library0 - 3, name,
           "storm 2: the opponent mills 6, you mill 3");
}

void test_tendrils(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Tendrils of Agony";
    fixture f(deck, all);
    f.b.players[0].spells_cast_this_turn = 2;
    report(f.cast(0, name, pool_of(0, 0, 2, 0, 0, 2), {player(1)}) > 0, name, "cast after two other spells");
    f.resolve_all();
    report(f.copy_targets(0) && f.copy_targets(0), name, "two copies");
    f.resolve_all();
    report(f.life(1) == 14 && f.life(0) == 26, name, "3 times: the opponent loses 2 and you gain 2");
}

void test_chain_of_smog(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Chain of Smog";
    fixture f(deck, all);
    f.hand_of(0, 2);
    f.hand_of(1, 2);
    report(f.cast(0, name, pool_of(0, 0, 1, 0, 0, 1), {player(1)}) > 0, name, "cast at the opponent");
    f.hand_of(0, 2);   // casting it took it from a hand of three
    f.resolve_all();
    report(f.b.players[1].hand.empty(), name, "they discard two cards");
    report(current_decision(f.b).kind == decision_kind::optional_choice && current_decision(f.b).player == 1, name,
           "that player may copy it");
    report(f.answer(1, true) && f.copy_targets(1, {player(0)}), name, "they copy it at you");
    report(f.b.priority.stack.back().controller == 1, name, "the copy is theirs");
    f.resolve_all();
    report(f.b.players[0].hand.empty(), name, "you discard two cards");
    report(f.answer(0, false), name, "you may copy it back; you don't");
    f.resolve_all();
    report(f.b.priority.stack.empty() && f.b.players[0].graveyard.size() == 3, name,
           "only the card goes to the graveyard, with your discards");
}

void test_lose_focus(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lose Focus";
    fixture f(deck, all);
    const int spell = f.cast(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player(0)});
    report(spell > 0, name, "the opponent casts Lightning Bolt");
    cost_choice twice;
    twice.replicate = 1;
    report(f.cast(0, name, pool_of(0, 1, 0, 0, 0, 1), {at(0)}, twice) == 0, name, "a spell target");
    target bear_spell;
    bear_spell.stack_id = spell;
    report(f.cast(0, name, pool_of(0, 1, 0, 0, 0, 1), {bear_spell}, twice) == 0, name, "replicate costs {U} more");
    report(f.cast(0, name, pool_of(0, 1, 0, 0, 0, 2), {bear_spell}, twice) == 0, name, "blue mana, not generic");
    report(f.cast(0, name, pool_of(0, 2, 0, 0, 0, 1), {bear_spell}, twice) > 0, name, "replicated once");
    f.resolve_all();
    report(f.copy_targets(0), name, "the copy keeps the target");
    f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 2);
    f.resolve_all();
    report(f.pay(1, true), name, "the opponent pays {2} for the copy");
    f.resolve_all();
    report(f.pay(1, false) || !mana_payment_for(f.b, 1), name, "and can't pay for the original");
    f.resolve_all();
    report(f.in(f.b.players[1].graveyard, "Lightning Bolt") && f.life(0) == 20 && f.b.priority.stack.empty(), name,
           "the Bolt is countered");
}

void test_chain_lightning(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Chain Lightning";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0, name, "cast at the opponent's creature");
    f.b.players[1].mana = pool_of(0, 0, 0, 2, 0, 0);
    f.resolve_all();
    report(current_decision(f.b).kind == decision_kind::mana_payment && current_decision(f.b).player == 1, name,
           "its controller may pay {R}{R}");
    report(f.pay(1, true) && f.answer(1, true), name, "they pay and copy it");
    report(f.copy_targets(1, {player(0)}), name, "at you");
    f.resolve_all();
    report(f.life(0) == 17 && !find_permanent(f.b, bear), name, "the bear died, you take 3");
    report(current_decision(f.b).kind == decision_kind::mana_payment && current_decision(f.b).player == 0, name,
           "now you may pay {R}{R}");
    report(f.pay(0, false), name, "you decline");
    f.resolve_all();
    report(f.b.priority.stack.empty(), name, "the chain ends");
    report(f.cast(0, name, pool_of(0, 0, 0, 1, 0, 0), {player(1)}) > 0, name, "cast at the opponent");
    f.resolve_all();
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(f.life(1) == 17 && !f.pay(1, true), name, "one red mana isn't enough");
    report(f.pay(1, false) && f.b.priority.stack.empty(), name, "they decline: no copy");
}

// Magecraft ("cast or copy") sees copies: storm copies make Pests and drain.
void test_magecraft_copies(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.field(0, "Sedgemoor Witch");
    f.field(0, "Witherbloom Apprentice");
    f.b.players[0].spells_cast_this_turn = 1;
    report(f.cast(0, "Tendrils of Agony", pool_of(0, 0, 2, 0, 0, 2), {player(1)}) > 0, "Sedgemoor Witch",
           "cast Tendrils after one spell");
    for (int i = 0; i < 20 && current_decision(f.b).kind != decision_kind::copy_targets; ++i) {
        const int chooser = trigger_choice_player(f.b);
        if (chooser >= 0) CHECK(choose_trigger(f.b, chooser, 0));
        else if (!pass_pair(f.b)) break;
    }
    report(f.copy_targets(0), "Sedgemoor Witch", "keep the copy's target");
    resolve_pending(f.b);
    int pests = 0;
    for (const auto& each : f.b.players[0].battlefield) pests += each.source->card_name == "Pest";
    report(pests == 2, "Sedgemoor Witch", "a Pest for the spell and one for its copy");
    // Tendrils twice (4 each way) and the Apprentice twice (1 each way).
    report(f.life(1) == 14 && f.life(0) == 26, "Witherbloom Apprentice", "drains for the spell and for its copy");
}
}

void run_cube_stage7k_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube Stage 7 part 3 (lane H): divided damage and copies\n";
    test_fury(deck, all);
    test_pyrokinesis(deck, all);
    test_fire_covenant(deck, all);
    test_brain_freeze(deck, all);
    test_tendrils(deck, all);
    test_chain_of_smog(deck, all);
    test_lose_focus(deck, all);
    test_chain_lightning(deck, all);
    test_magecraft_copies(deck, all);
}
