#include "combo_util.h"
static void probe() {
  const auto all = load_all_cards("cards.db"); const auto deck = load_deck("cards.db", "Search Demonstration");
  { NEW("Serra Paragon, then Lurrus: the player says whose permission casts the Ring");
    const int p = fld(g, 0, "Serra Paragon"), l = fld(g, 0, "Lurrus of the Dream-Den");
    const int r = g.grave(0, "Sol Ring"), f = g.grave(0, "Forest"); mana(g, 0);
    std::vector<int> by; for (auto& a : legal_game_actions(g.b)) if (auto* y = std::get_if<graveyard_cast_action>(&a.payload); y && y->object_id == r) by.push_back(y->choice.graveyard_source);
    EXPECT("both ways", by.size() == 2 && by[0] == 0 && by[1] == l, true);
    cost_choice c; c.graveyard_source = l; EXPECT("text", format_game_action(*parse_game_action(format_game_action({0, graveyard_cast_action{r, {}, std::nullopt, c}}))), format_game_action({0, graveyard_cast_action{r, {}, std::nullopt, c}}));
    EXPECT("by Lurrus", apply_game_action(g.b, {0, graveyard_cast_action{r, {}, std::nullopt, c}}), true); g.drive();
    EXPECT("land by Paragon", apply_game_action(g.b, {0, graveyard_cast_action{f, {}, std::nullopt, {}}}), true); g.drive();
    EXPECT("Paragon used", ob(g, p).graveyard_cast_turn == g.b.turn_number, true); }
}
