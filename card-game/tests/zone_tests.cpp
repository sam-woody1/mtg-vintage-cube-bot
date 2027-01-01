#include "zone_test_support.h"

namespace {
card spell_with(effect_action action, target_kind target) {
    card result;
    result.types = {card_type::instant};
    result.effects = {{effect_event::cast, action, 0, target}};
    return result;
}

void test_leave_and_return(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const card bear = find_card(deck, "Grizzly Bear");
    const int index = put_on_battlefield(b, 1, bear);
    put_on_battlefield(b, 1, bear);
    auto& subject = b.players[1].battlefield[index];
    const int original = subject.id;
    const int physical = subject.identity.id;
    subject.tapped = true;
    subject.damage_marked = 1;
    const card first_spell = find_card(deck, "Lightning Bolt");
    const card response = spell_with(effect_action::exile_return, target_kind::creature);
    const int first_index = put_in_hand(b, 0, first_spell);
    const int response_index = put_in_hand(b, 1, response);
    const auto initial = cards_by_owner(b);
    b.players[0].mana.red = 1;
    CHECK(play_card(b, 0, first_index, {{1, index}}));
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, response_index, {{1, index}}));
    CHECK(cards_by_owner(b) == initial);
    CHECK(pass_pair(b));
    CHECK(!engine_detail::locate_card(b, original));
    CHECK(b.exile.empty());
    const auto& returned = b.players[1].battlefield.back();
    CHECK(returned.identity.id == physical && returned.id != original);
    CHECK(!returned.tapped && returned.damage_marked == 0 && returned.summoning_sick);
    CHECK(pass_pair(b));
    CHECK(b.players[1].battlefield.size() == 2 && b.players[1].graveyard.size() == 1);
    CHECK(cards_by_owner(b) == initial);
}

void test_control_and_owner(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const card hound = find_card(all, "Ashen Hound");
    const int index = put_on_battlefield(b, 0, hound);
    const auto& subject = b.players[0].battlefield[index];
    const int object = subject.id;
    const int physical = subject.identity.id;
    const int bolt = put_in_hand(b, 0, find_card(deck, "Lightning Bolt"));
    const int steal = put_in_hand(b, 1, spell_with(effect_action::change_control, target_kind::creature));
    const auto initial = cards_by_owner(b);
    b.players[0].mana.red = 1;
    CHECK(play_card(b, 0, bolt, {{0, index}}));
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, steal, {{0, index}}));
    CHECK(pass_pair(b));
    CHECK(b.players[0].battlefield.empty());
    CHECK(b.players[1].battlefield.size() == 1);
    const auto* controlled = find_permanent(b, object);
    CHECK(controlled && controlled->controller == 1 && controlled->identity.owner == 0);
    CHECK(pass_pair(b));
    CHECK(b.players[1].battlefield.empty() && b.players[1].graveyard.size() == 1);
    CHECK(b.players[0].graveyard.size() == 2);
    CHECK(b.players[0].graveyard.back().identity.id == physical);
    CHECK(b.players[0].graveyard.back().id != object);
    CHECK(!b.priority.stack.empty() && b.priority.stack.back().controller == 1);
    CHECK(pass_pair(b));
    CHECK(b.players[0].life == 19 && b.players[1].life == 20);
    CHECK(cards_by_owner(b) == initial);
}

void test_library_and_terminal_zones(const std::vector<card>& deck) {
    Battle b;
    start_battle(b, deck, deck, 19);
    const auto initial = cards_by_owner(b);
    const auto old_hand = b.players[0].hand;
    CHECK(mulligan(b, 0));
    for (const auto& old : old_hand) CHECK(!engine_detail::locate_card(b, old.id));
    const auto bottom = b.players[0].hand[2];
    CHECK(put_on_bottom(b, 0, {2}));
    CHECK(b.players[0].library.front().identity.id == bottom.identity.id);
    CHECK(!engine_detail::locate_card(b, bottom.id));
    CHECK(keep_hand(b, 0) && keep_hand(b, 1));
    CHECK(cards_by_owner(b) == initial);

    advance_to(b, turn_step::main1);
    const auto bolt = find_card(deck, "Lightning Bolt");
    const int first = put_in_hand(b, 0, bolt);
    const int second = put_in_hand(b, 1, bolt);
    const auto before_cast = cards_by_owner(b);
    b.players[0].life = 3;
    b.players[0].mana.red = b.players[1].mana.red = 1;
    CHECK(play_card(b, 0, first, {{1, -1}}));
    const int unresolved_spell = b.priority.stack.front().id;
    CHECK(pass_priority(b, 0));
    CHECK(play_card(b, 1, second, {{0, -1}}));
    CHECK(pass_pair(b));
    CHECK(b.step == turn_step::game_over && b.winner == 1);
    const auto location = engine_detail::locate_card(b, unresolved_spell);
    CHECK(location && location->area == zone::stack);
    CHECK(cards_by_owner(b) == before_cast);
}

void test_exile_and_return_moves(const std::vector<card>& deck, const std::vector<card>& all) {
    Battle b = started_battle(deck);
    const int index = put_on_battlefield(b, 0, find_card(all, "Ashen Hound"));
    const auto original = b.players[0].battlefield[index];
    CHECK(!engine_detail::move_card(b, original.id, {zone::battlefield}));
    CHECK(!engine_detail::move_card(b, original.id, {zone::battlefield, 4}));
    const auto exiled = engine_detail::move_card(b, original.id, {zone::exile});
    CHECK(exiled && *exiled != original.id);
    if (!exiled) return;
    CHECK(b.players[0].battlefield.empty() && b.priority.pending.empty());
    CHECK(b.exile.size() == 1 && b.exile.front().identity.id == original.identity.id);
    CHECK(!engine_detail::move_card(b, original.id, {zone::hand}));
    const auto returned = engine_detail::move_card(b, *exiled, {zone::battlefield});
    CHECK(returned && *returned != original.id && *returned != *exiled);
    CHECK(b.exile.empty() && b.players[0].battlefield.size() == 1);
    CHECK(b.players[0].battlefield.front().identity.id == original.identity.id);
}

void test_order_before_reanimation_is_known(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const auto* hidden : {"Swamp", "Shallow Grave"}) {
        game_fixture f(deck, all);
        f.b.always_order_graveyard = true;
        put_in_hand(f.b, 1, f.get(hidden));
        const int bear = f.field(0, "Grizzly Bear");
        const int elves = f.field(0, "Llanowar Elves");
        engine_detail::move_cards_simultaneously(f.b, {{bear, {zone::graveyard}}, {elves, {zone::graveyard}}});
        const auto choice = event_choice_for(f.b, 0);
        CHECK(choice && choice->kind == event_choice_kind::graveyard_order && choice->options.size() == 3);
        CHECK(!event_choice_for(f.b, 1));
        if (!choice || choice->options.size() != 3) return;
        const int top = choice->options[1].source_id;
        CHECK(apply_game_action(f.b, {0, game_event_action{choice->id, 1}}));
        CHECK(f.b.players[0].graveyard.back().id == top);
        const std::string name = f.b.players[0].graveyard.back().source->card_name;
        CHECK(f.cast("Shallow Grave", pool_of(0, 0, 1, 0, 0, 1)));
        CHECK(f.first(0, name) > 0);
    }
}

void test_target_during_resolution(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const auto bear = find_card(deck, "Grizzly Bear");
    put_on_battlefield(b, 1, bear);
    put_on_battlefield(b, 1, bear);
    const int original = b.players[1].battlefield.front().id;
    const int other = b.players[1].battlefield.back().id;
    card spell = spell_with(effect_action::exile_return, target_kind::creature);
    spell.effects.push_back({effect_event::cast, effect_action::damage, 3, target_kind::creature});
    const int slot = put_in_hand(b, 0, spell);
    CHECK(play_card(b, 0, slot, {{1, 0}, {1, 0}}));
    CHECK(pass_pair(b));
    CHECK(b.players[1].battlefield.size() == 2 && b.players[1].graveyard.empty());
    CHECK(b.players[1].battlefield.front().id == other);
    CHECK(!find_permanent(b, original));
}
}

void run_zone_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Zone moves, object identity, and ownership\n";
    test_leave_and_return(deck);
    test_control_and_owner(deck, all);
    test_library_and_terminal_zones(deck);
    test_exile_and_return_moves(deck, all);
    test_order_before_reanimation_is_known(deck, all);
    test_target_during_resolution(deck);
}
