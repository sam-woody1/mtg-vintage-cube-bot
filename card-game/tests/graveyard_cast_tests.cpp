#include "abilities.h"
#include "zone_test_support.h"

namespace {
int put_in_graveyard(Battle& b, int player, const card& definition) {
    const int index = put_in_hand(b, player, definition);
    const auto object = engine_detail::move_card(b, b.players[player].hand[index].id, {zone::graveyard});
    if (!object) throw std::runtime_error("test setup: could not move card to graveyard");
    return *object;
}

void test_normal_and_graveyard_costs(const std::vector<card>& deck, const card& echo) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int slot = put_in_hand(b, 0, echo);
    const int hand_id = b.players[0].hand[slot].id;
    const int physical = b.players[0].hand[slot].identity.id;
    const auto initial = cards_by_owner(b);
    auto& state = b.players[0];
    state.mana.red = 1;
    state.mana.colorless = 1;
    CHECK(!cast_from_graveyard(b, 0, hand_id, {{1, -1}}));
    CHECK(!play_card(b, 0, slot, {{1, -1}}));
    CHECK(state.mana.total() == 2);

    state.mana.colorless = 2;
    CHECK(play_card(b, 0, slot, {{1, -1}}));
    if (b.priority.stack.empty()) return;
    CHECK(!b.priority.stack.back().exile_on_leave_stack);
    CHECK(pass_pair(b));
    CHECK(state.graveyard.size() == 1 && b.exile.empty() && b.players[1].life == 18);
    if (state.graveyard.empty()) return;
    const int graveyard_id = state.graveyard.back().id;
    CHECK(state.graveyard.back().identity.id == physical);
    CHECK(graveyard_id != hand_id);

    state.mana.red = 1;
    state.mana.blue = 1;
    state.mana.colorless = 1;
    mana_pool overpayment = state.mana;
    mana_pool exact;
    exact.red = exact.colorless = 1;
    CHECK(!cast_from_graveyard(b, 0, graveyard_id, {}, exact));
    CHECK(!cast_from_graveyard(b, 0, graveyard_id, {{1, -1}}, overpayment));
    CHECK(state.graveyard.size() == 1 && state.mana.total() == 3 && b.priority.stack.empty());
    CHECK(cast_from_graveyard(b, 0, graveyard_id, {{1, -1}}, exact));
    if (b.priority.stack.empty()) return;
    const auto entry = b.priority.stack.back();
    CHECK(entry.id != graveyard_id && entry.physical_card && entry.physical_card->id == physical);
    CHECK(entry.exile_on_leave_stack && entry.controller == 0);
    CHECK(state.graveyard.empty() && state.mana.total() == 1 && state.mana.blue == 1);
    CHECK(!engine_detail::locate_card(b, graveyard_id));
    CHECK(cards_by_owner(b) == initial);
    CHECK(pass_pair(b));
    CHECK(b.players[1].life == 16 && state.graveyard.empty() && b.exile.size() == 1);
    if (b.exile.empty()) return;
    CHECK(b.exile.back().id != entry.id && b.exile.back().identity.id == physical);
    CHECK(!cast_from_graveyard(b, 0, b.exile.back().id, {{1, -1}}));
    CHECK(cards_by_owner(b) == initial);
}

void test_exile_after_lost_target(const std::vector<card>& deck, const card& echo) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    const int victim = put_on_battlefield(b, 1, find_card(deck, "Grizzly Bear"));
    const int victim_id = b.players[1].battlefield[victim].id;
    const int original = put_in_graveyard(b, 0, echo);
    const int physical = b.players[0].graveyard.back().identity.id;
    const auto initial = cards_by_owner(b);
    CHECK(!cast_from_graveyard(b, 0, original, {{1, victim}}));
    CHECK(b.players[0].graveyard.size() == 1 && b.priority.stack.empty());
    b.players[0].mana.red = b.players[0].mana.colorless = 1;
    CHECK(cast_from_graveyard(b, 0, original, {{1, victim}}));
    CHECK(engine_detail::move_card(b, victim_id, {zone::graveyard}));
    CHECK(pass_pair(b));
    CHECK(b.priority.stack.empty() && b.players[0].graveyard.empty() && b.exile.size() == 1);
    if (!b.exile.empty()) CHECK(b.exile.back().identity.id == physical);
    CHECK(b.players[1].life == 20 && cards_by_owner(b) == initial);
}

void test_permissions_and_timing(const std::vector<card>& deck, const card& echo) {
    Battle b = started_battle(deck);
    auto bear = find_card(deck, "Grizzly Bear");
    bear.cast_from_graveyard = graveyard_casting{};
    auto land = find_card(deck, "Forest");
    land.cast_from_graveyard = graveyard_casting{};
    const int own_bear = put_in_graveyard(b, 0, bear);
    const int own_land = put_in_graveyard(b, 0, land);
    const int ordinary = put_in_graveyard(b, 0, find_card(deck, "Lightning Bolt"));
    const int opponent_echo = put_in_graveyard(b, 1, echo);
    const auto initial = cards_by_owner(b);

    CHECK(!cast_from_graveyard(b, 0, own_bear));
    advance_step(b);
    CHECK(b.step == turn_step::upkeep && priority_player(b) == 0);
    CHECK(!cast_from_graveyard(b, 0, own_bear));
    advance_to(b, turn_step::main1);
    CHECK(!cast_from_graveyard(b, 0, own_land));
    CHECK(!cast_from_graveyard(b, 0, ordinary, {{1, -1}}));
    CHECK(!cast_from_graveyard(b, 0, opponent_echo, {{1, -1}}));
    CHECK(b.priority.stack.empty() && cards_by_owner(b) == initial);
    b.players[1].mana.red = b.players[1].mana.colorless = 1;
    CHECK(!cast_from_graveyard(b, 1, opponent_echo, {{0, -1}}));
    CHECK(pass_priority(b, 0));
    CHECK(cast_from_graveyard(b, 1, opponent_echo, {{0, -1}}));
    CHECK(!cast_from_graveyard(b, 0, own_bear)); // No priority with the instant on the stack.
    CHECK(pass_priority(b, 1));
    CHECK(!cast_from_graveyard(b, 0, own_bear)); // It is a creature and the stack is occupied.
    CHECK(pass_priority(b, 0));
    CHECK(b.players[0].life == 18 && b.exile.size() == 1);
    CHECK(cast_from_graveyard(b, 0, own_bear));
    CHECK(pass_pair(b));
    CHECK(b.players[0].battlefield.size() == 1 && b.exile.size() == 1);
    CHECK(cards_by_owner(b) == initial);
}

void test_exile_when_leaving_stack(const std::vector<card>& deck, const card& echo) {
    card interruption;
    interruption.card_name = "Stack interruption test fixture";
    interruption.types = {card_type::instant};
    interruption.effects = {{effect_event::cast, effect_action::counter, 0, target_kind::spell}};

    for (bool counter : {false, true}) {
        Battle b = started_battle(deck);
        advance_to(b, turn_step::main1);
        const int grave_id = put_in_graveyard(b, 0, echo);
        const int physical = b.players[0].graveyard.back().identity.id;
        const int response = put_in_hand(b, 1, interruption);
        const auto initial = cards_by_owner(b);
        b.players[0].mana.red = b.players[0].mana.colorless = 1;
        CHECK(cast_from_graveyard(b, 0, grave_id, {{1, -1}}));
        if (b.priority.stack.empty()) continue;
        const int spell_id = b.priority.stack.back().id;
        if (counter) {
            CHECK(pass_priority(b, 0));
            CHECK(play_card(b, 1, response, {{-1, -1, spell_id}}));
            CHECK(pass_pair(b));
        } else {
            CHECK(engine_detail::move_card(b, spell_id, {zone::hand}));
        }
        CHECK(!engine_detail::locate_card(b, spell_id));
        CHECK(b.players[0].graveyard.empty() && b.exile.size() == 1 && b.players[1].life == 20);
        if (!b.exile.empty()) CHECK(b.exile.back().identity.id == physical);
        CHECK(cards_by_owner(b) == initial);
    }
}

void test_cannot_target_its_own_graveyard_object(const std::vector<card>& deck) {
    Battle b = started_battle(deck);
    advance_to(b, turn_step::main1);
    card retrieval;
    retrieval.card_name = "Graveyard casting target test fixture";
    retrieval.types = {card_type::instant};
    retrieval.cast_from_graveyard = graveyard_casting{};
    retrieval.cast_from_graveyard->cost.generic_cost = 1;
    retrieval.effects = {{effect_event::cast, effect_action::return_graveyard_to_hand, 0,
                          target_kind::own_graveyard_card}};
    const int source = put_in_graveyard(b, 0, retrieval);
    const int other = put_in_graveyard(b, 0, find_card(deck, "Grizzly Bear"));
    const int physical = b.players[0].graveyard.back().identity.id;
    auto& state = b.players[0];
    state.mana.colorless = 1;
    const auto initial = cards_by_owner(b);
    CHECK(!cast_from_graveyard(b, 0, source, {{-1, -1, 0, source}}));
    CHECK(state.mana.colorless == 1 && b.priority.stack.empty() && state.graveyard.front().id == source);
    CHECK(cast_from_graveyard(b, 0, source, {{-1, -1, 0, other}}));
    CHECK(pass_pair(b));
    CHECK(state.hand.back().identity.id == physical && state.hand.back().id != other);
    CHECK(state.graveyard.size() == 1 && state.graveyard.back().id != source && b.exile.empty());
    CHECK(cards_by_owner(b) == initial);
}

void test_milled_catalog_spell() {
    const auto demo = load_deck("cards.db", "Graveyard Demonstration");
    CHECK(demo.size() == 40);
    const auto is_echo = [](const card_instance& object) { return object.source->card_name == "Emberline Echo"; };
    Battle b;
    int echo_identity = 0;
    for (unsigned seed = 0; seed < 100 && echo_identity == 0; ++seed) {
        b = started_battle(demo, seed);
        const auto& library = b.players[0].library;
        if (library.size() < 2) break;
        const auto first_two = library.rbegin() + 2;
        const auto found = std::find_if(library.rbegin(), first_two, is_echo);
        if (found != first_two) echo_identity = found->identity.id;
    }
    CHECK(echo_identity > 0);
    if (echo_identity == 0) return;
    advance_to(b, turn_step::main1);
    const int ledger = put_in_hand(b, 0, find_card(demo, "Ruin Ledger"));
    auto& player = b.players[0];
    const auto initial = cards_by_owner(b);
    const auto library_size = player.library.size();
    player.mana.colorless = 2;
    CHECK(play_card(b, 0, ledger) && pass_pair(b));
    CHECK(player.battlefield.size() == 1);
    if (player.battlefield.size() != 1) return;
    CHECK(activate_ability(b, 0, player.battlefield.front().id, 1));
    CHECK(pass_pair(b));
    CHECK(player.library.size() == library_size - 2 && player.graveyard.size() == 2);
    const auto found = std::find_if(player.graveyard.begin(), player.graveyard.end(), [&](const auto& object) {
        return object.identity.id == echo_identity;
    });
    CHECK(found != player.graveyard.end());
    if (found == player.graveyard.end()) return;
    player.mana.red = player.mana.colorless = 1;
    CHECK(cast_from_graveyard(b, 0, found->id, {{1, -1}}) && pass_pair(b));
    CHECK(b.players[1].life == 18 && b.exile.size() == 1 && b.exile.back().identity.id == echo_identity);
    CHECK(cards_by_owner(b) == initial);
}
}

void run_graveyard_cast_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Casting from graveyards and leaving the stack\n";
    const auto echo = find_card(all, "Emberline Echo");
    CHECK(echo.cast_from_graveyard && echo.cast_from_graveyard->cost.generic_cost == 1 &&
          echo.cast_from_graveyard->cost.r_cost == 1 && echo.cast_from_graveyard->exile_on_leave_stack);
    test_normal_and_graveyard_costs(deck, echo);
    test_exile_after_lost_target(deck, echo);
    test_permissions_and_timing(deck, echo);
    test_exile_when_leaving_stack(deck, echo);
    test_cannot_target_its_own_graveyard_object(deck);
    test_milled_catalog_spell();
}
