// Engine tests for Auras (docs/aura-design.md): an Aura spell targets what it will enchant and
// enters attached to it, an Aura whose target is gone doesn't resolve, an Aura that can't stay
// attached goes to the graveyard (704.5m), "enchant creature card in a graveyard" with the
// return-and-attach of Animate Dead, Necromancy's cleanup-step sacrifice, "For Mirrodin!" and an
// attacks trigger that needs another attacker. Fixture cards 440-445.
#include "auras.h"
#include "combat.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
target in_graveyard(int id) {
    target t;
    t.graveyard_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int attached(int id) const {
        const auto* object = find_permanent(b, id);
        return object ? object->attached_to : -1;
    }
    int power(int id) const { return current_power(b, *find_permanent(b, id)); }
    int toughness(int id) const { return current_toughness(b, *find_permanent(b, id)); }
    bool in_graveyard_named(int player, const std::string& name) const {
        const auto& cards = b.players[player].graveyard;
        return std::any_of(cards.begin(), cards.end(), [&](const auto& each) { return each.source->card_name == name; });
    }
    // Player 1 answers with Infernal Grasp on `creature`, then everything resolves.
    void grasp(int creature) {
        engine_detail::grant_priority(b, 1);
        CHECK(start(1, "Infernal Grasp", pool_of(0, 0, 1, 0, 0, 1), {at(creature)}) > 0);
        resolve_pending(b);
    }
};

void test_enchant_creature(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    const int other = f.field(0, "Grizzly Bear");
    const int gauntlet = f.field(0, "Ironbark Gauntlet");
    const mana_pool white = pool_of(1, 0, 0, 0, 0, 0);
    CHECK(f.start(0, "Binding Glow", white, {}) == 0);              // an Aura spell needs its target
    CHECK(f.start(0, "Binding Glow", white, {at(gauntlet)}) == 0);  // enchant creature
    f.b.players[0].hand.clear();
    CHECK(f.cast("Binding Glow", white, {at(bear)}));
    const int glow = f.first(0, "Binding Glow");
    CHECK(glow != 0 && f.attached(glow) == bear);
    CHECK(f.power(bear) == 4 && f.toughness(bear) == 4);
    CHECK(current_has_keyword(f.b, *find_permanent(f.b, bear), keyword::flying));
    CHECK(f.power(other) == 2 && !current_has_keyword(f.b, *find_permanent(f.b, other), keyword::flying));
    // The creature dies: the Aura goes to its owner's graveyard (704.5m).
    f.grasp(bear);
    CHECK(!find_permanent(f.b, bear) && !find_permanent(f.b, glow));
    CHECK(f.in_graveyard_named(0, "Binding Glow"));
}

void test_aura_target_gone(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = f.field(0, "Grizzly Bear");
    CHECK(f.start(0, "Binding Glow", pool_of(1, 0, 0, 0, 0, 0), {at(bear)}) > 0);
    // In response the target dies: the Aura spell doesn't resolve and goes to the graveyard (608.3b).
    f.grasp(bear);
    CHECK(f.count(0, "Binding Glow") == 0 && f.in_graveyard_named(0, "Binding Glow"));
    CHECK(f.b.priority.stack.empty());
}

void test_enchant_restriction(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int mine = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    const mana_pool blue = pool_of(0, 1, 0, 0, 0, 0);
    CHECK(f.start(0, "Ally Ward", blue, {at(theirs)}) == 0);   // enchant creature you control
    f.b.players[0].hand.clear();
    CHECK(f.cast("Ally Ward", blue, {at(mine)}));
    const int ward = f.first(0, "Ally Ward");
    CHECK(f.attached(ward) == mine);
    CHECK(current_has_keyword(f.b, *find_permanent(f.b, mine), keyword::hexproof));
    // The creature changes control: "enchant creature you control" no longer holds (704.5m).
    engine_detail::change_control(f.b, mine, 1);
    check_state_based_actions(f.b);
    CHECK(!find_permanent(f.b, ward) && f.in_graveyard_named(0, "Ally Ward") && find_permanent(f.b, mine));
    // Protection from the Aura's quality: it can't stay attached either (702.16c).
    const int bear = f.field(0, "Grizzly Bear");
    f.b.players[0].hand.clear();
    CHECK(f.cast("Ally Ward", blue, {at(bear)}));
    const int second = f.first(0, "Ally Ward");
    CHECK(f.attached(second) == bear);
    continuous_effect shield;
    shield.target_id = bear;
    shield.change.operation = continuous_operation::grant_protection;
    shield.change.shield.colors = color_bit(card_color::blue);
    CHECK(add_continuous_effect(f.b, shield));
    check_state_based_actions(f.b);
    CHECK(!find_permanent(f.b, second) && find_permanent(f.b, bear));
}

void test_grave_tether(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int land = add_to_graveyard(f.b, 1, f.get("Forest"));
    const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    const mana_pool black = pool_of(0, 0, 1, 0, 0, 1);
    CHECK(f.start(0, "Grave Tether", black, {in_graveyard(land)}) == 0);   // a creature card
    CHECK(f.start(0, "Grave Tether", black, {at(f.field(1, "Grizzly Bear"))}) == 0);   // in a graveyard
    f.b.players[0].hand.clear();
    // Cast from another player's graveyard: it returns under its caster's control, enchanted.
    CHECK(f.cast("Grave Tether", black, {in_graveyard(bear)}));
    const int tether = f.first(0, "Grave Tether");
    const int returned = f.first(0, "Grizzly Bear");
    CHECK(tether != 0 && returned != 0 && f.attached(tether) == returned);
    CHECK(find_permanent(f.b, tether)->enchanted_card == 0);
    CHECK(f.power(returned) == 1 && f.toughness(returned) == 2);   // gets -1/-0
    // The Aura leaves: that creature's controller sacrifices it (into its owner's graveyard).
    f.b.players[0].mana = pool_of(1, 0, 1, 0, 0, 1);
    f.b.players[0].hand.clear();
    CHECK(f.cast("Vindicate", pool_of(1, 0, 1, 0, 0, 1), {at(tether)}));
    CHECK(!find_permanent(f.b, tether) && f.count(0, "Grizzly Bear") == 0);
    CHECK(f.in_graveyard_named(1, "Grizzly Bear") && f.in_graveyard_named(0, "Grave Tether"));
    // The returned creature dies: the Aura goes too.
    const int again = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    f.b.players[0].hand.clear();
    CHECK(f.cast("Grave Tether", black, {in_graveyard(again)}));
    const int second = f.first(0, "Grave Tether");
    const int creature = f.first(0, "Grizzly Bear");
    CHECK(f.attached(second) == creature);
    f.grasp(creature);
    CHECK(!find_permanent(f.b, second) && !find_permanent(f.b, creature));
}

void test_grave_tether_card_leaves(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    const mana_pool black = pool_of(0, 0, 1, 0, 0, 1);
    // The card leaves the graveyard with the spell on the stack: it doesn't resolve.
    CHECK(f.start(0, "Grave Tether", black, {in_graveyard(bear)}) > 0);
    engine_detail::move_card(f.b, bear, {zone::exile});
    resolve_pending(f.b);
    CHECK(f.count(0, "Grave Tether") == 0 && f.in_graveyard_named(0, "Grave Tether"));
    // It leaves with the enters trigger waiting: the Aura enchants nothing and is put into the
    // graveyard; nothing returns.
    const int second = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    f.b.players[0].hand.clear();
    CHECK(f.start(0, "Grave Tether", black, {in_graveyard(second)}) > 0);
    CHECK(pass_pair(f.b));   // the Aura resolves; its trigger waits on the stack
    const int tether = f.first(0, "Grave Tether");
    CHECK(tether != 0 && find_permanent(f.b, tether)->enchanted_card == second && !f.b.priority.stack.empty());
    engine_detail::move_card(f.b, second, {zone::exile});
    check_state_based_actions(f.b);
    resolve_pending(f.b);
    CHECK(!find_permanent(f.b, tether) && f.count(0, "Grizzly Bear") == 0);
}

void test_night_summons(const std::vector<card>& deck, const std::vector<card>& all) {
    // Cast at sorcery speed: it stays.
    {
        fixture f(deck, all);
        const int bear = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        CHECK(f.start(0, "Night Summons", pool_of(0, 0, 1, 0, 0, 2)) > 0);
        CHECK(pass_pair(f.b));
        CHECK(trigger_choice_player(f.b) == 0);
        CHECK(!choose_trigger(f.b, 0, 0, {at(f.field(1, "Grizzly Bear"))}));   // a card in a graveyard
        CHECK(choose_trigger(f.b, 0, 0, {in_graveyard(bear)}));
        resolve_pending(f.b);
        const int summons = f.first(0, "Night Summons");
        const int returned = f.first(0, "Grizzly Bear");
        CHECK(summons != 0 && returned != 0 && f.attached(summons) == returned);
        CHECK(is_aura(f.b, *find_permanent(f.b, summons)));
        f.next_upkeep_of(1);
        CHECK(find_permanent(f.b, summons) && find_permanent(f.b, returned));
    }
    // Cast when a sorcery couldn't have been: sacrificed at the next cleanup step, and the
    // creature with it.
    {
        fixture f(deck, all);
        const int bear = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
        advance_to(f.b, turn_step::end);
        engine_detail::grant_priority(f.b, 0);
        CHECK(f.start(0, "Night Summons", pool_of(0, 0, 1, 0, 0, 2)) > 0);
        CHECK(pass_pair(f.b));
        CHECK(choose_trigger(f.b, 0, 0, {in_graveyard(bear)}));
        resolve_pending(f.b);
        const int summons = f.first(0, "Night Summons");
        const int returned = f.first(0, "Grizzly Bear");
        CHECK(summons != 0 && returned != 0 && f.attached(summons) == returned);
        f.b.players[0].hand.clear();
        f.b.players[1].hand.clear();
        advance_to(f.b, turn_step::upkeep);
        CHECK(!find_permanent(f.b, summons) && !find_permanent(f.b, returned));
        CHECK(f.in_graveyard_named(0, "Night Summons") && f.in_graveyard_named(0, "Grizzly Bear"));
    }
    // With no target the trigger is removed: it stays an enchantment that isn't an Aura.
    {
        fixture f(deck, all);
        f.b.players[0].graveyard.clear();
        f.b.players[1].graveyard.clear();
        CHECK(f.cast("Night Summons", pool_of(0, 0, 1, 0, 0, 2)));
        const int summons = f.first(0, "Night Summons");
        CHECK(summons != 0 && !is_aura(f.b, *find_permanent(f.b, summons)));
        check_state_based_actions(f.b);
        CHECK(find_permanent(f.b, summons));
    }
}

void test_rally_lens(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    CHECK(f.cast("Rally Lens", pool_of(0, 0, 0, 0, 0, 1)));
    const int lens = f.first(0, "Rally Lens");
    const int rebel = f.first(0, "Rally Rebel");
    CHECK(lens != 0 && rebel != 0 && f.attached(lens) == rebel);
    CHECK(find_permanent(f.b, rebel)->source->token &&
          current_characteristics(f.b, *find_permanent(f.b, rebel)).colors == color_bit(card_color::red));
    const int bear = f.field(0, "Grizzly Bear");
    find_permanent(f.b, rebel)->summoning_sick = false;
    // Attacking alone: no card.
    std::size_t hand = f.b.players[0].hand.size();
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, rebel)}));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == hand);
    // With another creature: draw a card.
    f.next_upkeep_of(0);
    advance_to(f.b, turn_step::declare_attackers);
    hand = f.b.players[0].hand.size();
    CHECK(declare_attackers(f.b, {f.index_of(0, rebel), f.index_of(0, bear)}));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == hand + 1);
    // The other creature attacks without the equipped one: no card.
    f.next_upkeep_of(0);
    const int other = f.field(0, "Grizzly Bear");
    advance_to(f.b, turn_step::declare_attackers);
    hand = f.b.players[0].hand.size();
    CHECK(declare_attackers(f.b, {f.index_of(0, other), f.index_of(0, bear)}));
    resolve_pending(f.b);
    CHECK(f.b.players[0].hand.size() == hand);
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"DELETE FROM card_effects WHERE card_id = 441 AND action = 'enchant'", "an Aura without an enchant row"},
        {"UPDATE card_subtypes SET subtype = 'Shrine' WHERE card_id = 441", "an enchant row on a non-Aura"},
        {"UPDATE card_effects SET target = 'permanent' WHERE card_id = 441 AND action = 'enchant'",
         "enchant permanent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 441 AND action = 'enchant'", "enchant with an amount"},
        {"UPDATE card_effects SET event = 'enters' WHERE card_id = 441 AND action = 'enchant'",
         "enchant as an enters row"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) "
         "VALUES (441, 2, 'cast', 'enchant', 0, 'creature', 1)",
         "two enchant rows"},
        {"INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) "
         "VALUES (441, 2, 'cast', 'draw', 1, 'you', 1)",
         "an Aura with another cast row"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 440 AND action = 'enchant'",
         "return_and_attach of an Aura that enchants a creature"},
        {"UPDATE card_effects SET target = 'graveyard_creature' WHERE card_id = 440 AND action = 'return_and_attach'",
         "return_and_attach with a target on an Aura"},
        {"UPDATE card_effects SET target = 'none' WHERE card_id = 442 AND action = 'return_and_attach'",
         "return_and_attach of a non-Aura with no target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 442 AND action = 'return_and_attach'",
         "return_and_attach with an amount"},
        {"UPDATE card_triggers SET event = 'leaves_battlefield' WHERE card_id = 442 AND ability_index = 1",
         "return_and_attach on leaving"},
        {"UPDATE card_triggers SET event = 'enters' WHERE card_id = 442 AND ability_index = 2",
         "sacrifice_returned on entering"},
        {"UPDATE card_triggers SET subject = 'another' WHERE card_id = 440 AND ability_index = 2",
         "sacrifice_returned when another permanent leaves"},
        {"DELETE FROM card_effects WHERE card_id = 442 AND action = 'return_and_attach'",
         "sacrifice_returned with nothing returned"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 442 AND action = 'sacrifice_returned'",
         "sacrifice_returned with a target"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 443 AND action = 'create_token_attach'",
         "create_token_attach of two tokens"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 443 AND action = 'create_token_attach'",
         "create_token_attach for an opponent"},
        {"UPDATE card_effects SET token_card_id = NULL WHERE card_id = 443 AND action = 'create_token_attach'",
         "create_token_attach without a token"},
        {"UPDATE card_effects SET token_card_id = 1 WHERE card_id = 443 AND action = 'create_token_attach'",
         "create_token_attach of a card that isn't a token"},
        {"UPDATE card_subtypes SET subtype = 'Fortification' WHERE card_id = 443", "create_token_attach on a non-Equipment"},
        {"INSERT INTO card_keywords VALUES (6, 'flash_sacrifice')", "flash_sacrifice on a sorcery"},
        {"INSERT INTO card_keywords VALUES (442, 'flash')", "flash_sacrifice with flash"},
        {"UPDATE card_triggers SET min_attackers = 1 WHERE card_id = 443 AND ability_index = 2",
         "min_attackers 1"},
        {"UPDATE card_triggers SET min_attackers = 2 WHERE card_id = 443 AND ability_index = 1",
         "min_attackers on an enters trigger"},
        {"UPDATE card_effects SET delay_step = 'cleanup' WHERE card_id = 442 AND action = 'sacrifice_returned'",
         "a data row naming the cleanup step"},
    };
    expect_rejected_rows(cases, "aura rows");
}
}

void run_aura_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Auras\n";
    test_enchant_creature(deck, all);
    test_aura_target_gone(deck, all);
    test_enchant_restriction(deck, all);
    test_grave_tether(deck, all);
    test_grave_tether_card_leaves(deck, all);
    test_night_summons(deck, all);
    test_rally_lens(deck, all);
    test_rejected_rows();
}
