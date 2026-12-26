#include "layers_util.h"
void run(D deck, D all) {
  IN("Vehicle type controls"); const int c = fld(g, 0, "Smuggler's Copter"); EXPECT("plain Copter is a Vehicle", st(g, c, "Vehicle"), true); const int f = fld(g, 0, "Figure of Destiny"); const int s = wal(g, 0, "Saheeli, Sublime Artificer", 7); { G h = g; h.act(0, s, 2, {at(c), at(f)}); h.drive(); cleanup(h); EXPECT("copy over, no level: Vehicle", st(h, c, "Vehicle"), true); } g.act(0, s, 2, {at(c), at(f)}); g.drive(); g.act(0, c, 1); g.drive(); EXPECT("as Figure no Vehicle", st(g, c, "Vehicle"), false); cleanup(g); EXPECT("name", nm(g, c), std::string("Smuggler's Copter")); EXPECT("Vehicle", st(g, c, "Vehicle"), true); EXPECT("Spirit", st(g, c, "Spirit"), true); EXPECT("creature no", ty(g, c, card_type::creature), false); OUT
}
PROBE_MAIN
