#include "combo_util.h"
void run(D deck, D all) {
  { NEW("Jitte on a double striker, pumped between the damage steps"); const int l = fld(g, 0, "Loot, the Pathfinder"), j = fld(g, 0, "Umezawa's Jitte"); ob(g, j).attached_to = l; g.attack({l}); for (int i = 0; i < 40 && cou(g, j, "charge") < 2; ++i) if (!g.tick()) g.advance_one_plain(); show(g); EXPECT("first damage", g.life(1), 18); EXPECT("pump", g.act(0, j, 2), true); g.drive(); g.to(turn_step::main2); g.drive(); EXPECT("2+4", g.life(1), 14); EXPECT("counters", cou(g, j, "charge"), 3); }
  { NEW("True-Name Nemesis blocks a creature of the chosen player: no damage to it"); const int t = fld(g, 0, "True-Name Nemesis"), b = fld(g, 1, "Titania, Protector of Argoth"); ob(g, t).chosen_player = 1; nextturn(g, 1); g.attack({b}); g.to(turn_step::declare_blockers); EXPECT("blocks", apply_game_action(g.b, {0, block_action{{{t, b}}}}), true); g.drive(); g.to(turn_step::main2); EXPECT("alive", alive(g, t), true); EXPECT("no damage", ob(g, t).damage_marked, 0); EXPECT("Titania dies to 3 damage", alive(g, b), false); }
}
PROBE_MAIN
#undef NEW
