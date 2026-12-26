#include "leaving_h.h"
void run(D deck, D all) {
  for (int mode = 0; mode < 3; ++mode) S("Avatar Roku, firebending 4, then land mana", std::cout << (mode == 0 ? " fire mana kept, nothing spent\n" : mode == 1 ? " all four fire mana spent, then two Mountains tapped\n" : " lands tapped, no fire mana ever\n");
    const int m1 = fld(g, 0, "Mountain"), m2 = fld(g, 0, "Mountain"); int r = 0; if (mode < 2) { r = fld(g, 0, "The Legend of Roku"); EXPECT("flip", engine_detail::transform_permanent(g.b, r), true); re(g); g.drive(); } else r = fld(g, 0, "Grizzly Bear");
    ob(g, r).summoning_sick = false; g.b.players[0].mana = {}; EXPECT("att", g.attack({r}), true); g.drive(); EXPECT("step", int(g.b.step), int(turn_step::declare_attackers)); EXPECT("fire mana", g.b.players[0].mana.red, mode < 2 ? 4 : 0);
    if (mode == 1) for (int i = 0; i < 4; ++i) { const int b = inh(g, 0, "Lightning Bolt"); EXPECT("bolt", castx(g, 0, b, {pl(1)}), true); g.drive(); }
    if (mode == 1) EXPECT("all spent", tm(g, 0), 0);
    if (mode) { EXPECT("tap", tapany(g, 0, m1), true); EXPECT("tap", tapany(g, 0, m2), true); EXPECT("two red", tm(g, 0), 2); }
    pass_pair(g.b); EXPECT("next step", int(g.b.step), int(turn_step::declare_blockers)); EXPECT("mana after the step ended", tm(g, 0), mode ? 0 : 4);)
}
PROBE_MAIN
