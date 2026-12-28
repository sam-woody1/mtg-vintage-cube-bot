// Rules the audit had listed as known limits: costs locked in before mana is made, mulligans in rounds, miracle cards
// revealed only if the player wants to, and which counter "remove a counter" takes.
#include "game_actions.h"
#include "mana_abilities.h"
#include "mtgo_support.h"
#include "player_view.h"

using namespace mtgo;

namespace {
void test_locked_costs(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "costs locked in";
    const auto offered = [](const Battle& b, int id) {
        for (const auto& each : legal_game_actions(b))
            if (const auto* a = std::get_if<play_action>(&each.payload); a && a->object_id == id) return true;
        return false;
    };
    fixture f(deck, all);
    f.next_turn_of(0);
    // Emry, Lurker of the Loch ({2}{U}, affinity for artifacts) with two Lotus Petals: {U}.
    const int petal = f.field(0, "Lotus Petal");
    f.field(0, "Lotus Petal");
    const int emry = f.hold(0, "Emry, Lurker of the Loch");
    f.me.mana = {};
    report(!offered(f.b, emry), name, "no mana yet");
    int index = 0;
    for (const auto& each : mana_abilities_of(f.b, *f.find(petal))) index = each.index;
    report(f.make_mana(0, petal, index, 1) && !f.find(petal) && f.me.mana.blue == 1, name, "a Petal sacrificed for {U}");
    report(offered(f.b, emry), name, "it still counts for affinity");
    Battle other = f.b;
    engine_detail::grant_priority(other, 0);
    report(!offered(other, emry), name, "but not once something else has happened");
    report(f.play(0, emry, pool_of(0, 1, 0, 0, 0, 0)) != 0, name, "cast for {U}");
    report(f.me.mana.total() == 0 && !f.b.before_mana, name, "all of it spent");
}

void test_mulligan_rounds(const std::vector<card>& deck) {
    const std::string name = "mulligans";
    Battle b;
    start_battle(b, deck, deck, 42);
    const int first = current_decision(b).player, second = 1 - first;
    apply_game_action(b, {first, mulligan_action{}});
    report(current_decision(b).player == second, name, "the other player decides before a second mulligan");
    apply_game_action(b, {second, mulligan_action{}});
    report(current_decision(b).player == first, name, "then the first again");
    apply_game_action(b, {first, mulligan_action{}});
    report(current_decision(b).player == second, name, "and so on");
    apply_game_action(b, {second, bottom_action{{b.players[second].hand.front().id}}});
    report(current_decision(b).player == second && apply_game_action(b, {second, keep_action{}}), name, "keeping");
    report(current_decision(b).player == first && apply_game_action(b, {first, mulligan_action{}}) &&
               current_decision(b).player == first, name, "after which the first goes on alone");
}

void test_miracle(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "miracle";
    for (const bool reveal : {false, true}) {
        fixture f(deck, all);
        f.next_turn_of(0);
        f.me.cards_drawn_this_turn = 0;
        const auto hand = f.me.hand.size();
        f.stock(0, "Metamorphosis Fanatic");
        engine_detail::draw_cards(f.b, 0, 1);
        engine_detail::grant_priority(f.b, 0);
        report(current_decision(f.b).kind == decision_kind::trigger && current_decision(f.b).player == 0, name, "asks first");
        report(view_for(f.b, 0).waiting.size() == 1 && view_for(f.b, 1).waiting.empty(), name, "the opponent isn't shown the card");
        report(legal_game_actions(f.b).size() == 2, name, "reveal it or not");
        report(apply_game_action(f.b, {0, trigger_action{0, {}, {}, reveal ? std::vector<int>{} : std::vector<int>{0}}}), name, "answered");
        report(f.b.priority.stack.size() == (reveal ? 1u : 0u) && f.me.hand.size() == hand + 1, name,
               reveal ? "the trigger is on the stack" : "nothing happens");
        report(priority_player(f.b) == 0, name, "and the player has priority");
    }
}

void test_counter_choice(const std::vector<card>& deck, const std::vector<card>& all) {
    const std::string name = "remove a counter";
    for (const int kind : {0, 1, 2}) {
        fixture f(deck, all);
        f.next_turn_of(0);
        const int elf = f.field(0, "Glen Elendra Guardian");
        f.find(elf)->counters = {{"-1/-1", 1}, {"stun", 1}};
        f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
        const int bolt = f.b.priority.stack.back().id;
        f.me.mana = pool_of(0, 2, 0, 0, 0, 0);
        std::vector<int> listed;
        for (const auto& each : legal_game_actions(f.b))
            if (const auto* a = std::get_if<activate_action>(&each.payload); a && a->object_id == elf) {
                listed.push_back(a->payment.choice.counter_kind);
                const auto text = format_game_action(each);
                const auto back = parse_game_action(text);
                report(back && std::get<activate_action>(back->payload).payment.choice.counter_kind == listed.back(), name, "written and read back");
            }
        report(listed == std::vector<int>{1, 2}, name, "both kinds are offered");
        cost_choice choice;
        choice.counter_kind = kind;
        report(f.activate(0, elf, 1, pool_of(0, 2, 0, 0, 0, 0), {on_stack(bolt)}, choice), name, "activated");
        report(f.counters(elf, "stun") == (kind == 2 ? 0 : 1) && f.counters(elf, "-1/-1") == (kind == 2 ? 1 : 0), name, "the chosen kind");
        choice.counter_kind = 3;
        report(!f.activate(0, elf, 1, pool_of(0, 2, 0, 0, 0, 0), {on_stack(bolt)}, choice), name, "no such kind");
    }
}

void test_concede(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    f.next_turn_of(0);
    lose_game(f.b, 0);
    report(f.b.winner == 1 && current_decision(f.b).kind == decision_kind::finished, "concede", "the other player wins");
}

void test_combinations(const std::vector<card>& deck, const std::vector<card>& all) {
    {   // Painter's Servant makes every card share a color, so Grindstone mills the whole library, lands and all.
        const std::string name = "Painter's Servant and Grindstone";
        fixture f(deck, all);
        f.next_turn_of(0);
        const int servant = f.field(0, "Painter's Servant"), stone = f.field(0, "Grindstone");
        f.find(servant)->chosen_name = "blue";
        report(f.you.library.size() > 10, name, "a library to mill");
        report(f.activate(0, stone, 1, pool_of(0, 0, 0, 0, 0, 3), {on_player(1)}), name, "activated");
        f.resolve();
        report(f.you.library.empty(), name, "all of it");
    }
    {   // "Colorless spells from the top of your library": nothing is colorless any more.
        const std::string name = "Painter's Servant and Mystic Forge";
        for (const bool painted : {false, true}) {
            fixture f(deck, all);
            f.next_turn_of(0);
            f.field(0, "Mystic Forge");
            if (painted) f.find(f.field(0, "Painter's Servant"))->chosen_name = "red";
            const int top = f.stock(0, "Karn, Scion of Urza");
            f.me.mana = any_mana();
            bool offered = false;
            for (const auto& each : legal_game_actions(f.b)) std::visit([&](const auto& a) { if constexpr (std::is_same_v<std::decay_t<decltype(a)>, permitted_cast_action> || std::is_same_v<std::decay_t<decltype(a)>, graveyard_cast_action> || std::is_same_v<std::decay_t<decltype(a)>, play_action>) offered = offered || a.object_id == top; }, each.payload);
            report(offered == !painted, name, painted ? "Karn isn't colorless any more" : "Karn is colorless");
        }
    }
    {   // Thespian's Stage as Dark Depths has no ice counters: Marit Lage.
        const std::string name = "Thespian's Stage and Dark Depths";
        fixture f(deck, all);
        f.next_turn_of(0);
        const int stage = f.field(0, "Thespian's Stage"), depths = f.field(0, "Dark Depths");
        f.find(depths)->counters["ice"] = 10;
        report(f.activate(0, stage, 1, pool_of(0, 0, 0, 0, 0, 2), {on(depths)}) ||
                   f.activate(0, stage, 2, pool_of(0, 0, 0, 0, 0, 2), {on(depths)}), name, "copies it");
        f.resolve();
        for (int i = 0; i < 4 && f.find(depths) && f.find(stage); ++i) {   // the legend rule: keep the copy
            const auto view = event_choice_for(f.b, 0);
            if (!view) break;
            for (std::size_t n = 0; n < view->options.size(); ++n)
                if (view->options[n].source_id == stage && choose_game_event(f.b, 0, view->id, static_cast<int>(n))) break;
        }
        f.resolve();
        report(f.count(0, "Marit Lage") == 1 && !f.find(stage) && !f.find(depths), name, "a 20/20");
        report(f.power(f.first(0, "Marit Lage")) == 20, name, "of the right size");
    }
    {   // Grist is a creature card in exile: its loyalty abilities are lent too (at most one each turn, rule 606.3).
        const std::string name = "Agatha's Soul Cauldron and Grist";
        fixture f(deck, all);
        f.next_turn_of(0);
        const int cauldron = f.field(0, "Agatha's Soul Cauldron"), bear = f.field(0, "Grizzly Bear");
        report(f.activate(0, cauldron, 1, {}, {on_card(f.bury(0, "Grist, the Hunger Tide"))}) && f.aim(0, {on(bear)}), name, "a creature card is exiled");
        f.resolve();
        const auto lent = lent_abilities(f.b, *f.find(bear));
        report(lent.size() == 3, name, "three loyalty abilities");
        if (lent.size() == 3) {
            report(!f.activate(0, bear, lent[1].index), name, "no loyalty to pay -2");
            report(f.activate(0, bear, lent[0].index) && f.counters(bear, "loyalty") == 1, name, "+1");
            f.resolve();
            report(f.count(0, "Black and Green Insect") >= 1, name, "an Insect");
            report(!f.activate(0, bear, lent[0].index), name, "once each turn");
        }
    }
    {   // Voq as Grist from a graveyard: a planeswalker, with its loyalty.
        const std::string name = "Voq and Grist";
        fixture f(deck, all);
        f.next_turn_of(0);
        f.bury(1, "Grist, the Hunger Tide");
        f.put(0, "Voq, Torchbearer", any_mana());
        pass_pair(f.b);
        const auto view = zone_choice_for(f.b, 0);
        report(view && view->options.size() == 1 && choose_zone_replacement(f.b, 0, view->id, 1), name, "a creature card in a graveyard");
        f.resolve();
        const int grist = f.first(0, "Grist, the Hunger Tide");
        report(grist && f.counters(grist, "loyalty") == 3 && !current_has_type(f.b, *f.find(grist), card_type::creature), name, "a planeswalker with loyalty 3");
    }
    {   // Q's copy of a card with an adventure, cast as the adventure: nothing of it is left anywhere.
        const std::string name = "Q and Bonecrusher Giant";
        fixture f(deck, all);
        f.next_turn_of(0);
        f.me.library.clear();
        f.me.hand.clear();
        f.stock(0, "Bonecrusher Giant");
        f.put(0, "Q, Stacking the Deck", pool_of(0, 0, 0, 2, 0, 2));
        f.resolve();
        const int giant = f.in(f.b.exile, "Bonecrusher Giant");
        cost_choice cost;
        cost.pitch_ids = {f.hold(0, "Forest")};
        report(f.activate(0, giant, 1, {}, {}, cost), name, "a copy");
        pass_pair(f.b);
        const auto view = optional_choice_for(f.b, 0);
        cost_choice stomp;
        stomp.adventure = true;
        f.me.mana = pool_of(0, 0, 0, 1, 0, 1);
        report(view && cast_during_resolution(f.b, 0, view->cast_object_id, {on_player(1)}, std::nullopt, 0, stomp), name, "cast as Stomp");
        f.resolve();
        report(f.you.life == 18 && f.b.exile.size() == 2 && f.me.graveyard.empty(), name, "2 damage, and the copy ceases to exist");
    }
    {   // Q's copy of a card with a land on its back is a spell only: a land isn't cast.
        const std::string name = "Q and Sink into Stupor";
        fixture f(deck, all);
        f.next_turn_of(0);
        f.me.library.clear();
        f.me.hand.clear();
        f.stock(0, "Sink into Stupor");
        f.put(0, "Q, Stacking the Deck", pool_of(0, 0, 0, 2, 0, 2));
        f.resolve();
        cost_choice cost;
        cost.pitch_ids = {f.hold(0, "Forest")};
        report(f.activate(0, f.b.exile.back().id, 1, {}, {}, cost), name, "a copy");
        pass_pair(f.b);
        const auto view = optional_choice_for(f.b, 0);
        cost_choice back;
        back.back_face = true;
        f.me.mana = any_mana();
        report(view && !cast_during_resolution(f.b, 0, view->cast_object_id, {}, std::nullopt, 0, back), name, "not the land");
    }
    {   // Phasing out isn't leaving the battlefield (rule 702.26d): what is exiled "until it leaves" stays exiled.
        const std::string name = "Talon Gates of Madara and Deep-Cavern Bat";
        fixture f(deck, all);
        f.next_turn_of(1);
        f.me.hand.clear();
        const int bolt = f.hold(0, "Lightning Bolt");
        f.put(1, "Deep-Cavern Bat", any_mana());
        pass_pair(f.b);
        for (int i = 0; i < 12 && !f.in(f.b.exile, "Lightning Bolt"); ++i) {
            const auto actions = legal_game_actions(f.b);
            const game_action* chosen = nullptr;
            for (const auto& each : actions) {
                if (const auto* a = std::get_if<optional_action>(&each.payload); a && !a->accept) continue;
                if (const auto* a = std::get_if<hand_choice_action>(&each.payload); a && a->object_ids.empty()) continue;
                chosen = &each;
                break;
            }
            if (std::any_of(actions.begin(), actions.end(), [](const auto& each) { return std::holds_alternative<pass_action>(each.payload); })) pass_pair(f.b);
            else if (chosen) apply_game_action(f.b, *chosen);
        }
        report(bolt && f.in(f.b.exile, "Lightning Bolt") != 0, name, "the Bat takes a card");
        const int bat = f.first(1, "Deep-Cavern Bat");
        report(f.activate(0, f.hold(0, "Talon Gates of Madara"), 2, pool_of(0, 0, 0, 0, 0, 4)) && f.aim(0, {on(bat)}), name, "phase the Bat out");
        f.resolve();
        report(!f.find(bat) && f.in(f.b.exile, "Lightning Bolt") != 0, name, "the card stays exiled");
        f.next_turn_of(0);
        f.next_turn_of(1);
        report(f.find(bat) && f.in(f.b.exile, "Lightning Bolt") != 0, name, "still, once the Bat is back");
        f.put(1, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on(bat)});
        f.resolve();
        report(f.in(f.me.hand, "Lightning Bolt") != 0, name, "returned when it dies");
    }
    {   // A gift is given as the spell resolves (rule 702.174): not if its only target is gone.
        const std::string name = "Into the Flood Maw";
        fixture f(deck, all);
        f.next_turn_of(0);
        const int ring = f.field(1, "Sol Ring");
        cost_choice gift;
        gift.modes = {2};
        gift.kicked = true;
        report(f.put(0, name, pool_of(0, 1, 0, 0, 0, 0), {on(ring)}, gift) > 0, name, "a gift is promised");
        engine_detail::move_card(f.b, ring, zone_destination{zone::graveyard});
        f.resolve();
        report(f.count(1, "Fish") == 0 && f.in(f.me.graveyard, name), name, "no Fish if the spell doesn't resolve");
    }
    {   // "For as long as this creature remains" ends when it phases out (rule 702.26f), and doesn't start again.
        const std::string name = "Talon Gates of Madara and The Wondrous Wasp";
        fixture f(deck, all);
        f.next_turn_of(1);
        const int swift = f.field(0, "Monastery Swiftspear");
        f.put(1, "The Wondrous Wasp", any_mana());
        pass_pair(f.b);
        report(f.aim(1, {on(swift)}), name, "the Wasp stings a creature");
        f.resolve();
        report(!f.keyword_of(swift, keyword::haste), name, "it has no abilities");
        const int wasp = f.first(1, "The Wondrous Wasp");
        report(f.activate(0, f.hold(0, "Talon Gates of Madara"), 2, pool_of(0, 0, 0, 0, 0, 4)) && f.aim(0, {on(wasp)}), name, "phase the Wasp out");
        f.resolve();
        report(!f.find(wasp) && f.keyword_of(swift, keyword::haste), name, "its abilities are back");
        f.next_turn_of(0);
        f.next_turn_of(1);
        report(f.find(wasp) && f.keyword_of(swift, keyword::haste), name, "also once the Wasp has phased in");
    }
    {
        const std::string name = "Bonecrusher Giant";
        fixture f(deck, all);
        const int giant = f.field(0, name);
        report(f.put(0, "Mutagenic Growth", pool_of(0, 0, 0, 0, 1, 0), {on(giant)}) > 0, name, "your own spell targets it");
        f.resolve();
        report(f.me.life == 18, name, "2 damage to you");
    }
    {
        const std::string name = "Phyrexian Dragon Engine";
        fixture f(deck, all);
        const int engine = f.bury(0, name);
        f.me.hand.clear();
        for (int i = 0; i < 8; ++i) f.stock(0, "Island");
        report(f.activate(0, engine, 2, pool_of(0, 0, 0, 2, 0, 3)), name, "unearthed with no cards in hand");
        pass_pair(f.b);
        pass_pair(f.b);
        f.answer(0, true);
        report(f.me.hand.size() == 3, name, "an empty hand may be discarded for three cards");
    }
    {   // Connive with the creature gone (rule 701.50b): its controller still draws and discards.
        const std::string name = "Ledger Shredder";
        fixture f(deck, all);
        f.next_turn_of(0);
        const int shredder = f.field(1, name);
        f.stock(1, "Forest");
        f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
        f.resolve();
        f.put(0, "Lightning Bolt", pool_of(0, 0, 0, 1, 0, 0), {on_player(1)});
        engine_detail::move_card(f.b, shredder, zone_destination{zone::graveyard});
        const auto hand = f.you.hand.size();
        for (int i = 0; i < 6 && !hand_choice_for(f.b, 1) && !f.b.priority.stack.empty(); ++i) pass_pair(f.b);
        report(f.you.hand.size() == hand + 1 && hand_choice_for(f.b, 1), name, "draws, and has to discard");
    }
}
}

void run_rules_gaps_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Rules once listed as limits\n";
    test_locked_costs(deck, all);
    test_mulligan_rounds(deck);
    test_miracle(deck, all);
    test_counter_choice(deck, all);
    test_concede(deck, all);
    test_combinations(deck, all);
}
