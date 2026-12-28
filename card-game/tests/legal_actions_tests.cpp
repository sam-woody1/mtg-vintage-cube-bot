// Engine tests for legal_game_actions and the action text format: each decision kind lists its
// actions, every listed action is legal, and applying any of them leaves a consistent game.
// Also regressions for engine bugs the random-play fuzzer (tools/fuzz_games.cpp) found.
// Fixture cards only.
#include "casting_permissions.h"
#include "damage.h"
#include "event_choice.h"
#include "game_actions.h"
#include "test_support.h"
#include "zones.h"

#include <algorithm>
#include <map>
#include <set>
#include <string>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}

template <class T>
int count_of(const std::vector<game_action>& actions) {
    return static_cast<int>(std::count_if(actions.begin(), actions.end(), [](const game_action& each) {
        return std::holds_alternative<T>(each.payload);
    }));
}

template <class T, class Pred>
int count_if_of(const std::vector<game_action>& actions, Pred pred) {
    return static_cast<int>(std::count_if(actions.begin(), actions.end(), [&](const game_action& each) {
        const auto* payload = std::get_if<T>(&each.payload);
        return payload && pred(*payload);
    }));
}

// Each physical card (card_identity::id) and where it is counted, tokens left out.
std::map<int, int> card_places(const Battle& b) {
    std::map<int, int> places;
    const auto add = [&](const card_instance& each) {
        if (!each.source->token) ++places[each.identity.id];
    };
    for (const auto& p : b.players) {
        for (const auto& each : p.library) add(each);
        for (const auto& each : p.hand) add(each);
        for (const auto& each : p.graveyard) add(each);
        for (const auto& each : p.battlefield) add(each);
    }
    for (const auto& each : b.exile) add(each);
    for (const auto& entry : b.priority.stack)
        if (entry.physical_card) ++places[entry.physical_card->id];
    return places;
}

// The cards are all still in exactly one place, and the game can go on.
bool consistent(const Battle& b, const std::map<int, int>& before) {
    const auto after = card_places(b);
    for (const auto& [id, count] : before)
        if (count == 1 && (!after.count(id) || after.at(id) != 1)) return false;
    return current_decision(b).kind == decision_kind::finished || !legal_game_actions(b).empty();
}

// Checks the listing for the current decision; returns it.
std::vector<game_action> check_listing(const Battle& b, decision_kind kind, const std::string& what) {
    const auto decision = current_decision(b);
    report(decision.kind == kind, what, "the expected decision");
    const auto actions = legal_game_actions(b);
    report(!actions.empty(), what, "some actions are listed");
    const auto places = card_places(b);
    bool legal = true, applied = true, kept = true, text = true, chooser = true;
    for (const auto& action : actions) {
        chooser = chooser && action.player == decision.player;
        legal = legal && is_legal_game_action(b, action);
        Battle copy = b;
        if (!apply_game_action(copy, action)) applied = false;
        else kept = kept && consistent(copy, places);
        const auto line = format_game_action(action);
        const auto parsed = parse_game_action(line);
        text = text && parsed && format_game_action(*parsed) == line;
    }
    report(chooser, what, "every action is the deciding player's");
    report(legal, what, "every action is legal");
    report(applied, what, "every action applies");
    report(kept, what, "every action leaves a consistent game");
    report(text, what, "every action round-trips as text");
    std::vector<std::string> lines;
    for (const auto& action : actions) lines.push_back(format_game_action(action));
    std::sort(lines.begin(), lines.end());
    report(std::adjacent_find(lines.begin(), lines.end()) == lines.end(), what, "no action twice");
    // Listing is deterministic and changes nothing; the other player has nothing to do.
    const auto again = legal_game_actions(b);
    bool same = again.size() == actions.size();
    for (std::size_t i = 0; same && i < actions.size(); ++i)
        same = format_game_action(again[i]) == format_game_action(actions[i]);
    report(same, what, "the same list twice");
    if (decision.player >= 0) report(legal_game_actions(b, 1 - decision.player).empty(), what, "nothing for the other player");
    return actions;
}

struct fixture : game_fixture {
    using game_fixture::game_fixture;
    // Player `who` gets priority with this hand and pool.
    void ready(int who, const std::vector<std::string>& hand, const mana_pool& pool) {
        std::vector<card> cards;
        for (const auto& name : hand) cards.push_back(get(name));
        set_hand(b, who, cards);
        b.players[who].mana = pool;
        engine_detail::grant_priority(b, who);
    }
    int hand_id(int who, const std::string& name) const {
        for (const auto& each : b.players[who].hand)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    // Plays the first listed action that matches.
    template <class T, class Pred>
    bool take(Pred pred) {
        for (const auto& action : legal_game_actions(b))
            if (const auto* payload = std::get_if<T>(&action.payload); payload && pred(*payload))
                return apply_game_action(b, action);
        return false;
    }
};

void test_opening_hand_and_advance(const std::vector<card>& deck) {
    std::cout << "legal actions: opening hand, advance\n";
    Battle b;
    start_battle(b, deck, deck, 7);
    auto actions = check_listing(b, decision_kind::opening_hand, "opening hand");
    CHECK(actions.size() == 2 && count_of<keep_action>(actions) == 1 && count_of<mulligan_action>(actions) == 1);
    CHECK(apply_game_action(b, {0, mulligan_action{}}));
    CHECK(current_decision(b).player == 1 && apply_game_action(b, {1, keep_action{}}));   // in rounds (rule 103.5)
    // After a mulligan: mulligan again, or put one of the seven cards on the bottom (keeping
    // needs the bottom first).
    actions = check_listing(b, decision_kind::opening_hand, "after a mulligan");
    CHECK(count_of<keep_action>(actions) == 0 && count_of<mulligan_action>(actions) == 1 &&
          count_of<bottom_action>(actions) == 7);
    CHECK(apply_game_action(b, actions.back()));
    actions = check_listing(b, decision_kind::opening_hand, "after the bottom");
    CHECK(actions.size() == 1 && count_of<keep_action>(actions) == 1);
    CHECK(apply_game_action(b, actions.front()));
    // The untap step goes on by itself: the automatic advance, for no player.
    actions = check_listing(b, decision_kind::advance, "untap");
    CHECK(actions.size() == 1 && actions.front().player == -1 && count_of<advance_action>(actions) == 1);
    CHECK(legal_game_actions(b, 0).empty() && legal_game_actions(b, -1).size() == 1);
}

void test_priority(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: priority\n";
    fixture f(deck, all);
    f.b.players[0].battlefield.clear();
    f.b.players[1].battlefield.clear();
    f.field(0, "Forest");
    f.field(0, "Forest");
    f.ready(0, {"Forest", "Grizzly Bear", "Hardlight Lance"}, {});
    // No mana: pass, the land, and each Forest's mana ability.
    auto actions = check_listing(f.b, decision_kind::priority, "empty pool");
    CHECK(actions.size() == 4 && count_of<pass_action>(actions) == 1 && count_of<play_action>(actions) == 1 &&
          count_of<mana_action>(actions) == 2);
    // With {R}{G}: the Bear, and Hardlight Lance at each player (any target; no creature is out).
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 1, 0);
    actions = check_listing(f.b, decision_kind::priority, "with mana");
    const int bear = f.hand_id(0, "Grizzly Bear"), lance = f.hand_id(0, "Hardlight Lance");
    CHECK(count_if_of<play_action>(actions, [&](const play_action& a) { return a.object_id == bear; }) == 1);
    CHECK(count_if_of<play_action>(actions, [&](const play_action& a) { return a.object_id == lance; }) == 2);
    // Once the land is played, it is gone from the list (one land a turn).
    CHECK(f.take<play_action>([&](const play_action& a) { return a.object_id == f.hand_id(0, "Forest"); }));
    actions = check_listing(f.b, decision_kind::priority, "after the land");
    CHECK(count_if_of<play_action>(actions, [&](const play_action& a) { return a.object_id == lance; }) == 2);
    CHECK(count_if_of<play_action>(actions, [&](const play_action& a) { return a.object_id == f.hand_id(0, "Forest"); }) == 0);
    // The opponent may only pass or make mana while a spell waits.
    CHECK(f.take<play_action>([&](const play_action& a) { return a.object_id == bear; }));
    actions = check_listing(f.b, decision_kind::priority, "with a spell on the stack");
    CHECK(actions.front().player == 0 && count_of<play_action>(actions) == 0);
}

void test_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: X, modes, kicker, alternative costs, abilities\n";
    {   // X: Charged Golem {X}{X} with four mana is X = 0, 1 or 2.
        fixture f(deck, all);
        f.ready(0, {"Charged Golem"}, pool_of(0, 0, 0, 0, 0, 4));
        const auto actions = check_listing(f.b, decision_kind::priority, "X spell");
        std::vector<int> xs;
        for (const auto& each : actions)
            if (const auto* play = std::get_if<play_action>(&each.payload)) xs.push_back(play->choice.x);
        std::sort(xs.begin(), xs.end());
        CHECK((xs == std::vector<int>{0, 1, 2}));
    }
    {   // Modes: Split Decision's first mode needs a creature; its second a target too.
        fixture f(deck, all);
        f.b.players[0].battlefield.clear();
        f.b.players[1].battlefield.clear();
        f.field(1, "Grizzly Bear");
        f.field(1, "Ruin Ledger");
        f.ready(0, {"Split Decision"}, pool_of(0, 0, 0, 2, 0, 0));
        const auto actions = check_listing(f.b, decision_kind::priority, "modal spell");
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) { return a.choice.modes == std::vector<int>{1}; }) == 1);
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) { return a.choice.modes == std::vector<int>{2}; }) == 1);
    }
    {   // Kicker: Kindled Spark with and without its kicker.
        fixture f(deck, all);
        f.ready(0, {"Kindled Spark"}, pool_of(0, 0, 0, 3, 0, 0));
        const auto actions = check_listing(f.b, decision_kind::priority, "kicker");
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) { return a.choice.kicked; }) > 0);
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) { return !a.choice.kicked; }) > 0);
    }
    {   // An alternative cost: Quick Ember for 2 life on its controller's turn, with no mana.
        fixture f(deck, all);
        f.ready(0, {"Quick Ember"}, {});
        const auto actions = check_listing(f.b, decision_kind::priority, "alternative cost");
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) { return a.choice.option != 0; }) > 0);
    }
    {   // Activated abilities: Swelling Brute's pump, a loyalty ability, crew, a graveyard card and
        // a prepared permanent's spell.
        fixture f(deck, all);
        const int brute = f.field(0, "Swelling Brute");
        const int tactician = f.field(0, "Ashen Tactician");
        find_permanent(f.b, tactician)->counters["loyalty"] = 3;
        const int cart = f.field(0, "Rattlecart");
        f.field(0, "Tusked Charger");
        const int scholar = f.field(0, "Vigil Scholar");
        engine_detail::become_prepared(*find_permanent(f.b, scholar));
        const int echo = add_to_graveyard(f.b, 0, f.get("Emberline Echo"));
        f.ready(0, {}, pool_of(0, 0, 0, 4, 0, 0));
        const auto actions = check_listing(f.b, decision_kind::priority, "abilities");
        const auto from = [&](int id) {
            return count_if_of<activate_action>(actions, [&](const activate_action& a) { return a.object_id == id; });
        };
        // Ashen Tactician: +1; 0 at up to one of three creatures (4); -2 at a creature (3); -X
        // for X = 0..3 at any of six targets (two players, three creatures, itself: 24).
        CHECK(from(brute) == 1 && from(tactician) == 32 && from(cart) >= 1);
        CHECK(count_if_of<activate_action>(actions, [&](const activate_action& a) {
            return a.object_id == cart && !a.payment.choice.tap_ids.empty();
        }) == from(cart));
        CHECK(count_if_of<graveyard_cast_action>(actions, [&](const graveyard_cast_action& a) { return a.object_id == echo; }) > 0);
        CHECK(count_if_of<prepared_cast_action>(actions, [&](const prepared_cast_action& a) { return a.object_id == scholar; }) > 0);
        // A loyalty ability once a turn: after one, the others are gone from the list.
        CHECK(f.take<activate_action>([&](const activate_action& a) { return a.object_id == tactician; }));
        f.b.players[1 - priority_player(f.b)].mana = {};
        resolve_pending(f.b);
        engine_detail::grant_priority(f.b, 0);
        const auto after = check_listing(f.b, decision_kind::priority, "after a loyalty ability");
        CHECK(count_if_of<activate_action>(after, [&](const activate_action& a) { return a.object_id == tactician; }) == 0);
    }
}

void test_combat(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: attackers, blockers, combat damage\n";
    fixture f(deck, all);
    f.b.players[0].battlefield.clear();
    f.b.players[1].battlefield.clear();
    const int charger = f.field(0, "Tusked Charger");
    f.field(0, "Grizzly Bear");
    const int walker = f.field(1, "Ashen Tactician");
    find_permanent(f.b, walker)->counters["loyalty"] = 3;
    f.field(1, "Grizzly Bear");
    f.field(1, "Mire Adder");
    advance_to(f.b, turn_step::declare_attackers);
    // Two possible attackers: each stays, attacks the player or attacks the planeswalker (3 x 3).
    auto actions = check_listing(f.b, decision_kind::attackers, "attackers");
    CHECK(actions.size() == 9 && count_if_of<attack_action>(actions, [](const attack_action& a) {
        return !a.planeswalker_ids.empty();
    }) == 5);
    CHECK(count_if_of<attack_action>(actions, [&](const attack_action& a) {   // one at each (rule 508.1b)
        return a.planeswalker_ids.size() == 2 && a.planeswalker_ids[0] != a.planeswalker_ids[1];
    }) == 2);
    CHECK(apply_game_action(f.b, {0, attack_action{{charger}}}));
    CHECK(pass_pair(f.b));
    // Two untapped creatures, one attacker: each blocks it or not.
    actions = check_listing(f.b, decision_kind::blockers, "blockers");
    CHECK(actions.size() == 4);
    CHECK(f.take<block_action>([](const block_action& a) { return a.blocks.size() == 2; }));
    CHECK(pass_pair(f.b));
    // Trample over two blockers: every split between them, and to the player only what is left once
    // each has lethal damage.
    actions = check_listing(f.b, decision_kind::combat_damage, "combat damage");
    CHECK(actions.size() == 9 && count_if_of<damage_action>(actions, [](const damage_action& a) {   // 5 over 2 and 1
        return a.assignments.size() == 1 && a.assignments[0].to_defender > 0;
    }) == 3);
}

void test_cleanup_discard(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: cleanup discard\n";
    fixture f(deck, all);
    std::vector<card> nine(9, f.get("Grizzly Bear"));
    advance_to(f.b, turn_step::end);
    set_hand(f.b, 0, nine);
    advance_to(f.b, turn_step::cleanup);
    const auto actions = check_listing(f.b, decision_kind::discard, "discard to seven");
    CHECK(actions.size() == 36);   // two of nine
}

void test_resolution_choices(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: triggers and resolution choices\n";
    {   // A triggered ability's targets: Ember Whelp deals 2 damage to any target.
        fixture f(deck, all);
        f.b.players[1].battlefield.clear();
        f.ready(0, {"Ember Whelp"}, pool_of(0, 0, 0, 3, 0, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        CHECK(pass_pair(f.b));
        const auto actions = check_listing(f.b, decision_kind::trigger, "trigger targets");
        CHECK(count_of<trigger_action>(actions) == static_cast<int>(2 + f.b.players[0].battlefield.size()));
    }
    {   // Searching: each card the search allows, or none.
        fixture f(deck, all);
        f.ready(0, {"Archive Delve"}, pool_of(0, 0, 2, 0, 0, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::library_search, "library search");
        CHECK(actions.size() == f.b.players[0].library.size());   // any card, but not none (rule 701.23d)
    }
    {   // Scry 2: both on top in either order, one on top (two ways), or both on the bottom.
        fixture f(deck, all);
        f.ready(0, {"Tidewatch Glance"}, pool_of(0, 1, 0, 0, 0, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::library_look, "scry");
        CHECK(actions.size() == 5);
    }
    {   // Arrange three: every order.
        fixture f(deck, all);
        f.ready(0, {"Shuffled Augury"}, pool_of(0, 1, 0, 0, 0, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::library_look, "arrange");
        CHECK(actions.size() == 6 || actions.size() == 12);   // twice if it may shuffle
    }
    {   // Discarding two of the hand.
        fixture f(deck, all);
        f.ready(0, {"Grim Rummage", "Grizzly Bear", "Forest"}, pool_of(0, 0, 0, 1, 0, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::hand_choice, "discard two");
        CHECK(actions.size() == 6);   // two of the four cards in hand
    }
    {   // "You may put a creature card from your hand onto the battlefield": none or the Bear.
        fixture f(deck, all);
        const int gate = f.field(0, "Ambush Gate");
        f.ready(0, {"Grizzly Bear", "Forest"}, pool_of(0, 0, 0, 1, 0, 0));
        CHECK(f.take<activate_action>([&](const activate_action& a) { return a.object_id == gate; }));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::hand_choice, "put from hand");
        CHECK(actions.size() == 2);
    }
    {   // "You may draw a card": yes or no.
        fixture f(deck, all);
        f.ready(0, {"Tidewatch Familiar"}, pool_of(0, 2, 0, 0, 0, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::optional_choice, "optional");
        CHECK(actions.size() == 2);
    }
    {   // The color of your choice (a Quiet Mandate that grants protection from it instead).
        fixture f(deck, all);
        card mandate = f.get("Quiet Mandate");
        auto change = *mandate.effects[0].continuous();
        change.shield.choose_color = true;
        mandate.effects[0].details = change;
        const int bear = f.field(0, "Grizzly Bear");
        set_hand(f.b, 0, {mandate});
        f.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
        engine_detail::grant_priority(f.b, 0);
        CHECK(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[0].id, {at(bear)}}}));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::color_choice, "color choice");
        CHECK(actions.size() == 5);
    }
    {   // Counter unless its controller pays {2}: pay (once the mana is there), decline, or make mana.
        fixture f(deck, all);
        f.b.players[0].battlefield.clear();
        f.field(0, "Forest");
        f.field(0, "Forest");
        f.ready(0, {"Grizzly Bear"}, pool_of(0, 0, 0, 0, 2, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        f.ready(1, {"Toll Ward"}, pool_of(0, 2, 0, 0, 0, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        resolve_pending(f.b);
        auto actions = check_listing(f.b, decision_kind::mana_payment, "mana payment");
        CHECK(count_of<payment_action>(actions) == 1 && count_of<mana_action>(actions) == 2 &&
              actions.front().player == 0);
        CHECK(f.take<mana_action>([](const mana_action&) { return true; }));
        CHECK(f.take<mana_action>([](const mana_action&) { return true; }));
        actions = check_listing(f.b, decision_kind::mana_payment, "mana payment with mana");
        CHECK(count_of<payment_action>(actions) == 2);
    }
    {   // An opponent sacrifices one of two creatures.
        fixture f(deck, all);
        f.b.players[1].battlefield.clear();
        f.field(1, "Grizzly Bear");
        f.field(1, "Mire Adder");
        f.ready(0, {"Grim Decree"}, pool_of(0, 0, 2, 0, 0, 0));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::permanent_choice, "sacrifice");
        CHECK(actions.size() == 2 && actions.front().player == 1);
    }
    {   // Pay 2 life as it enters, or it enters tapped.
        fixture f(deck, all);
        f.ready(0, {"Thornwater Ford"}, {});
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        const auto actions = check_listing(f.b, decision_kind::replacement, "pay life or enter tapped");
        CHECK(actions.size() == 2);
    }
    {   // Two damage shields compete: the player picks which applies.
        fixture f(deck, all);
        CHECK(add_damage_shield(f.b, {1}, 2, "Short shield"));
        CHECK(add_damage_shield(f.b, {1}, 4, "Long shield"));
        f.ready(0, {"Emberline Echo"}, pool_of(0, 0, 0, 3, 0, 0));
        target opponent;
        opponent.player_index = 1;
        CHECK(apply_game_action(f.b, {0, play_action{f.hand_id(0, "Emberline Echo"), {opponent}}}));
        CHECK(pass_pair(f.b));
        const auto actions = check_listing(f.b, decision_kind::game_event, "damage prevention");
        CHECK(actions.size() == 2 && actions.front().player == 1);
    }
}


void test_other_zones_and_faces(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: adventures, back faces, hand abilities, permissions\n";
    fixture f(deck, all);
    const int bear = f.field(1, "Grizzly Bear");
    // A hand card with "{1}, discard this: draw a card" and "Exile this from your hand: add {R}".
    card cycler = f.get("Divination");
    effect draw = cycler.effects[0];
    draw.event = effect_event::activated;
    cycler.effects.push_back(draw);
    activated_ability cycling;
    cycling.from_hand = true;
    cycling.mana = parse_mana_cost("{1}");
    cycler.activated_abilities.push_back(cycling);
    mana_ability pitch;
    pitch.tap_source = false;
    pitch.exile_from_hand = true;
    pitch.options = {parse_mana_cost("{R}")};
    cycler.mana_abilities.push_back(pitch);
    const int exiled = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    CHECK(grant_temporary_cast_permission(f.b, 0, exiled));
    f.ready(0, {"Thornwick Courier", "Twinned Envoy"}, pool_of(0, 2, 0, 0, 1, 3));
    put_in_hand(f.b, 0, cycler);
    const int courier = f.hand_id(0, "Thornwick Courier"), envoy = f.hand_id(0, "Twinned Envoy");
    const int cycler_id = f.hand_id(0, "Divination");
    const auto actions = check_listing(f.b, decision_kind::priority, "other zones and faces");
    // The adventure (Quick Errand, 2 damage to target creature) at each creature.
    CHECK(count_if_of<play_action>(actions, [&](const play_action& a) {
        return a.object_id == courier && a.choice.adventure && a.targets.size() == 1 && a.targets[0].permanent_id == bear;
    }) == 1);
    CHECK(count_if_of<play_action>(actions, [&](const play_action& a) { return a.object_id == courier && !a.choice.adventure; }) == 1);
    CHECK(count_if_of<play_action>(actions, [&](const play_action& a) { return a.object_id == envoy && a.choice.back_face; }) == 1);
    CHECK(count_if_of<activate_action>(actions, [&](const activate_action& a) { return a.object_id == cycler_id; }) == 1);
    CHECK(count_if_of<mana_action>(actions, [&](const mana_action& a) { return a.object_id == cycler_id; }) == 1);
    CHECK(count_if_of<permitted_cast_action>(actions, [&](const permitted_cast_action& a) { return a.object_id == exiled; }) == 1);
}

void test_large_combats(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: large combats\n";
    fixture f(deck, all);
    f.b.players[0].battlefield.clear();
    f.b.players[1].battlefield.clear();
    std::vector<int> attackers;
    for (int i = 0; i < 7; ++i) attackers.push_back(f.field(0, "Grizzly Bear"));
    for (int i = 0; i < 5; ++i) f.field(1, "Grizzly Bear");
    advance_to(f.b, turn_step::declare_attackers);
    // Seven attackers: every subset.
    auto actions = check_listing(f.b, decision_kind::attackers, "seven attackers");
    CHECK(actions.size() == 128);
    CHECK(apply_game_action(f.b, {0, attack_action{{attackers[0], attackers[1], attackers[2]}}}));
    CHECK(pass_pair(f.b));
    // Five blockers and three attackers (4^5 declarations): none, the 15 single blocks, each
    // attacker blocked by all five and by each of the 10 pairs, then others up to the cap.
    actions = check_listing(f.b, decision_kind::blockers, "five blockers");
    CHECK(actions.size() == legal_action_caps::block_sets);
    const auto blocks_of = [&](std::size_t many) {
        return count_if_of<block_action>(actions, [&](const block_action& a) { return a.blocks.size() == many; });
    };
    CHECK(blocks_of(0) == 1 && blocks_of(1) == 15 && blocks_of(2) >= 30 && blocks_of(3) > 20 && blocks_of(4) > 20);
}

void test_prevention_distribution(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: prevention distribution\n";
    fixture f(deck, all);
    f.b.players[0].battlefield.clear();
    f.b.players[1].battlefield.clear();
    const int first = f.field(0, "Grizzly Bear"), second = f.field(0, "Grizzly Bear");
    CHECK(add_damage_shield(f.b, {1}, 1, "Thin shield"));
    advance_to(f.b, turn_step::declare_attackers);
    CHECK(apply_game_action(f.b, {0, attack_action{{first, second}}}));
    CHECK(pass_pair(f.b) && apply_game_action(f.b, {1, block_action{}}) && pass_pair(f.b));
    // One point of shield over two sources: from the first or from the second.
    const auto actions = check_listing(f.b, decision_kind::game_event, "distribution");
    CHECK(actions.size() == 2 && count_if_of<game_event_action>(actions, [](const game_event_action& a) {
        return a.distribution.size() == 2;
    }) == 2);
}

void test_take_look(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: look and take\n";
    fixture f(deck, all);
    for (int i = 0; i < 4; ++i) put_on_library_top(f.b, 0, f.get(i % 2 ? "Grizzly Bear" : "Healing Salve"));
    f.ready(0, {"Rootdig Survey"}, pool_of(0, 0, 0, 0, 2, 0));
    CHECK(f.take<play_action>([](const play_action&) { return true; }));
    resolve_pending(f.b);
    // Up to one of the two Bears goes to hand; the rest go to the bottom.
    const auto actions = check_listing(f.b, decision_kind::library_look, "take");
    CHECK(actions.size() == 3 && count_if_of<look_action>(actions, [](const look_action& a) {
        return a.choice.hand.empty() && a.choice.bottom.size() == 4;
    }) == 1);
}

// Grave Sift puts the cards not taken into the graveyard, so each listed choice must too.
void test_take_look_rest_to_graveyard(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: look, take, rest to graveyard\n";
    fixture f(deck, all);
    for (const char* name : {"Forest", "Healing Salve", "Grizzly Bear"}) put_on_library_top(f.b, 0, f.get(name));
    f.ready(0, {"Grave Sift"}, pool_of(0, 0, 0, 0, 1, 1));
    CHECK(f.take<play_action>([](const play_action&) { return true; }));
    resolve_pending(f.b);
    const auto actions = check_listing(f.b, decision_kind::library_look, "take, rest to graveyard");
    CHECK(actions.size() == 2 && count_if_of<look_action>(actions, [](const look_action& a) {
        return a.choice.bottom.empty() && a.choice.hand.size() + a.choice.graveyard.size() == 3;
    }) == 2);
}

void test_action_text() {
    std::cout << "legal actions: action text\n";
    cost_choice choice;
    choice.x = 3;
    choice.phyrexian_life = {true, false};
    choice.modes = {1, 2};
    choice.tap_ids = {9};
    target t;
    t.permanent_id = 12;
    const game_action actions[] = {
        {0, play_action{5, {t, target{1}}, choice, pool_of(1, 0, 0, 0, 0, 2)}},
        {1, look_action{4, {{1, 2}, {3}, {}, {}, true}}},
        {0, damage_action{{{7, {{8, 2}, {9, 1}}, 3}}}},
        {-1, advance_action{}},
        {1, search_action{2, std::nullopt}},
        {0, activate_action{3, 2, {}, {pool_of(0, 0, 0, 1, 0, 0), choice}}},
    };
    for (const auto& action : actions) {
        const auto line = format_game_action(action);
        const auto parsed = parse_game_action(line);
        CHECK(parsed && parsed->player == action.player && parsed->payload.index() == action.payload.index() &&
              format_game_action(*parsed) == line);
    }
    const auto play = parse_game_action(format_game_action(actions[0]));
    const auto* payload = play ? std::get_if<play_action>(&play->payload) : nullptr;
    CHECK(payload && payload->choice.x == 3 && payload->choice.phyrexian_life == std::vector<bool>({true, false}) &&
          payload->targets.size() == 2 && payload->targets[0].permanent_id == 12 && payload->allocation &&
          payload->allocation->colorless == 2 && payload->choice.modes == std::vector<int>({1, 2}) &&
          payload->choice.tap_ids == std::vector<int>({9}) && payload->object_id == 5);
    const auto look = parse_game_action(format_game_action(actions[1]));
    const auto* looked = look ? std::get_if<look_action>(&look->payload) : nullptr;
    CHECK(looked && looked->request_id == 4 && looked->choice.top == std::vector<int>({1, 2}) &&
          looked->choice.bottom == std::vector<int>({3}) && looked->choice.shuffle);
    // Malformed text is refused.
    CHECK(!parse_game_action("") && !parse_game_action("0 fly") && !parse_game_action("0 pass 1") &&
          !parse_game_action("0 play 5") && !parse_game_action("0 optional 1 2") && parse_game_action("0 pass"));
}

// Fuzzer regression: a token that dies to a state-based action ceases to exist in the same check
// (rule 704.3, 704.5d), so no player gets priority while it sits in a graveyard.
void test_dead_token_ceases_to_exist(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "fuzzer regressions: dead tokens\n";
    fixture f(deck, all);
    const auto tokens = engine_detail::create_tokens(f.b, 1, card_ref(f.get("Squire")), 1);
    CHECK(tokens.size() == 1);
    find_permanent(f.b, tokens.front())->damage_marked = 1;
    engine_detail::grant_priority(f.b, 0);
    CHECK(f.count(1, "Squire") == 0 && f.b.players[1].graveyard.empty() && priority_player(f.b) == 0);
    Battle copy = f.b;
    CHECK(!check_state_based_actions(copy));
}

// Creatures that must attack join every declaration, and the declarations that include them are
// listed even with six possible attackers and a planeswalker to attack (review regression).
void test_required_attackers(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: creatures that must attack\n";
    for (const int bears : {1, 3}) {
        fixture f(deck, all);
        f.b.players[0].battlefield.clear();
        f.b.players[1].battlefield.clear();
        std::vector<int> brutes;
        for (int i = 0; i < 5; ++i) brutes.push_back(f.field(0, "Raging Brute"));
        for (int i = 0; i < bears; ++i) f.field(0, "Grizzly Bear");
        const int walker = f.field(1, "Ashen Tactician");
        find_permanent(f.b, walker)->counters["loyalty"] = 3;
        advance_to(f.b, turn_step::declare_attackers);
        const auto actions = check_listing(f.b, decision_kind::attackers, "must attack");
        const bool all_include = std::all_of(actions.begin(), actions.end(), [&](const game_action& each) {
            const auto* attack = std::get_if<attack_action>(&each.payload);
            return attack && std::all_of(brutes.begin(), brutes.end(), [&](int id) {
                return std::find(attack->attacker_ids.begin(), attack->attacker_ids.end(), id) != attack->attacker_ids.end();
            });
        });
        CHECK(all_include);
        // One Bear: each Brute at the player or the planeswalker, and the Bear at either or at home
        // (2^5 x 3). Three Bears: 2^5 x 3^3, more than the cap.
        CHECK(actions.size() == (bears == 1 ? 96u : legal_action_caps::attack_sets));
        CHECK(count_if_of<attack_action>(actions, [](const attack_action& a) {
            return a.attacker_ids.size() == 5 && a.planeswalker_ids.empty();
        }) == 1);
    }
    // Six possible attackers and a planeswalker: 3^6 declarations, cut off at attack_sets, no
    // attack first.
    fixture f(deck, all);
    f.b.players[0].battlefield.clear();
    f.b.players[1].battlefield.clear();
    for (int i = 0; i < 6; ++i) f.field(0, "Grizzly Bear");
    const int walker = f.field(1, "Ashen Tactician");
    find_permanent(f.b, walker)->counters["loyalty"] = 3;
    advance_to(f.b, turn_step::declare_attackers);
    const auto actions = check_listing(f.b, decision_kind::attackers, "six attackers and a planeswalker");
    CHECK(actions.size() == legal_action_caps::attack_sets);
    CHECK(std::get<attack_action>(actions.front().payload).attacker_ids.empty() &&
          std::get<attack_action>(actions[1].payload).attacker_ids.size() == 6);
}

// X and Phyrexian symbols come from the cost actually paid (a graveyard cost or a permission's
// cost), and each Phyrexian payment is listed once (review regression).
void test_paid_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: X and Phyrexian symbols of the cost paid\n";
    fixture f(deck, all);
    f.b.players[1].battlefield.clear();
    card echo = f.get("Emberline Echo");
    echo.cast_from_graveyard->cost = parse_mana_cost("{X}{R}");
    const int from_graveyard = add_to_graveyard(f.b, 0, echo);
    const int with_x = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    CHECK(grant_temporary_cast_permission(f.b, 0, with_x, parse_mana_cost("{X}{X}{G}")));
    const int with_life = add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    CHECK(grant_temporary_cast_permission(f.b, 0, with_life, parse_mana_cost("{G/P}")));
    card phyrexian = f.get("Grizzly Bear");
    phyrexian.cost = parse_mana_cost("{1}{G/P}");
    f.ready(0, {}, pool_of(0, 0, 0, 3, 1, 0));
    const int in_hand = f.b.players[0].hand[static_cast<std::size_t>(put_in_hand(f.b, 0, phyrexian))].id;
    const auto actions = check_listing(f.b, decision_kind::priority, "costs paid");
    std::set<int> graveyard_xs, permission_xs;
    for (const auto& each : actions) {
        if (const auto* cast = std::get_if<graveyard_cast_action>(&each.payload); cast && cast->object_id == from_graveyard)
            graveyard_xs.insert(cast->choice.x);
        if (const auto* cast = std::get_if<permitted_cast_action>(&each.payload); cast && cast->object_id == with_x)
            permission_xs.insert(cast->choice.x);
    }
    CHECK((graveyard_xs == std::set<int>{0, 1, 2, 3}));   // {X}{R} from {R}{R}{R}{G}
    CHECK((permission_xs == std::set<int>{0, 1}));        // {X}{X}{G}
    // {G/P}: mana or 2 life, each once.
    const auto life_picks = [&](auto is_spell) {
        std::set<std::vector<bool>> picks;
        for (const auto& each : actions) {
            if (const auto* cast = std::get_if<permitted_cast_action>(&each.payload); cast && is_spell(cast->object_id))
                picks.insert(cast->choice.phyrexian_life);
            if (const auto* cast = std::get_if<play_action>(&each.payload); cast && is_spell(cast->object_id))
                picks.insert(cast->choice.phyrexian_life);
        }
        return picks;
    };
    const std::set<std::vector<bool>> each_way{{false}, {true}};
    CHECK(life_picks([&](int id) { return id == with_life; }) == each_way);
    CHECK(life_picks([&](int id) { return id == in_hand; }) == each_way);
}

// Crew lists sets with enough power from untapped creatures, even when it takes three of six
// (review regression): the strongest creatures first, then sets that need every member.
void test_crew_choices(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: crew\n";
    fixture f(deck, all);
    f.b.players[0].battlefield.clear();
    f.b.players[1].battlefield.clear();
    const int cart = f.field(0, "Rattlecart");
    for (int i = 0; i < 6; ++i) f.field(0, "Mire Adder");
    const int bear = f.field(0, "Grizzly Bear");
    find_permanent(f.b, bear)->tapped = true;
    f.ready(0, {}, {});
    const auto crews = [&](const std::vector<game_action>& list, auto pred) {
        return count_if_of<activate_action>(list, [&](const activate_action& a) { return a.object_id == cart && pred(a); });
    };
    const auto any = [](const activate_action&) { return true; };
    const auto uses_bear = [&](const activate_action& a) {
        return std::find(a.payment.choice.tap_ids.begin(), a.payment.choice.tap_ids.end(), bear) !=
               a.payment.choice.tap_ids.end();
    };
    auto actions = check_listing(f.b, decision_kind::priority, "crew 3 with 1-power creatures");
    CHECK(crews(actions, any) == static_cast<int>(legal_action_caps::cost_card_sets));
    CHECK(crews(actions, [](const activate_action& a) { return a.payment.choice.tap_ids.size() != 3; }) == 0);
    CHECK(crews(actions, uses_bear) == 0);
    // Untapped, the 2-power Bear comes first: the Bear and one 1/1 (strongest first), then the
    // sets that need every member.
    find_permanent(f.b, bear)->tapped = false;
    actions = check_listing(f.b, decision_kind::priority, "crew 3 with a Bear");
    CHECK(crews(actions, any) == static_cast<int>(legal_action_caps::cost_card_sets));
    const auto first = std::find_if(actions.begin(), actions.end(), [&](const game_action& each) {
        const auto* a = std::get_if<activate_action>(&each.payload);
        return a && a->object_id == cart;
    });
    CHECK(first != actions.end() &&
          std::get<activate_action>(first->payload).payment.choice.tap_ids == std::vector<int>({bear, f.b.players[0].battlefield[1].id}));
    // Too little power: no crew at all.
    for (auto& object : f.b.players[0].battlefield)
        if (object.id != cart && object.id != bear) object.tapped = true;
    actions = check_listing(f.b, decision_kind::priority, "crew 3 with 2 power");
    CHECK(crews(actions, any) == 0);
    // Two Bears and a 1/1: both Bears, or either Bear with the 1/1; never all three.
    for (auto& object : f.b.players[0].battlefield) object.tapped = false;
    f.b.players[0].battlefield.erase(f.b.players[0].battlefield.begin() + 2, f.b.players[0].battlefield.begin() + 7);
    const int second_bear = f.field(0, "Grizzly Bear");
    actions = check_listing(f.b, decision_kind::priority, "crew 3 with two Bears");
    CHECK(crews(actions, any) == 3);
    CHECK(crews(actions, [&](const activate_action& a) {
        return a.payment.choice.tap_ids == std::vector<int>({bear, second_bear});
    }) == 1);
}

// Scry or surveil 5 lists all on top and all away first (review regression).
// Divided damage, replicate and the targets of copies: every listed division, replicate count and
// copy target is legal, applies, and round-trips as text (Stage 7 part 3).
void test_divided_and_copies(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: divided damage, replicate, copy targets\n";
    {
        fixture f(deck, all);
        f.field(1, "Grizzly Bear");
        f.field(1, "Tusked Charger");
        f.ready(0, {"Twin Spark"}, pool_of(0, 0, 0, 1, 0, 1));
        const auto actions = check_listing(f.b, decision_kind::priority, "divided and replicated spell");
        const int spark = f.hand_id(0, "Twin Spark");
        const auto plays = [&](auto pred) {
            return count_if_of<play_action>(actions, [&](const play_action& a) { return a.object_id == spark && pred(a); });
        };
        // Replicated at most once with {R}{1}; both creatures split 1+1, replicated or not.
        CHECK(plays([](const play_action& a) { return a.choice.division == std::vector<int>({1, 1}); }) == 2);
        CHECK(plays([](const play_action& a) { return a.choice.replicate == 1; }) > 0);
        CHECK(plays([](const play_action& a) { return a.choice.replicate > 1; }) == 0);
        CHECK(plays([](const play_action& a) { return a.choice.option != 0; }) == 0);   // replicate isn't an alternative cost
        CHECK(f.take<play_action>([&](const play_action& a) {
            return a.object_id == spark && a.choice.replicate == 1 && a.choice.division.size() == 2;
        }));
        resolve_pending(f.b);
        for (int i = 0; i < 6 && current_decision(f.b).kind != decision_kind::copy_targets; ++i) pass_pair(f.b);
        const auto copies = check_listing(f.b, decision_kind::copy_targets, "copy targets");
        CHECK(count_of<copy_action>(copies) == static_cast<int>(copies.size()));
        CHECK(f.take<copy_action>([](const copy_action&) { return true; }));
        CHECK(f.b.priority.stack.back().copy && f.b.priority.stack.back().division == std::vector<int>({1, 1}));
    }
    {   // An enters trigger's division.
        fixture f(deck, all);
        f.field(1, "Grizzly Bear");
        f.ready(0, {"Shard Hurler"}, pool_of(0, 0, 0, 1, 0, 2));
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        for (int i = 0; i < 4 && trigger_choice_player(f.b) < 0; ++i) pass_pair(f.b);
        const auto actions = check_listing(f.b, decision_kind::trigger, "divided trigger");
        CHECK(count_if_of<trigger_action>(actions, [](const trigger_action& a) { return a.division.size() == 2; }) == 1);
    }
}

void test_large_scry(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: scry and surveil 5\n";
    for (const auto mode : {look_mode::scry, look_mode::surveil}) {
        fixture f(deck, all);
        card glance = f.get("Tidewatch Glance");
        for (auto& each : glance.effects)
            if (auto* look = each.look()) {
                each.amount = 5;
                look->mode = mode;
            }
        for (int i = 0; i < 5; ++i) put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
        set_hand(f.b, 0, {glance});
        f.b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
        engine_detail::grant_priority(f.b, 0);
        CHECK(f.take<play_action>([](const play_action&) { return true; }));
        resolve_pending(f.b);
        const auto actions = check_listing(f.b, decision_kind::library_look, "look at five");
        CHECK(actions.size() == legal_action_caps::look_sets);
        const auto* first = std::get_if<look_action>(&actions[0].payload);
        const auto* second = std::get_if<look_action>(&actions[1].payload);
        const auto& away = [&](const look_action* a) { return mode == look_mode::scry ? a->choice.bottom : a->choice.graveyard; };
        CHECK(first && first->choice.top.size() == 5 && away(first).empty());
        CHECK(second && second->choice.top.empty() && away(second).size() == 5);
    }
}
}

// Stage 7 part 2 costs: a choice of additional costs, a sacrifice as an alternative cost, delve,
// buyback, and land plays from the graveyard.
void test_stage7_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Bitter Levy: discard a card or pay 3 life; both are listed.
        fixture f(deck, all);
        f.ready(0, {"Bitter Levy", "Mountain"}, pool_of(0, 0, 2, 0, 0, 0));
        f.field(1, "Grizzly Bear");
        const auto actions = check_listing(f.b, decision_kind::priority, "choice of additional costs");
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) {
            return a.choice.additional_choice == 1 && a.choice.discard_ids.size() == 1; }) > 0);
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) {
            return a.choice.additional_choice == 2 && a.choice.discard_ids.empty(); }) > 0);
    }
    {   // Quarry Collapse: sacrifice a Mountain instead of its mana cost, on your turn, with no mana.
        fixture f(deck, all);
        f.ready(0, {"Quarry Collapse"}, {});
        const int mountain = f.field(0, "Mountain");
        f.field(1, "Grizzly Bear");
        const auto actions = check_listing(f.b, decision_kind::priority, "sacrifice as an alternative cost");
        CHECK(count_if_of<play_action>(actions, [&](const play_action& a) {
            return a.choice.option != 0 && a.choice.sacrifice_ids == std::vector<int>{mountain}; }) > 0);
    }
    {   // Tomb Scour ({5}{U}, delve) with five cards in the graveyard and only {U}.
        fixture f(deck, all);
        f.ready(0, {"Tomb Scour"}, pool_of(0, 1, 0, 0, 0, 0));
        for (int i = 0; i < 5; ++i) add_to_graveyard(f.b, 0, f.get("Mountain"));
        const auto actions = check_listing(f.b, decision_kind::priority, "delve");
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) { return a.choice.delve_ids.size() == 5; }) == 1);
    }
    {   // Echoing Jolt: with and without buyback.
        fixture f(deck, all);
        f.ready(0, {"Echoing Jolt"}, pool_of(0, 0, 0, 1, 0, 3));
        const auto actions = check_listing(f.b, decision_kind::priority, "buyback");
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) { return a.choice.buyback; }) > 0);
        CHECK(count_if_of<play_action>(actions, [](const play_action& a) { return !a.choice.buyback; }) > 0);
    }
    {   // Rootbound Kiln: a land in the graveyard may be played.
        fixture f(deck, all);
        f.ready(0, {}, {});
        f.field(0, "Rootbound Kiln");
        const int land = add_to_graveyard(f.b, 0, f.get("Mountain"));
        const auto actions = check_listing(f.b, decision_kind::priority, "land from the graveyard");
        CHECK(count_if_of<graveyard_cast_action>(actions, [&](const graveyard_cast_action& a) {
            return a.object_id == land; }) == 1);
    }
}

// "Counter target activated or triggered ability": the listing offers each ability on the stack,
// never a spell, and "up to one" adds no target.
void test_ability_targets(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: abilities on the stack as targets\n";
    fixture f(deck, all);
    const int squire = f.b.players[0].battlefield[put_on_battlefield(f.b, 0, f.get("Ascendant Squire"))].id;
    f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 0);
    engine_detail::grant_priority(f.b, 0);
    CHECK(apply_game_action(f.b, {0, activate_action{squire, 1, {}, {}}}));
    const int ability = f.b.priority.stack.back().id;
    f.ready(1, {"Quell the Rite", "Hushing Adept"}, pool_of(0, 2, 0, 0, 0, 1));
    const auto actions = check_listing(f.b, decision_kind::priority, "ability targets");
    const int quell = f.hand_id(1, "Quell the Rite");
    CHECK(count_if_of<play_action>(actions, [&](const play_action& play) {
        return play.object_id == quell && play.targets.size() == 1 && play.targets[0].stack_id == ability;
    }) == 1);
    CHECK(count_if_of<play_action>(actions, [&](const play_action& play) { return play.object_id == quell; }) == 1);
    CHECK(f.take<play_action>([&](const play_action& play) { return play.object_id == f.hand_id(1, "Hushing Adept"); }));
    CHECK(pass_pair(f.b));   // the Adept resolves; its trigger needs its targets
    const auto choices = check_listing(f.b, decision_kind::trigger, "up to one ability");
    CHECK(count_of<trigger_action>(choices) == 2);   // the Squire's ability, or none
    CHECK(f.take<trigger_action>([&](const trigger_action& choice) {
        return choice.targets.size() == 1 && choice.targets[0].stack_id == ability;
    }));
}

// Impulse permissions: a land is played with a "play" permission; a spell's alternative cost is
// offered unless the permission is free. Dash is a cost option of a hand card.
void test_impulse_actions(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "legal actions: impulse permissions and dash\n";
    fixture f(deck, all);
    const auto exile = [&](const std::string& name) {
        const int index = put_in_hand(f.b, 0, f.get(name));
        return engine_detail::move_card(f.b, f.b.players[0].hand[index].id, {zone::exile}).value_or(0);
    };
    const int land = exile("Mountain"), ember = exile("Quick Ember"), free_ember = exile("Quick Ember");
    play_permission_terms play;
    play.lands = true;
    play.alternatives = true;
    CHECK(!grant_temporary_cast_permission(f.b, 0, land));   // a land needs a "play" permission
    CHECK(grant_temporary_cast_permission(f.b, 0, land, std::nullopt, false, false, play));
    CHECK(grant_temporary_cast_permission(f.b, 0, ember, std::nullopt, false, false, play));
    CHECK(grant_temporary_cast_permission(f.b, 0, free_ember, mana_cost{}, false, false, play));
    f.ready(0, {"Gutter Prowler"}, pool_of(0, 0, 0, 1, 0, 1));
    const int prowler = f.hand_id(0, "Gutter Prowler");
    const auto actions = check_listing(f.b, decision_kind::priority, "impulse permissions");
    CHECK(count_if_of<permitted_cast_action>(actions, [&](const permitted_cast_action& a) {
        return a.object_id == land && a.targets.empty();
    }) == 1);
    CHECK(count_if_of<permitted_cast_action>(actions, [&](const permitted_cast_action& a) {
        return a.object_id == ember && a.choice.option == 1;
    }) > 0);
    CHECK(count_if_of<permitted_cast_action>(actions, [&](const permitted_cast_action& a) {
        return a.object_id == free_ember && a.choice.option == 1;
    }) == 0);
    CHECK(count_if_of<permitted_cast_action>(actions, [&](const permitted_cast_action& a) {
        return a.object_id == free_ember;
    }) > 0);
    CHECK(count_if_of<play_action>(actions, [&](const play_action& a) {
        return a.object_id == prowler && a.choice.option == 1;
    }) == 1);
}

void run_legal_actions_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    test_opening_hand_and_advance(deck);
    test_priority(deck, all);
    test_costs(deck, all);
    test_combat(deck, all);
    test_cleanup_discard(deck, all);
    test_resolution_choices(deck, all);
    test_other_zones_and_faces(deck, all);
    test_large_combats(deck, all);
    test_prevention_distribution(deck, all);
    test_take_look(deck, all);
    test_action_text();
    test_dead_token_ceases_to_exist(deck, all);
    test_required_attackers(deck, all);
    test_paid_costs(deck, all);
    test_crew_choices(deck, all);
    test_large_scry(deck, all);
    test_stage7_costs(deck, all);
    test_take_look_rest_to_graveyard(deck, all);
    test_ability_targets(deck, all);
    test_impulse_actions(deck, all);
    test_divided_and_copies(deck, all);
}
