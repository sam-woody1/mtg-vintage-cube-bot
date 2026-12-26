#include "leftovers_util.h"
inline int knownlib(const G& g, int viewer, int owner) { return int(known_library_cards(g.b, viewer, owner).size()); }
inline void saw(G& g, int viewer, int owner, int id) { g.b.players[owner].library_seen_by[viewer].push_back(id); }
void run(D deck, D all) {
  S("the opponent knows my top card, and I draw it: it is known in my hand", g.lib(0, "Swamp"); const int i = g.lib(0, "Counterspell"); saw(g, 1, 0, i); engine_detail::draw_card(g.b, 0); EXPECT("known", seen(g, 1), 1); engine_detail::draw_card(g.b, 0); EXPECT("the next isn't", seen(g, 1), 1);)
  S("the opponent knows my top card, and I Ponder without shuffling: they no longer know where it is", g.lib(0, "Island"); g.lib(0, "Swamp"); const int i = g.lib(0, "Counterspell"); saw(g, 1, 0, i); EXPECT("before", knownlib(g, 1, 0), 1); g.play(0, "Ponder"); g.drive(); EXPECT("library", knownlib(g, 1, 0), 0); EXPECT("hand", seen(g, 1), 0); EXPECT("I know the two others or shuffled", knownlib(g, 0, 0) == 2 || g.b.players[0].times_shuffled > 0, true);)
}
PROBE_MAIN
