#include "layers_util.h"
void run(D deck, D all) {
  IN("Jitte was a levelled Figure of Destiny this turn: still an Equipment afterwards (205.1a)"); const int j = fld(g, 0, "Umezawa's Jitte"), f = fld(g, 0, "Figure of Destiny"), b = fld(g, 0, "Grizzly Bear"); const int s = wal(g, 0, "Saheeli, Sublime Artificer", 7); { G h = g; h.act(0, s, 2, {at(j), at(f)}); h.drive(); nextturn(h, 0); mana(h, 0); EXPECT("control: equips", take(h, 0, "activate " + std::to_string(j)), true); h.drive(); settle(h); EXPECT("control: attached", ob(h, j).attached_to != 0, true); } g.act(0, s, 2, {at(j), at(f)}); g.drive(); g.act(0, j, 1); g.drive(); EXPECT("2/2", pt(g, j), std::string("2/2")); nextturn(g, 0); mana(g, 0); EXPECT("name", nm(g, j), std::string("Umezawa's Jitte")); EXPECT("Equipment", st(g, j, "Equipment"), true); EXPECT("equips", take(g, 0, "activate " + std::to_string(j)), true); g.drive(); settle(g); EXPECT("attached", ob(g, j).attached_to != 0, true); (void)b; OUT
}
PROBE_MAIN
