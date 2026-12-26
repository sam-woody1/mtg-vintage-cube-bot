#include "fights_util.h"
void run(D deck, D all) {
  { NEW("Impractical Joke + protected player: combat damage is dealt"); g.b.players[1].protection_from_everything = true; const int m = fld(g, 0, "Ulvenwald Oddity"); G h = g; EXPECT("cast without target", g.play(0, "Impractical Joke", {target{}}), true); g.drive(); EXPECT("rule on", g.in_grave(0, "Impractical Joke") > 0, true); g.attack({m}); g.drive(); blk(g, {}); g.to(turn_step::main2); EXPECT("16", g.life(1), 16); h.attack({m}); h.drive(); blk(h, {}); h.to(turn_step::main2); EXPECT("without: 20", h.life(1), 20); }
}
PROBE_MAIN
#undef NEW
