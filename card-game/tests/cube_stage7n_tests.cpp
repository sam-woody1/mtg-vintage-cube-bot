// Behaviour tests for the Stage 7 part 4 (lane K) cube cards: graveyard recursion and finishers.
// Uro, Phlage, Woodfall Primus, Worldspine Wurm, Blightsteel Colossus, Emrakul, the Aeons Torn,
// Seasoned Pyromancer and Yawgmoth's Will.
#include "abilities.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "hand_choice.h"
#include "permanent_choice.h"
#include "stack.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

const std::vector<std::string> cube_stage7n_cards_with_tests = {
    "Uro, Titan of Nature's Wrath", "Phlage, Titan of Fire's Fury", "Woodfall Primus", "Worldspine Wurm",
    "Blightsteel Colossus", "Emrakul, the Aeons Torn", "Seasoned Pyromancer", "Yawgmoth's Will"};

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

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    target spot(int id) const {
        for (int who = 0; who < 2; ++who)
            if (const int index = index_of(who, id); index >= 0) return target{who, index};
        return {};
    }
    void settle() {
        engine_detail::grant_priority(b, b.active_player);
        resolve_pending(b);
    }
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
    // Puts the waiting triggers on the stack, giving `targets` to the ones that need them, and
    // resolves everything.
    void place(const std::vector<target>& targets) {
        for (int i = 0; i < 10 && trigger_choice_player(b) >= 0; ++i) {
            const int who = trigger_choice_player(b);
            if (!choose_trigger(b, who, 0) && !choose_trigger(b, who, 0, targets)) break;
        }
        resolve_pending(b);
    }
    // Five other cards in player 0's graveyard, for an escape cost.
    std::vector<int> fill_graveyard(int cards = 5) {
        std::vector<int> ids;
        for (int i = 0; i < cards; ++i) ids.push_back(add_to_graveyard(b, 0, get("Forest")));
        return ids;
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

void test_uro(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Uro, Titan of Nature's Wrath";
    {   // From hand: it gains 3, draws, may put a land onto the battlefield, and is sacrificed.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        const int stack_id = f.start(0, name, pool_of(0, 1, 0, 0, 2, 0));
        report(stack_id > 0, name, "cast for {1}{G}{U}");
        const auto ids = set_hand(f.b, 0, {f.get("Forest"), f.get("Grizzly Bear")});
        resolve_pending(f.b);
        for (int i = 0; i < 4; ++i) {
            if (const auto ask = hand_choice_for(f.b, 0)) {
                report(ask->put_onto_battlefield && ask->min == 0 && ask->cards.size() == 3 && ask->cards[0].eligible &&
                           !ask->cards[1].eligible, name, "may put a land card from hand onto the battlefield");
                CHECK(choose_hand_cards(f.b, 0, ask->request_id, {ids[0]}));
            }
            resolve_pending(f.b);
        }
        report(f.b.players[0].life == 23, name, "gain 3 life");
        report(f.b.players[0].hand.size() == 2, name, "draw a card (one in, the land out)");
        report(f.count(0, "Forest") == 1, name, "the land is on the battlefield");
        report(f.count(0, name) == 0 && f.in_zone(f.b.players[0].graveyard, name), name, "sacrificed: it didn't escape");
    }
    {   // Escape: {G}{G}{U}{U} and five other cards.
        fixture f(deck, all);
        const int uro = add_to_graveyard(f.b, 0, f.get(name));
        auto others = f.fill_graveyard(4);
        const mana_pool cost = pool_of(0, 2, 0, 0, 2, 0);
        report(!f.graveyard_cast(0, uro, cost, exiling(others)), name, "four other cards: no escape");
        others.push_back(add_to_graveyard(f.b, 0, f.get("Forest")));
        report(!f.graveyard_cast(0, uro, pool_of(0, 1, 0, 0, 2, 0), exiling(others)), name, "the escape cost is {G}{G}{U}{U}");
        report(f.graveyard_cast(0, uro, cost, exiling(others)), name, "escape");
        f.b.players[0].hand.clear();
        resolve_pending(f.b);
        if (const auto ask = hand_choice_for(f.b, 0)) CHECK(choose_hand_cards(f.b, 0, ask->request_id, {}));
        resolve_pending(f.b);
        const int id = f.first(0, name);
        report(id != 0 && f.power(id) == 6, name, "escaped: a 6/6 that stays");
        report(f.b.players[0].life == 23 && f.b.players[0].hand.size() == 1, name, "its enters trigger still happens");
        report(f.b.exile.size() == 5 && f.b.players[0].graveyard.empty(), name, "five cards exiled");
        find_permanent(f.b, id)->summoning_sick = false;
        f.to_attack(0);
        const auto hand = f.b.players[0].hand.size();
        const int life = f.b.players[0].life;
        CHECK(f.attack(0, {id}));
        resolve_pending(f.b);
        if (const auto ask = hand_choice_for(f.b, 0)) CHECK(choose_hand_cards(f.b, 0, ask->request_id, {}));
        resolve_pending(f.b);
        report(f.b.players[0].life == life + 3 && f.b.players[0].hand.size() == hand + 1, name,
               "attacking: 3 life and a card");
    }
}

void test_phlage(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Phlage, Titan of Fire's Fury";
    {
        fixture f(deck, all);
        report(f.start(0, name, pool_of(1, 0, 0, 2, 0, 0)) > 0, name, "cast for {1}{R}{W}");
        resolve_pending(f.b);
        f.place({player(1)});
        report(f.b.players[1].life == 17 && f.b.players[0].life == 23, name, "3 damage to any target and 3 life");
        report(f.count(0, name) == 0 && f.in_zone(f.b.players[0].graveyard, name), name, "sacrificed: it didn't escape");
    }
    {
        fixture f(deck, all);
        const int phlage = add_to_graveyard(f.b, 0, f.get(name));
        const auto others = f.fill_graveyard();
        const int bear = f.field(1, "Grizzly Bear");
        report(!f.graveyard_cast(0, phlage, pool_of(1, 0, 0, 2, 0, 0), exiling(others)), name,
               "the escape cost is {R}{R}{W}{W}");
        report(f.graveyard_cast(0, phlage, pool_of(2, 0, 0, 2, 0, 0), exiling(others)), name, "escape");
        resolve_pending(f.b);
        f.place({f.spot(bear)});
        const int id = f.first(0, name);
        report(id != 0 && f.power(id) == 6, name, "escaped: a 6/6 that stays");
        report(f.count(1, "Grizzly Bear") == 0 && f.b.players[0].life == 23, name, "its enters trigger kills a creature");
        find_permanent(f.b, id)->summoning_sick = false;
        f.to_attack(0);
        CHECK(f.attack(0, {id}));
        f.place({player(1)});
        report(f.b.players[1].life == 17 && f.b.players[0].life == 26, name, "attacking: 3 damage and 3 life");
    }
}

void test_woodfall_primus(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Woodfall Primus";
    fixture f(deck, all);
    const int land = f.field(1, "Forest");
    const int land2 = f.field(1, "Forest");
    const int bear = f.field(1, "Grizzly Bear");
    report(f.get(name).has_keyword(keyword::trample) && f.get(name).has_keyword(keyword::persist), name,
           "trample and persist");
    report(f.start(0, name, pool_of(0, 0, 0, 0, 8, 0)) > 0, name, "cast");
    resolve_pending(f.b);
    report(!choose_trigger(f.b, 0, 0, {f.spot(bear)}), name, "a creature isn't a noncreature permanent");
    report(choose_trigger(f.b, 0, 0, {f.spot(land)}), name, "target a land");
    resolve_pending(f.b);
    report(f.index_of(1, land) < 0 && f.in_zone(f.b.players[1].graveyard, "Forest"), name, "destroyed");
    const int primus = f.first(0, name);
    f.bury(primus);
    const int back = f.first(0, name);
    report(back != 0 && back != primus && f.counters(back, "-1/-1") == 1 && f.power(back) == 5, name,
           "persist: back with a -1/-1 counter");
    report(trigger_choice_player(f.b) == 0 && choose_trigger(f.b, 0, 0, {f.spot(land2)}), name, "it enters again");
    resolve_pending(f.b);
    report(f.index_of(1, land2) < 0, name, "and destroys another");
    f.bury(back);
    report(f.count(0, name) == 0 && f.in_zone(f.b.players[0].graveyard, name), name, "the second time it stays dead");
}

void test_worldspine_wurm(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Worldspine Wurm";
    {
        fixture f(deck, all);
        const int wurm = f.field(0, name);
        report(f.power(wurm) == 15 && f.get(name).has_keyword(keyword::trample), name, "a 15/15 with trample");
        const auto library = f.b.players[0].library.size();
        f.bury(wurm);
        report(f.count(0, "Wurm") == 3, name, "dies: three Wurm tokens");
        const int token = f.first(0, "Wurm");
        const auto view = current_characteristics(f.b, *find_permanent(f.b, token));
        report(view.stats.power == 5 && view.stats.toughness == 5 && view.has_keyword(keyword::trample) &&
                   view.colors == static_cast<color_mask>(card_color::green) && view.has_subtype("Wurm"), name,
               "5/5 green Wurms with trample");
        report(f.b.players[0].graveyard.empty() && f.b.players[0].library.size() == library + 1 &&
                   f.in_zone(f.b.players[0].library, name), name, "and it is shuffled into its owner's library");
    }
    {   // Discarded: shuffled in, no tokens.
        fixture f(deck, all);
        const auto ids = set_hand(f.b, 0, {f.get(name)});
        engine_detail::discard_cards(f.b, ids);
        f.settle();
        report(f.count(0, "Wurm") == 0 && f.b.players[0].graveyard.empty() && f.in_zone(f.b.players[0].library, name),
               name, "from anywhere: discarded, it is shuffled in without tokens");
    }
}

void test_blightsteel(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Blightsteel Colossus";
    {   // Unblocked: eleven poison counters, and the defending player loses.
        fixture f(deck, all);
        const int colossus = f.field(0, name);
        const auto view = current_characteristics(f.b, *find_permanent(f.b, colossus));
        report(view.has_keyword(keyword::trample) && view.has_keyword(keyword::infect) &&
                   view.has_keyword(keyword::indestructible) && view.stats.power == 11, name,
               "an 11/11 with trample, infect and indestructible");
        f.to_attack(0);
        CHECK(f.attack(0, {colossus}));
        pass_pair(f.b);
        CHECK(f.blocks({}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[1].poison == 11 && f.b.players[1].life == 20, name, "eleven poison counters, no life lost");
        report(f.b.step == turn_step::game_over && f.b.winner == 0, name, "ten or more: the defending player loses");
    }
    {   // Blocked: -1/-1 counters on the blocker, the rest tramples over as poison.
        fixture f(deck, all);
        const int colossus = f.field(0, name);
        const int bear = f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {colossus}));
        pass_pair(f.b);
        CHECK(f.blocks({{bear, colossus}}));
        advance_to(f.b, turn_step::end_combat);
        report(f.count(1, "Grizzly Bear") == 0 && f.b.players[1].poison == 9 && f.b.step != turn_step::game_over, name,
               "2 to the blocker as counters, 9 poison tramples over");
        report(find_permanent(f.b, colossus) && find_permanent(f.b, colossus)->damage_marked == 2, name,
               "it is dealt damage as usual");
    }
    {   // It never reaches a graveyard.
        fixture f(deck, all);
        const int colossus = f.field(0, name);
        engine_detail::move_card(f.b, colossus, engine_detail::sacrifice_destination());
        f.settle();
        report(f.b.players[0].graveyard.empty() && f.in_zone(f.b.players[0].library, name), name,
               "sacrificed: shuffled into its owner's library instead");
        const auto ids = set_hand(f.b, 0, {f.get(name)});
        engine_detail::discard_cards(f.b, ids);
        f.settle();
        report(f.b.players[0].graveyard.empty() && f.b.players[0].hand.empty(), name, "discarded: the same");
        const int top = put_on_library_top(f.b, 0, f.get(name));
        const auto size = f.b.players[0].library.size();
        engine_detail::move_card(f.b, top, {zone::graveyard});
        f.settle();
        report(f.b.players[0].graveyard.empty() && f.b.players[0].library.size() == size, name, "milled: the same");
    }
}

void test_emrakul(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Emrakul, the Aeons Torn";
    {   // Can't be countered; an extra turn when cast.
        fixture f(deck, all);
        const int stack_id = f.start(0, name, pool_of(0, 0, 0, 0, 0, 15));
        report(stack_id > 0, name, "cast for {15}");
        report(f.b.priority.stack.size() == 2 || trigger_choice_player(f.b) == 0 || !f.b.priority.pending.empty(), name,
               "its cast trigger");
        CHECK(pass_priority(f.b, 0));
        const int spell_id = f.b.priority.stack.front().id;
        report(f.start(1, "Tidal Denial", pool_of(0, 4, 0, 0, 0, 0), {spell(spell_id)}) > 0, name, "a counterspell");
        resolve_pending(f.b);
        const int emrakul = f.first(0, name);
        report(emrakul != 0, name, "it can't be countered");
        report(f.b.extra_turns.size() == 1 && f.b.extra_turns.front() == 0, name, "an extra turn after this one");
        const auto view = current_characteristics(f.b, *find_permanent(f.b, emrakul));
        report(view.stats.power == 15 && view.has_keyword(keyword::flying), name, "a 15/15 flier");
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        report(f.b.active_player == 0, name, "the extra turn is taken");
    }
    {   // Countering the cast trigger's source doesn't matter: the trigger is independent of the spell.
        fixture f(deck, all);
        const int emrakul = f.field(0, name);
        const int bear = f.field(1, "Grizzly Bear");
        report(f.start(0, "Thorn Dart", pool_of(0, 0, 0, 0, 1, 0), {at(emrakul)}) == 0, name,
               "protection: a colored spell can't target it");
        report(f.start(1, "Thorn Dart", pool_of(0, 0, 0, 0, 1, 0), {at(emrakul)}) == 0, name,
               "whoever casts it");
        report(f.cast("Blank Dart", pool_of(0, 0, 0, 0, 0, 2), {at(emrakul)}), name, "a colorless spell can");
        report(find_permanent(f.b, emrakul)->damage_marked == 2, name, "and damages it");
        report(f.start(0, "Ember Whelp", pool_of(0, 0, 0, 3, 0, 0)) > 0, name, "a red creature");
        resolve_pending(f.b);
        report(choose_trigger(f.b, 0, 0, {f.spot(emrakul)}), name, "its ability isn't a spell: it can target it");
        resolve_pending(f.b);
        report(find_permanent(f.b, emrakul)->damage_marked == 4, name, "and damages it");
        (void)bear;
    }
    {   // Annihilator 6.
        fixture f(deck, all);
        const int emrakul = f.field(0, name);
        std::vector<int> theirs;
        for (int i = 0; i < 5; ++i) theirs.push_back(f.field(1, "Forest"));
        for (int i = 0; i < 3; ++i) theirs.push_back(f.field(1, "Grizzly Bear"));
        const int mine = f.field(0, "Forest");
        f.to_attack(0);
        CHECK(f.attack(0, {emrakul}));
        resolve_pending(f.b);
        const auto ask = permanent_choice_for(f.b, 1);
        report(ask && ask->count == 6 && ask->min == 6 && ask->options.size() == 8, name,
               "the defending player chooses six permanents");
        report(ask && !choose_permanents(f.b, 1, ask->request_id, {theirs[0], theirs[1], theirs[2], theirs[3], theirs[4]}),
               name, "five isn't enough");
        report(ask && choose_permanents(f.b, 1, ask->request_id,
                                        {theirs[0], theirs[1], theirs[2], theirs[3], theirs[4], theirs[5]}),
               name, "six are sacrificed");
        resolve_pending(f.b);
        report(f.b.players[1].battlefield.size() == 2 && f.b.players[1].graveyard.size() == 6, name,
               "two permanents are left");
        report(f.index_of(0, mine) >= 0, name, "the attacker's permanents are untouched");
    }
    {   // Fewer than six: all of them.
        fixture f(deck, all);
        const int emrakul = f.field(0, name);
        f.field(1, "Forest");
        f.field(1, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {emrakul}));
        resolve_pending(f.b);
        if (const auto ask = permanent_choice_for(f.b, 1))
            CHECK(choose_permanents(f.b, 1, ask->request_id, default_permanent_choice(*ask)));
        resolve_pending(f.b);
        report(f.b.players[1].battlefield.empty(), name, "with fewer than six, everything is sacrificed");
    }
    {   // Put into a graveyard from anywhere: its owner shuffles their graveyard into their library.
        fixture f(deck, all);
        add_to_graveyard(f.b, 0, f.get("Forest"));
        add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        add_to_graveyard(f.b, 1, f.get("Forest"));
        const auto library = f.b.players[0].library.size();
        const auto ids = set_hand(f.b, 0, {f.get(name)});
        engine_detail::discard_cards(f.b, ids);
        f.settle();
        report(f.b.players[0].graveyard.empty() && f.b.players[0].library.size() == library + 3 &&
                   f.in_zone(f.b.players[0].library, name), name, "discarded: the graveyard is shuffled into the library");
        report(f.b.players[1].graveyard.size() == 1, name, "only its owner's");
        const int emrakul = f.field(0, name);
        add_to_graveyard(f.b, 0, f.get("Forest"));
        f.bury(emrakul);
        report(f.b.players[0].graveyard.empty() && f.count(0, name) == 0, name, "from the battlefield too");
    }
}

void test_seasoned_pyromancer(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Seasoned Pyromancer";
    {
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        report(f.start(0, name, pool_of(0, 0, 0, 3, 0, 0)) > 0, name, "cast");
        const auto ids = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Forest"), f.get("Grizzly Bear")});
        const auto library = f.b.players[0].library.size();
        resolve_pending(f.b);
        const auto ask = hand_choice_for(f.b, 0);
        report(ask && ask->count == 2 && ask->min == 2, name, "discard two cards");
        CHECK(ask && choose_hand_cards(f.b, 0, ask->request_id, {ids[0], ids[1]}));
        resolve_pending(f.b);
        report(f.b.players[0].library.size() == library - 2 && f.b.players[0].hand.size() == 3, name, "then draw two");
        report(f.count(0, "Red Elemental") == 1, name, "one nonland card discarded: one Elemental");
        const auto view = current_characteristics(f.b, *find_permanent(f.b, f.first(0, "Red Elemental")));
        report(view.stats.power == 1 && view.stats.toughness == 1 && view.has_subtype("Elemental") &&
                   view.colors == static_cast<color_mask>(card_color::red), name, "a 1/1 red Elemental");
    }
    {   // Two nonland cards: two tokens. An empty hand: nothing discarded, two cards drawn.
        fixture f(deck, all);
        f.b.players[0].hand.clear();
        CHECK(f.start(0, name, pool_of(0, 0, 0, 3, 0, 0)) > 0);
        const auto ids = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Grizzly Bear")});
        resolve_pending(f.b);
        if (const auto ask = hand_choice_for(f.b, 0)) CHECK(choose_hand_cards(f.b, 0, ask->request_id, ids));
        resolve_pending(f.b);
        report(f.count(0, "Red Elemental") == 2, name, "two nonland cards: two Elementals");
        f.b.players[0].hand.clear();
        CHECK(f.start(0, name, pool_of(0, 0, 0, 3, 0, 0)) > 0);
        resolve_pending(f.b);
        report(f.count(0, "Red Elemental") == 2 && f.b.players[0].hand.size() == 2, name,
               "an empty hand: no tokens, two cards");
    }
    {   // From the graveyard: {3}{R}{R}, exile it: two Elementals.
        fixture f(deck, all);
        const int card_id = add_to_graveyard(f.b, 0, f.get(name));
        f.b.players[0].mana = pool_of(0, 0, 0, 4, 0, 0);
        report(!activate_ability(f.b, 0, card_id, 1, {}, {}), name, "the ability costs {3}{R}{R}");
        f.b.players[0].mana = pool_of(0, 0, 0, 5, 0, 0);
        report(apply_game_action(f.b, {0, activate_action{card_id, 1, {}, {}}}), name, "activated from the graveyard");
        report(f.in_zone(f.b.exile, name) && f.b.players[0].graveyard.empty(), name, "the card is exiled as a cost");
        resolve_pending(f.b);
        report(f.count(0, "Red Elemental") == 2, name, "two Elementals");
        const int fielded = f.field(0, name);
        f.b.players[0].mana = pool_of(0, 0, 0, 5, 0, 0);
        report(!activate_ability(f.b, 0, fielded, 1, {}, {}), name, "not from the battlefield");
    }
}

void test_yawgmoths_will(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Yawgmoth's Will";
    fixture f(deck, all);
    const int errand = add_to_graveyard(f.b, 0, f.get("Thorn Dart"));
    const int land = add_to_graveyard(f.b, 0, f.get("Forest"));
    const int uro = add_to_graveyard(f.b, 0, f.get("Uro, Titan of Nature's Wrath"));
    const int bear = f.field(1, "Grizzly Bear");
    report(!f.graveyard_cast(0, errand, pool_of(0, 0, 0, 0, 1, 0), {}, {at(bear)}), name, "nothing before it resolves");
    report(f.cast(name, pool_of(0, 0, 3, 0, 0, 0)), name, "cast for {2}{B}");
    report(f.in_zone(f.b.exile, name) && !f.in_zone(f.b.players[0].graveyard, name), name, "it is exiled itself");
    report(f.graveyard_cast(0, land, {}), name, "play a land from the graveyard");
    report(f.count(0, "Forest") == 1, name, "the land is on the battlefield");
    report(f.graveyard_cast(0, errand, pool_of(0, 0, 0, 0, 1, 0), {}, {at(bear)}), name, "cast a spell from the graveyard");
    resolve_pending(f.b);
    report(f.count(1, "Grizzly Bear") == 0 && f.in_zone(f.b.exile, "Thorn Dart"), name,
           "it resolves and is exiled instead of going back");
    // A card with escape, cast for its mana cost: not escaped, so sacrificed, and exiled instead.
    cost_choice printed;
    printed.graveyard_play = true;
    f.b.players[0].hand.clear();
    report(f.graveyard_cast(0, uro, pool_of(0, 1, 0, 0, 2, 0), printed), name, "a creature for its mana cost");
    report(!f.b.priority.stack.back().escaped, name, "that isn't an escape");
    resolve_pending(f.b);
    if (const auto ask = hand_choice_for(f.b, 0)) CHECK(choose_hand_cards(f.b, 0, ask->request_id, {}));
    resolve_pending(f.b);
    report(f.count(0, "Uro, Titan of Nature's Wrath") == 0 && f.in_zone(f.b.exile, "Uro, Titan of Nature's Wrath") &&
               f.b.players[0].graveyard.empty(), name, "sacrificed, and exiled instead of reaching the graveyard");
    report(f.b.players[1].graveyard.size() == 1, name, "the opponent's cards go to their graveyard");
    const int later = add_to_graveyard(f.b, 0, f.get("Thorn Dart"));
    f.next_upkeep_of(1);
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    const int target_bear = f.field(1, "Grizzly Bear");
    report(!f.graveyard_cast(0, later, pool_of(0, 0, 0, 0, 1, 0), {}, {at(target_bear)}), name, "only until end of turn");
}
}

void run_cube_stage7n_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards, Stage 7 part 4 (lane K)\n";
    test_uro(deck, all);
    test_phlage(deck, all);
    test_woodfall_primus(deck, all);
    test_worldspine_wurm(deck, all);
    test_blightsteel(deck, all);
    test_emrakul(deck, all);
    test_seasoned_pyromancer(deck, all);
    test_yawgmoths_will(deck, all);
}
