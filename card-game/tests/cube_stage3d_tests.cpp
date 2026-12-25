// Behaviour tests for the Stage 3 part 4 cube cards: Treasure, counter costs and stun, attacking
// tokens and battle cry, and "up to" targets.
#include "combat.h"
#include "continuous_effects.h"
#include "effects.h"
#include "game_actions.h"
#include "library_search.h"
#include "mana_abilities.h"
#include "optional_choice.h"
#include "zones.h"
#include "test_support.h"

const std::vector<std::string> cube_stage3d_cards_with_tests = {
    "Generous Plunderer", "Glen Elendra Guardian", "Cryogen Relic", "Wishclaw Talisman", "Staff of the Storyteller",
    "Hero of Bladehold", "Sanguine Evangelist", "Agent Bishop, Man in Black"};

namespace {
constexpr color_mask black = static_cast<color_mask>(card_color::black);
constexpr color_mask white = static_cast<color_mask>(card_color::white);

target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

struct fixture {
    Battle b;
    const std::vector<card>& all;
    fixture(const std::vector<card>& deck, const std::vector<card>& all_cards)
        : b(started_battle(deck)), all(all_cards) {
        advance_to(b, turn_step::main1);
        b.players[0].mana = b.players[1].mana = {};
    }
    card get(const std::string& name) const { return find_card(all, name); }
    int field(int player, const std::string& name) {
        return b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
    }
    bool cast(const std::string& name, const mana_pool& pool, std::vector<target> targets = {}, int player = 0) {
        const int index = put_in_hand(b, player, get(name));
        b.players[player].mana = pool;
        return apply_game_action(b, {player, play_action{b.players[player].hand[index].id, std::move(targets), {}}});
    }
    // Casts a permanent and resolves it and its triggers; returns its ID.
    int cast_permanent(const std::string& name, const mana_pool& pool) {
        if (!cast(name, pool)) return 0;
        resolve_pending(b);
        return first(0, name);
    }
    std::vector<const permanent*> named(int player, const std::string& name) const {
        std::vector<const permanent*> found;
        for (const auto& object : b.players[player].battlefield)
            if (object.source->card_name == name) found.push_back(&object);
        return found;
    }
    int count(int player, const std::string& name) const { return static_cast<int>(named(player, name).size()); }
    int first(int player, const std::string& name) const {
        const auto found = named(player, name);
        return found.empty() ? 0 : found.front()->id;
    }
    int counters(int id, const std::string& kind) {
        return find_permanent(b, id) ? find_permanent(b, id)->counter_count(kind) : -1;
    }
    bool activate(int id, int index, const mana_pool& pool, std::vector<target> targets = {}, int player = 0) {
        b.players[player].mana = pool;
        return apply_game_action(b, {player, activate_action{id, index, std::move(targets), {}}});
    }
    bool choose(int player, std::vector<target> targets) {
        return apply_game_action(b, {player, trigger_action{0, std::move(targets)}});
    }
    int index_of(int player, int id) const {
        const auto& objects = b.players[player].battlefield;
        for (std::size_t i = 0; i < objects.size(); ++i)
            if (objects[i].id == id) return static_cast<int>(i);
        return -1;
    }
    // On to player 0's next turn, at `step`, with both hands emptied so cleanup never waits.
    void next_turn(turn_step step) {
        set_hand(b, 0, {});
        advance_to(b, turn_step::end);
        advance_to(b, turn_step::main1);
        set_hand(b, 1, {});
        advance_to(b, turn_step::end);
        advance_to(b, step);
    }
};

void test_generous_plunderer(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Generous Plunderer";
    for (const bool accept : {true, false}) {
        fixture f(deck, all);
        const int plunderer = f.field(0, name);
        f.next_turn(turn_step::upkeep);
        report(f.b.active_player == 0 && f.b.priority.stack.size() == 1 && f.b.priority.stack[0].targets.empty(), name,
               "at the beginning of your upkeep, with no target yet");
        CHECK(pass_pair(f.b));
        const auto ask = optional_choice_for(f.b, 0);
        report(ask.has_value(), name, "you may create a Treasure");
        if (ask) CHECK(choose_optional(f.b, 0, ask->request_id, accept));
        if (accept) {   // "When you do, target opponent ...": a second trigger
            report(f.count(0, "Treasure") == 1 && f.count(1, "Treasure") == 0 && trigger_choice_player(f.b) == 0, name,
                   "when you do: a reflexive trigger");
            report(!f.choose(0, {{0, -1}}), name, "target opponent");
            report(f.choose(0, {{1, -1}}), name, "targets an opponent");
        }
        resolve_pending(f.b);
        if (!accept) {
            report(f.count(0, "Treasure") == 0 && f.count(1, "Treasure") == 0, name, "declined: no Treasures");
            continue;
        }
        const auto mine = f.named(0, "Treasure");
        const auto theirs = f.named(1, "Treasure");
        report(mine.size() == 1 && !mine[0]->tapped && mine[0]->source->token, name, "you create a Treasure");
        report(theirs.size() == 1 && theirs[0]->tapped, name, "when you do, the opponent creates a tapped Treasure");
        // Treasure: {T}, Sacrifice this artifact: Add one mana of any color.
        const int treasure = mine.empty() ? 0 : mine[0]->id;
        f.b.players[0].mana = {};
        report(activate_mana_ability(f.b, 0, treasure, 1, 3) && f.b.players[0].mana.red == 1 &&
               !find_permanent(f.b, treasure), name, "a Treasure makes one mana of any color");
        // Whenever it attacks: damage equal to the number of artifacts the defending player controls.
        f.field(1, "Sol Ring");
        f.field(1, "Grizzly Bear");   // not an artifact
        f.field(1, "Sol Ring");
        f.field(0, "Sol Ring");
        advance_to(f.b, turn_step::declare_attackers);
        const int life = f.b.players[1].life;
        report(declare_attackers(f.b, {f.index_of(0, plunderer)}), name, "attacks");
        resolve_pending(f.b);
        report(f.b.players[1].life == life - 3 && f.b.players[0].life == 20, name,
               "damage equal to the defending player's artifacts");
        const permanent* object = find_permanent(f.b, plunderer);
        report(object && current_has_keyword(f.b, *object, keyword::menace), name, "menace");
    }
}

// Fuzz seed 427: the opponent had protection from everything (The One Ring) as Generous Plunderer's
// upkeep trigger triggered. "Target opponent" then has no legal target, so the trigger is removed
// (rule 603.3d) rather than waiting for a target no one can choose.
void test_generous_plunderer_protected_opponent(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Generous Plunderer, opponent with protection";
    fixture f(deck, all);
    f.field(0, name.substr(0, name.find(',')));
    set_hand(f.b, 0, {});
    advance_to(f.b, turn_step::end);
    advance_to(f.b, turn_step::main1);
    set_hand(f.b, 1, {});
    advance_to(f.b, turn_step::end);
    f.b.players[1].protection_from_everything = true;   // until player 1's next turn
    const target_spec opponent{target_kind::target_opponent};
    report(!has_legal_targets(f.b, {opponent}, 0) && has_legal_targets(f.b, {opponent}, 1), name,
           "a protected opponent is no legal target");
    report(has_legal_targets(f.b, {target_spec{target_kind::player}}, 0), name,
           "target player: the unprotected player is still legal");
    advance_to(f.b, turn_step::upkeep);
    CHECK(f.b.active_player == 0 && pass_pair(f.b));
    if (const auto ask = optional_choice_for(f.b, 0)) CHECK(choose_optional(f.b, 0, ask->request_id, true));
    report(f.count(0, "Treasure") == 1 && trigger_choice_player(f.b) == -1 && f.b.priority.pending.empty() &&
           f.b.priority.stack.empty(), name, "the reflexive trigger is removed");
    report(!legal_game_actions(f.b).empty(), name, "the game goes on");
}

void test_glen_elendra_guardian(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Glen Elendra Guardian";
    fixture f(deck, all);
    const int guardian = f.cast_permanent(name, pool_of(0, 1, 0, 0, 0, 2));
    const permanent* object = find_permanent(f.b, guardian);
    report(object && f.counters(guardian, "-1/-1") == 1 && current_power(f.b, *object) == 2 &&
           current_toughness(f.b, *object) == 3, name, "enters with a -1/-1 counter: 2/3");
    report(object && current_has_keyword(f.b, *object, keyword::flying) &&
           current_has_keyword(f.b, *object, keyword::flash), name, "flash, flying");
    // {1}{U}, Remove a counter: Counter target noncreature spell. Its controller draws a card.
    report(f.cast("Sol Ring", pool_of(0, 0, 0, 0, 0, 1)), name, "a noncreature spell");
    target spell;
    spell.stack_id = f.b.priority.stack.back().id;
    report(!f.activate(guardian, 1, pool_of(0, 0, 0, 0, 0, 2), {spell}), name, "costs {1}{U}");
    const auto hand = f.b.players[0].hand.size();
    report(f.activate(guardian, 1, pool_of(0, 1, 0, 0, 0, 1), {spell}) && f.counters(guardian, "-1/-1") == 0 &&
           current_power(f.b, *find_permanent(f.b, guardian)) == 3, name, "removing the counter makes it a 3/4");
    resolve_pending(f.b);
    report(f.count(0, "Sol Ring") == 0 && f.b.players[0].graveyard.size() == 1 &&
           f.b.players[0].hand.size() == hand + 1, name, "counters it; its controller draws");
    // No counters left: no more activations.
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {{1, -1}}), name, "another spell");
    spell.stack_id = f.b.priority.stack.back().id;
    report(!f.activate(guardian, 1, pool_of(0, 1, 0, 0, 0, 1), {spell}), name, "needs a counter to remove");
    resolve_pending(f.b);
    // Noncreature only; any kind of counter will do.
    find_permanent(f.b, guardian)->counters["+1/+1"] = 1;
    f.cast("Grizzly Bear", pool_of(0, 0, 0, 0, 1, 1));
    spell.stack_id = f.b.priority.stack.back().id;
    report(!f.activate(guardian, 1, pool_of(0, 1, 0, 0, 0, 1), {spell}), name, "noncreature spells only");
    resolve_pending(f.b);
    f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {{1, -1}});
    spell.stack_id = f.b.priority.stack.back().id;
    report(f.activate(guardian, 1, pool_of(0, 1, 0, 0, 0, 1), {spell}) && f.counters(guardian, "+1/+1") == 0,
           name, "a +1/+1 counter pays too");
    resolve_pending(f.b);
    // An opponent's spell: its controller, the opponent, draws.
    find_permanent(f.b, guardian)->counters["+1/+1"] = 1;
    f.b.players[1].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(pass_priority(f.b, 0) && priority_player(f.b) == 1 &&
           f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {{0, -1}}, 1) && pass_priority(f.b, 1) &&
           priority_player(f.b) == 0, name, "the opponent casts a spell");
    spell.stack_id = f.b.priority.stack.back().id;
    const auto mine = f.b.players[0].hand.size();
    const auto theirs = f.b.players[1].hand.size();
    report(f.activate(guardian, 1, pool_of(0, 1, 0, 0, 0, 1), {spell}), name, "counters the opponent's spell");
    resolve_pending(f.b);
    report(f.b.players[1].hand.size() == theirs + 1 && f.b.players[0].hand.size() == mine &&
           f.b.players[0].life == 20, name, "its controller draws, not you");
}

void test_cryogen_relic(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Cryogen Relic";
    fixture f(deck, all);
    const auto hand = f.b.players[0].hand.size();
    const int relic = f.cast_permanent(name, pool_of(0, 1, 0, 0, 0, 1));
    report(relic && f.b.players[0].hand.size() == hand + 1, name, "enters: draw a card");
    const int tapped = f.field(1, "Grizzly Bear");
    const int untapped = f.field(1, "Grizzly Bear");
    find_permanent(f.b, tapped)->tapped = true;
    report(!f.activate(relic, 1, pool_of(0, 1, 0, 0, 0, 1), {at(untapped)}), name, "target tapped creature");
    report(!f.activate(relic, 1, pool_of(0, 0, 0, 0, 0, 2), {at(tapped)}), name, "costs {1}{U}");
    report(f.activate(relic, 1, pool_of(0, 1, 0, 0, 0, 1), {at(tapped)}) && !find_permanent(f.b, relic), name,
           "sacrifice it");
    resolve_pending(f.b);
    report(f.counters(tapped, "stun") == 1 && f.b.players[0].hand.size() == hand + 2, name,
           "a stun counter; leaving draws a card");
    // Up to one: no target is fine.
    fixture g(deck, all);
    const int other = g.cast_permanent(name, pool_of(0, 1, 0, 0, 0, 1));
    const auto before = g.b.players[0].hand.size();
    report(g.activate(other, 1, pool_of(0, 1, 0, 0, 0, 1), {{}}), name, "up to one target");
    resolve_pending(g.b);
    report(g.b.players[0].hand.size() == before + 1, name, "still draws when it leaves");
    // The stunned creature doesn't untap in its controller's next untap step.
    advance_to(f.b, turn_step::end);
    set_hand(f.b, 0, {});
    advance_to(f.b, turn_step::main1);
    report(f.b.active_player == 1 && find_permanent(f.b, tapped)->tapped && f.counters(tapped, "stun") == 0, name,
           "stun: stays tapped once");
}

void test_wishclaw_talisman(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Wishclaw Talisman";
    fixture f(deck, all);
    const int talisman = f.cast_permanent(name, pool_of(0, 0, 1, 0, 0, 1));
    report(talisman && f.counters(talisman, "wish") == 3, name, "enters with three wish counters");
    report(!f.activate(talisman, 1, {}), name, "costs {1}");
    const auto hand = f.b.players[0].hand.size();
    report(f.activate(talisman, 1, pool_of(0, 0, 0, 0, 0, 1)) && f.counters(talisman, "wish") == 2 &&
           find_permanent(f.b, talisman)->tapped, name, "{1}, {T}, remove a wish counter");
    resolve_pending(f.b);
    const auto view = library_search_for(f.b, 0);
    report(view && view->options.size() == f.b.players[0].library.size(), name, "search for any card");
    if (view) CHECK(choose_library_card(f.b, 0, view->request_id, view->options.front().object_id));
    resolve_pending(f.b);
    const permanent* object = find_permanent(f.b, talisman);
    report(f.b.players[0].hand.size() == hand + 1 && object && object->controller == 1 && f.count(1, name) == 1,
           name, "into your hand; an opponent gains control of it");
    // The new controller can activate it only during their turn.
    f.next_turn(turn_step::main1);
    report(f.b.active_player == 0 && !find_permanent(f.b, talisman)->tapped, name, "it untapped for its controller");
    f.b.players[1].mana = pool_of(0, 0, 0, 0, 0, 1);
    report(f.cast("Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {{1, -1}}) && pass_priority(f.b, 0) &&
           priority_player(f.b) == 1 && !f.activate(talisman, 1, pool_of(0, 0, 0, 0, 0, 1), {}, 1),
           name, "activate only during your turn");
    resolve_pending(f.b);
    report(f.counters(talisman, "wish") == 2, name, "no counter removed");
}

void test_staff_of_the_storyteller(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Staff of the Storyteller";
    fixture f(deck, all);
    const int staff = f.cast_permanent(name, pool_of(1, 0, 0, 0, 0, 1));
    const auto spirits = f.named(0, "Spirit");
    report(staff && spirits.size() == 1 && current_has_keyword(f.b, *spirits[0], keyword::flying) &&
           current_characteristics(f.b, *spirits[0]).colors == white, name, "enters: a 1/1 white Spirit with flying");
    report(f.counters(staff, "story") == 1, name, "creating a creature token: a story counter");
    // Several at once count once; noncreature tokens and an opponent's tokens don't count.
    engine_detail::create_tokens(f.b, 0, card_ref(f.get("Spirit")), 2);
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.counters(staff, "story") == 2, name, "one or more creature tokens");
    engine_detail::create_tokens(f.b, 0, card_ref(f.get("Clue")), 1);
    engine_detail::create_tokens(f.b, 1, card_ref(f.get("Spirit")), 1);
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.counters(staff, "story") == 2, name, "your creature tokens only");
    // {W}, {T}, Remove a story counter: Draw a card.
    const auto hand = f.b.players[0].hand.size();
    report(!f.activate(staff, 1, pool_of(0, 0, 0, 0, 0, 1)), name, "costs {W}");
    report(f.activate(staff, 1, pool_of(1, 0, 0, 0, 0, 0)) && f.counters(staff, "story") == 1, name,
           "removes a story counter");
    resolve_pending(f.b);
    report(f.b.players[0].hand.size() == hand + 1, name, "draws a card");
    find_permanent(f.b, staff)->tapped = false;
    find_permanent(f.b, staff)->counters.clear();
    report(!f.activate(staff, 1, pool_of(1, 0, 0, 0, 0, 0)), name, "needs a story counter");
}

void test_hero_of_bladehold(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Hero of Bladehold";
    fixture f(deck, all);
    const int hero = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    advance_to(f.b, turn_step::declare_attackers);
    report(declare_attackers(f.b, {f.index_of(0, hero), f.index_of(0, bear)}), name, "attacks");
    resolve_pending(f.b);
    const auto soldiers = f.named(0, "White Soldier");
    bool ready = soldiers.size() == 2;
    for (const auto* soldier : soldiers)
        ready = ready && soldier->tapped && soldier->attacking &&
                current_characteristics(f.b, *soldier).colors == white;
    report(ready, name, "two 1/1 white Soldier tokens, tapped and attacking");
    report(current_power(f.b, *find_permanent(f.b, bear)) == 3 && current_power(f.b, *find_permanent(f.b, hero)) == 3,
           name, "battle cry: each other attacking creature gets +1/+0");
    int soldier_power = 0;
    for (const auto* soldier : soldiers) soldier_power += current_power(f.b, *soldier);
    report(soldier_power == 2 || soldier_power == 4, name, "the tokens get +1/+0 if battle cry resolves last");
    const int life = f.b.players[1].life;
    pass_pair(f.b);
    CHECK(declare_blockers(f.b, {}));
    advance_to(f.b, turn_step::end_combat);
    report(f.b.players[1].life == life - 3 - 3 - soldier_power, name, "the tokens deal combat damage");
}

void test_sanguine_evangelist(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Sanguine Evangelist";
    fixture f(deck, all);
    const int evangelist = f.cast_permanent(name, pool_of(1, 0, 0, 0, 0, 2));
    const auto bats = f.named(0, "Bat");
    report(evangelist && bats.size() == 1 && current_has_keyword(f.b, *bats[0], keyword::flying) &&
           current_characteristics(f.b, *bats[0]).colors == black, name, "enters: a 1/1 black Bat with flying");
    const int bear = f.field(0, "Grizzly Bear");
    find_permanent(f.b, evangelist)->summoning_sick = false;   // as on a later turn
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(declare_attackers(f.b, {f.index_of(0, evangelist), f.index_of(0, bear)}));
    resolve_pending(f.b);
    report(current_power(f.b, *find_permanent(f.b, bear)) == 3 &&
           current_power(f.b, *find_permanent(f.b, evangelist)) == 2, name, "battle cry");
    engine_detail::move_battlefield_to_graveyard(f.b, {evangelist});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.count(0, "Bat") == 2, name, "dies: another Bat");
    // Leaving another way isn't dying.
    fixture g(deck, all);
    const int other = g.field(0, name);
    engine_detail::move_card(g.b, other, {zone::exile});
    engine_detail::grant_priority(g.b, 0);
    resolve_pending(g.b);
    report(g.count(0, "Bat") == 0, name, "only when it dies");
}

void test_agent_bishop(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "Agent Bishop, Man in Black";
    fixture f(deck, all);
    const int bishop = f.field(0, name);
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    report(current_power(f.b, *find_permanent(f.b, bishop)) == 1, name, "a 1/2");
    advance_to(f.b, turn_step::begin_combat);
    report(trigger_choice_player(f.b) == 0, name, "at the beginning of combat on your turn");
    report(!f.choose(0, {at(bear), at(bear)}), name, "two different creatures");
    report(f.choose(0, {at(bear), at(theirs)}), name, "any creatures");
    resolve_pending(f.b);
    report(f.counters(bear, "+1/+1") == 1 && f.counters(theirs, "+1/+1") == 1 && f.counters(bishop, "+1/+1") == 0,
           name, "a +1/+1 counter on each");
    set_hand(f.b, 0, {});
    advance_to(f.b, turn_step::end);
    advance_to(f.b, turn_step::begin_combat);
    report(f.b.active_player == 1 && trigger_choice_player(f.b) == -1, name, "not on an opponent's turn");
    set_hand(f.b, 1, {});
    advance_to(f.b, turn_step::end);
    advance_to(f.b, turn_step::begin_combat);
    report(f.b.active_player == 0 && f.choose(0, {at(bishop), {}}), name, "up to two: one");
    resolve_pending(f.b);
    report(f.counters(bishop, "+1/+1") == 1 && f.counters(bear, "+1/+1") == 1, name, "only the one chosen");
    f.next_turn(turn_step::begin_combat);
    report(f.choose(0, {{}, {}}), name, "up to two: none");
    resolve_pending(f.b);
    report(f.counters(bishop, "+1/+1") == 1 && f.counters(bear, "+1/+1") == 1, name, "nothing changes");
}
}

void run_cube_stage3d_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 3 Treasure, counter costs, attacking tokens, up-to targets\n";
    test_generous_plunderer(deck, all);
    test_generous_plunderer_protected_opponent(deck, all);
    test_glen_elendra_guardian(deck, all);
    test_cryogen_relic(deck, all);
    test_wishclaw_talisman(deck, all);
    test_staff_of_the_storyteller(deck, all);
    test_hero_of_bladehold(deck, all);
    test_sanguine_evangelist(deck, all);
    test_agent_bishop(deck, all);
}
