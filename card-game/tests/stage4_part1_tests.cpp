// Engine tests for Stage 4 part 1: linked exile ("until this leaves the battlefield", "the exiled
// card"), delayed triggers at the next upkeep or end step that aren't about an object, and
// looking at a library's top card or a random card in a hand. Fixture cards 126-129.
#include "game_actions.h"
#include "hand_choice.h"
#include "optional_choice.h"
#include "zones.h"
#include "zone_replacements.h"
#include "test_support.h"

#include <algorithm>

namespace {
target at(int id) {
    target t;
    t.permanent_id = id;
    return t;
}
const target opponent{1, -1};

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
        const int id = b.players[player].battlefield[put_on_battlefield(b, player, get(name))].id;
        find_permanent(b, id)->summoning_sick = false;
        return id;
    }
    // Casts from player 0's hand; the spell resolves.
    bool cast(const std::string& name, const mana_pool& pool, std::vector<target> targets = {}) {
        const int index = put_in_hand(b, 0, get(name));
        b.players[0].mana = pool;
        return play_card(b, 0, index, targets) && pass_pair(b);
    }
    // The trigger waiting for targets gets these; everything then resolves.
    bool aim(std::vector<target> targets) {
        const bool ok = apply_game_action(b, {0, trigger_action{0, std::move(targets)}});
        resolve_pending(b);
        return ok;
    }
    int first(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return each.id;
        return 0;
    }
    int count(const std::vector<card_instance>& zone, const std::string& name) const {
        return static_cast<int>(std::count_if(zone.begin(), zone.end(),
                                              [&](const auto& each) { return each.source->card_name == name; }));
    }
    bool pick(int chooser, const std::vector<int>& ids) {
        const auto view = hand_choice_for(b, chooser);
        const bool ok = view && choose_hand_cards(b, chooser, view->request_id, ids);
        resolve_pending(b);
        return ok;
    }
};

void test_until_leaves(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Exiled while the vault stays; back under its owner's control when the vault leaves.
        fixture f(deck, all);
        const int theirs = f.field(1, "Grizzly Bear");
        CHECK(f.cast("Pocket Vault", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(theirs)}));
        CHECK(!find_permanent(f.b, theirs) && f.count(f.b.exile, "Grizzly Bear") == 1 && f.b.linked_exiles.size() == 1);
        advance_to(f.b, turn_step::end);   // nothing else returns it
        CHECK(f.count(f.b.exile, "Grizzly Bear") == 1);
        engine_detail::move_card(f.b, f.first(0, "Pocket Vault"), {zone::graveyard});
        CHECK(f.first(1, "Grizzly Bear") != 0 && f.b.exile.empty() && f.b.linked_exiles.empty());
        CHECK(f.first(0, "Grizzly Bear") == 0);
    }
    {   // The vault left before its trigger resolved: nothing is exiled (rule 610.3c).
        fixture f(deck, all);
        const int theirs = f.field(1, "Grizzly Bear");
        CHECK(f.cast("Pocket Vault", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(apply_game_action(f.b, {0, trigger_action{0, {at(theirs)}}}));
        engine_detail::move_card(f.b, f.first(0, "Pocket Vault"), {zone::graveyard});
        resolve_pending(f.b);
        CHECK(find_permanent(f.b, theirs) && f.b.exile.empty() && f.b.linked_exiles.empty());
    }
    {   // Another permanent leaving doesn't return it, nor does a second vault leaving.
        fixture f(deck, all);
        const int theirs = f.field(1, "Grizzly Bear");
        const int other = f.field(1, "Grizzly Bear");
        CHECK(f.cast("Pocket Vault", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(theirs)}));
        const int first_vault = f.first(0, "Pocket Vault");
        CHECK(f.cast("Pocket Vault", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(other)}));
        int second_vault = 0;
        for (const auto& each : f.b.players[0].battlefield)
            if (each.source->card_name == "Pocket Vault" && each.id != first_vault) second_vault = each.id;
        engine_detail::move_card(f.b, second_vault, {zone::graveyard});
        CHECK(f.count(f.b.exile, "Grizzly Bear") == 1 && f.b.players[1].battlefield.size() == 1);
        engine_detail::move_card(f.b, first_vault, {zone::graveyard});
        CHECK(f.b.exile.empty() && f.b.players[1].battlefield.size() == 2);
    }
    {   // A returning card whose entry asks its owner a question: the return waits for the answer.
        fixture f(deck, all);
        card vault = f.get("Pocket Vault");
        for (auto& e : vault.effects) e.filter = {};   // any permanent, for this test
        const int ford = f.field(1, "Thornwater Ford");
        const int index = put_in_hand(f.b, 0, vault);
        f.b.players[0].mana = pool_of(1, 0, 0, 0, 0, 1);
        CHECK(play_card(f.b, 0, index, {}) && pass_pair(f.b));
        CHECK(f.aim({at(ford)}));
        const int mine = f.first(0, "Pocket Vault");
        CHECK(f.count(f.b.exile, "Thornwater Ford") == 1);
        engine_detail::move_card(f.b, mine, {zone::graveyard});
        const auto pay = zone_choice_for(f.b, 1);
        CHECK(pay && choose_zone_replacement(f.b, 1, pay->id, 1));
        resolve_pending(f.b);
        const permanent* back = nullptr;
        for (const auto& each : f.b.players[1].battlefield)
            if (each.source->card_name == "Thornwater Ford") back = &each;
        CHECK(back && !back->tapped && f.b.players[1].life == 18 && f.b.exile.empty());
    }
    {   // The card left exile first: it stays where it went.
        fixture f(deck, all);
        const int theirs = f.field(1, "Grizzly Bear");
        CHECK(f.cast("Pocket Vault", pool_of(1, 0, 0, 0, 0, 1)));
        CHECK(f.aim({at(theirs)}));
        engine_detail::move_card(f.b, f.b.exile[0].id, {zone::graveyard});
        engine_detail::move_card(f.b, f.first(0, "Pocket Vault"), {zone::graveyard});
        CHECK(f.first(1, "Grizzly Bear") == 0 && f.count(f.b.players[1].graveyard, "Grizzly Bear") == 1);
    }
}

void test_exiled_card(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // The controller picks a nonland card; it comes back to the hand when the warden leaves.
        fixture f(deck, all);
        const auto hand = set_hand(f.b, 1, {f.get("Grizzly Bear"), f.get("Mountain"), f.get("Divination")});
        CHECK(f.cast("Hand Warden", pool_of(1, 0, 1, 0, 0, 0)));
        resolve_pending(f.b, true);   // "target opponent" is the only opponent
        CHECK(known_hand_cards(f.b, 0) == hand);
        CHECK(!f.pick(0, {hand[1]}));   // a land can't be chosen
        CHECK(f.pick(0, {hand[2]}));
        CHECK(f.count(f.b.exile, "Divination") == 1 && f.b.players[1].hand.size() == 2);
        engine_detail::move_card(f.b, f.first(0, "Hand Warden"), {zone::graveyard});
        CHECK(f.count(f.b.exile, "Divination") == 1);   // the leaves trigger returns it, not the move
        engine_detail::grant_priority(f.b, 0);
        resolve_pending(f.b, true);
        CHECK(f.b.exile.empty() && f.count(f.b.players[1].hand, "Divination") == 1 && f.b.linked_exiles.empty());
    }
    {   // The warden left before its enters trigger resolved: the card stays exiled.
        fixture f(deck, all);
        set_hand(f.b, 1, {f.get("Divination")});
        CHECK(f.cast("Hand Warden", pool_of(1, 0, 1, 0, 0, 0)));
        engine_detail::move_card(f.b, f.first(0, "Hand Warden"), {zone::graveyard});
        engine_detail::grant_priority(f.b, 0);   // the leaves trigger goes on the stack above it
        resolve_pending(f.b, true);
        CHECK(f.count(f.b.exile, "Divination") == 1 && f.b.players[1].hand.empty());
    }
}

void test_scheduled(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Look at the top card now; draw at the next turn's upkeep, not before.
        fixture f(deck, all);
        const int trinket = f.field(0, "Seer's Trinket");
        const int top = f.b.players[1].library.back().id;
        CHECK(apply_game_action(f.b, {0, activate_action{trinket, 1, {opponent}, {}}}));
        resolve_pending(f.b, true);
        CHECK(known_library_cards(f.b, 0, 1) == std::vector<int>{top} && known_library_cards(f.b, 1, 1).empty());
        CHECK(f.b.delayed_triggers.size() == 1 && f.b.delayed_triggers[0].step == trigger_step::upkeep);
        const auto hand = f.b.players[0].hand.size();
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b, true);
        CHECK(f.b.players[0].hand.size() == hand);
        advance_to(f.b, turn_step::upkeep);   // the opponent's upkeep: "the next turn's upkeep"
        resolve_pending(f.b, true);
        CHECK(f.b.active_player == 1 && f.b.players[0].hand.size() == hand + 1);
        CHECK(f.b.delayed_triggers.empty());
        engine_detail::shuffle_library(f.b, 1);   // a shuffle forgets what was seen
        CHECK(known_library_cards(f.b, 0, 1).empty());
    }
    {   // A random card from a hand; the draw comes at the next end step.
        fixture f(deck, all);
        const auto hand = set_hand(f.b, 1, {f.get("Grizzly Bear"), f.get("Mountain"), f.get("Divination")});
        const auto mine = f.b.players[0].hand.size();
        CHECK(f.cast("Peeking Charm", pool_of(0, 1, 0, 0, 0, 0), {opponent}));
        const auto seen = known_hand_cards(f.b, 0);
        CHECK(seen.size() == 1 && std::find(hand.begin(), hand.end(), seen[0]) != hand.end());
        CHECK(f.b.players[0].hand.size() == mine);
        advance_to(f.b, turn_step::end);
        resolve_pending(f.b, true);
        CHECK(f.b.players[0].hand.size() == mine + 1 && f.b.delayed_triggers.empty());
    }
    {   // Your own hand: you already see it.
        fixture f(deck, all);
        CHECK(f.cast("Peeking Charm", pool_of(0, 1, 0, 0, 0, 0), {target{0, -1}}));
        CHECK(f.b.players[0].hand_seen_by_opponent.empty());
    }
}

void test_rejected_rows() {
    const bad_row cases[] = {
        {"UPDATE card_effects SET link = 'forever' WHERE card_id = 126", "an unknown link"},
        {"UPDATE card_effects SET action = 'destroy' WHERE card_id = 126", "a link on a destroy"},
        {"UPDATE card_effects SET link = NULL WHERE card_id = 127 AND position = 1 AND event = 'enters'",
         "return_linked with nothing linked"},
        {"DELETE FROM card_effects WHERE card_id = 127 AND action = 'return_linked'", "a linked card never returned"},
        {"UPDATE card_effects SET delay_step = 'upkeep' WHERE card_id = 128 AND action = 'look_library_top'",
         "delay_step on another action"},
        {"UPDATE card_effects SET delay_step = 'cleanup' WHERE card_id = 128 AND action = 'schedule'",
         "an unknown delay step"},
        {"DELETE FROM card_effects WHERE card_id = 128 AND event = 'delayed'", "schedule with nothing to trigger"},
        {"DELETE FROM card_effects WHERE card_id = 129 AND action = 'schedule'", "delayed rows with no setup"},
        {"UPDATE card_effects SET action = 'sacrifice_it', amount = 0, target = 'none' WHERE card_id = 129 AND "
         "event = 'delayed'", "sacrifice_it after schedule"},
        {"UPDATE card_effects SET target = 'player' WHERE card_id = 129 AND event = 'delayed'",
         "a delayed row choosing a target"},
        {"UPDATE card_effects SET target = 'you' WHERE card_id = 127 AND action = 'exile_chosen'",
         "exiling from your own hand"},
        {"UPDATE card_effects SET amount = 1 WHERE card_id = 128 AND action = 'look_library_top'",
         "looking with an amount"},
        {"UPDATE card_effects SET action = 'exile', amount = 0, target = 'permanent', link = 'until_source_leaves' "
         "WHERE card_id = 123", "a link on a spell"},
    };
    expect_rejected_rows(cases, "stage 4 part 1 rows");
}
}

void run_stage4_part1_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Linked exile, scheduled delayed triggers, looking at cards\n";
    test_until_leaves(deck, all);
    test_exiled_card(deck, all);
    test_scheduled(deck, all);
    test_rejected_rows();
}
