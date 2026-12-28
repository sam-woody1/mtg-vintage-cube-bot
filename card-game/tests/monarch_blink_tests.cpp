// Engine tests for the monarch (rule 724: become_monarch, its end-step draw and combat-damage
// triggers, condition 'monarch', trigger rules 'you_attacked' and 'attacked', link
// 'until_opponent_monarch'), amount_from 'recipient_hand', grant_trigger from a spell and about
// one creature, once-per-batch combat damage triggers, create_linked_token, exile_return,
// condition 'it_returned_to_you', and domain (domain_cost_reduction, stats_equal_domain).
// Fixture cards 360-372.
#include "continuous_effects.h"
#include "game_actions.h"
#include "monarch.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    int power(int id) const { return find_permanent(b, id) ? current_power(b, *find_permanent(b, id)) : -100; }
    int toughness(int id) const { return find_permanent(b, id) ? current_toughness(b, *find_permanent(b, id)) : -100; }
    bool has(int id, keyword k) const { return find_permanent(b, id) && current_has_keyword(b, *find_permanent(b, id), k); }
    void to_attack(int who) {
        if (b.active_player != who || b.step > turn_step::declare_attackers) next_upkeep_of(who);
        advance_to(b, turn_step::declare_attackers);
    }
    bool attack(int who, const std::vector<int>& ids, const std::vector<int>& planeswalkers = {}) {
        std::vector<int> indexes;
        for (int id : ids) indexes.push_back(index_of(who, id));
        return declare_attackers(b, indexes, planeswalkers);
    }
    // Declares the attack, resolves its triggers, declares no blocks and deals combat damage.
    void attack_unblocked(int who, const std::vector<int>& ids, const std::vector<int>& planeswalkers = {}) {
        CHECK(attack(who, ids, planeswalkers));
        resolve_pending(b);
        pass_pair(b);
        CHECK(declare_blockers(b, {}));
        advance_to(b, turn_step::end_combat);
    }
    // Player 0 casts a permanent spell and it resolves; its enters trigger waits for its targets.
    bool spell(const std::string& name, const mana_pool& pool) {
        return start(0, name, pool) != 0 && pass_pair(b);
    }
    // Puts the first waiting trigger on the stack with these targets ({}: its one "up to one"
    // target left unchosen) and resolves everything.
    bool aim(std::vector<target> targets) {
        if (targets.empty()) targets.push_back(target{});
        const int chooser = trigger_choice_player(b);
        if (chooser < 0 || !apply_game_action(b, {chooser, trigger_action{0, std::move(targets)}})) return false;
        resolve_pending(b);
        return true;
    }
    std::size_t waiting() const { return b.priority.pending.size() + b.priority.stack.size(); }
    std::size_t waiting_from(const std::string& name) const {
        const auto from = [&](const stack_entry& each) { return each.source->card_name == name; };
        return static_cast<std::size_t>(std::count_if(b.priority.pending.begin(), b.priority.pending.end(), from) +
                                        std::count_if(b.priority.stack.begin(), b.priority.stack.end(), from));
    }
    int exiled(const std::string& name) const {
        return static_cast<int>(std::count_if(b.exile.begin(), b.exile.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    int planeswalker(int who, const std::string& name, int loyalty) {
        const int id = field(who, name);
        find_permanent(b, id)->counters["loyalty"] = loyalty;
        return id;
    }
    // Outside the game's own flow, so its triggers are handed out here.
    void destroy(int id) {
        engine_detail::move_battlefield_to_graveyard(b, {id});
        engine_detail::grant_priority(b, b.active_player);
    }
    void hand_of(int who, int cards) {
        b.players[who].hand.clear();
        for (int i = 0; i < cards; ++i) put_in_hand(b, who, get("Forest"));
    }
};

const std::string rules_card = "The Monarch";

void test_monarch(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "monarch";
    {   // Nobody is the monarch until an effect says so.
        fixture f(deck, all);
        report(f.b.monarch == -1, name, "a game starts with no monarch");
        advance_to(f.b, turn_step::end);
        report(f.waiting_from(rules_card) == 0, name, "no monarch, no draw");
    }
    {   // become_monarch; the monarch draws at the beginning of their own end step.
        fixture f(deck, all);
        report(f.cast("Crown Bearer", pool_of(1, 0, 0, 0, 0, 1)) && f.b.monarch == 0, name, "you become the monarch");
        f.hand_of(0, 0);
        advance_to(f.b, turn_step::end);
        report(f.waiting_from(rules_card) == 1 && f.b.players[0].hand.empty(), name,
               "the draw is a trigger at the monarch's end step");
        report(!f.b.priority.stack.empty() && f.b.priority.stack.back().controller == 0, name,
               "the monarch controls it");
        resolve_pending(f.b);
        report(f.b.players[0].hand.size() == 1, name, "the monarch draws a card");
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::end);
        report(f.b.active_player == 1 && f.waiting_from(rules_card) == 0, name, "not at another player's end step");
        report(f.b.monarch == 0, name, "still the monarch");
    }
    {   // Combat damage to the monarch: the creature's controller becomes the monarch.
        fixture f(deck, all);
        engine_detail::become_monarch(f.b, 0);
        const int bear = f.field(1, "Grizzly Bear");
        f.to_attack(1);
        CHECK(f.attack(1, {bear}));
        pass_pair(f.b);
        CHECK(declare_blockers(f.b, {}));
        pass_pair(f.b);
        assign_default_damage(f.b);
        report(f.b.players[0].life == 18 && f.b.monarch == 0 && f.waiting_from(rules_card) == 1, name,
               "taking the title is a trigger");
        resolve_pending(f.b);
        report(f.b.monarch == 1, name, "the attacker's controller becomes the monarch");
        f.hand_of(1, 0);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.b.players[1].hand.size() == 1, name, "the new monarch draws at their end step");
    }
    {   // A creature that hits a planeswalker leaves the monarch alone.
        fixture f(deck, all);
        engine_detail::become_monarch(f.b, 0);
        const int bear = f.field(1, "Grizzly Bear");
        const int walker = f.planeswalker(0, "Ashen Tactician", 3);
        f.to_attack(1);
        f.attack_unblocked(1, {bear}, {walker});
        report(f.b.monarch == 0 && f.counters(walker, "loyalty") == 1, name, "damage to a planeswalker isn't to the monarch");
    }
    {
        fixture f(deck, all);
        engine_detail::become_monarch(f.b, 0);
        const int mine = f.field(0, "Grizzly Bear");
        f.to_attack(0);
        CHECK(f.attack(0, {mine}));
        pass_pair(f.b);
        CHECK(declare_blockers(f.b, {}));
        pass_pair(f.b);
        assign_default_damage(f.b);
        report(f.b.players[1].life == 18 && f.b.monarch == 0 && f.waiting_from(rules_card) == 0, name,
               "the monarch's own creatures change nothing: damage to another player isn't a trigger");
    }
    {   // Becoming the monarch again does nothing; the other player taking it ends your reign.
        fixture f(deck, all);
        engine_detail::become_monarch(f.b, 1);
        engine_detail::become_monarch(f.b, 1);
        report(f.b.monarch == 1, name, "one monarch");
        engine_detail::become_monarch(f.b, 0);
        report(f.b.monarch == 0, name, "the title moves");
        engine_detail::become_monarch(f.b, 2);
        report(f.b.monarch == 0, name, "no such player");
    }
}

void test_attacked_monarch(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "you_attacked and recipient_hand";
    {
        fixture f(deck, all);
        f.field(0, "Throne Guard");
        const int bear = f.field(1, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 0);
        f.to_attack(1);
        f.hand_of(1, 3);
        CHECK(f.attack(1, {bear}));
        report(f.waiting_from("Throne Guard") == 1, name, "an opponent attacks you while you're the monarch");
        resolve_pending(f.b);
        report(f.b.players[1].life == 17 && f.b.players[0].life == 20, name, "damage equal to the cards in their hand");
    }
    {   // An empty hand: no damage.
        fixture f(deck, all);
        f.field(0, "Throne Guard");
        const int bear = f.field(1, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 0);
        f.to_attack(1);
        f.hand_of(1, 0);
        CHECK(f.attack(1, {bear}));
        resolve_pending(f.b);
        report(f.b.players[1].life == 20, name, "no cards, no damage");
    }
    {   // Not the monarch, or the attacker is: nothing triggers.
        fixture f(deck, all);
        f.field(0, "Throne Guard");
        const int bear = f.field(1, "Grizzly Bear");
        f.to_attack(1);
        CHECK(f.attack(1, {bear}));
        report(f.waiting() == 0, name, "no monarch");
    }
    {
        fixture f(deck, all);
        f.field(0, "Throne Guard");
        const int bear = f.field(1, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 1);
        f.to_attack(1);
        CHECK(f.attack(1, {bear}));
        report(f.waiting() == 0, name, "the attacker is the monarch");
    }
    {   // Only a planeswalker is attacked: that isn't attacking you.
        fixture f(deck, all);
        f.field(0, "Throne Guard");
        const int bear = f.field(1, "Grizzly Bear");
        const int bear2 = f.field(1, "Grizzly Bear");
        const int walker = f.planeswalker(0, "Ashen Tactician", 3);
        engine_detail::become_monarch(f.b, 0);
        f.to_attack(1);
        f.hand_of(1, 2);
        CHECK(f.attack(1, {bear, bear2}, {walker, walker}));
        report(f.waiting() == 0, name, "attacking only a planeswalker");
    }
    {   // One at the planeswalker and one at you: once.
        fixture f(deck, all);
        f.field(0, "Throne Guard");
        const int bear = f.field(1, "Grizzly Bear");
        const int bear2 = f.field(1, "Grizzly Bear");
        const int walker = f.planeswalker(0, "Ashen Tactician", 3);
        engine_detail::become_monarch(f.b, 0);
        f.to_attack(1);
        f.hand_of(1, 2);
        CHECK(f.attack(1, {bear, bear2}, {walker, 0}));
        report(f.waiting_from("Throne Guard") == 1, name, "one creature attacks you: one trigger");
    }
    {   // Its controller attacking isn't an opponent attacking.
        fixture f(deck, all);
        const int guard = f.field(0, "Throne Guard");
        engine_detail::become_monarch(f.b, 0);
        f.to_attack(0);
        CHECK(f.attack(0, {guard}));
        report(f.waiting() == 0, name, "you attacking");
    }
}

void test_until_opponent_monarch(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "until_opponent_monarch";
    {
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int mine = f.field(0, "Venomhide Brute");
        CHECK(f.spell("Court Jailer", pool_of(1, 0, 0, 0, 0, 2)));
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(mine)}}}), name, "a creature an opponent controls");
        CHECK(f.aim({at(bear)}));
        report(!find_permanent(f.b, bear) && f.exiled("Grizzly Bear") == 1, name, "exiles it");
        f.destroy(f.first(0, "Court Jailer"));
        report(f.exiled("Grizzly Bear") == 1, name, "the Jailer leaving doesn't return it");
        engine_detail::become_monarch(f.b, 0);
        report(f.exiled("Grizzly Bear") == 1, name, "you becoming the monarch doesn't return it");
        engine_detail::become_monarch(f.b, 1);
        report(f.exiled("Grizzly Bear") == 0 && f.count(1, "Grizzly Bear") == 1 && f.count(0, "Grizzly Bear") == 0,
               name, "an opponent becomes the monarch: it returns under its owner's control");
        report(f.b.linked_exiles.empty(), name, "the link is over");
    }
    {   // The opponent already being the monarch isn't becoming it.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 1);
        CHECK(f.spell("Court Jailer", pool_of(1, 0, 0, 0, 0, 2)));
        CHECK(f.aim({at(bear)}));
        engine_detail::become_monarch(f.b, 1);
        report(f.exiled("Grizzly Bear") == 1, name, "already the monarch: it stays exiled");
        engine_detail::become_monarch(f.b, 0);
        engine_detail::become_monarch(f.b, 1);
        report(f.exiled("Grizzly Bear") == 0 && f.count(1, "Grizzly Bear") == 1, name, "taking it back returns it");
    }
    {   // Through the game's own trigger: combat damage to the monarch.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        const int other = f.field(1, "Venomhide Brute");
        CHECK(f.spell("Court Jailer", pool_of(1, 0, 0, 0, 0, 2)));
        CHECK(f.aim({at(bear)}));
        engine_detail::become_monarch(f.b, 0);
        f.to_attack(1);
        f.attack_unblocked(1, {other});
        resolve_pending(f.b);
        report(f.b.monarch == 1 && f.count(1, "Grizzly Bear") == 1, name, "the title changing hands frees it");
    }
    {   // Becoming the monarch ends only this kind of link.
        fixture f(deck, all);
        const int brute = f.field(1, "Venomhide Brute");
        CHECK(f.spell("Vault Warden", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(brute)}));
        engine_detail::become_monarch(f.b, 1);
        engine_detail::become_monarch(f.b, 0);
        report(f.exiled("Venomhide Brute") == 1 && f.b.linked_exiles.size() == 1, name,
               "a card exiled with another link stays exiled");
    }
}

void test_condition_monarch(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "condition monarch";
    for (int monarch : {-1, 0, 1}) {
        fixture f(deck, all);
        const int herald = f.field(0, "Royal Herald");
        if (monarch >= 0) engine_detail::become_monarch(f.b, monarch);
        f.to_attack(0);
        CHECK(f.attack(0, {herald}));
        resolve_pending(f.b);
        report(f.b.players[0].life == (monarch == 0 ? 22 : 20), name,
               monarch == 0 ? "the monarch gains 2 life" : "not the monarch: nothing");
    }
}

void test_granted_object_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "grant_trigger about a creature";
    {
        fixture f(deck, all);
        f.field(0, "Arena Mentor");
        const int a = f.field(0, "Grizzly Bear");
        const int b2 = f.field(0, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 1);
        advance_to(f.b, turn_step::begin_combat);
        report(f.aim({at(a)}) && f.counters(a, "+1/+1") == 1, name, "a +1/+1 counter on target creature");
        report(f.b.turn_triggers.size() == 1 && f.b.turn_triggers.front().object_id == a, name, "granted for that creature");
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(f.attack(0, {a, b2}));
        report(f.waiting() == 1, name, "only that creature attacking triggers it");
        resolve_pending(f.b);
        report(f.has(a, keyword::trample) && !f.has(b2, keyword::trample), name, "it gains trample");
        f.hand_of(0, 0);
        advance_to(f.b, turn_step::cleanup);
        advance_to(f.b, turn_step::upkeep);
        report(f.b.turn_triggers.empty() && !f.has(a, keyword::trample), name, "both end with the turn");
    }
    {   // The defending player isn't the monarch.
        fixture f(deck, all);
        f.field(0, "Arena Mentor");
        const int a = f.field(0, "Grizzly Bear");
        engine_detail::become_monarch(f.b, 0);
        advance_to(f.b, turn_step::begin_combat);
        CHECK(f.aim({at(a)}));
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(f.attack(0, {a}));
        report(f.waiting() == 0 && !f.has(a, keyword::trample), name, "attacking a player who isn't the monarch");
    }
    {   // Attacking the monarch's planeswalker isn't attacking the monarch.
        fixture f(deck, all);
        f.field(0, "Arena Mentor");
        const int a = f.field(0, "Grizzly Bear");
        const int walker = f.planeswalker(1, "Ashen Tactician", 3);
        engine_detail::become_monarch(f.b, 1);
        advance_to(f.b, turn_step::begin_combat);
        CHECK(f.aim({at(a)}));
        advance_to(f.b, turn_step::declare_attackers);
        CHECK(f.attack(0, {a}, {walker}));
        report(f.waiting() == 0, name, "attacking a planeswalker");
    }
    {   // The target gone as it resolves: no counter and nothing granted.
        fixture f(deck, all);
        f.field(0, "Arena Mentor");
        const int a = f.field(0, "Grizzly Bear");
        advance_to(f.b, turn_step::begin_combat);
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(a)}}}));
        f.destroy(a);
        resolve_pending(f.b);
        report(f.b.turn_triggers.empty(), name, "an illegal target grants nothing");
    }
}

void test_spell_granted_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "a spell's granted trigger";
    {   // Two creatures connect at once: one trigger.
        fixture f(deck, all);
        const int a = f.field(0, "Grizzly Bear");
        const int b2 = f.field(0, "Grizzly Bear");
        report(f.cast("Rallying Cry", pool_of(0, 0, 0, 1, 0, 0)) && f.b.turn_triggers.size() == 1, name,
               "a sorcery grants a trigger for the turn");
        f.to_attack(0);
        CHECK(f.attack(0, {a, b2}));
        pass_pair(f.b);
        CHECK(declare_blockers(f.b, {}));
        pass_pair(f.b);
        assign_default_damage(f.b);
        report(f.waiting() == 1, name, "one or more creatures: once for the damage step");
        resolve_pending(f.b);
        report(f.b.players[0].life == 23 && f.b.players[1].life == 16, name, "gain 3 life once");
    }
    {   // Two of them: each triggers.
        fixture f(deck, all);
        const int a = f.field(0, "Grizzly Bear");
        CHECK(f.cast("Rallying Cry", pool_of(0, 0, 0, 1, 0, 0)));
        CHECK(f.cast("Rallying Cry", pool_of(0, 0, 0, 1, 0, 0)));
        f.to_attack(0);
        f.attack_unblocked(0, {a});
        resolve_pending(f.b);
        report(f.b.players[0].life == 26, name, "two spells, two triggers");
    }
    {   // No damage dealt to a player: nothing. Gone next turn.
        fixture f(deck, all);
        const int a = f.field(0, "Grizzly Bear");
        const int blocker = f.field(1, "Venomhide Brute");
        CHECK(f.cast("Rallying Cry", pool_of(0, 0, 0, 1, 0, 0)));
        f.to_attack(0);
        CHECK(f.attack(0, {a}));
        pass_pair(f.b);
        CHECK(declare_blockers(f.b, {{f.index_of(1, blocker), a}}));
        advance_to(f.b, turn_step::end_combat);
        report(f.b.players[0].life == 20, name, "a blocked creature deals no damage to a player");
        f.to_attack(1);
        report(f.b.turn_triggers.empty(), name, "\"this turn\" ends");
    }
    {   // An opponent's creatures aren't "creatures you control".
        fixture f(deck, all);
        const int theirs = f.field(1, "Grizzly Bear");
        f.to_attack(1);
        f.b.turn_triggers.push_back({card_ref{f.get("Rallying Cry")}, 0, 1, -1});
        f.attack_unblocked(1, {theirs});
        resolve_pending(f.b);
        report(f.b.players[0].life == 18, name, "creatures you control, not an opponent's");
    }
}

void test_linked_token(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "create_linked_token";
    {
        fixture f(deck, all);
        const int brute = f.field(1, "Venomhide Brute");   // mana value 4
        CHECK(f.spell("Vault Warden", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(brute)}));
        report(f.exiled("Venomhide Brute") == 1, name, "exiles the target");
        f.destroy(f.first(0, "Vault Warden"));
        report(f.waiting() == 1, name, "leaving the battlefield triggers");
        resolve_pending(f.b);
        const int token = f.first(1, "Phantom");
        report(token != 0 && f.count(0, "Phantom") == 0 && f.count(1, "Phantom") == 1, name,
               "the exiled card's owner creates the token");
        report(f.power(token) == 4 && f.toughness(token) == 4, name, "X/X, X the exiled card's mana value");
        const permanent* object = find_permanent(f.b, token);
        report(object && object->source->token && current_has_type(f.b, *object, card_type::creature) &&
                   object->source->power == 4 && object->source->toughness == 4,
               name, "a creature token whose own power and toughness are X");
        report(f.exiled("Venomhide Brute") == 1 && f.b.linked_exiles.empty(), name, "the card stays exiled");
    }
    {   // No target: no card, no token.
        fixture f(deck, all);
        f.field(1, "Venomhide Brute");
        CHECK(f.spell("Vault Warden", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({}));
        f.destroy(f.first(0, "Vault Warden"));
        resolve_pending(f.b);
        report(f.count(1, "Phantom") == 0 && f.count(0, "Phantom") == 0, name, "nothing exiled, no token");
        // Not even a 0/0 that dies at once: nothing has left the opponent's battlefield.
        report(f.b.players[1].permanent_left_turn != f.b.turn_number, name, "no token was created and died");
    }
    {   // The card has left exile: it's no longer "the exiled card".
        fixture f(deck, all);
        const int brute = f.field(1, "Venomhide Brute");
        CHECK(f.spell("Vault Warden", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(brute)}));
        CHECK(engine_detail::move_card(f.b, f.b.exile.front().id, {zone::hand}).has_value());
        f.destroy(f.first(0, "Vault Warden"));
        resolve_pending(f.b);
        report(f.count(1, "Phantom") == 0, name, "a card that left exile makes no token");
    }
    {   // An exiled token has ceased to exist.
        fixture f(deck, all);
        const int squire = engine_detail::create_tokens(f.b, 1, card_ref{f.get("Squire")}, 1).front();
        CHECK(f.spell("Vault Warden", pool_of(1, 0, 0, 0, 0, 1)));
        report(f.aim({at(squire)}) && f.count(1, "Squire") == 0, name, "a token may be the target");
        f.destroy(f.first(0, "Vault Warden"));
        resolve_pending(f.b);
        report(f.count(1, "Phantom") == 0, name, "an exiled token is gone: no Phantom");
    }
    {   // Another Warden's card isn't this one's.
        fixture f(deck, all);
        const int brute = f.field(1, "Venomhide Brute");
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(f.spell("Vault Warden", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(brute)}));
        const int first = f.first(0, "Vault Warden");
        CHECK(f.spell("Vault Warden", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(bear)}));
        f.destroy(first);
        resolve_pending(f.b);
        const int token = f.first(1, "Phantom");
        report(f.count(1, "Phantom") == 1 && f.power(token) == 4 && f.b.linked_exiles.size() == 1, name,
               "each Warden sizes its own token");
    }
}

void test_exile_return(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "exile_return";
    {   // A new object: no counters, untapped, and its enters trigger.
        fixture f(deck, all);
        const int warden = f.field(0, "Hearth Warden");
        find_permanent(f.b, warden)->counters["+1/+1"] = 2;
        find_permanent(f.b, warden)->tapped = true;
        CHECK(f.spell("Flicker Adept", pool_of(0, 1, 0, 0, 0, 1)));
        const int adept = f.first(0, "Flicker Adept");
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(adept)}}}), name, "another permanent");
        CHECK(f.aim({at(warden)}));
        const int back = f.first(0, "Hearth Warden");
        report(back != 0 && back != warden && f.b.exile.empty(), name, "it left and came back as a new object");
        const permanent* object = find_permanent(f.b, back);
        report(object && !object->tapped && object->counters.empty() && object->summoning_sick, name,
               "untapped, no counters, summoning sick");
        report(f.b.players[0].life == 23, name, "it entered again: its enters trigger");
    }
    {   // Under its owner's control.
        fixture f(deck, all);
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(engine_detail::change_control(f.b, bear, 0));
        CHECK(f.spell("Flicker Adept", pool_of(0, 1, 0, 0, 0, 1)));
        CHECK(f.aim({at(bear)}));
        report(f.count(1, "Grizzly Bear") == 1 && f.count(0, "Grizzly Bear") == 0, name,
               "returns under its owner's control");
    }
    {   // A token ceases to exist; no target does nothing.
        fixture f(deck, all);
        const int squire = engine_detail::create_tokens(f.b, 0, card_ref{f.get("Squire")}, 1).front();
        CHECK(f.spell("Flicker Adept", pool_of(0, 1, 0, 0, 0, 1)));
        CHECK(f.aim({at(squire)}));
        engine_detail::grant_priority(f.b, 0);   // state-based actions: a token in exile ceases to exist
        report(f.count(0, "Squire") == 0 && f.b.exile.empty(), name, "a token doesn't come back");
        CHECK(f.spell("Flicker Adept", pool_of(0, 1, 0, 0, 0, 1)));
        report(f.aim({}) && f.count(0, "Flicker Adept") == 2, name, "up to one: no target");
    }
}

void test_returned_to_you(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "it_returned_to_you";
    const auto attack_exiling = [](fixture& f, int shepherd, int victim) {
        f.to_attack(0);
        CHECK(f.attack(0, {shepherd}));
        CHECK(f.aim({at(victim)}));
    };
    {   // Your own card: it comes back to you, so a counter.
        fixture f(deck, all);
        const int shepherd = f.field(0, "Dusk Shepherd");
        const int warden = f.field(0, "Hearth Warden");
        const int forest = f.field(0, "Forest");
        f.to_attack(0);
        CHECK(f.attack(0, {shepherd}));
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(shepherd)}}}), name, "another permanent");
        report(!apply_game_action(f.b, {0, trigger_action{0, {at(forest)}}}), name, "nonland");
        CHECK(f.aim({at(warden)}));
        report(f.exiled("Hearth Warden") == 1 && f.b.delayed_triggers.size() == 1, name, "exiled until the end step");
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(0, "Hearth Warden") == 1 && f.b.exile.empty(), name, "returned at the next end step");
        report(f.counters(shepherd, "+1/+1") == 1, name, "it entered under your control: a counter");
        report(f.b.players[0].life == 23, name, "and its enters trigger");
    }
    {   // An opponent's card returns to them: no counter.
        fixture f(deck, all);
        const int shepherd = f.field(0, "Dusk Shepherd");
        const int bear = f.field(1, "Grizzly Bear");
        attack_exiling(f, shepherd, bear);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(1, "Grizzly Bear") == 1 && f.counters(shepherd, "+1/+1") == 0, name,
               "under its owner's control, so no counter");
    }
    {   // A card you control but don't own returns to its owner.
        fixture f(deck, all);
        const int shepherd = f.field(0, "Dusk Shepherd");
        const int bear = f.field(1, "Grizzly Bear");
        CHECK(engine_detail::change_control(f.b, bear, 0));
        attack_exiling(f, shepherd, bear);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(1, "Grizzly Bear") == 1 && f.count(0, "Grizzly Bear") == 0 &&
                   f.counters(shepherd, "+1/+1") == 0, name, "a stolen creature goes home: no counter");
    }
    {   // A card you own that an opponent controlled comes back to you.
        fixture f(deck, all);
        const int shepherd = f.field(0, "Dusk Shepherd");
        const int bear = f.field(0, "Grizzly Bear");
        CHECK(engine_detail::change_control(f.b, bear, 1));
        attack_exiling(f, shepherd, bear);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(0, "Grizzly Bear") == 1 && f.counters(shepherd, "+1/+1") == 1, name,
               "your card from their side: a counter");
    }
    {   // No target: nothing is set up.
        fixture f(deck, all);
        const int shepherd = f.field(0, "Dusk Shepherd");
        f.to_attack(0);
        CHECK(f.attack(0, {shepherd}));
        CHECK(f.aim({}));
        report(f.b.delayed_triggers.empty(), name, "no target, no delayed trigger");
    }
    {   // A token never returns.
        fixture f(deck, all);
        const int shepherd = f.field(0, "Dusk Shepherd");
        const int squire = engine_detail::create_tokens(f.b, 0, card_ref{f.get("Squire")}, 1).front();
        attack_exiling(f, shepherd, squire);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(0, "Squire") == 0 && f.counters(shepherd, "+1/+1") == 0, name, "a token doesn't return: no counter");
    }
    {   // The card left exile first: nothing returns, no counter.
        fixture f(deck, all);
        const int shepherd = f.field(0, "Dusk Shepherd");
        const int warden = f.field(0, "Hearth Warden");
        attack_exiling(f, shepherd, warden);
        CHECK(engine_detail::move_card(f.b, f.b.exile.front().id, {zone::graveyard}).has_value());
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(0, "Hearth Warden") == 0 && f.counters(shepherd, "+1/+1") == 0, name,
               "a card that left exile isn't returned");
    }
    {   // The Shepherd is gone: the card still returns.
        fixture f(deck, all);
        const int shepherd = f.field(0, "Dusk Shepherd");
        const int warden = f.field(0, "Hearth Warden");
        attack_exiling(f, shepherd, warden);
        advance_to(f.b, turn_step::end_combat);
        f.destroy(shepherd);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b);
        report(f.count(0, "Hearth Warden") == 1, name, "the card returns without the Shepherd");
    }
}

void test_domain(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "domain";
    {
        fixture f(deck, all);
        report(engine_detail::domain_count(f.b, 0) == 0, name, "no lands, no types");
        f.field(0, "Forest");
        f.field(0, "Forest");
        f.field(0, "Mountain");
        f.field(1, "Sablemere Hollow");
        report(engine_detail::domain_count(f.b, 0) == 2 && engine_detail::domain_count(f.b, 1) == 1, name,
               "each basic land type among lands you control, once");
        f.field(0, "Tidewater Flat");
        report(engine_detail::domain_count(f.b, 0) == 4, name, "a land with two types counts for both");
        f.field(0, "Mirefield Shrine");
        report(engine_detail::domain_count(f.b, 0) == 5 && engine_detail::domain_count(f.b, 2) == 0, name,
               "types a land gains count");
    }
    {   // Cost reduction: {5}{U} less {1} for each type.
        fixture f(deck, all);
        report(f.start(0, "Fivefold Seal", pool_of(0, 1, 0, 0, 0, 4)) == 0, name, "no types: the full cost");
        f.b.players[0].hand.clear();
        report(f.cast("Fivefold Seal", pool_of(0, 1, 0, 0, 0, 5)) && f.b.players[0].mana.total() == 0, name, "{5}{U}");
    }
    {
        fixture f(deck, all);
        f.field(0, "Forest");
        f.field(0, "Mountain");
        f.field(1, "Sablemere Hollow");
        report(f.start(0, "Fivefold Seal", pool_of(0, 1, 0, 0, 0, 2)) == 0, name, "two types: {3}{U}, not less");
        f.b.players[0].hand.clear();
        report(f.cast("Fivefold Seal", pool_of(0, 1, 0, 0, 0, 4)) && f.b.players[0].mana.total() == 1, name,
               "two types: {1} less for each");
    }
    {   // Five types: only the colored mana is left; a tax is paid first.
        fixture f(deck, all);
        for (const char* land : {"Forest", "Mountain", "Sablemere Hollow", "Tidewater Flat"}) f.field(0, land);
        report(f.start(0, "Fivefold Seal", pool_of(0, 0, 0, 0, 0, 3)) == 0, name, "the colored mana is never reduced");
        f.b.players[0].hand.clear();
        report(f.cast("Fivefold Seal", pool_of(0, 1, 0, 0, 0, 0)), name, "five types: {U}");
        f.field(1, "Tax Warden");
        report(f.start(0, "Fivefold Seal", pool_of(0, 1, 0, 0, 0, 0)) == 0, name, "an increase applies first");
        f.b.players[0].hand.clear();
        report(f.cast("Fivefold Seal", pool_of(0, 1, 0, 0, 0, 1)), name, "{6}{U} less five");
        // A reduction larger than the generic cost leaves none, never less.
        card cheap = f.get("Fivefold Seal");
        cheap.cost = parse_mana_cost("{1}{U}");
        const int index = put_in_hand(f.b, 0, cheap);
        f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
        engine_detail::grant_priority(f.b, 0);
        report(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[index].id, {}, {}}}), name,
               "{1}{U} (with the tax, {2}{U}) less five is {U}");
    }
    {   // Power and toughness.
        fixture f(deck, all);
        const int forest = f.field(0, "Forest");
        f.field(0, "Mountain");
        f.field(1, "Sablemere Hollow");
        const int beast = f.field(0, "Landbound Beast");
        report(f.power(beast) == 2 && f.toughness(beast) == 2, name, "power and toughness are the number of types");
        f.field(0, "Tidewater Flat");
        report(f.power(beast) == 4 && f.toughness(beast) == 4, name, "they change with the lands");
        find_permanent(f.b, beast)->counters["+1/+1"] = 1;
        report(f.power(beast) == 5 && f.toughness(beast) == 5, name, "counters add to it");
        f.destroy(forest);
        report(f.power(beast) == 4 && f.toughness(beast) == 4, name, "a type lost");
        f.field(0, "Mirefield Shrine");
        report(f.power(beast) == 5 && f.toughness(beast) == 5, name, "a type gained from an effect");
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET target = 'opponent' WHERE card_id = 360", "become_monarch for an opponent"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 360", "become_monarch amount"},
        {"UPDATE card_triggers SET monarch = 'you_attacked' WHERE card_id = 363", "you_attacked on attacks"},
        {"UPDATE card_triggers SET player = 'you' WHERE card_id = 361", "you_attacked when you attack"},
        {"UPDATE card_triggers SET monarch = 'attacked' WHERE card_id = 361", "attacked on player_attacks"},
        {"UPDATE card_effects SET amount = 2 WHERE card_id = 361", "recipient_hand with an amount"},
        {"UPDATE card_effects SET action = 'gain_life' WHERE card_id = 361", "recipient_hand on gain_life"},
        {"UPDATE card_effects SET target = 'creature' WHERE card_id = 361", "recipient_hand on a creature"},
        {"UPDATE card_effects SET link = 'until_opponent_monarch', action = 'exile_chosen', target = 'opponent', "
         "amount = 1, target_filter = NULL WHERE card_id = 362", "until_opponent_monarch on exile_chosen"},
        {"UPDATE card_effects SET link = 'until_a_monarch' WHERE card_id = 362", "unknown link"},
        {"UPDATE card_effects SET target = 'permanent' WHERE card_id = 364 AND action = 'grant_trigger'",
         "grant_trigger with a chosen permanent target"},
        {"UPDATE card_effects SET target = 'previous_target' WHERE card_id = 365 AND action = 'grant_trigger'",
         "previous_target with no earlier target"},
        {"UPDATE card_triggers SET granted = 0 WHERE card_id = 365", "a spell's trigger that isn't granted"},
        {"UPDATE card_triggers SET once_per_batch = 1 WHERE card_id = 363", "once_per_batch on attacks"},
        {"UPDATE card_effects SET token_card_id = NULL WHERE card_id = 366 AND ability_index = 2",
         "create_linked_token without a token"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 366 AND ability_index = 2",
         "create_linked_token with a recipient"},
        {"UPDATE card_effects SET link = NULL WHERE card_id = 366 AND ability_index = 1",
         "create_linked_token without a linked exile"},
        {"UPDATE card_effects SET link = 'until_source_leaves' WHERE card_id = 366 AND ability_index = 1",
         "create_linked_token with another link"},
        {"UPDATE card_effects SET token_card_id = 367 WHERE card_id = 360", "token_card_id on another action"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 368", "exile_return amount"},
        {"UPDATE card_effects SET target = 'player', target_filter = NULL, target_optional = NULL WHERE card_id = 368",
         "exile_return on a player"},
        {"UPDATE card_effects SET then_delayed = 1 WHERE card_id = 368", "exile_return with a delayed trigger"},
        {"UPDATE card_effects SET condition = 'it_returned_to_you' WHERE card_id = 360",
         "it_returned_to_you outside delayed rows"},
        {"UPDATE card_effects SET position = 3 WHERE card_id = 369 AND action = 'return_it'",
         "it_returned_to_you before return_it"},
        {"UPDATE card_effects SET condition = NULL WHERE card_id = 369 AND action = 'put_counters'",
         "a delayed row that isn't about the object"},
        {"UPDATE card_static_abilities SET affects = NULL WHERE card_id = 370", "domain_cost_reduction for no object"},
        {"UPDATE card_static_abilities SET amount = 1 WHERE card_id = 370", "domain_cost_reduction amount"},
        {"UPDATE cards SET mana_cost = '{U}' WHERE id = 370", "domain_cost_reduction with no generic mana"},
        {"UPDATE card_static_abilities SET condition = 'delirium' WHERE card_id = 370",
         "domain_cost_reduction with a condition"},
        {"UPDATE card_static_abilities SET affects = NULL, filter = 'creature' WHERE card_id = 371",
         "stats_equal_domain for other creatures"},
        {"UPDATE card_static_abilities SET effect = 'stats_equal_domain' WHERE card_id = 370",
         "stats_equal_domain on a noncreature"},
    };
    expect_rejected_rows(cases, "monarch, linked exile and blink rows");
}
}

void run_monarch_blink_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "The monarch, linked exile and blink\n";
    test_monarch(deck, all);
    test_attacked_monarch(deck, all);
    test_until_opponent_monarch(deck, all);
    test_condition_monarch(deck, all);
    test_granted_object_trigger(deck, all);
    test_spell_granted_trigger(deck, all);
    test_linked_token(deck, all);
    test_exile_return(deck, all);
    test_returned_to_you(deck, all);
    test_domain(deck, all);
    test_rejected_rows();
}
