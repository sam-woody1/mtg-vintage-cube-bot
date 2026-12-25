// legal_game_actions, object IDs and known cards, as a training program uses them.
#define NEW(n) std::cout << "-- " n "\n"

template <class T> std::vector<T> listed(const Battle& b) {
    std::vector<T> out;
    for (const auto& action : legal_game_actions(b))
        if (const auto* payload = std::get_if<T>(&action.payload)) out.push_back(*payload);
    return out;
}

Battle at_main(const std::vector<card>& deck, int seat, unsigned seed = 3) {
    Battle b;
    start_battle(b, deck, deck, seed, seat);
    keep_hand(b, seat);
    keep_hand(b, 1 - seat);
    advance_to(b, turn_step::main1);
    for (auto& player : b.players) player.hand.clear();
    return b;
}

void run(const std::vector<card>& deck, const std::vector<card>& all) {
    const auto put = [&](Battle& b, int player, const char* name) {
        const int index = put_on_battlefield(b, player, find_card(all, name));
        b.players[player].battlefield[index].summoning_sick = false;
        return b.players[player].battlefield[index].id;
    };
    const auto resolve = [](Battle& b, int player) { return pass_priority(b, player) && pass_priority(b, 1 - player); };
    {
        NEW("both seats are offered the same choices");
        // Many equal permanents on both sides, so the lists are cut short.
        for (const char* name : {"Fury", "Candelabra of Tawnos", "Lightning Bolt", "Mind Twist", "Toxic Deluge"}) {
            std::size_t count[2]{};
            int own[2]{}, theirs[2]{};
            for (int seat = 0; seat < 2; ++seat) {
                Battle b = at_main(deck, seat);
                std::set<int> mine;
                for (int player : {seat, 1 - seat})
                    for (int i = 0; i < 6; ++i)
                        for (const char* other : {"Grizzly Bear", "Forest"}) {
                            const int id = put(b, player, other);
                            find_permanent(b, id)->tapped = true;
                            if (player == seat) mine.insert(id);
                        }
                set_hand(b, seat, {find_card(all, name)});
                b.players[seat].mana = pool_of(0, 0, 3, 5, 0, 4);
                if (std::string(name) == "Candelabra of Tawnos") {
                    b.players[seat].hand.clear();
                    put(b, seat, name);
                }
                if (std::string(name) == "Fury") {
                    EXPECT("Fury is cast", play_card(b, seat, 0) && resolve(b, seat), true);
                }
                for (const auto& action : legal_game_actions(b)) {
                    ++count[seat];
                    std::vector<target> targets;
                    if (const auto* play = std::get_if<play_action>(&action.payload)) targets = play->targets;
                    if (const auto* use = std::get_if<activate_action>(&action.payload)) targets = use->targets;
                    if (const auto* trigger = std::get_if<trigger_action>(&action.payload)) targets = trigger->targets;
                    for (const auto& chosen : targets)
                        if (chosen.permanent_id) ++(mine.count(chosen.permanent_id) ? own : theirs)[seat];
                }
            }
            EXPECT(name, count[0], count[1]);
            EXPECT("own permanents as targets", own[0], own[1]);
            EXPECT("the opponent's permanents as targets", theirs[0], theirs[1]);
            EXPECT("something is listed", count[0] > 1, true);
        }
    }
    {
        NEW("Brainstorm lists every ordered pair to put back");
        Battle b = at_main(deck, 0);
        set_hand(b, 0, {find_card(all, "Brainstorm"), find_card(all, "Sol Ring"), find_card(all, "Fury")});
        b.players[0].mana = pool_of(0, 1, 0, 0, 0, 0);
        EXPECT("cast", play_card(b, 0, 0) && resolve(b, 0), true);
        std::set<std::vector<int>> pairs;
        for (const auto& choice : listed<hand_choice_action>(b)) pairs.insert(choice.object_ids);
        std::set<std::vector<int>> wanted;
        for (const auto& first : b.players[0].hand)
            for (const auto& second : b.players[0].hand)
                if (first.id != second.id) wanted.insert({first.id, second.id});
        EXPECT("cards in hand", b.players[0].hand.size(), std::size_t(5));
        EXPECT("the ordered pairs", pairs == wanted, true);
    }
    {
        NEW("delve pays for a tax");
        Battle b = at_main(deck, 0);
        put(b, 1, "Thalia, Guardian of Thraben");
        set_hand(b, 0, {find_card(all, "Dig Through Time")});
        for (int i = 0; i < 7; ++i) add_to_graveyard(b, 0, find_card(all, "Forest"));
        b.players[0].mana = pool_of(0, 2, 0, 0, 0, 0);
        const auto ways = listed<play_action>(b);
        EXPECT("Dig Through Time is listed", !ways.empty(), true);
        for (const auto& way : ways) EXPECT("seven cards delved", way.choice.delve_ids.size(), std::size_t(7));
    }
    {
        NEW("attacks: every way to split two attackers, and the same share for each attacker");
        Battle b = at_main(deck, 0);
        put(b, 0, "Grizzly Bear");
        put(b, 0, "Grizzly Bear");
        const int jace = put(b, 1, "Jace, the Mind Sculptor");
        find_permanent(b, jace)->counters["loyalty"] = 3;
        advance_to(b, turn_step::declare_attackers);
        EXPECT("each stays home, attacks the player or attacks Jace", listed<attack_action>(b).size(), std::size_t(9));
    }
    {
        NEW("a large X is listed, and only what can be paid");
        Battle b = at_main(deck, 0);
        set_hand(b, 0, {find_card(all, "Walking Ballista")});
        b.players[0].mana = pool_of(0, 0, 0, 0, 0, 40);
        int largest = -1;
        for (const auto& play : listed<play_action>(b)) largest = std::max(largest, play.choice.x);
        EXPECT("Walking Ballista with 40 mana", largest, 20);
    }
    {
        NEW("a crewed Vehicle can't crew itself");
        Battle b = at_main(deck, 0);
        const int copter = put(b, 0, "Smuggler's Copter"), bear = put(b, 0, "Grizzly Bear");
        const auto crews = [&](int with) {
            for (const auto& use : listed<activate_action>(b))
                if (use.object_id == copter && use.payment.choice.tap_ids == std::vector<int>{with}) return true;
            return false;
        };
        EXPECT("the Bear can crew", crews(bear), true);
        for (const auto& action : legal_game_actions(b)) {
            const auto* use = std::get_if<activate_action>(&action.payload);
            if (use && use->object_id == copter) { apply_game_action(b, action); break; }
        }
        resolve(b, 0);
        EXPECT("Smuggler's Copter is a creature", current_has_type(b, *find_permanent(b, copter), card_type::creature), true);
        EXPECT("it isn't offered for its own crew cost", crews(copter), false);
    }
    {
        NEW("a refused action changes nothing");
        Battle b = at_main(deck, 0);
        const auto ids = set_hand(b, 0, {find_card(all, "Lightning Bolt"), find_card(all, "Force of Will")});
        put(b, 1, "Grizzly Bear");
        b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
        const auto before = legal_game_actions(b);
        const auto rng = b.rng;
        const int next = b.next_object_id;
        target nobody;
        nobody.permanent_id = 99999;
        EXPECT("Bolt without a target", apply_game_action(b, {0, play_action{ids[0]}}), false);
        EXPECT("Bolt at an object that isn't there", apply_game_action(b, {0, play_action{ids[0], {nobody}}}), false);
        EXPECT("Force of Will without its costs", apply_game_action(b, {0, play_action{ids[1]}}), false);
        EXPECT("the other player acting", apply_game_action(b, {1, pass_action{}}), false);
        const auto after = legal_game_actions(b);
        bool same = before.size() == after.size();
        for (std::size_t i = 0; same && i < before.size(); ++i) same = format_game_action(before[i]) == format_game_action(after[i]);
        EXPECT("the same actions are listed", same, true);
        EXPECT("random numbers and IDs are untouched", b.rng == rng && b.next_object_id == next, true);
        EXPECT("the mana is still there", b.players[0].mana.red, 1);
    }
    {
        NEW("listing the actions changes nothing");
        Battle b = at_main(deck, 0);
        set_hand(b, 0, {find_card(all, "Lightning Bolt")});
        b.players[0].mana = pool_of(0, 0, 0, 1, 0, 0);
        const auto rng = b.rng;
        const int next = b.next_object_id;
        legal_game_actions(b);
        EXPECT("random numbers, IDs, hand and mana", b.rng == rng && b.next_object_id == next && b.players[0].hand.size() == 1 &&
               b.players[0].mana.red == 1, true);
    }
    {
        NEW("an object ID doesn't tell the deck slot of a hidden card");
        // Over many shuffles, the lowest ID in a library is as often in each slot of the deck.
        constexpr int games = 4000;
        std::vector<int> slot(4, 0);
        for (int seed = 0; seed < games; ++seed) {
            Battle b;
            start_battle(b, deck, deck, unsigned(seed), 0);
            const auto& library = b.players[0].library;
            const auto lowest = std::min_element(library.begin(), library.end(),
                [](const auto& a, const auto& c) { return a.id < c.id; });
            ++slot[std::size_t((lowest->identity.id - 1) % int(deck.size()) * 4 / int(deck.size()))];
        }
        for (int count : slot) EXPECT("a quarter of the games each", std::abs(count - games / 4) < 150, true);
    }
    {
        NEW("the opening shuffle is fair");
        constexpr int games = 8000;
        for (int player = 0; player < 2; ++player) {
            std::vector<int> top(deck.size(), 0);
            for (int seed = 0; seed < games; ++seed) {
                Battle b;
                start_battle(b, deck, deck, unsigned(seed), seed % 2);
                ++top[std::size_t(b.players[player].library.back().identity.id - 1) % deck.size()];
            }
            const double expected = double(games) / double(deck.size());
            double chi = 0;
            for (int count : top) chi += (count - expected) * (count - expected) / expected;
            const double degrees = double(deck.size() - 1);
            EXPECT("each card on top about equally often", chi < degrees + 5 * std::sqrt(2 * degrees), true);
        }
    }
    {
        NEW("a card returned to its owner's hand is known to the opponent, a drawn one isn't");
        Battle b = at_main(deck, 0);
        const int bear = put(b, 1, "Grizzly Bear");
        put_in_hand(b, 1, find_card(all, "Sol Ring"));
        set_hand(b, 0, {find_card(all, "Brazen Borrower")});
        b.players[0].mana = pool_of(0, 5, 0, 0, 0, 0);
        bool cast = false;
        for (const auto& play : listed<play_action>(b))
            if (!cast && play.targets.size() == 1 && play.targets[0].permanent_id == bear) cast = apply_game_action(b, {0, play});
        EXPECT("Petty Theft is cast", cast && resolve(b, 0), true);
        const auto known = known_hand_cards(b, 0);
        EXPECT("cards in hand", b.players[1].hand.size(), std::size_t(2));
        EXPECT("known cards", known.size(), std::size_t(1));
        EXPECT("it is the Bear", !known.empty() && b.players[1].hand.back().id == known[0], true);
    }
}
#undef NEW
PROBE_MAIN
