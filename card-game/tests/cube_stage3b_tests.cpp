// Behaviour tests for the Stage 3 cube cards with counters: Luminarch Aspirant, Super Shredder
// and Bristly Bill, Spine Sower.
#include "continuous_effects.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

const std::vector<std::string> cube_stage3b_cards_with_tests = {"Luminarch Aspirant", "Super Shredder",
                                                                "Bristly Bill, Spine Sower"};

namespace {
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
    int plus(int id) { return find_permanent(b, id) ? find_permanent(b, id)->counter_count("+1/+1") : -1; }
    bool stats(int id, int power, int toughness) {
        const permanent* object = find_permanent(b, id);
        return object && current_power(b, *object) == power && current_toughness(b, *object) == toughness;
    }
    bool choose(int player, int id) {
        target at;
        at.permanent_id = id;
        return apply_game_action(b, {player, trigger_action{0, {at}}});
    }
};

void test_luminarch_aspirant(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int aspirant = f.field(0, "Luminarch Aspirant");
    const int bear = f.field(0, "Grizzly Bear");
    const int theirs = f.field(1, "Grizzly Bear");
    report(f.stats(aspirant, 1, 1), "Luminarch Aspirant", "a 1/1");
    advance_to(f.b, turn_step::begin_combat);
    report(trigger_choice_player(f.b) == 0, "Luminarch Aspirant", "at the beginning of combat on your turn");
    report(!f.choose(0, theirs), "Luminarch Aspirant", "target creature you control");
    report(f.choose(0, bear), "Luminarch Aspirant", "targets your creature");
    resolve_pending(f.b);
    report(f.plus(bear) == 1 && f.stats(bear, 3, 3) && f.plus(aspirant) == 0, "Luminarch Aspirant",
           "puts a +1/+1 counter on it");
    // It can target itself; counters stay from turn to turn.
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::begin_combat);   // the opponent's turn: nothing
    report(f.b.active_player == 1 && trigger_choice_player(f.b) == -1 && f.plus(bear) == 1, "Luminarch Aspirant",
           "not on an opponent's turn");
    set_hand(f.b, 1, {});
    advance_to(f.b, turn_step::cleanup);
    advance_to(f.b, turn_step::begin_combat);
    report(f.b.active_player == 0 && f.choose(0, aspirant), "Luminarch Aspirant", "targets itself");
    resolve_pending(f.b);
    report(f.stats(aspirant, 2, 2) && f.plus(bear) == 1, "Luminarch Aspirant", "counters last");
}

void test_super_shredder(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int shredder = f.field(0, "Super Shredder");
    const permanent* object = find_permanent(f.b, shredder);
    report(object && current_has_keyword(f.b, *object, keyword::menace) && f.stats(shredder, 1, 1), "Super Shredder",
           "a 1/1 with menace");
    // Any other permanent, either player's, leaving for anywhere.
    const int theirs = f.field(1, "Grizzly Bear");
    const int ring = f.field(0, "Sol Ring");
    engine_detail::move_battlefield_to_graveyard(f.b, {theirs});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.plus(shredder) == 1, "Super Shredder", "an opponent's creature dies");
    engine_detail::move_card(f.b, ring, {zone::exile});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.plus(shredder) == 2 && f.stats(shredder, 3, 3), "Super Shredder", "your artifact is exiled");
    // Two at once: two triggers.
    const int first = f.field(1, "Forest");
    const int second = f.field(1, "Forest");
    engine_detail::move_battlefield_to_graveyard(f.b, {first, second});
    engine_detail::grant_priority(f.b, 0);
    resolve_pending(f.b);
    report(f.plus(shredder) == 4, "Super Shredder", "each permanent that leaves");
    // Not itself.
    fixture g(deck, all);
    const int alone = g.field(0, "Super Shredder");
    engine_detail::move_card(g.b, alone, {zone::hand});
    engine_detail::grant_priority(g.b, 0);
    report(g.b.priority.stack.empty() && trigger_choice_player(g.b) == -1, "Super Shredder", "another permanent");
}

void test_bristly_bill(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bill = f.field(0, "Bristly Bill, Spine Sower");
    const int theirs = f.field(1, "Grizzly Bear");
    report(f.stats(bill, 2, 2), "Bristly Bill, Spine Sower", "a 2/2");
    const int land = put_in_hand(f.b, 0, f.get("Forest"));
    report(apply_game_action(f.b, {0, play_action{f.b.players[0].hand[land].id, {}, {}}}), "Bristly Bill, Spine Sower",
           "plays a land");
    report(trigger_choice_player(f.b) == 0 && f.choose(0, theirs), "Bristly Bill, Spine Sower",
           "landfall: target creature, any player's");
    resolve_pending(f.b);
    report(f.plus(theirs) == 1 && f.plus(bill) == 0, "Bristly Bill, Spine Sower", "a +1/+1 counter on it");
    // An opponent's land, or your nonland permanent, doesn't trigger it.
    const int their_land = put_in_hand(f.b, 1, f.get("Forest"));
    engine_detail::move_card(f.b, f.b.players[1].hand[their_land].id, {zone::battlefield, 1});
    const int ring = put_in_hand(f.b, 0, f.get("Sol Ring"));
    engine_detail::move_card(f.b, f.b.players[0].hand[ring].id, {zone::battlefield, 0});
    engine_detail::grant_priority(f.b, 0);
    report(trigger_choice_player(f.b) == -1 && f.b.priority.stack.empty(), "Bristly Bill, Spine Sower",
           "a land you control");
    // A land put onto the battlefield (not played) counts.
    const int extra = put_in_hand(f.b, 0, f.get("Forest"));
    engine_detail::move_card(f.b, f.b.players[0].hand[extra].id, {zone::battlefield, 0});
    engine_detail::grant_priority(f.b, 0);
    report(trigger_choice_player(f.b) == 0 && f.choose(0, theirs), "Bristly Bill, Spine Sower", "any land entering");
    resolve_pending(f.b);
    report(f.plus(theirs) == 2, "Bristly Bill, Spine Sower", "another counter");
    // {3}{G}{G}: double the +1/+1 counters on each creature you control.
    const int bear = f.field(0, "Grizzly Bear");
    find_permanent(f.b, bear)->counters["+1/+1"] = 2;
    find_permanent(f.b, bill)->counters["+1/+1"] = 1;
    find_permanent(f.b, bill)->counters["wish"] = 1;
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 3);
    report(!apply_game_action(f.b, {0, activate_action{bill, 1, {}}}), "Bristly Bill, Spine Sower", "costs {3}{G}{G}");
    f.b.players[0].mana = pool_of(0, 0, 0, 0, 2, 3);
    report(apply_game_action(f.b, {0, activate_action{bill, 1, {}}}) && !find_permanent(f.b, bill)->tapped,
           "Bristly Bill, Spine Sower", "activates without tapping");
    resolve_pending(f.b);
    report(f.plus(bear) == 4 && f.plus(bill) == 2 &&
           find_permanent(f.b, bill)->counter_count("wish") == 1 && f.plus(theirs) == 2, "Bristly Bill, Spine Sower",
           "doubles +1/+1 counters on your creatures only");
}
}

void run_cube_stage3b_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 3 counters\n";
    test_luminarch_aspirant(deck, all);
    test_super_shredder(deck, all);
    test_bristly_bill(deck, all);
}
