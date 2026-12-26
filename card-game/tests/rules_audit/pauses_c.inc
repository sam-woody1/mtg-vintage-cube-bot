#include "combo_util.h"
void run(D deck, D all) {
  const auto turn = [&](G& g, int p) { g.b.active_player = p; engine_detail::grant_priority(g.b, p); };
  const auto hole = [&](G& g, int p, int x, const char* n = "Portable Hole") { turn(g, p); g.want = {at(x)}; g.play(p, n); g.drive(); EXPECT("took it", alive(g, x), false); return newestn(g, p, n); };
  const auto meta = [&](G& g, int p, const char* n) { turn(g, p); g.prefer = copying(g, n); g.play(p, "Phyrexian Metamorph"); g.drive(); g.prefer = {}; return newestn(g, p, n); };
  // P0's Cloak and Dagger takes a Metamorph of P1
  const auto cloak = [&](G& g, int x) { turn(g, 0); g.play(0, "Cloak and Dagger, Entwined"); g.prefer = [&g, x](const game_action& a) { if (auto* t = std::get_if<trigger_action>(&a.payload)) { for (auto& e : t->targets) if (g.same(e, at(x))) return true; return false; } if (auto* p = std::get_if<permanent_choice_action>(&a.payload)) return p->object_ids == std::vector<int>{x}; return false; };
    for (int i = 0; i < 30; ++i) { const auto d = current_decision(g.b); if (d.kind != decision_kind::priority && !std::get_if<trigger_action>(&legal_game_actions(g.b).front().payload)) list(g, ""); if (!g.tick()) break; } g.prefer = {}; EXPECT("cloak took it", alive(g, x), false); return newestn(g, 0, "Cloak and Dagger, Entwined"); };
  const auto copyAny = [&](G& g, const char* n) { g.prefer = copying(g, n); };
  { NEW("Recurring Nightmare under my Will and their Voidwalker"); fld(g, 1, "Dauthi Voidwalker"); const int r = g.grave(0, "Grizzly Bear"); g.play(0, "Yawgmoth's Will"); g.drive(); fld(g, 0, "Llanowar Elves"); const int n = fld(g, 0, "Recurring Nightmare"); (void)r; EXPECT("act", take(g, 0, "activate " + std::to_string(n)), true); g.drive(); show(g); EXPECT("nightmare in hand", g.in_hand(0, "Recurring Nightmare"), true); EXPECT("bear", cnt(g, 0, "Grizzly Bear"), 1); }
  { NEW("Legion Extruder sacrifices a Hole holding a Diamond as a cost"); const int x = fld(g, 1, "Mox Diamond"); inh(g, 1, "Forest"); const int h = hole(g, 0, x); const int w = fld(g, 0, "Legion Extruder"); (void)h; EXPECT("act", take(g, 0, "activate " + std::to_string(w)), true); g.drive(); show(g); EXPECT("golem", bf(g, 0), 2); }
  { NEW("Upheaval while a Wave holds a Metamorph and a Hole holds a Ring"); fld(g, 1, "Llanowar Elves"); const int x = meta(g, 1, "Llanowar Elves"); const int w = fld(g, 0, "Parallax Wave"); ob(g, w).counters["fade"] = 5; turn(g, 0); g.act(0, w, 1, {at(x)}); g.drive(); const int r = fld(g, 1, "Sol Ring"); hole(g, 0, r); g.play(0, "Upheaval"); g.drive(); show(g); EXPECT("ring", cnt(g, 1, "Sol Ring"), 1); }
}
PROBE_MAIN
#undef NEW
