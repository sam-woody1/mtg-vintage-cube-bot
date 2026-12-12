// Behaviour tests for the Stage 2 cube cards with follow-ups and delayed triggers: Sneak
// Attack, Shallow Grave and Flickerwisp.
#include "continuous_effects.h"
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

const std::vector<std::string> cube_stage2h_cards_with_tests = {"Sneak Attack", "Shallow Grave", "Flickerwisp"};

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
    permanent* named(int player, const std::string& name) {
        for (auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return &each;
        return nullptr;
    }
    bool in_zone(const std::vector<card_instance>& zone, const std::string& name) const {
        return std::any_of(zone.begin(), zone.end(), [&](const card_instance& each) { return each.source->card_name == name; });
    }
    bool cast(const std::string& name, const mana_pool& pool) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, {}, {}}})) return false;
        return pass_pair(b);
    }
};

void test_sneak_attack(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int sneak = f.field(0, "Sneak Attack");
    const auto hand = set_hand(f.b, 0, {f.get("Lightning Bolt"), f.get("Flametongue Kavu")});
    report(!activate_ability(f.b, 0, sneak, 1, {}, {}), "Sneak Attack", "costs {R}");
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(activate_ability(f.b, 0, sneak, 1, {}, {}) && pass_pair(f.b), "Sneak Attack", "activates");
    const auto view = hand_choice_for(f.b, 0);
    report(view && view->min == 0 && !view->cards[0].eligible && view->cards[1].eligible &&
           choose_hand_cards(f.b, 0, view->request_id, {hand[1]}), "Sneak Attack", "you may put a creature card");
    // Flametongue Kavu's own trigger needs a target: give it the opponent's creature.
    const int target_id = f.field(1, "Grizzly Bear");
    target bear;
    bear.permanent_id = target_id;
    if (trigger_choice_player(f.b) == 0) apply_game_action(f.b, {0, trigger_action{0, {bear}}});
    resolve_pending(f.b);
    permanent* kavu = f.named(0, "Flametongue Kavu");
    report(kavu && current_has_keyword(f.b, *kavu, keyword::haste), "Sneak Attack", "that creature gains haste");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(!f.named(0, "Flametongue Kavu") && f.in_zone(f.b.players[0].graveyard, "Flametongue Kavu") &&
           f.named(0, "Sneak Attack"), "Sneak Attack", "sacrificed at the beginning of the next end step");
}

// "a creature card": one, even with two in hand.
void test_sneak_attack_one_card(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int sneak = f.field(0, "Sneak Attack");
    const auto hand = set_hand(f.b, 0, {f.get("Grizzly Bear"), f.get("Flametongue Kavu")});
    f.b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
    report(activate_ability(f.b, 0, sneak, 1, {}, {}) && pass_pair(f.b), "Sneak Attack", "activates");
    const auto view = hand_choice_for(f.b, 0);
    report(view && view->count == 1 && !choose_hand_cards(f.b, 0, view->request_id, {hand[0], hand[1]}) &&
           choose_hand_cards(f.b, 0, view->request_id, {hand[0]}), "Sneak Attack", "only one creature card");
    resolve_pending(f.b);
    report(f.named(0, "Grizzly Bear") && !f.named(0, "Flametongue Kavu"), "Sneak Attack", "puts just that one");
}

void test_shallow_grave(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    add_to_graveyard(f.b, 0, f.get("Grizzly Bear"));
    add_to_graveyard(f.b, 0, f.get("Ashen Hound"));
    add_to_graveyard(f.b, 0, f.get("Sol Ring"));
    add_to_graveyard(f.b, 1, f.get("Flametongue Kavu"));   // only your own graveyard
    report(f.cast("Shallow Grave", pool_of(0, 0, 1, 0, 0, 1)), "Shallow Grave", "casts");
    resolve_pending(f.b);
    permanent* hound = f.named(0, "Ashen Hound");
    report(hound && !f.named(0, "Grizzly Bear") && current_has_keyword(f.b, *hound, keyword::haste),
           "Shallow Grave", "the top creature card returns with haste");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(!f.named(0, "Ashen Hound") && f.in_zone(f.b.exile, "Ashen Hound") && f.b.players[1].life == 20,
           "Shallow Grave", "exiled at the beginning of the next end step");
}

void test_flickerwisp(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int theirs = f.field(1, "Sol Ring");
    report(f.cast("Flickerwisp", pool_of(2, 0, 0, 0, 0, 1)), "Flickerwisp", "casts");
    permanent* wisp = f.named(0, "Flickerwisp");
    report(wisp && current_has_keyword(f.b, *wisp, keyword::flying), "Flickerwisp", "flying");
    target self;
    self.permanent_id = wisp ? wisp->id : 0;
    report(!apply_game_action(f.b, {0, trigger_action{0, {self}}}), "Flickerwisp", "another target permanent");
    target ring;
    ring.permanent_id = theirs;
    report(apply_game_action(f.b, {0, trigger_action{0, {ring}}}), "Flickerwisp", "targets the opponent's artifact");
    resolve_pending(f.b);
    report(!f.named(1, "Sol Ring") && f.in_zone(f.b.exile, "Sol Ring"), "Flickerwisp", "exiles it");
    advance_to(f.b, turn_step::end);
    resolve_pending(f.b);
    report(f.named(1, "Sol Ring") && f.b.exile.empty(), "Flickerwisp",
           "returns it under its owner's control at the next end step");
}
}

void run_cube_stage2h_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 2 follow-ups and delayed triggers\n";
    test_sneak_attack(deck, all);
    test_sneak_attack_one_card(deck, all);
    test_shallow_grave(deck, all);
    test_flickerwisp(deck, all);
}
