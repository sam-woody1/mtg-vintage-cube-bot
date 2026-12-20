// Engine tests for Sagas (rule 714: lore counters, chapter abilities, the sacrifice after the
// last chapter), modal triggered and activated abilities (modes chosen as the ability is put on
// the stack or activated), token copies of permanents (rule 707) and mana that lasts until end of
// combat (firebending). Fixture cards 460-468.
#include "abilities.h"
#include "effects.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "stack.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
// A permanent as a game action's target.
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
    // A permanent as a target of a direct engine call: where it is on the battlefield.
    target spot(int id) const {
        for (int who = 0; who < 2; ++who)
            if (const int index = index_of(who, id); index >= 0) return target{who, index};
        return {};
    }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const auto& each) { return each.source->card_name == name; });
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
    // On to `who`'s next precombat main phase (its lore counters added), triggers left waiting.
    void next_main_of(int who) {
        next_upkeep_of(who);
        for (int i = 0; i < 10 && b.step != turn_step::main1; ++i) {
            resolve_pending(b);
            if (!pass_pair(b)) advance_step(b);
        }
    }
    bool activate(int who, int id, std::vector<target> targets, std::vector<int> modes = {},
                  const mana_pool& pool = {}) {
        b.players[who].mana = pool;
        activation_payment payment;
        payment.choice.modes = std::move(modes);
        return apply_game_action(b, {who, activate_action{id, 1, std::move(targets), payment}});
    }
    // Every waiting trigger: without targets, or with `targets`.
    void place(const std::vector<target>& targets) {
        for (int i = 0; i < 10 && trigger_choice_player(b) >= 0; ++i) {
            const int who = trigger_choice_player(b);
            if (!choose_trigger(b, who, 0) && !choose_trigger(b, who, 0, targets)) break;
        }
        resolve_pending(b);
    }
    int saga(int who, const std::string& name) const { return first(who, name); }
};

void test_saga_chapters(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sagas";
    {   // Chapter I as it enters, II after the next draw step, III, then it is sacrificed.
        fixture f(deck, all);
        const int life = f.b.players[0].life;
        CHECK(f.cast("Tale of Trials", pool_of(1, 0, 0, 0, 0, 1)));
        const int tale = f.saga(0, "Tale of Trials");
        report(tale > 0 && f.counters(tale, "lore") == 1 && f.b.players[0].life == life + 1, name,
               "enters with a lore counter, which triggers chapter I");
        f.next_main_of(1);
        report(f.counters(tale, "lore") == 1, name, "no lore counter in an opponent's main phase");
        f.next_main_of(0);
        resolve_pending(f.b);
        report(f.counters(tale, "lore") == 2 && f.b.players[0].life == life + 3, name,
               "a lore counter as its controller's precombat main phase begins: chapter II");
        const int bear = f.field(1, "Grizzly Bear");
        f.next_main_of(0);
        report(f.counters(tale, "lore") == 3 && trigger_choice_player(f.b) == 0 && find_permanent(f.b, tale), name,
               "not sacrificed while its last chapter waits to be put on the stack");
        CHECK(choose_trigger(f.b, 0, 0, {f.spot(bear)}));
        report(find_permanent(f.b, tale) != nullptr, name, "nor while it is on the stack");
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && !find_permanent(f.b, tale) && f.in_zone(f.b.players[0].graveyard,
                                                                                     "Tale of Trials"),
               name, "chapter III resolves, then the Saga is sacrificed");
    }
    {   // A last chapter with no legal target is removed; the Saga goes at once.
        fixture f(deck, all);
        CHECK(f.cast("Tale of Trials", pool_of(1, 0, 0, 0, 0, 1)));
        const int tale = f.saga(0, "Tale of Trials");
        f.next_main_of(0);
        resolve_pending(f.b);
        f.next_main_of(0);
        report(f.b.priority.pending.empty() && !find_permanent(f.b, tale), name,
               "a chapter without targets is removed, and the Saga sacrificed");
    }
    {   // A two-chapter Saga: sacrificed after chapter II.
        fixture f(deck, all);
        const auto hand = f.b.players[0].hand.size();
        CHECK(f.cast("Short Tale", pool_of(0, 0, 0, 0, 1, 0)));
        const int tale = f.saga(0, "Short Tale");
        report(f.b.players[0].hand.size() == hand + 1, name, "chapter I of a two-chapter Saga");
        const int life = f.b.players[0].life;
        f.next_main_of(0);
        resolve_pending(f.b);
        report(f.b.players[0].life == life + 2 && !find_permanent(f.b, tale) &&
                   f.in_zone(f.b.players[0].graveyard, "Short Tale"), name, "its final chapter is II");
    }
}

void test_lore_counters(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Lore counters";
    {   // Two counters at once: each chapter reached triggers.
        fixture f(deck, all);
        const int life = f.b.players[0].life;
        CHECK(f.cast("Tale of Trials", pool_of(1, 0, 0, 0, 0, 1)));
        const int tale = f.saga(0, "Tale of Trials");
        const int quill = f.field(0, "Lore Quill");
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.activate(0, quill, {at(tale)}));
        CHECK(pass_pair(f.b));
        report(f.counters(tale, "lore") == 3 && f.b.priority.pending.size() == 2, name,
               "lore counters from 1 to 3 trigger chapters II and III");
        f.place({f.spot(bear)});
        report(f.b.players[0].life == life + 3 && !find_permanent(f.b, bear) && !find_permanent(f.b, tale), name,
               "both resolve, then it is sacrificed");
    }
    {   // On a permanent that isn't a Saga, lore counters do nothing.
        fixture f(deck, all);
        const int quill = f.field(0, "Lore Quill");
        const int bear = f.field(0, "Grizzly Bear");
        CHECK(f.activate(0, quill, {at(bear)}));
        resolve_pending(f.b);
        report(f.counters(bear, "lore") == 2 && find_permanent(f.b, bear) && f.b.priority.pending.empty(), name,
               "a creature with lore counters isn't a Saga");
    }
    {   // An opponent's Saga gets no lore counter in your main phase, and yours not in theirs.
        fixture f(deck, all);
        CHECK(f.cast("Short Tale", pool_of(0, 0, 0, 0, 1, 0)));
        const int tale = f.saga(0, "Short Tale");
        f.next_main_of(1);
        resolve_pending(f.b);
        report(find_permanent(f.b, tale) && f.counters(tale, "lore") == 1, name, "only the active player's Sagas");
    }
}

void test_modal_triggers(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Modal triggers";
    {   // A modal attack trigger: its controller chooses the mode, and that mode's targets.
        fixture f(deck, all);
        const int raider = f.field(0, "Choosing Raider");
        f.to_attack(0);
        CHECK(f.attack(0, {raider}));
        report(trigger_choice_player(f.b) == 0, name, "a modal trigger waits for its mode");
        report(!choose_trigger(f.b, 0, 0), name, "no mode: refused");
        report(!choose_trigger(f.b, 0, 0, {}, {}, {1, 2}), name, "two modes of a choose-one: refused");
        report(!choose_trigger(f.b, 0, 0, {}, {}, {3}), name, "a mode it doesn't have: refused");
        report(!choose_trigger(f.b, 0, 0, {}, {}, {2}), name, "a targeted mode without its target: refused");
        bool one = false, two = false;
        for (const auto& action : legal_game_actions(f.b, 0))
            if (const auto* choice = std::get_if<trigger_action>(&action.payload)) {
                one = one || choice->modes == std::vector<int>{1};
                two = two || (choice->modes == std::vector<int>{2} && choice->targets.size() == 1);
            }
        report(one && two, name, "legal actions offer each mode, with its targets");
        const game_action round{0, trigger_action{0, {player(1)}, {}, {2}}};
        const auto parsed = parse_game_action(format_game_action(round));
        report(parsed && std::get<trigger_action>(parsed->payload).modes == std::vector<int>{2}, name,
               "the chosen modes survive as action text");
        const int life = f.b.players[1].life;
        CHECK(choose_trigger(f.b, 0, 0, {player(1)}, {}, {2}));
        resolve_pending(f.b);
        report(f.b.players[1].life == life - 1, name, "the chosen mode's instructions only");
    }
    {   // The other mode.
        fixture f(deck, all);
        const int raider = f.field(0, "Choosing Raider");
        f.to_attack(0);
        CHECK(f.attack(0, {raider}));
        const int life = f.b.players[0].life;
        CHECK(choose_trigger(f.b, 0, 0, {}, {}, {1}));
        resolve_pending(f.b);
        report(f.b.players[0].life == life + 2 && f.b.players[1].life == 20, name, "mode 1: gain 2 life");
    }
    {   // "Choose one or both" on an older trigger event: both, in printed order.
        fixture f(deck, all);
        const auto hand = f.b.players[0].hand.size();
        const int life = f.b.players[0].life;
        CHECK(f.start(0, "Twofold Herald", pool_of(0, 1, 0, 0, 0, 2)) > 0);
        for (int i = 0; i < 5 && trigger_choice_player(f.b) < 0; ++i) pass_pair(f.b);
        report(trigger_choice_player(f.b) == 0, name, "an enters trigger with modes waits");
        CHECK(choose_trigger(f.b, 0, 0, {}, {}, {2, 1}));
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == hand + 1 && f.b.players[0].life == life + 3, name,
               "both modes: draw a card and gain 3 life");
    }
    {   // Every mode needs a target and none has one: the trigger is removed (rule 603.3c).
        fixture f(deck, all);
        CHECK(f.cast("Binding Choice", pool_of(1, 0, 0, 0, 0, 2)));
        report(f.b.priority.pending.empty() && f.b.priority.stack.empty(), name,
               "no mode can be chosen: removed from the game");
    }
    {   // With a target, the mode that taps it.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.start(0, "Binding Choice", pool_of(1, 0, 0, 0, 0, 2)) > 0);
        for (int i = 0; i < 5 && trigger_choice_player(f.b) < 0; ++i) pass_pair(f.b);
        CHECK(choose_trigger(f.b, 0, 0, {f.spot(bear)}, {}, {2}));
        resolve_pending(f.b);
        report(find_permanent(f.b, bear) && find_permanent(f.b, bear)->tapped, name, "mode 2 taps it");
    }
}

void test_modal_activations(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Modal activated abilities";
    fixture f(deck, all);
    const int engine = f.field(0, "Mode Engine");
    report(!f.activate(0, engine, {}, {}, pool_of(0, 0, 0, 0, 0, 1)), name, "no mode: refused");
    report(!f.activate(0, engine, {}, {1, 2}, pool_of(0, 0, 0, 0, 0, 1)), name, "two modes: refused");
    bool damage = false;
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    for (const auto& action : legal_game_actions(f.b, 0))
        if (const auto* use = std::get_if<activate_action>(&action.payload); use && use->object_id == engine)
            damage = damage || (use->payment.choice.modes == std::vector<int>{2} && use->targets.size() == 1);
    report(damage, name, "legal actions offer the targeted mode");
    const int life = f.b.players[1].life;
    CHECK(f.activate(0, engine, {player(1)}, {2}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    report(f.b.players[1].life == life - 1, name, "mode 2 deals 1 damage to the target player");
    const int own = f.b.players[0].life;
    CHECK(f.activate(0, engine, {}, {1}, pool_of(0, 0, 0, 0, 0, 1)));
    resolve_pending(f.b);
    report(f.b.players[0].life == own + 1, name, "mode 1 gains 1 life");
}

void test_token_copy(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Token copies";
    fixture f(deck, all);
    const int lens = f.field(0, "Mirror Lens");
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    report(!f.activate(0, lens, {at(theirs)}), name, "only a creature you control");
    CHECK(f.activate(0, lens, {at(bear)}));
    resolve_pending(f.b);
    int copy = 0;
    for (const auto& each : f.b.players[0].battlefield)
        if (each.id != bear && each.source->card_name == "Grizzly Bear") copy = each.id;
    const permanent* token = find_permanent(f.b, copy);
    report(token && token->source->token && token->source->power == 2 &&
               current_has_keyword(f.b, *token, keyword::haste), name, "a hasty token copy of the creature");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(!find_permanent(f.b, copy) && find_permanent(f.b, bear), name, "sacrificed at the next end step");
}

void test_combat_mana(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Mana until end of combat";
    fixture f(deck, all);
    const int dancer = f.field(0, "Ember Dancer");
    f.to_attack(0);
    CHECK(f.attack(0, {dancer}));
    resolve_pending(f.b);
    f.b.players[0].mana.green += 1;
    report(f.b.players[0].mana.red == 2, name, "the attack trigger adds {R}{R}");
    CHECK(pass_pair(f.b));
    report(f.b.step == turn_step::declare_blockers && f.b.players[0].mana.red == 2 && f.b.players[0].mana.green == 0,
           name, "it stays as the step ends; other mana empties");
    f.b.players[0].mana.red = 1;   // one was spent
    declare_blockers(f.b, {});
    resolve_pending(f.b);
    CHECK(pass_pair(f.b));
    report(f.b.players[0].mana.red == 1, name, "only what is left of it stays");
    advance_to(f.b, turn_step::main2);
    report(f.b.players[0].mana.red == 0 && f.b.players[0].combat_mana.total() == 0, name, "gone after combat");
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_triggers SET chapter = 0 WHERE card_id = 460 AND ability_index = 2", "a chapter without a number"},
        {"UPDATE card_triggers SET chapter = 2 WHERE card_id = 462", "a chapter number on an attack trigger"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 460 AND ability_index = 1",
         "a chapter about another object"},
        {"UPDATE card_triggers SET player = 'you' WHERE card_id = 460 AND ability_index = 1", "a chapter with a player"},
        {"UPDATE card_triggers SET filter = 'creature' WHERE card_id = 460 AND ability_index = 1",
         "a chapter with a filter"},
        {"UPDATE card_triggers SET chapter = 4 WHERE card_id = 460 AND ability_index = 3", "a chapter skipped"},
        {"DELETE FROM card_subtypes WHERE card_id = 468 AND subtype = 'Saga'", "chapters on a non-Saga"},
        {"INSERT INTO card_subtypes VALUES (461, 'Saga')", "a Saga without chapters"},
        {"DELETE FROM card_ability_modes WHERE card_id = 462", "modal effects without a mode rule"},
        {"UPDATE card_ability_modes SET choose_max = 3 WHERE card_id = 462", "more modes chosen than there are"},
        {"UPDATE card_ability_modes SET choose_max = 0 WHERE card_id = 463", "choose_max below choose_min"},
        {"UPDATE card_ability_modes SET event = 'cast' WHERE card_id = 462", "a mode rule for a spell"},
        {"UPDATE card_ability_modes SET ability_index = 2 WHERE card_id = 464", "a mode rule naming no ability"},
        {"UPDATE card_effects SET mode = NULL WHERE card_id = 462 AND position = 1",
         "an instruction of a modal ability outside its modes"},
        {"UPDATE card_effects SET mode = 1 WHERE card_id = 467 AND position = 2", "a modal ability with one mode"},
        {"UPDATE card_effects SET mode = 1 WHERE card_id = 465 AND event = 'delayed'", "a mode on a delayed trigger"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 465 AND event = 'activated'",
         "create_token_copy without a chosen target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 465 AND event = 'activated'",
         "create_token_copy with an amount"},
        {"UPDATE card_effects SET then_until_end_of_turn = 1 WHERE card_id = 465 AND event = 'activated'",
         "a token copy's exception until end of turn"},
        {"UPDATE card_effects SET mana_until_end_of_combat = 1 WHERE card_id = 460 AND ability_index = 1",
         "mana_until_end_of_combat on gain_life"},
        {"UPDATE card_effects SET mana = '{R}|{G}' WHERE card_id = 466", "combat mana with a choice of mana"},
    };
    expect_rejected_rows(rows, "Saga and modal ability rows");
}
}

void run_saga_modal_trigger_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Sagas, modal abilities, token copies and combat mana\n";
    test_saga_chapters(deck, all);
    test_lore_counters(deck, all);
    test_modal_triggers(deck, all);
    test_modal_activations(deck, all);
    test_token_copy(deck, all);
    test_combat_mana(deck, all);
    test_rejected_rows();
}
