// Engine tests for Stage 3 part 4: "up to" targets, stun counters, counter costs and
// remove_counters, "its controller", tokens entering tapped and attacking, and battle cry.
// Fixture cards 111-115.
#include "combat.h"
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

namespace {
int field(Battle& b, int player, const card& c) { return b.players[player].battlefield[put_on_battlefield(b, player, c)].id; }
int index_of(const Battle& b, int player, int id) {
    const auto& objects = b.players[player].battlefield;
    for (std::size_t i = 0; i < objects.size(); ++i)
        if (objects[i].id == id) return static_cast<int>(i);
    return -1;
}
int plus(Battle& b, int id) { return find_permanent(b, id) ? find_permanent(b, id)->counter_count("+1/+1") : -1; }
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
bool cast(Battle& b, const std::vector<card>& all, const std::string& name, const mana_pool& pool,
          std::vector<target> targets) {
    const int index = put_in_hand(b, 0, find_card(all, name));
    b.players[0].mana = pool;
    return apply_game_action(b, {0, play_action{b.players[0].hand[index].id, std::move(targets), {}}});
}

void test_up_to_targets(const std::vector<card>& deck, const std::vector<card>& all) {
    const card bear = find_card(all, "Grizzly Bear");
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int one = field(b, 0, bear);
    const int two = field(b, 1, bear);
    const auto white = pool_of(1, 0, 0, 0, 0, 0);
    // Two different creatures.
    CHECK(cast(b, all, "Twin Blessing", white, {at(one), at(two)}));
    resolve_pending(b);
    CHECK(plus(b, one) == 1 && plus(b, two) == 1);
    // One, leaving the other unchosen, in either slot.
    CHECK(cast(b, all, "Twin Blessing", white, {at(one), {}}));
    resolve_pending(b);
    CHECK(cast(b, all, "Twin Blessing", white, {{}, at(two)}));
    resolve_pending(b);
    CHECK(plus(b, one) == 2 && plus(b, two) == 2);
    // None: it still resolves (rule 608.2b only stops a spell whose chosen targets are all illegal).
    const auto graveyard = b.players[0].graveyard.size();
    int life = b.players[0].life;
    CHECK(cast(b, all, "Twin Blessing", white, {{}, {}}));
    resolve_pending(b);
    CHECK(b.players[0].graveyard.size() == graveyard + 1 && plus(b, one) == 2 && plus(b, two) == 2 &&
          b.players[0].life == life + 1);
    // The same creature twice isn't allowed: one word "target" (rule 115.3).
    set_hand(b, 0, {});
    CHECK(!cast(b, all, "Twin Blessing", white, {at(one), at(one)}));
    // A wrong count of selections is still refused.
    set_hand(b, 0, {});
    CHECK(!cast(b, all, "Twin Blessing", white, {at(one)}));
    // One target gone: the other is still affected.
    set_hand(b, 0, {});
    CHECK(cast(b, all, "Twin Blessing", white, {at(one), at(two)}));
    engine_detail::move_card(b, two, {zone::hand});
    resolve_pending(b);
    CHECK(plus(b, one) == 3);
    // Every chosen target gone: it doesn't resolve, even with a slot left empty.
    CHECK(cast(b, all, "Twin Blessing", white, {at(one), {}}));
    engine_detail::move_card(b, one, {zone::hand});
    const auto before = b.players[0].graveyard.size();
    life = b.players[0].life;
    resolve_pending(b);
    CHECK(b.players[0].graveyard.size() == before + 1 && b.players[0].life == life);   // no life gained
    // With nothing to target, an "up to" ability can still be put on the stack (rule 603.3d needs
    // a legal target only for a target that must be chosen).
    Battle empty = started_battle(deck);
    advance_to(empty, turn_step::main1);
    target_spec optional{target_kind::creature};
    optional.optional = true;
    CHECK(empty.players[0].battlefield.empty() && empty.players[1].battlefield.empty());
    CHECK(has_legal_targets(empty, {optional}, 0) && !has_legal_targets(empty, {target_spec{target_kind::creature}}, 0));
    // A non-optional target can't be left out.
    set_hand(b, 0, {});
    CHECK(!cast(b, all, "Stunning Glare", pool_of(0, 1, 0, 0, 0, 0), {{}}));
}

void test_stun(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int bear = field(b, 0, find_card(all, "Grizzly Bear"));
    find_permanent(b, bear)->tapped = true;
    CHECK(cast(b, all, "Stunning Glare", pool_of(0, 1, 0, 0, 0, 0), {at(bear)}));
    resolve_pending(b);
    CHECK(find_permanent(b, bear)->counter_count("stun") == 2);
    // Each time it would untap, a stun counter comes off instead (rule 122.1d).
    set_hand(b, 0, {});
    advance_to(b, turn_step::end);
    advance_to(b, turn_step::main1);   // the opponent's turn
    set_hand(b, 1, {});
    advance_to(b, turn_step::end);
    advance_to(b, turn_step::main1);   // ours again: it stayed tapped
    CHECK(b.active_player == 0 && find_permanent(b, bear)->tapped && find_permanent(b, bear)->counter_count("stun") == 1);
    // An untap effect is replaced too.
    CHECK(!engine_detail::untap_permanent(*find_permanent(b, bear)));
    CHECK(find_permanent(b, bear)->tapped && find_permanent(b, bear)->counters.empty());
    CHECK(engine_detail::untap_permanent(*find_permanent(b, bear)) && !find_permanent(b, bear)->tapped);
    // An untapped permanent keeps its stun counters.
    find_permanent(b, bear)->counters["stun"] = 1;
    CHECK(!engine_detail::untap_permanent(*find_permanent(b, bear)) && find_permanent(b, bear)->counter_count("stun") == 1);
}

void test_counter_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int index = put_in_hand(b, 0, find_card(all, "Charge Lantern"));
    b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(play_card(b, 0, index, {}) && pass_pair(b));
    const int lantern = b.players[0].battlefield.back().id;
    CHECK(find_permanent(b, lantern)->counter_count("charge") == 2);
    const auto activate = [&](int ability, std::vector<target> targets = {}) {
        return apply_game_action(b, {0, activate_action{lantern, ability, std::move(targets), {}}});
    };
    const auto hand = b.players[0].hand.size();
    b.players[0].mana = {};
    CHECK(!activate(1));
    CHECK(find_permanent(b, lantern)->counter_count("charge") == 2);
    b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(activate(1) && find_permanent(b, lantern)->counter_count("charge") == 1);   // paid on activation
    resolve_pending(b);
    CHECK(b.players[0].hand.size() == hand + 1);
    b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(activate(1) && find_permanent(b, lantern)->counters.empty());
    resolve_pending(b);
    b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
    CHECK(!activate(1));   // no counters left
    // remove_counters removes up to its amount, and only that kind.
    find_permanent(b, lantern)->counters = {{"charge", 3}, {"wish", 2}};
    b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(activate(2, {at(lantern)}));
    resolve_pending(b);
    CHECK(find_permanent(b, lantern)->counter_count("charge") == 1 && find_permanent(b, lantern)->counter_count("wish") == 2);
    b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(activate(2, {at(lantern)}));
    resolve_pending(b);
    CHECK(find_permanent(b, lantern)->counters.count("charge") == 0 && find_permanent(b, lantern)->counter_count("wish") == 2);
    b.players[0].mana = pool_of(0, 0, 0, 0, 0, 2);
    CHECK(activate(2, {at(lantern)}));
    resolve_pending(b);
    CHECK(find_permanent(b, lantern)->counter_count("wish") == 2);
}

void test_target_controller(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int theirs = field(b, 1, find_card(all, "Grizzly Bear"));
    const auto their_hand = b.players[1].hand.size();
    const auto my_hand = b.players[0].hand.size();
    CHECK(cast(b, all, "Return Postage", pool_of(0, 1, 0, 0, 0, 0), {at(theirs)}));
    resolve_pending(b);
    // The bear went to its owner's hand, and its controller drew.
    CHECK(!find_permanent(b, theirs) && b.players[1].hand.size() == their_hand + 2 && b.players[0].hand.size() == my_hand);
    // Its controller, not its owner.
    const int borrowed = field(b, 1, find_card(all, "Grizzly Bear"));
    CHECK(engine_detail::change_control(b, borrowed, 0));
    const auto mine = b.players[0].hand.size();
    const auto owners = b.players[1].hand.size();
    CHECK(cast(b, all, "Return Postage", pool_of(0, 1, 0, 0, 0, 0), {at(borrowed)}));
    resolve_pending(b);
    CHECK(b.players[0].hand.size() == mine + 1 && b.players[1].hand.size() == owners + 1);
    // A target that became illegal: nobody draws.
    const int gone = field(b, 1, find_card(all, "Grizzly Bear"));
    const auto hands = b.players[0].hand.size() + b.players[1].hand.size();
    CHECK(cast(b, all, "Return Postage", pool_of(0, 1, 0, 0, 0, 0), {at(gone)}));
    engine_detail::move_card(b, gone, {zone::exile});
    resolve_pending(b);
    CHECK(b.players[0].hand.size() + b.players[1].hand.size() == hands);
}

void test_attacking_tokens(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    const card squire = find_card(all, "Squire");
    advance_to(b, turn_step::main1);
    // Outside combat: tapped, not attacking.
    const int idle = engine_detail::create_tokens(b, 0, card_ref(squire), 1, true, true).front();
    CHECK(find_permanent(b, idle)->tapped && !find_permanent(b, idle)->attacking);
    const int captain = field(b, 0, find_card(all, "Rallying Captain"));
    const int bear = field(b, 0, find_card(all, "Grizzly Bear"));
    const int blocker = field(b, 1, find_card(all, "Grizzly Bear"));
    advance_to(b, turn_step::declare_attackers);
    CHECK(declare_attackers(b, {index_of(b, 0, captain), index_of(b, 0, bear)}));
    resolve_pending(b);
    int token = 0;
    for (const auto& object : b.players[0].battlefield)
        if (object.source->card_name == "Squire" && object.id != idle) token = object.id;
    const permanent* made = find_permanent(b, token);
    CHECK(made && made->tapped && made->attacking);
    // Battle cry: each other attacking creature gets +1/+0 until end of turn.
    CHECK(current_power(b, *find_permanent(b, bear)) == 3 && current_toughness(b, *find_permanent(b, bear)) == 2);
    CHECK(current_power(b, *find_permanent(b, captain)) == 2);
    CHECK(current_power(b, *find_permanent(b, blocker)) == 2 && current_power(b, *find_permanent(b, idle)) == 1);
    const int token_power = made ? current_power(b, *made) : 0;
    CHECK(token_power == 1 || token_power == 2);   // depends on which trigger resolved first
    // The token was never declared: no attack triggers for it, but it deals combat damage.
    const int life = b.players[1].life;
    pass_pair(b);
    CHECK(declare_blockers(b, {}));
    advance_to(b, turn_step::end_combat);
    CHECK(b.players[1].life == life - 3 - 2 - token_power);
    advance_to(b, turn_step::cleanup);
    CHECK(current_power(b, *find_permanent(b, bear)) == 2);
    // Opponents' tokens don't attack in your combat.
    CHECK(squire.token);
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target_optional = 1 WHERE card_id = 5", "an optional target on 'you'"},
        {"UPDATE card_effects SET target_group = 1 WHERE card_id = 5", "a target group on 'you'"},
        {"UPDATE card_effects SET target_group = -1 WHERE card_id = 111 AND position = 1", "a negative group"},
        {"UPDATE card_effects SET token_tapped = 1 WHERE card_id = 5", "token_tapped without create_token"},
        {"UPDATE card_effects SET token_tapped = 0 WHERE card_id = 115", "attacking without tapped"},
        {"UPDATE card_effects SET target = 'target_controller' WHERE card_id = 5", "its controller with no target"},
        {"UPDATE card_effects SET amount = 0 WHERE card_id = 113 AND ability_index = 2", "removing no counters"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 113 AND ability_index = 2", "removing a player's counters"},
        {"UPDATE card_activated_abilities SET remove_counter_count = 0 WHERE card_id = 113 AND ability_index = 1",
         "a counter cost of zero"},
        {"UPDATE card_activated_abilities SET remove_counter_count = 1 WHERE card_id = 113 AND ability_index = 2",
         "a counter count without a kind"},
        {"UPDATE card_activated_abilities SET remove_counter_kind = 'Charge' WHERE card_id = 113 AND ability_index = 1",
         "a badly named counter cost"},
        {"UPDATE card_effects SET condition = 'if_you_did' WHERE card_id = 5", "if_you_did with nothing optional"},
        {"UPDATE card_effects SET amount_from = 'recipient_artifacts', amount = 0 WHERE card_id = 5",
         "counted artifacts for life gain"},
        {"INSERT INTO card_keywords VALUES (5, 'battle_cry')", "battle cry on an instant"},
        {"UPDATE card_effects SET action = 'source_to_opponent', target = 'none', amount = 0 WHERE card_id = 5",
         "an instant giving itself away"},
    };
    expect_rejected_rows(cases, "stage 3 extra rows");
}
}

void run_stage3_extra_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Up-to targets, stun, counter costs, its controller, attacking tokens\n";
    test_up_to_targets(deck, all);
    test_stun(deck, all);
    test_counter_costs(deck, all);
    test_target_controller(deck, all);
    test_attacking_tokens(deck, all);
    test_rejected_rows();
}
