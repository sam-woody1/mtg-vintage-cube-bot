#include "library_search.h"
#include "zone_test_support.h"

namespace {
int library_object(const Player& player, const std::string& name) {
    const auto found = std::find_if(player.library.begin(), player.library.end(), [&](const auto& object) {
        return object.source->card_name == name;
    });
    return found == player.library.end() ? 0 : found->id;
}

void test_search_to_battlefield(const card& forest, const card& mountain, const card& survey,
                                const card& observer, bool pick) {
    card nonbasic = forest;
    nonbasic.card_name = "Forest Road test fixture";
    nonbasic.supertypes.clear();
    std::vector<card> deck(8, forest);
    const card* definitions[] = {&mountain, &nonbasic, &observer};
    for (const card* definition : definitions)
        deck.insert(deck.end(), 8, *definition);
    Battle b = started_battle(deck);
    put_on_battlefield(b, 0, forest);
    advance_to(b, turn_step::main1);
    CHECK(play_card(b, 0, put_in_hand(b, 0, mountain)));
    const int spell = put_in_hand(b, 0, survey);
    const auto initial = cards_by_owner(b);
    CHECK(tap_for_mana(b, 0, 0));
    CHECK(tap_for_mana(b, 0, 1));
    CHECK(play_card(b, 0, spell));
    CHECK(pass_pair(b));

    const auto view = library_search_for(b, 0);
    CHECK(view && !library_search_for(b, 1) && priority_player(b) == -1);
    if (!view) return;
    auto& player = b.players[0];
    const int wrong_subtype = library_object(player, mountain.card_name);
    const int wrong_supertype = library_object(player, nonbasic.card_name);
    const int land = library_object(player, observer.card_name);
    CHECK(wrong_subtype && wrong_supertype && land);
    const auto location = engine_detail::locate_card(b, land);
    if (!location || !wrong_subtype || !wrong_supertype) return;
    const int physical = player.library[location->index].identity.id;
    const auto choices_expected = std::count_if(player.library.begin(), player.library.end(), [&](const auto& object) {
        return object.source->card_name == forest.card_name || object.source->card_name == observer.card_name;
    });
    CHECK(view->options.size() == static_cast<std::size_t>(choices_expected));
    CHECK(std::all_of(view->options.begin(), view->options.end(), [&](const auto& option) {
        return option.name == forest.card_name || option.name == observer.card_name;
    }));
    const auto before = library_order(player);
    const auto rng_before = b.rng;
    const auto hand_size = player.hand.size();
    CHECK(!choose_library_card(b, 0, view->request_id, wrong_subtype));
    CHECK(!choose_library_card(b, 0, view->request_id, wrong_supertype));
    CHECK(library_order(player) == before && b.rng == rng_before);
    CHECK(player.battlefield.size() == 2 && player.hand.size() == hand_size && player.life == 20);
    CHECK(library_search_player(b) == 0);

    auto expected = before;
    auto expected_rng = rng_before;
    if (pick) expected.erase(expected.begin() + location->index);
    std::shuffle(expected.begin(), expected.end(), expected_rng);
    CHECK(choose_library_card(b, 0, view->request_id, pick ? std::optional<int>{land} : std::nullopt));
    CHECK(library_order(player) == expected && b.rng == expected_rng);
    CHECK(player.life == 22 && player.hand.size() == hand_size && player.lands_played_this_turn == 1);
    CHECK(player.graveyard.size() == 1 && player.graveyard.back().source->card_name == survey.card_name);
    if (pick) {
        CHECK(player.battlefield.size() == 3);
        const auto& entered = player.battlefield.back();
        const bool tapped = survey.effects.front().search()->enters_tapped;
        CHECK(entered.source->card_name == observer.card_name && entered.tapped == tapped);
        CHECK(entered.identity.id == physical && entered.identity.owner == 0 && entered.controller == 0);
        CHECK(entered.id != land && !engine_detail::locate_card(b, land));
        if (tapped) {
            CHECK(!tap_for_mana(b, 0, 2));
            CHECK(b.priority.stack.size() == 1);
            if (!b.priority.stack.empty()) {
                CHECK(b.priority.stack.back().event == effect_event::enters_tapped);
                CHECK(pass_pair(b));
            }
            CHECK(player.life == 25 && b.priority.stack.empty());
        } else {
            CHECK(b.priority.stack.empty() && player.life == 22);
            CHECK(tap_for_mana(b, 0, 2));
        }
    } else {
        CHECK(player.battlefield.size() == 2 && b.priority.stack.empty());
    }
    CHECK(cards_by_owner(b) == initial);
}

void test_entry_defaults(const card& forest, const card& survey, const card& observer) {
    Battle b = started_battle(std::vector<card>(8, forest));
    advance_to(b, turn_step::main1);
    const auto slot = put_in_hand(b, 0, survey);
    const int spell_id = b.players[0].hand[slot].id;
    const auto initial = cards_by_owner(b);
    CHECK(!engine_detail::move_card(b, spell_id, {zone::battlefield, 0, false, true}));
    CHECK(!engine_detail::move_card(b, spell_id, {zone::exile, -1, false, true}));
    CHECK(cards_by_owner(b) == initial && b.players[0].hand[slot].id == spell_id);
    CHECK(play_card(b, 0, put_in_hand(b, 0, observer)));
    CHECK(b.players[0].battlefield.size() == 1 && !b.players[0].battlefield.front().tapped);
    CHECK(b.priority.stack.empty() && b.players[0].life == 20);
    CHECK(tap_for_mana(b, 0, 0));
    CHECK(b.priority.stack.empty());
}
}

void run_battlefield_search_tests(const std::vector<card>& all) {
    std::cout << "SQL search filters and tapped battlefield entry\n";
    const auto forest = find_card(all, "Forest");
    const auto mountain = find_card(all, "Mountain");
    const auto survey = find_card(all, "Mossline Survey");
    const auto observer = find_card(all, "Bellgrove Underpass");
    CHECK(forest.has_type(card_type::land) && forest.has_supertype(card_supertype::basic) && forest.has_subtype("Forest"));
    CHECK(mountain.has_supertype(card_supertype::basic) && mountain.has_subtype("Mountain") && !mountain.has_subtype("Forest"));
    CHECK(survey.effects.size() == 2 && survey.effects.front().search());
    if (survey.effects.size() != 2 || !survey.effects.front().search()) return;
    const auto& spec = *survey.effects.front().search();
    CHECK(spec.type == card_type::land && spec.supertype == card_supertype::basic && spec.subtype == "Forest");
    CHECK(spec.destination == search_destination::battlefield && spec.enters_tapped);
    test_search_to_battlefield(forest, mountain, survey, observer, true);
    test_search_to_battlefield(forest, mountain, survey, observer, false);
    auto untapped_survey = survey;
    untapped_survey.effects.front().search()->enters_tapped = false;
    test_search_to_battlefield(forest, mountain, untapped_survey, observer, true);
    test_entry_defaults(forest, survey, observer);
}
