#include "test_support.h"
#include "player_view.h"

// Companion (rules 103.2b, 116.2g and 702.139).

namespace {
std::vector<card> deck_of(const std::vector<card>& all, const std::vector<std::string>& names, const std::string& rest = "Mountain") {
    std::vector<card> deck;
    for (const auto& name : names) deck.push_back(find_card(all, name));
    while (deck.size() < 40) deck.push_back(find_card(all, rest));
    return deck;
}

bool allowed(const std::vector<card>& all, const std::string& companion, const std::vector<std::string>& names) {
    return companion_problem(find_card(all, companion), deck_of(all, names)).empty();
}

bool listed(const Battle& b) {
    for (const auto& each : legal_game_actions(b))
        if (std::holds_alternative<companion_action>(each.payload)) return true;
    return false;
}

void test_conditions(const std::vector<card>& all) {
    const std::string lurrus = "Lurrus of the Dream-Den", lutri = "Lutri, the Spellchaser", zirda = "Zirda, the Dawnwaker";
    report(!companion_problem(find_card(all, "Lightning Bolt"), deck_of(all, {})).empty(), "companion", "a card without the ability can't be one");
    report(allowed(all, lurrus, {"Black Lotus", "Grizzly Bear", "Lightning Bolt"}), lurrus, "permanents of mana value 2 or less");
    report(!allowed(all, lurrus, {"Black Lotus", "Snapcaster Mage", "Flametongue Kavu"}), lurrus, "not a permanent card of mana value 4");
    report(allowed(all, lurrus, {"Time Spiral", "Upheaval"}), lurrus, "instants and sorceries may cost anything");
    report(allowed(all, lurrus, {"Walking Ballista"}), lurrus, "X is 0 in a deck");
    report(allowed(all, lutri, {"Lightning Bolt", "Black Lotus"}), lutri, "nonland cards with different names, any number of Mountains");
    report(!allowed(all, lutri, {"Lightning Bolt", "Black Lotus", "Lightning Bolt"}), lutri, "not two Lightning Bolts");
    report(allowed(all, zirda, {"Lightning Bolt", "Sol Ring", "Umezawa's Jitte", "Scalding Tarn"}), zirda, "mana abilities, equip and fetching are activated abilities; an instant needs none");
    report(allowed(all, zirda, {"Volcanic Island", "Jace, the Mind Sculptor"}), zirda, "a basic land type's mana ability and loyalty abilities count");
    report(!allowed(all, zirda, {"Grizzly Bear"}), zirda, "not a creature without abilities");
    report(!allowed(all, zirda, {"Mox Ruby", "Oath of Druids"}), zirda, "a triggered ability isn't an activated one");
    report(!allowed(all, zirda, {"Urza's Saga"}), zirda, "an ability it would gain later isn't on the card");
}

void test_taking_it(const std::vector<card>& all) {
    const std::string name = "companion";
    const auto deck = deck_of(all, {});
    const card lurrus = find_card(all, "Lurrus of the Dream-Den");
    Battle refused;
    bool thrown = false;
    try { start_battle(refused, deck_of(all, {"Flametongue Kavu"}), deck, 1, 0, {lurrus, std::nullopt}); } catch (const std::invalid_argument&) { thrown = true; }
    report(thrown, name, "a deck that breaks the condition can't start with it");

    Battle b;
    start_battle(b, deck, deck, 7, 0, {lurrus, std::nullopt});
    report(b.players[0].companion && !b.players[1].companion && b.players[0].hand.size() == 7 && b.players[0].library.size() == 33, name, "outside the game, not in the deck");
    const auto theirs = view_for(b, 1);
    report(theirs.players[0].companion && theirs.players[0].companion->name == lurrus.card_name, name, "the opponent sees which card was revealed");
    keep_hand(b, 0);
    keep_hand(b, 1);
    b.players[0].mana = pool_of(0, 0, 0, 3, 0, 0);
    report(b.step == turn_step::main1 || !companion_to_hand(b, 0), name, "not before the main phase");
    advance_to(b, turn_step::main1);
    b.players[0].mana = pool_of(0, 0, 0, 2, 0, 0);
    report(!apply_game_action(b, {0, companion_action{}}) && !listed(b), name, "two mana isn't enough");
    b.players[0].mana = pool_of(0, 0, 0, 3, 0, 1);
    b.players[1].mana = pool_of(0, 0, 0, 3, 0, 0);
    report(!apply_game_action(b, {1, companion_action{}}), name, "the other player has none");
    report(listed(b), name, "listed as a legal action");
    const int bolt = b.players[0].hand[static_cast<std::size_t>(put_in_hand(b, 0, find_card(all, "Lightning Bolt")))].id;
    {
        Battle waiting = b;
        apply_game_action(waiting, {0, play_action{bolt, {target{1}}}});
        waiting.players[0].mana = pool_of(0, 0, 0, 3, 0, 0);
        report(!waiting.priority.stack.empty() && !companion_to_hand(waiting, 0), name, "not with something on the stack");
    }
    const std::size_t hand = b.players[0].hand.size();
    const auto action = parse_game_action(format_game_action({0, companion_action{}}));
    report(action && apply_game_action(b, *action), name, "pay {3} (the action survives being written down)");
    report(b.priority.stack.empty() && priority_player(b) == 0, name, "a special action: nothing uses the stack and you keep priority");
    report(!b.players[0].companion && b.players[0].hand.size() == hand + 1 && b.players[0].hand.back().source->card_name == lurrus.card_name, name, "it is in your hand");
    const auto& mana = b.players[0].mana;
    report(mana.red + mana.colorless == 1, name, "three mana were paid");
    const auto after = view_for(b, 1);
    report(!after.players[0].companion && after.players[0].hand.size() == 1 && after.players[0].hand.front().name == lurrus.card_name, name, "the opponent knows you hold it");
    b.players[0].mana = pool_of(3, 0, 3, 3, 0, 0);
    report(!apply_game_action(b, {0, companion_action{}}) && !listed(b), name, "only once a game");
    const int lurrus_id = b.players[0].hand.back().id;
    b.players[0].mana = pool_of(1, 0, 1, 1, 0, 0);
    report(apply_game_action(b, {0, play_action{lurrus_id}}), name, "cast like any other card");
    resolve_pending(b);
    report(b.players[0].battlefield.size() == 1, name, "and it resolves");

    game_setup setup;
    setup.decks = {deck, deck};
    setup.seed = 7;
    setup.companions[1] = find_card(all, "Lutri, the Spellchaser");
    Battle again;
    report(!replay_game(again, setup, {}) && again.players[1].companion, name, "a replay starts with the companions too");
}
}

void run_companion_tests(const std::vector<card>& all) {
    std::cout << "Companion\n";
    test_conditions(all);
    test_taking_it(all);
}
