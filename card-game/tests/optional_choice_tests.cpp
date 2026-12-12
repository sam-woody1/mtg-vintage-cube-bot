// Engine tests for "you may" instructions (card_effects.optional). Uses original fixture cards.
#include "game_actions.h"
#include "zones.h"
#include "test_support.h"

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
    std::optional<optional_choice_view> ask() const { return optional_choice_for(b, 0); }
    bool answer(bool accept) { return ask() && apply_game_action(b, {0, optional_action{ask()->request_id, accept}}); }
    bool on_battlefield(int player, const std::string& name) const {
        for (const auto& each : b.players[player].battlefield)
            if (each.source->card_name == name) return true;
        return false;
    }
};

// Each optional instruction asks on its own, in order, and only its controller answers.
void test_two_optional_instructions(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool first : {true, false}) {
        for (const bool second : {true, false}) {
            fixture f(deck, all);
            const int bear = put_on_battlefield(f.b, 1, f.get("Grizzly Bear"));
            const int index = put_in_hand(f.b, 0, f.get("Hesitant Spark"));
            f.b.players[0].mana.red = 1;
            CHECK(play_card(f.b, 0, index, {target{1, bear}, target{1, -1}}) && pass_pair(f.b));
            const auto ask = f.ask();
            CHECK(ask && ask->source_name == "Hesitant Spark" && ask->action == "damage");
            CHECK(current_decision(f.b).kind == decision_kind::optional_choice && current_decision(f.b).player == 0);
            CHECK(optional_choice_player(f.b) == 0 && !optional_choice_for(f.b, 1) && priority_player(f.b) == -1);
            if (!ask) continue;
            CHECK(!choose_optional(f.b, 1, ask->request_id, true));
            CHECK(!apply_game_action(f.b, {1, optional_action{ask->request_id, true}}));
            CHECK(!choose_optional(f.b, 0, ask->request_id + 1, true));
            CHECK(!apply_game_action(f.b, {0, pass_action{}}));   // the choice comes first
            CHECK(f.answer(first));
            // Mid-resolution the damage is marked; the creature dies once the spell finishes (704.3).
            CHECK(f.b.players[1].battlefield[bear].damage_marked == (first ? 2 : 0));
            // The second instruction asks afresh; the first answer doesn't carry over.
            const auto next = f.ask();
            CHECK(next && next->request_id != ask->request_id && f.b.players[1].life == 20);
            CHECK(f.answer(second));
            CHECK(f.b.players[1].life == (second ? 19 : 20));
            CHECK(!f.ask() && f.b.priority.stack.empty() && priority_player(f.b) == 0);
            CHECK(f.b.players[0].graveyard.back().source->card_name == "Hesitant Spark");
            CHECK(f.on_battlefield(1, "Grizzly Bear") == !first);
        }
    }
}

// An instruction whose target became illegal does nothing, so it asks nothing.
void test_illegal_target_not_asked(const std::vector<card>& deck, const std::vector<card>& all) {
    fixture f(deck, all);
    const int bear = put_on_battlefield(f.b, 1, f.get("Grizzly Bear"));
    const int bear_id = f.b.players[1].battlefield[bear].id;
    const int index = put_in_hand(f.b, 0, f.get("Hesitant Spark"));
    f.b.players[0].mana.red = 1;
    CHECK(play_card(f.b, 0, index, {target{1, bear}, target{1, -1}}));
    CHECK(engine_detail::move_card(f.b, bear_id, {zone::graveyard}));
    CHECK(pass_pair(f.b));
    const auto ask = f.ask();
    CHECK(ask && ask->action == "damage");   // the player damage
    CHECK(f.answer(true));
    CHECK(f.b.players[1].life == 19 && !f.ask() && f.b.priority.stack.empty());
}

void test_optional_trigger(const std::vector<card>& deck, const std::vector<card>& all) {
    for (const bool accept : {true, false}) {
        fixture f(deck, all);
        const int index = put_in_hand(f.b, 0, f.get("Tidewatch Familiar"));
        f.b.players[0].mana.blue = 1;
        f.b.players[0].mana.colorless = 1;
        CHECK(play_card(f.b, 0, index));
        resolve_pending(f.b);
        const auto ask = f.ask();
        CHECK(ask && ask->source_name == "Tidewatch Familiar" && ask->action == "draw");
        const auto hand = f.b.players[0].hand.size();
        const auto library = f.b.players[0].library.size();
        CHECK(f.answer(accept));
        CHECK(f.b.players[0].hand.size() == hand + accept && f.b.players[0].library.size() == library - accept);
        CHECK(!f.ask() && f.b.priority.stack.empty() && f.on_battlefield(0, "Tidewatch Familiar"));
    }
}
}

void run_optional_choice_tests(const std::vector<card>& deck, const std::vector<card>& all) {
    std::cout << "Optional instructions\n";
    test_two_optional_instructions(deck, all);
    test_illegal_target_not_asked(deck, all);
    test_optional_trigger(deck, all);
}
