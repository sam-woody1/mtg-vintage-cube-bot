#include "samples1_h.h"
void run(D deck, D all) {
  S("extra: Six mills a land it then takes: the land was put into the graveyard first (701.17a), Moonshadow sees it", const int six = fld(g, 0, "Six"), m = fld(g, 0, "Moonshadow"); ob(g, m).counters["-1/-1"] = 6; g.lib(0, "Ponder"); g.lib(0, "Brainstorm"); g.lib(0, "Forest"); g.prefer = [](const game_action& a) { auto* l = std::get_if<look_action>(&a.payload); return l && !l->choice.hand.empty(); }; T(g.attack({six})); g.drive(); T(g.in_hand(0, "Forest")); EXPECT("counters", cou(g, m, "-1/-1"), 5);)
  S("extra: the same under Dauthi Voidwalker: milled into exile, still takeable (701.17c), Moonshadow sees nothing", const int six = fld(g, 0, "Six"), m = fld(g, 0, "Moonshadow"); fld(g, 1, "Dauthi Voidwalker"); ob(g, m).counters["-1/-1"] = 6; g.lib(0, "Ponder"); g.lib(0, "Brainstorm"); g.lib(0, "Forest"); g.prefer = [](const game_action& a) { auto* l = std::get_if<look_action>(&a.payload); return l && !l->choice.hand.empty(); }; T(g.attack({six})); g.drive(); T(g.in_hand(0, "Forest")); EXPECT("exile", int(g.b.exile.size()), 2); EXPECT("counters", cou(g, m, "-1/-1"), 6);)
}
PROBE_MAIN
