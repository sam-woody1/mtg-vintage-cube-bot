// Behaviour tests for the Stage 7 part 6 (lane X) cube cards: one-off pieces.
#include "abilities.h"
#include "casting_permissions.h"
#include "combat.h"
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
    "Impractical Joke", "Chaos Defiler", "Mutagen Man, Living Ooze", "The Ooze", "Plagon, Lord of the Beach",
    "Surrak, Elusive Hunter", "Ertai Resurrected",
    "Enduring Innocence",
    "Hexing Squelcher",
    "Ursine Monstrosity",
    "The Mind Stone",
    "Rain of Filth"};

namespace {
target player_target(int player) {
    target t;
    t.player_index = player;
    return t;
}

target spell_target(int id) {
    target t;
    t.stack_id = id;
    return t;
}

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

void test_chaos_defiler(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Chaos Defiler";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    const int other = f.field(1, "Grizzly Bear");
    f.field(1, "Forest");
    report(f.cast(name, pool_of(0, 0, 1, 1, 0, 3)), name, "cast for {3}{B}{R}");
    const int defiler = f.first(0, name);
    report(defiler && current_has_keyword(f.b, *f.object(defiler), keyword::trample), name, "trample");
    const auto view = permanent_choice_for(f.b, 0);
    report(view && view->options.size() == 2, name, "enters: choose a nonland permanent the opponent controls");
    report(view && choose_permanents(f.b, 0, view->request_id, {bear}), name, "the choice");
    resolve_pending(f.b);
    report(f.object(bear) == nullptr && f.object(other) != nullptr, name, "that one is destroyed");
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(defiler)}) && f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(defiler)}),
           name, "two Lightning Bolts");
    resolve_pending(f.b);
    report(f.object(defiler) == nullptr && f.object(other) == nullptr, name, "dies: the other one is destroyed");
}
}

void test_mutagen_man(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mutagen Man, Living Ooze";
    fixture f(deck, all);
    const int index = put_in_hand(f.b, 0, f.get(name));
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 2);
    play_action play{f.b.players[0].hand[index].id};
    play.choice.x = 2;
    report(apply_game_action(f.b, {0, play}), name, "cast for X=2: {X}{G}{G}");
    resolve_pending(f.b);
    const int man = f.first(0, name);
    report(man && current_has_keyword(f.b, *f.object(man), keyword::trample), name, "trample");
    report(f.count(0, "Mutagen") == 2, name, "enters: X Mutagen tokens");
    int mutagen = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == "Mutagen") mutagen = each.id;
    const int bear = f.field(0, "Grizzly Bear");
    report(f.activate(0, mutagen, 1, {at(bear)}), name, "a Mutagen's ability costs {0}");
    resolve_pending(f.b);
    report(f.counters(bear, "+1/+1") == 1 && f.count(0, "Mutagen") == 1, name, "a +1/+1 counter; sacrificed");
}

void test_the_ooze(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Ooze";
    fixture f(deck, all);
    const int ooze = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    f.find(bear)->counters["+1/+1"] = 1;
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}), name, "a creature with a counter dies");
    resolve_pending(f.b);
    report(f.count(0, "Mutagen") == 1, name, "a Mutagen token for each +1/+1 counter on it");
    const int card_id = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    target card;
    card.graveyard_id = card_id;
    report(f.activate(0, ooze, 2, {card}), name, "{T}: target card in a graveyard");
    resolve_pending(f.b);
    report(f.b.players[1].graveyard.empty() && f.count(0, "Mutagen") == 2, name, "exiled; another Mutagen");
    int mutagen = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.source->card_name == "Mutagen") mutagen = each.id;
    const int other = f.field(0, "Grizzly Bear");
    report(!f.activate(0, mutagen, 1, {at(ooze)}, pool_of(0, 0, 0, 0, 0, 1)), name, "The Ooze isn't a creature");
    report(!f.activate(0, mutagen, 1, {at(other)}), name, "a Mutagen costs {1}");
    report(f.activate(0, mutagen, 1, {at(other)}, pool_of(0, 0, 0, 0, 0, 1)), name, "Mutagen for {1}");
    resolve_pending(f.b);
    report(f.counters(other, "+1/+1") == 1, name, "a +1/+1 counter");
}

void test_plagon(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Plagon, Lord of the Beach";
    fixture f(deck, all);
    const int sage = f.field(0, "Lanky Sage");   // 0/3
    f.field(0, "Grizzly Bear");
    const std::size_t before = f.hand(0);
    report(f.cast(name, pool_of(0, 1, 0, 0, 0, 2)), name, "cast for {2}{U}");
    const int plagon = f.first(0, name);
    report(f.hand(0) == before + 2, name, "enters: a card for each creature with toughness greater than power");
    report(!f.activate(0, plagon, 2, {at(f.field(1, "Grizzly Bear"))}, pool_of(0, 1, 0, 0, 0, 0)), name,
           "a creature you control");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    report(f.activate(0, plagon, 2, {at(sage)}, pool_of(1, 0, 0, 0, 0, 0)), name, "{W/U} paid with {W}");
    resolve_pending(f.b);
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, sage)}));
    pass_pair(f.b);
    CHECK(declare_blockers(f.b, {}));
    advance_to(f.b, turn_step::end_combat);
    report(f.b.players[1].life == 17, name, "it assigns combat damage equal to its toughness");
}

void test_surrak(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Surrak, Elusive Hunter";
    {
        fixture f(deck, all);
        const std::size_t before = f.hand(0);
        const int spell = f.start(0, name, pool_of(0, 0, 0, 0, 1, 2));
        report(spell > 0, name, "cast for {2}{G}");
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Toll Ward", pool_of(0, 1, 0, 0, 0, 1), {spell_target(spell)}) > 0, name,
               "an opponent targets it with a counterspell");
        resolve_pending(f.b);
        const int surrak = f.first(0, name);
        report(surrak != 0, name, "this spell can't be countered");
        report(surrak && current_has_keyword(f.b, *f.object(surrak), keyword::trample), name, "trample");
        const int bear = f.field(0, "Grizzly Bear");
        const std::size_t now = f.hand(0);
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0, name, "Bolt a creature");
        resolve_pending(f.b);
        report(f.hand(0) == now + 1 && f.hand(0) >= before, name, "a creature you control: draw a card");
        const std::size_t later = f.hand(0);
        report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(surrak)}), name, "your own spell");
        report(f.hand(0) == later, name, "not an opponent's: no card");
    }
    {   // The spell trigger, with Surrak on the battlefield.
        fixture f(deck, all);
        f.field(0, name);
        const std::size_t before = f.hand(0);
        const int bear = f.start(0, "Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
        engine_detail::grant_priority(f.b, 1);
        report(f.start(1, "Wayward Gust", pool_of(0, 1, 0, 0, 0, 0), {spell_target(bear)}) > 0, name,
               "an opponent targets a creature spell");
        resolve_pending(f.b);
        report(f.hand(0) == before + 2, name, "a creature spell you control: draw a card (the Bear is back too)");
    }
}

void test_ertai_resurrected(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ertai Resurrected";
    const mana_pool cost = pool_of(0, 1, 1, 0, 0, 2);
    {   // Flash, in response to an activated ability: counter it.
        fixture f(deck, all);
        const int lens = f.field(1, "Spinning Lens");
        const std::size_t before = f.hand(1);
        report(f.activate(1, lens, 1, {}), name, "the opponent activates an ability");
        const int ability = f.b.priority.stack.back().id;
        engine_detail::grant_priority(f.b, 0);
        report(f.start(0, name, cost) > 0, name, "flash: cast for {2}{U}{B} in response");
        report(f.until_trigger(0), name, "enters: the trigger");
        report(apply_game_action(f.b, {0, trigger_action{0, {spell_target(ability)}, {}, {1}}}), name,
               "mode 1: counter target activated ability");
        resolve_pending(f.b);
        report(f.b.priority.stack.empty() && f.object(lens) != nullptr && f.hand(1) == before + 1, name,
               "countered; its controller draws a card");
    }
    {   // Mode 2: destroy another creature; its controller draws.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const std::size_t before = f.hand(1);
        report(f.start(0, name, cost) > 0, name, "cast");
        report(f.until_trigger(0), name, "the trigger");
        const int ertai = f.first(0, name);
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(ertai)}, {}, {2}}}), name, "another creature");
        report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}, {}, {2}}}), name,
               "mode 2: destroy target creature");
        resolve_pending(f.b);
        report(f.object(bear) == nullptr && f.hand(1) == before + 1, name, "destroyed; its controller draws a card");
    }
    {   // Up to one: no mode.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        report(f.start(0, name, cost) > 0 && f.until_trigger(0), name, "the trigger again");
        report(apply_game_action(f.b, {0, trigger_action{0, {}, {}, {}}}), name, "choose up to one: none");
        resolve_pending(f.b);
        report(f.object(bear) != nullptr, name, "nothing happens");
    }
}

void test_enduring_innocence(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Enduring Innocence";
    fixture f(deck, all);
    report(f.cast(name, pool_of(2, 0, 0, 0, 0, 1)), name, "cast for {1}{W}{W}");
    const int innocence = f.first(0, name);
    report(innocence && current_has_keyword(f.b, *f.object(innocence), keyword::lifelink), name, "lifelink");
    const std::size_t before = f.hand(0);
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)), name, "a 2/2 enters");
    report(f.hand(0) == before + 1, name, "another creature with power 2 or less: draw a card");
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)), name, "another 2/2");
    report(f.hand(0) == before + 1, name, "only once each turn");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    const std::size_t later = f.hand(0);
    f.field(1, "Grizzly Bear");
    report(f.hand(0) == later, name, "not an opponent's creature");
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) && f.hand(0) == later + 1, name, "again the next turn");
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(innocence)}), name, "it dies");
    resolve_pending(f.b);
    const int back = f.first(0, name);
    report(back != 0 && !current_has_type(f.b, *f.object(back), card_type::creature) &&
               current_has_type(f.b, *f.object(back), card_type::enchantment),
           name, "returned: an enchantment, not a creature");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    const std::size_t now = f.hand(0);
    report(f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1)) && f.hand(0) == now + 1, name,
           "the enchantment still draws");
}

void test_hexing_squelcher(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Hexing Squelcher";
    fixture f(deck, all);
    const int spell = f.start(0, name, pool_of(0, 0, 0, 1, 0, 1));
    report(spell > 0, name, "cast for {1}{R}");
    engine_detail::grant_priority(f.b, 1);
    report(f.start(1, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {spell_target(spell)}) > 0, name, "a counterspell");
    resolve_pending(f.b);
    const int squelcher = f.first(0, name);
    report(squelcher != 0, name, "this spell can't be countered");
    // Ward—Pay 2 life: declined, the Bolt is countered.
    engine_detail::grant_priority(f.b, 1);
    report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(squelcher)}) > 0, name, "Bolt it");
    resolve_pending(f.b);
    auto choice = optional_choice_for(f.b, 1);
    report(choice.has_value(), name, "ward: pay 2 life?");
    if (choice) choose_optional(f.b, 1, choice->request_id, false);
    resolve_pending(f.b);
    report(f.object(squelcher) != nullptr && f.b.players[1].life == 20, name, "not paid: countered");
    // Another creature you control has it too: paid, the Bolt resolves.
    const int bear = f.field(0, "Grizzly Bear");
    engine_detail::grant_priority(f.b, 1);
    report(f.start(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(bear)}) > 0, name, "Bolt another creature");
    resolve_pending(f.b);
    choice = optional_choice_for(f.b, 1);
    report(choice.has_value(), name, "other creatures have ward");
    if (choice) choose_optional(f.b, 1, choice->request_id, true);
    resolve_pending(f.b);
    report(f.object(bear) == nullptr && f.b.players[1].life == 18, name, "paid 2 life: it resolves");
    // Your own spells can't be countered.
    const int bolt = f.start(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {player_target(1)});
    engine_detail::grant_priority(f.b, 1);
    report(f.start(1, "Stack Snap", pool_of(0, 1, 0, 0, 0, 1), {spell_target(bolt)}) > 0, name, "counter a Bolt");
    resolve_pending(f.b);
    report(f.b.players[1].life == 15, name, "spells you control can't be countered");
    // Your own spell targeting your creature: no ward.
    const int other = f.field(0, "Grizzly Bear");
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {at(other)}) && !optional_choice_for(f.b, 1) &&
               f.object(other) == nullptr, name, "only an opponent's spells");
}

void test_ursine_monstrosity(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Ursine Monstrosity";
    fixture f(deck, all);
    const int ursine = f.field(0, name);
    report(current_has_keyword(f.b, *f.object(ursine), keyword::trample), name, "trample");
    f.b.players[0].graveyard.clear();
    add_to_graveyard(f.b, 0, f.get("Lightning Bolt"));
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    advance_to(f.b, turn_step::declare_attackers);
    report(f.b.players[0].graveyard.size() == 2, name, "beginning of combat: mill a card");
    report(f.power(ursine) == 5 && f.toughness(ursine) == 5, name, "+1/+1 for each card type in your graveyard");
    report(current_has_keyword(f.b, *f.object(ursine), keyword::indestructible), name, "indestructible");
    report(!declare_attackers(f.b, {}), name, "attacks that player this combat if able");
    report(declare_attackers(f.b, {f.index_of(0, ursine)}), name, "it attacks");
    pass_pair(f.b);
    CHECK(declare_blockers(f.b, {}));
    advance_to(f.b, turn_step::end_combat);
    report(f.b.players[1].life == 15, name, "5 damage");
    f.next_upkeep_of(1);
    report(f.power(ursine) == 3 && !current_has_keyword(f.b, *f.object(ursine), keyword::indestructible), name,
           "until end of turn");
    advance_to(f.b, turn_step::declare_attackers);
    report(f.b.must_attack_player.empty(), name, "only on your turn");
}

void test_the_mind_stone(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "The Mind Stone";
    fixture f(deck, all);
    report(f.cast(name, pool_of(1, 0, 0, 0, 0, 1)), name, "cast for {1}{W}");
    const int stone = f.first(0, name);
    report(current_has_keyword(f.b, *f.object(stone), keyword::indestructible), name, "indestructible");
    const int bear = f.field(0, "Grizzly Bear");
    f.find(bear)->counters["+1/+1"] = 1;
    advance_to(f.b, turn_step::cleanup);
    report(f.object(bear) != nullptr, name, "not harnessed: no end step trigger");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    f.find(stone)->summoning_sick = false;
    report(!f.activate(0, stone, 2, {}, pool_of(0, 0, 0, 0, 0, 6)), name, "harness costs {5}{W}");
    report(f.activate(0, stone, 2, {}, pool_of(1, 0, 0, 0, 0, 5)), name, "{5}{W}, {T}: harness");
    resolve_pending(f.b);
    advance_to(f.b, turn_step::end);
    report(f.until_trigger(0), name, "∞: at the beginning of your end step");
    report(!apply_game_action(f.b, {0, trigger_action{0, {at(stone)}}}), name, "another permanent");
    report(apply_game_action(f.b, {0, trigger_action{0, {at(bear)}}}), name, "target a nonland permanent you control");
    resolve_pending(f.b);
    const int back = f.first(0, "Grizzly Bear");
    report(f.object(bear) == nullptr && back != 0 && f.counters(back, "+1/+1") == 0, name,
           "exiled and returned: a new object");
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::main1);
    f.find(stone)->tapped = false;
    const auto mana_before = f.b.players[0].mana;
    report(apply_game_action(f.b, {0, mana_action{stone, 1}}), name, "{T}: Add {W}");
    report(f.b.players[0].mana.white == mana_before.white + 1, name, "one white mana");
}

void test_rain_of_filth(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Rain of Filth";
    fixture f(deck, all);
    const int forest = f.field(0, "Forest");
    const int swamp = f.field(0, "Mountain");
    report(f.cast(name, pool_of(0, 0, 1, 0, 0, 0)), name, "cast for {B}");
    const auto abilities = mana_abilities_of(f.b, *f.object(forest));
    report(abilities.size() == 2, name, "lands you control gain a mana ability");
    report(apply_game_action(f.b, {0, mana_action{forest, abilities.back().index}}), name, "sacrifice this land");
    report(f.object(forest) == nullptr && f.b.players[0].mana.black == 1, name, "add {B}");
    report(apply_game_action(f.b, {0, mana_action{swamp, 0}}) && f.b.players[0].mana.red == 1, name,
           "tap the Mountain first");
    const int index = mana_abilities_of(f.b, *f.object(swamp)).back().index;
    report(apply_game_action(f.b, {0, mana_action{swamp, index}}) && f.b.players[0].mana.black == 2, name,
           "then sacrifice it too: tapped doesn't matter");
    const int island = f.field(0, "Forest");
    report(mana_abilities_of(f.b, *f.object(island)).size() == 1, name, "a land that arrives later doesn't gain it");
    f.next_upkeep_of(1);
    report(f.b.granted_mana_abilities.empty(), name, "until end of turn");
}

void run_cube_stage8a_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_impractical_joke(deck, all);
    test_chaos_defiler(deck, all);
    test_mutagen_man(deck, all);
    test_the_ooze(deck, all);
    test_plagon(deck, all);
    test_surrak(deck, all);
    test_ertai_resurrected(deck, all);
    test_enduring_innocence(deck, all);
    test_hexing_squelcher(deck, all);
    test_ursine_monstrosity(deck, all);
    test_the_mind_stone(deck, all);
    test_rain_of_filth(deck, all);
}
