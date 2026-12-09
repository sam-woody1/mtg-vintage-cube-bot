#include "abilities.h"
#include "library_search.h"
#include "zone_test_support.h"

namespace {
int hand_index(const Battle& b, int player, const std::string& name) {
    const auto& hand = b.players[player].hand;
    const auto found = std::find_if(hand.begin(), hand.end(), [&](const auto& object) {
        return object.source.card_name == name;
    });
    return found == hand.end() ? -1 : static_cast<int>(found - hand.begin());
}

unsigned demo_seed(const std::vector<card>& deck) {
    for (unsigned seed = 0; seed < 100; ++seed) {
        const Battle b = started_battle(deck, seed);
        if (hand_index(b, 0, "Forest") >= 0 && hand_index(b, 0, "Trailmark Crossing") >= 0 &&
            hand_index(b, 1, "Mountain") >= 0 && hand_index(b, 1, "Lightning Bolt") >= 0)
            return seed;
    }
    throw std::runtime_error("No suitable search demonstration opening hand");
}

std::vector<int> library_order(const Player& player) {
    std::vector<int> order;
    for (const auto& object : player.library) order.push_back(object.id);
    return order;
}

std::vector<int> run_search_demo(const std::vector<card>& deck, unsigned seed, bool pick_card = true) {
    Battle b = started_battle(deck, seed);
    const auto initial = cards_by_owner(b);
    advance_to(b, turn_step::main1);
    CHECK(play_card(b, 0, hand_index(b, 0, "Forest")));
    advance_to(b, turn_step::untap);
    advance_to(b, turn_step::main1);
    CHECK(play_card(b, 1, hand_index(b, 1, "Mountain")));
    advance_to(b, turn_step::untap);
    advance_to(b, turn_step::main1);
    CHECK(play_card(b, 0, hand_index(b, 0, "Trailmark Crossing")));
    auto& player = b.players[0];
    if (player.battlefield.size() != 2) return {};
    const auto& crossing = player.battlefield.back();
    if (crossing.source.card_name != "Trailmark Crossing") return {};
    const int crossing_id = crossing.id;
    const int physical_crossing = crossing.identity.id;
    CHECK(!activate_ability(b, 0, crossing_id, 1)); // Mana has not been paid.
    CHECK(player.battlefield.size() == 2 && player.graveyard.empty());
    CHECK(tap_for_mana(b, 0, 0));
    CHECK(activate_ability(b, 0, crossing_id, 1));
    CHECK(player.mana.total() == 0 && player.battlefield.size() == 1);
    CHECK(player.graveyard.size() == 1 && player.graveyard.front().identity.id == physical_crossing);
    CHECK(library_search_player(b) == -1 && player.life == 20);
    CHECK(pass_priority(b, 0));
    CHECK(tap_for_mana(b, 1, 0));
    CHECK(play_card(b, 1, hand_index(b, 1, "Lightning Bolt"), {{0, -1}}));
    CHECK(pass_pair(b));
    CHECK(player.life == 17 && library_search_player(b) == -1);
    CHECK(pass_pair(b));
    CHECK(player.life == 18 && library_search_player(b) == 0 && priority_player(b) == -1);
    CHECK(b.priority.stack.size() == 1);
    CHECK(!library_search_for(b, 1));
    CHECK(!pass_priority(b, 0) && !pass_priority(b, 1));

    const auto view = library_search_for(b, 0);
    CHECK(view && !view->options.empty());
    if (!view || view->options.empty()) return {};
    std::vector<std::string> names;
    for (const auto& object : player.library) names.push_back(object.source.card_name);
    std::sort(names.begin(), names.end());
    CHECK(view->inspected_names == names);
    CHECK(std::all_of(view->options.begin(), view->options.end(), [](const auto& option) {
        return option.name == "Grizzly Bear";
    }));
    CHECK(std::is_sorted(view->options.begin(), view->options.end(), [](const auto& left, const auto& right) {
        return left.object_id < right.object_id;
    }));
    const int chosen = view->options.front().object_id;
    const auto chosen_location = engine_detail::locate_card(b, chosen);
    CHECK(chosen_location && chosen_location->area == zone::library && chosen_location->player == 0);
    if (!chosen_location) return {};
    const int physical_choice = player.library[chosen_location->index].identity.id;
    const auto wrong_type = std::find_if(player.library.begin(), player.library.end(), [](const auto& object) {
        return !object.source.has_type(card_type::creature);
    });
    CHECK(wrong_type != player.library.end());
    if (wrong_type == player.library.end()) return {};
    const auto old_order = library_order(player);
    const auto old_rng = b.rng;
    const auto old_hand_size = player.hand.size();
    CHECK(!choose_library_card(b, 0, view->request_id, wrong_type->id));
    CHECK(!choose_library_card(b, 1, view->request_id, chosen));
    CHECK(!choose_library_card(b, 0, view->request_id + 1, chosen));
    CHECK(!choose_library_card(b, 0, view->request_id, b.players[1].library.back().id));
    CHECK(library_order(player) == old_order && b.rng == old_rng);
    CHECK(player.life == 18 && player.hand.size() == old_hand_size && library_search_player(b) == 0);

    auto expected = old_order;
    if (pick_card) expected.erase(expected.begin() + chosen_location->index);
    auto expected_rng = old_rng;
    std::shuffle(expected.begin(), expected.end(), expected_rng);
    CHECK(choose_library_card(b, 0, view->request_id, pick_card ? std::optional<int>{chosen} : std::nullopt));
    if (pick_card) {
        CHECK(player.hand.size() == old_hand_size + 1 && player.hand.back().identity.id == physical_choice);
        CHECK(player.hand.back().id != chosen && !engine_detail::locate_card(b, chosen));
    } else {
        CHECK(player.hand.size() == old_hand_size && engine_detail::locate_card(b, chosen));
    }
    CHECK(library_order(player) == expected && b.rng == expected_rng);
    CHECK(player.life == 20 && priority_player(b) == 0 && b.priority.stack.empty());
    CHECK(!choose_library_card(b, 0, view->request_id, std::nullopt));
    CHECK(cards_by_owner(b) == initial);
    return library_order(player);
}

void test_empty_and_repeated_search(const std::vector<card>& starter) {
    const std::vector<card> short_deck(7, find_card(starter, "Forest"));
    Battle b = started_battle(short_deck);
    advance_to(b, turn_step::main1);
    card spell;
    spell.types = {card_type::instant};
    const effect search{effect_event::cast, effect_action::search_library, 0,
                        target_kind::you, 1, card_type::creature};
    spell.effects = {search, search, {effect_event::cast, effect_action::gain_life, 1, target_kind::you}};
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, put_in_hand(b, 1, spell)));
    CHECK(pass_pair(b));
    const auto first = library_search_for(b, 1);
    CHECK(first && first->options.empty() && !library_search_for(b, 0));
    if (!first) return;
    CHECK(!b.priority.stack.empty() && b.priority.stack.back().physical_card);
    CHECK(choose_library_card(b, 1, first->request_id, std::nullopt));
    const auto second = library_search_for(b, 1);
    CHECK(second && second->options.empty() && second->request_id != first->request_id);
    if (!second) return;
    CHECK(!choose_library_card(b, 1, first->request_id, std::nullopt));
    CHECK(choose_library_card(b, 1, second->request_id, std::nullopt));
    CHECK(b.players[1].life == 21 && b.players[1].graveyard.size() == 1);
    CHECK(b.priority.stack.empty() && priority_player(b) == 0 && !b.players[1].drew_from_empty);
}
}

void run_library_search_tests(const std::vector<card>& starter) {
    std::cout << "SQL activation, private search, and resumed resolution\n";
    const auto demo = load_deck("cards.db", "Search Demonstration");
    const auto fixture = find_card(demo, "Trailmark Crossing");
    CHECK(fixture.activated_abilities.size() == 1 && fixture.effects.size() == 3);
    if (fixture.activated_abilities.size() != 1 || fixture.effects.size() != 3) return;
    CHECK(fixture.activated_abilities.front().tap_source);
    CHECK(fixture.activated_abilities.front().sacrifice == sacrifice_cost::source);
    CHECK(fixture.activated_abilities.front().mana.generic_cost == 1);
    CHECK(fixture.effects[1].search_type == card_type::creature);
    const auto seed = demo_seed(demo);
    const auto first = run_search_demo(demo, seed);
    CHECK(!first.empty());
    CHECK(first == run_search_demo(demo, seed));
    CHECK(!run_search_demo(demo, seed, false).empty());
    test_empty_and_repeated_search(starter);
}
