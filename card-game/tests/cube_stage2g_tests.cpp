// Behaviour tests for the Stage 2 cube cards that make choices as they resolve: Show and Tell,
// Frantic Search and Reanimate.
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

const std::vector<std::string> cube_stage2g_cards_with_tests = {"Show and Tell", "Frantic Search", "Reanimate"};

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
    bool on_battlefield(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return true;
        return false;
    }
    bool cast(const std::string& name, const mana_pool& pool, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        if (!apply_game_action(b, {0, play_action{b.players[0].hand[index].id, targets, {}}})) return false;
        return pass_pair(b);
    }
};

void test_show_and_tell(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const auto mine = set_hand(f.b, 0, {f.get("Lightning Bolt"), f.get("Sol Ring"), f.get("Grizzly Bear")});
    const auto theirs = set_hand(f.b, 1, {f.get("Forest"), f.get("Counterspell")});
    report(f.cast("Show and Tell", pool_of(0, 1, 0, 0, 0, 2)), "Show and Tell", "casts");
    const auto first = hand_choice_for(f.b, 0);
    report(first && first->min == 0 && first->count == 1 && !first->cards[0].eligible && first->cards[1].eligible &&
           first->cards[2].eligible, "Show and Tell", "you may put one artifact, creature, enchantment or land");
    report(first && choose_hand_cards(f.b, 0, first->request_id, {mine[1]}), "Show and Tell", "you choose first");
    const auto second = hand_choice_for(f.b, 1);
    report(second && !second->cards[1].eligible && !f.on_battlefield(0, "Sol Ring") &&
           choose_hand_cards(f.b, 1, second->request_id, {theirs[0]}), "Show and Tell", "then the opponent");
    resolve_pending(f.b);
    report(f.on_battlefield(0, "Sol Ring") && f.on_battlefield(1, "Forest") && f.b.players[1].hand.size() == 1 &&
           f.b.players[0].hand.size() == 2,
           "Show and Tell", "both enter under their owners' control");
}

void test_frantic_search(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    std::vector<int> lands;
    for (int n = 0; n < 4; ++n) lands.push_back(f.field(0, "Forest"));
    const int bear = f.field(0, "Grizzly Bear");
    for (int id : lands) find_permanent(f.b, id)->tapped = true;
    find_permanent(f.b, bear)->tapped = true;
    set_hand(f.b, 0, {f.get("Forest")});
    put_on_library_top(f.b, 0, f.get("Grizzly Bear"));
    put_on_library_top(f.b, 0, f.get("Lightning Bolt"));
    report(f.cast("Frantic Search", pool_of(0, 1, 0, 0, 0, 2)), "Frantic Search", "casts");
    const auto discard = hand_choice_for(f.b, 0);
    report(discard && f.b.players[0].hand.size() == 3 && discard->count == 2 && !discard->put_onto_battlefield,
           "Frantic Search", "draws two, then discards two");
    report(discard && choose_hand_cards(f.b, 0, discard->request_id, {discard->cards[0].object_id,
                                                                       discard->cards[2].object_id}),
           "Frantic Search", "discards the chosen cards");
    const auto untap = permanent_choice_for(f.b, 0);
    report(untap && untap->count == 3 && untap->options.size() == 4 &&
           choose_permanents(f.b, 0, untap->request_id, {lands[0], lands[1], lands[3]}),
           "Frantic Search", "untaps up to three lands");
    resolve_pending(f.b);
    report(!find_permanent(f.b, lands[0])->tapped && find_permanent(f.b, lands[2])->tapped &&
           f.b.players[0].hand.size() == 1 && f.b.players[0].graveyard.size() == 3,
           "Frantic Search", "net: one card swapped, three lands untapped");
}

void test_reanimate(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    target theirs;
    theirs.graveyard_id = add_to_graveyard(f.b, 1, f.get("Grizzly Bear"));
    report(f.cast("Reanimate", pool_of(0, 0, 1, 0, 0, 0), {theirs}), "Reanimate", "targets a creature card");
    resolve_pending(f.b);
    report(f.on_battlefield(0, "Grizzly Bear") && f.b.players[1].graveyard.empty(), "Reanimate",
           "from any graveyard, under your control");
    report(f.b.players[0].life == 18, "Reanimate", "you lose life equal to its mana value");
    fixture g(deck, all);
    target own;
    own.graveyard_id = add_to_graveyard(g.b, 0, g.get("Sol Ring"));
    report(!g.cast("Reanimate", pool_of(0, 0, 1, 0, 0, 0), {own}), "Reanimate", "only a creature card");
}
}

void run_cube_stage2g_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Cube cards: Stage 2 choices while resolving\n";
    test_show_and_tell(deck, all);
    test_frantic_search(deck, all);
    test_reanimate(deck, all);
}
