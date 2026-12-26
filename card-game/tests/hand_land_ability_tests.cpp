// Engine tests for Stage 7 part 5 (lane O): abilities activated from hand that cost {1} less for
// each legendary creature you control (channel), Lhurgoyf power and toughness from card types in
// all graveyards, "that creature deals damage equal to its power", "mill that many cards, then you
// may put a creature card from among them into your hand", and voting (will of the council).
// Fixture cards 480-486.
#include "abilities.h"
#include "continuous_effects.h"
#include "game_actions.h"
#include "library_look.h"
#include "optional_choice.h"
#include "permanent_choice.h"
#include "stack.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
target player(int index) {
    target t;
    t.player_index = index;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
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
    // Puts the waiting triggers on the stack, giving `targets` to the ones that need them, and
    // resolves everything.
    void place(const std::vector<target>& targets) {
        for (int i = 0; i < 10 && trigger_choice_player(b) >= 0; ++i) {
            const int who = trigger_choice_player(b);
            if (!choose_trigger(b, who, 0) && !choose_trigger(b, who, 0, targets)) break;
        }
        resolve_pending(b);
    }
    int in_hand(int who, const std::string& name) {
        return b.players[who].hand[put_in_hand(b, who, get(name))].id;
    }
    bool activate_from_hand(int who, int id, const mana_pool& pool) {
        b.players[who].mana = pool;
        return apply_game_action(b, {who, activate_action{id, 1, {}, {}}});
    }
    // Player 0 attacks with `attacker`, unblocked, and play goes on until a choice or combat ends.
    void hit_with(int attacker) {
        if (b.active_player != 0 || b.step > turn_step::declare_attackers) next_upkeep_of(0);
        advance_to(b, turn_step::declare_attackers);
        CHECK(declare_attackers(b, {index_of(0, attacker)}, {}));
        for (int i = 0; i < 40 && b.step != turn_step::end_combat && b.step != turn_step::game_over; ++i) {
            if (optional_choice_for(b, 0) || library_look_for(b, 0)) return;
            advance_one(b);
        }
    }
    bool answer_optional(bool yes) {
        const auto ask = optional_choice_for(b, 0);
        return ask && choose_optional(b, 0, ask->request_id, yes);
    }
    bool vote(int who, int id) {
        const auto ask = permanent_choice_for(b, who);
        return ask && choose_permanents(b, who, ask->request_id, {id});
    }
};

void test_channel_cost_reduction(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "channel";
    {   // No legendary creature: the full {2}{G}. The card is discarded and the ability resolves.
        fixture f(deck, all);
        const int shrine = f.in_hand(0, "Mossgate Shrine");
        report(!f.activate_from_hand(0, shrine, pool_of(0, 0, 0, 0, 2, 0)), name, "{G}{G} isn't {2}{G}");
        report(f.activate_from_hand(0, shrine, pool_of(0, 0, 0, 0, 3, 0)), name, "{2}{G} from hand");
        report(f.in_zone(f.b.players[0].graveyard, "Mossgate Shrine") && !f.in_zone(f.b.players[0].hand, "Mossgate Shrine"),
               name, "discarded as a cost");
        resolve_pending(f.b);
        report(f.b.players[0].life == 24, name, "it resolves");
    }
    {   // One legendary creature: {1}{G}. A nonlegendary one, a legendary land or an opponent's doesn't count.
        fixture f(deck, all);
        f.field(0, "Plain Warden");
        f.field(0, "Mossgate Shrine");
        f.field(1, "Elder Warden");
        const int shrine = f.in_hand(0, "Mossgate Shrine");
        report(!f.activate_from_hand(0, shrine, pool_of(0, 0, 0, 0, 2, 0)), name,
               "nonlegendary, land and opponent's legends don't reduce it");
        f.field(0, "Elder Warden");
        const card shrine_card = f.get("Mossgate Shrine");   // get() returns a copy: keep it alive
        const auto* ability = &shrine_card.activated_abilities.front();
        report(activation_mana_cost(f.b, 0, *ability).generic_cost == 1, name, "{1} less for one legendary creature");
        report(activation_mana_cost(f.b, 1, *ability).generic_cost == 1, name, "counted for the player who activates it");
        report(!f.activate_from_hand(0, shrine, pool_of(0, 0, 0, 0, 1, 0)), name, "{G} isn't enough with one");
        report(f.activate_from_hand(0, shrine, pool_of(0, 0, 0, 0, 2, 0)), name, "{1}{G} with one");
        report(f.b.players[0].mana.green == 0, name, "both mana spent");
    }
    {   // Never below {0} generic, and colored mana is never reduced.
        fixture f(deck, all);
        for (int i = 0; i < 3; ++i) f.field(0, "Elder Warden");
        const card shrine_card = f.get("Mossgate Shrine");
        const auto& ability = shrine_card.activated_abilities.front();
        const auto cost = activation_mana_cost(f.b, 0, ability);
        report(cost.generic_cost == 0 && cost.g_cost == 1, name, "three legends: {G}");
        const int shrine = f.in_hand(0, "Mossgate Shrine");
        report(!f.activate_from_hand(0, shrine, pool_of(0, 0, 0, 0, 0, 1)), name, "the {G} is still due");
        report(f.activate_from_hand(0, shrine, pool_of(0, 0, 0, 0, 1, 0)), name, "{G} alone");
    }
    {   // Listed among the legal actions from hand; not from the battlefield.
        fixture f(deck, all);
        f.field(0, "Elder Warden");
        const int shrine = f.in_hand(0, "Mossgate Shrine");
        const int land = f.field(0, "Mossgate Shrine");
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 0);
        const auto actions = legal_game_actions(f.b, 0);
        const auto listed = [&](int id) {
            return std::any_of(actions.begin(), actions.end(), [&](const game_action& each) {
                const auto* activate = std::get_if<activate_action>(&each.payload);
                return activate && activate->object_id == id && activate->ability_index == 1;
            });
        };
        report(listed(shrine), name, "listed with the reduced cost");
        report(!listed(land) && !f.activate_from_hand(0, land, pool_of(0, 0, 0, 0, 3, 0)), name,
               "not from the battlefield");
        report(!f.activate_from_hand(1, shrine, pool_of(0, 0, 0, 0, 3, 0)), name, "only its owner, from their hand");
    }
}

void test_graveyard_types(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "stats_equal_graveyard_types";
    fixture f(deck, all);
    f.b.players[0].graveyard.clear();
    f.b.players[1].graveyard.clear();
    const int lurker = f.field(0, "Grave Lurker");
    report(f.power(lurker) == 0 && f.toughness(lurker) == 1, name, "empty graveyards: 0/1");
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    report(f.power(lurker) == 1 && f.toughness(lurker) == 2, name, "a creature card: 1/2");
    add_to_graveyard(f.b, 1, f.get("Forest"));
    report(f.power(lurker) == 2 && f.toughness(lurker) == 3, name, "the opponent's graveyard counts too");
    add_to_graveyard(f.b, 1, f.get("Plain Warden"));
    report(f.power(lurker) == 2, name, "a second creature card adds nothing");
    add_to_graveyard(f.b, 0, f.get("Iron Returner"));
    report(f.power(lurker) == 3 && f.toughness(lurker) == 4, name, "an artifact creature adds artifact");
    add_to_graveyard(f.b, 0, f.get("Council Verdict"));
    add_to_graveyard(f.b, 0, f.get("Blank Dart"));
    report(f.power(lurker) == 5 && f.toughness(lurker) == 6, name, "sorcery and instant: 5/6");
    find_permanent(f.b, lurker)->counters["+1/+1"] = 2;
    report(f.power(lurker) == 7 && f.toughness(lurker) == 8, name, "counters apply after the defined stats");
    const int other = f.field(1, "Grave Lurker");
    report(f.power(other) == 5, name, "every Lhurgoyf counts every graveyard");
    f.b.players[0].graveyard.clear();
    report(f.power(lurker) == 4 && f.power(other) == 2, name, "it changes as the graveyards do");
}

void test_event_object_damage(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "event_object_damage";
    {   // Ember Lurker enters: it deals damage equal to its power.
        fixture f(deck, all);
        f.b.players[0].graveyard.clear();
        f.b.players[1].graveyard.clear();
        add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
        add_to_graveyard(f.b, 1, f.get("Forest"));
        report(f.start(0, "Ember Lurker", pool_of(0, 0, 0, 1, 0, 3)) > 0, name, "cast");
        resolve_pending(f.b);
        report(trigger_choice_player(f.b) == 0, name, "its own entering triggers");
        f.place({player(1)});
        report(f.b.players[1].life == 18, name, "2 damage: its power");
    }
    {   // Another Lhurgoyf you control: that creature deals the damage, with its own deathtouch and
        // lifelink. A Lhurgoyf an opponent controls or a non-Lhurgoyf doesn't trigger it.
        fixture f(deck, all);
        f.field(0, "Ember Lurker");
        const int giant = f.field(1, "Rooted Giant");
        report(f.start(0, "Plain Warden", pool_of(1, 0, 0, 0, 0, 1)) > 0, name, "a Human");
        resolve_pending(f.b);
        report(trigger_choice_player(f.b) < 0, name, "a non-Lhurgoyf doesn't trigger it");
        engine_detail::move_card(f.b, f.b.players[1].hand[put_in_hand(f.b, 1, f.get("Deep Lurker"))].id,
                                 {zone::battlefield});
        f.settle();
        report(trigger_choice_player(f.b) < 0, name, "an opponent's Lhurgoyf doesn't trigger it");
        report(f.start(0, "Deep Lurker", pool_of(0, 0, 1, 0, 0, 2)) > 0, name, "Deep Lurker");
        resolve_pending(f.b);
        report(trigger_choice_player(f.b) == 0, name, "another Lhurgoyf you control triggers it");
        f.place({f.spot(giant)});
        report(!find_permanent(f.b, giant), name, "Deep Lurker's 2 damage has deathtouch");
        report(f.b.players[0].life == 22, name, "and lifelink: its controller gains 2");
    }
    {   // "That creature" has left: its last known power, dealt by the ability.
        fixture f(deck, all);
        f.b.players[0].graveyard.clear();
        f.b.players[1].graveyard.clear();
        add_to_graveyard(f.b, 1, f.get("Forest"));
        add_to_graveyard(f.b, 1, f.get("Blank Dart"));
        add_to_graveyard(f.b, 1, f.get("Council Verdict"));
        f.field(0, "Ember Lurker");
        report(f.start(0, "Grave Lurker", pool_of(0, 0, 0, 0, 1, 1)) > 0, name, "Grave Lurker");
        resolve_pending(f.b);
        const int lurker = f.first(0, "Grave Lurker");
        CHECK(choose_trigger(f.b, 0, 0, {player(1)}));
        engine_detail::move_card(f.b, lurker, {zone::exile});
        f.settle();
        report(f.b.players[1].life == 17, name, "3 damage: its power as it left");
    }
}

void test_mill_take(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "look_rest 'mill'";
    {   // Two combat damage: mill two, take the creature card. Both were milled first: Rooted Giant's
        // "put into a graveyard" trigger happens, and doesn't move it out of the hand.
        fixture f(deck, all);
        const int lurker = f.field(0, "Deep Lurker");
        put_on_library_top(f.b, 0, f.get("Forest"));
        put_on_library_top(f.b, 0, f.get("Rooted Giant"));
        put_on_library_top(f.b, 0, f.get("Forest"));
        f.b.players[0].graveyard.clear();
        const auto library = f.b.players[0].library.size();
        f.hit_with(lurker);
        report(f.answer_optional(true), name, "you may mill that many");
        const auto look = library_look_for(f.b, 0);
        report(look && look->cards.size() == 2 && look->spec.mill_first && look->must_take == 1 &&
                   !look->cards[0].can_take && look->cards[1].can_take,
               name, "the top two, a creature card may be taken");
        if (!look) return;
        library_look_choice land;
        land.hand = {look->cards[0].object_id};
        land.graveyard = {look->cards[1].object_id};
        report(!choose_library_look(f.b, 0, look->request_id, land), name, "not a land");
        library_look_choice giant;
        giant.hand = {look->cards[1].object_id};
        giant.graveyard = {look->cards[0].object_id};
        report(choose_library_look(f.b, 0, look->request_id, giant), name, "the creature card");
        for (int i = 0; i < 40 && f.b.step != turn_step::end_combat; ++i) advance_one(f.b);
        report(f.in_zone(f.b.players[0].hand, "Rooted Giant"), name, "into the hand");
        report(f.b.players[0].graveyard.size() == 1 && f.in_zone(f.b.players[0].graveyard, "Forest"), name,
               "the rest stay milled");
        report(f.b.players[0].library.size() == library - 2, name, "two cards left the library");
        report(f.b.players[0].life == 22 && f.b.players[1].life == 18, name, "lifelink");
    }
    {   // Declined: nothing is milled. Taking nothing is allowed too.
        fixture f(deck, all);
        const int lurker = f.field(0, "Deep Lurker");
        put_on_library_top(f.b, 0, f.get("Rooted Giant"));
        f.b.players[0].graveyard.clear();
        f.hit_with(lurker);
        report(f.answer_optional(false), name, "declined");
        report(!library_look_for(f.b, 0) && f.b.players[0].graveyard.empty(), name, "nothing milled");
    }
    {   // A card that never reaches the graveyard can't be chosen (rule 701.17c).
        fixture f(deck, all);
        const int lurker = f.field(0, "Deep Lurker");
        put_on_library_top(f.b, 0, f.get("Forest"));
        put_on_library_top(f.b, 0, f.get("Iron Returner"));
        f.b.players[0].graveyard.clear();
        f.hit_with(lurker);
        CHECK(f.answer_optional(true));
        const auto look = library_look_for(f.b, 0);
        report(look && look->cards.size() == 2, name, "looked");
        if (!look) return;
        library_look_choice choice;
        choice.hand = {look->cards[0].object_id};
        choice.graveyard = {look->cards[1].object_id};
        const auto hand = f.b.players[0].hand.size();
        report(!choose_library_look(f.b, 0, look->request_id, choice), name, "Iron Returner can't be chosen");
        choice.graveyard.insert(choice.graveyard.begin(), choice.hand.front());
        choice.hand.clear();
        report(choose_library_look(f.b, 0, look->request_id, choice), name, "nothing chosen");
        report(f.b.players[0].hand.size() == hand && !f.in_zone(f.b.players[0].hand, "Iron Returner"), name,
               "shuffled into the library instead of milled: not put into the hand");
        report(f.in_zone(f.b.players[0].library, "Iron Returner") && f.in_zone(f.b.players[0].graveyard, "Forest"),
               name, "the other card is milled");
    }
}

void test_vote(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "vote_exile";
    {   // Different votes: a tie, both exiled. Lands and the caster's permanents can't be voted for.
        fixture f(deck, all);
        const int mine = f.field(0, "Plain Warden");
        const int bear = f.field(1, "Grizzly Bear");
        const int warden = f.field(1, "Elder Warden");
        const int land = f.field(1, "Forest");
        report(f.start(0, "Council Verdict", pool_of(2, 0, 0, 0, 0, 1)) > 0, name, "cast");
        resolve_pending(f.b);
        const auto ask = permanent_choice_for(f.b, 0);
        report(ask && ask->purpose == permanent_choice_purpose::vote && ask->count == 1 && ask->min == 1 &&
                   ask->options.size() == 2,
               name, "the caster votes first, for one of the two");
        report(!permanent_choice_for(f.b, 1), name, "not both at once");
        report(!f.vote(0, mine) && !f.vote(0, land), name, "not its own permanent or a land");
        if (ask) report(!choose_permanents(f.b, 0, ask->request_id, {}), name, "a vote must be cast");
        if (ask) report(!choose_permanents(f.b, 0, ask->request_id, {bear, warden}), name, "one vote each");
        const auto listed = legal_game_actions(f.b, 0);
        report(listed.size() == 2, name, "two votes listed");
        report(f.vote(0, bear), name, "votes for the bear");
        report(find_permanent(f.b, bear) && find_permanent(f.b, warden), name, "nothing is exiled yet");
        const auto theirs = permanent_choice_for(f.b, 1);
        report(theirs && theirs->options.size() == 2, name, "then the opponent votes, among the same permanents");
        report(f.vote(1, warden), name, "votes for the warden");
        resolve_pending(f.b);
        report(!find_permanent(f.b, bear) && !find_permanent(f.b, warden) && f.in_zone(f.b.exile, "Grizzly Bear") &&
                   f.in_zone(f.b.exile, "Elder Warden"),
               name, "tied for most: both exiled");
        report(find_permanent(f.b, mine) && find_permanent(f.b, land), name, "the rest stay");
        report(f.in_zone(f.b.players[0].graveyard, "Council Verdict"), name, "the sorcery resolved");
    }
    {   // The same vote: only that one.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int warden = f.field(1, "Elder Warden");
        CHECK(f.start(0, "Council Verdict", pool_of(2, 0, 0, 0, 0, 1)) > 0);
        resolve_pending(f.b);
        CHECK(f.vote(0, warden));
        CHECK(f.vote(1, warden));
        resolve_pending(f.b);
        report(find_permanent(f.b, bear) && !find_permanent(f.b, warden), name, "the most votes: exiled alone");
    }
    {   // One candidate: no choice to make. None: nothing happens.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.start(0, "Council Verdict", pool_of(2, 0, 0, 0, 0, 1)) > 0);
        resolve_pending(f.b);
        report(!permanent_choice_for(f.b, 0) && !permanent_choice_for(f.b, 1) && !find_permanent(f.b, bear), name,
               "the only candidate is exiled");
        CHECK(f.start(0, "Council Verdict", pool_of(2, 0, 0, 0, 0, 1)) > 0);
        resolve_pending(f.b);
        report(f.b.priority.stack.empty() && !permanent_choice_for(f.b, 0), name, "no candidate: it just resolves");
    }
}

void test_rejected_rows() {
    const bad_row rows[] = {
        {"UPDATE card_activated_abilities SET mana_cost = '{G}' WHERE card_id = 480",
         "a cost reduction with no generic mana"},
        {"UPDATE card_activated_abilities SET cost_reduction_filter = 'legendary creature you_control' WHERE card_id = 480",
         "a cost reduction naming a controller"},
        {"UPDATE card_activated_abilities SET cost_reduction_filter = 'tapped legendary creature' WHERE card_id = 480",
         "a cost reduction naming a tapped state"},
        {"INSERT INTO card_static_abilities (card_id, position, effect, affects, amount) "
         "VALUES (480, 1, 'stats_equal_graveyard_types', 'self', 1)",
         "stats_equal_graveyard_types on a land"},
        {"UPDATE card_static_abilities SET amount = -1 WHERE card_id = 483", "a negative toughness bonus"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 483",
         "stats_equal_graveyard_types for other creatures"},
        {"UPDATE card_static_abilities SET condition = 'delirium' WHERE card_id = 483",
         "stats_equal_graveyard_types with a condition"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 484", "event_object_damage with an amount"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 484", "event_object_damage to no chosen target"},
        {"UPDATE card_triggers SET event = 'draws', subject = 'any', filter = NULL WHERE card_id = 484",
         "event_object_damage with no object"},
        {"UPDATE card_effects SET choice_filter = NULL WHERE card_id = 486", "vote_exile with nothing to vote for"},
        {"UPDATE card_effects SET optional = 1 WHERE card_id = 486", "an optional vote"},
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 486", "vote_exile with a target"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 486", "vote_exile with an amount"},
        {"UPDATE card_triggers SET event = 'attacks' WHERE card_id = 485", "mill that many outside combat damage"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 485", "mill that many with an amount"},
        {"UPDATE card_effects SET look_rest = 'graveyard' WHERE card_id = 485", "event_amount on a plain look"},
    };
    expect_rejected_rows(rows, "hand and land ability rows");
}
}

void run_hand_land_ability_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Abilities from hand, Lhurgoyfs and voting\n";
    test_channel_cost_reduction(deck, all);
    test_graveyard_types(deck, all);
    test_event_object_damage(deck, all);
    test_mill_take(deck, all);
    test_vote(deck, all);
    test_rejected_rows();
}
