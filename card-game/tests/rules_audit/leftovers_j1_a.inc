#include "leftovers_util.h"
void run(D deck, D all) {
  S("Serra Paragon casts Abhorrent Oculus, exiling exactly the six others", const int s = fld(g, 0, "Serra Paragon"); (void)s; g.grave(0, "Abhorrent Oculus"); for (const char* n : {"Archon of Cruelty", "Birds of Paradise", "City of Traitors", "Dig Through Time", "Indatha Triome", "Oliphaunt"}) g.grave(0, n); mana(g, 0); int n = 0; for (auto& a : legal_game_actions(g.b)) if (auto* x = std::get_if<graveyard_cast_action>(&a.payload); x && x->choice.exile_ids.size() == 6) { ++n; } EXPECT("offered", n > 0, true);)
  S("Blightsteel Colossus milled: the library is shuffled", g.lib(0, "Forest"); g.lib(0, "Island"); g.lib(0, "Blightsteel Colossus"); g.lib(0, "Swamp"); const int before = g.b.players[0].times_shuffled; engine_detail::move_cards_simultaneously(g.b, {{g.b.players[0].library.back().id, {zone::graveyard}}, {g.b.players[0].library[g.b.players[0].library.size() - 2].id, {zone::graveyard}}}); EXPECT("shuffled", g.b.players[0].times_shuffled, before + 1); EXPECT("grave", g.in_grave(0, "Blightsteel Colossus"), 0);)
}
PROBE_MAIN
