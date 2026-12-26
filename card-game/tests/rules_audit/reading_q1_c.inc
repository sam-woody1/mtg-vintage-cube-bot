#include "leaving_h.h"
void run(D deck, D all) {
  for (const char* who : {"Leader, Super-Genius", "Raffine, Scheming Seer"}) for (int c = 0; c < 2; ++c) S("stolen conniver goes home in response", const bool raf = std::string(who)[0] == 'R'; std::cout << " " << who << (c ? ", control: nothing in response\n" : ", Boseiju on Civil War\n");
    lands(g, 0, 8, "Island"); lands(g, 1, 8, "Swamp"); const int r = fld(g, 1, who); const int bear = fld(g, 0, "Grizzly Bear");
    g.pay = true; mana(g, 0); g.want = {at(r)}; g.prefer = [&](const game_action& a) { auto* t = std::get_if<trigger_action>(&a.payload); if (!t) return false; for (auto& x : t->targets) if (x.permanent_id == r) return true; return false; };
    g.play(0, "The Super Hero Civil War"); for (int i = 0; i < 60; ++i) { mana(g, 0); if (!g.tick()) break; } g.prefer = {}; EXPECT("stolen", ctl(g, r), 0);
    g.b.players[0].hand.clear(); g.b.players[1].hand.clear(); inh(g, 0, "Mox Pearl"); inh(g, 1, "Mox Jet"); const int bo = inh(g, 1, "Boseiju, Who Endures"); g.want = {at(bear)};
    if (raf) { EXPECT("att", g.attack({bear}), true); } else g.to(turn_step::begin_combat);
    EXPECT("trigger", T(g), true); if (!c) { EXPECT("bos", g.act(1, bo, 1, {at(fst(g, 0, "The Super Hero Civil War"))}), true); g.accept = false; } g.drive(); EXPECT("home", ctl(g, r), c ? 0 : 1);
    EXPECT("P0 discards (P0's creature connived)", int(g.b.players[0].graveyard.size()), c ? 1 : 2); EXPECT("P1 graveyard: only Boseiju", int(g.b.players[1].graveyard.size()), c ? 0 : 1);)
}
PROBE_MAIN
