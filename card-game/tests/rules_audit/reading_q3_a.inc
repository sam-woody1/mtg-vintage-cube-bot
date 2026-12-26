#include "leaving_h.h"
void run(D deck, D all) {
  for (int mode = 0; mode < 2; ++mode) S("Arena of Glory exerted, away during my next untap step", std::cout << (mode ? " it was the opponent's during my next untap step\n" : " stays mine\n");
    lands(g, 1, 3); lands(g, 0, 3); turn_of(g, 0); g.b.step = turn_step::main1; const int ar = fld(g, 0, "Arena of Glory"); ex(g, 0, 0, 0, 0, 1, 0, 0);
    bool did = false; for (auto& a : legal_game_actions(g.b)) if (auto* m = std::get_if<mana_action>(&a.payload)) if (m->object_id == ar) { Battle c = g.b; apply_game_action(c, a); if (!c.players[0].restricted_mana.empty()) { did = apply_game_action(g.b, a); break; } }
    EXPECT("exert", did, true); g.b.players[0].restricted_mana.clear(); nextturn(g, 1); if (mode) { change_control(g.b, ar, 1); re(g); } 
    nextturn(g, 0); if (!mode) EXPECT("still tapped after my next untap step", tap(g, ar), true);
    if (mode) { change_control(g.b, ar, 0); re(g); ob(g, ar).tapped = true; }
    nextturn(g, 1); nextturn(g, 0); EXPECT("untaps in the untap step after that", tap(g, ar), false);)
  // Badgermole Cub, Tolarian Academy animated by Nissa, no artifacts
  S("Badgermole Cub, Academy that is a creature, no artifacts", fld(g, 0, "Badgermole Cub"); const int ac = fld(g, 0, "Tolarian Academy"); fld(g, 0, "Nissa, Who Shakes the World"); const int ni = fst(g, 0, "Nissa, Who Shakes the World"); EXPECT("+1", g.act(0, ni, 1, {at(ac)}), true); g.drive(); EXPECT("creature", ty(g, ac, card_type::creature), true); g.b.players[0].mana = {}; EXPECT("tap", apply_game_action(g.b, {0, mana_action{ac, 1, 0}}), true); EXPECT("mana (it produced none, so nothing triggers)", tm(g, 0), 0);)
  S("Nissa + Yavimaya, Cradle with no creatures", fld(g, 0, "Yavimaya, Cradle of Growth"); const int ac = fld(g, 0, "Gaea's Cradle"); fld(g, 0, "Nissa, Who Shakes the World"); g.b.players[0].mana = {}; std::cout << acts(g, ac) << "\n"; EXPECT("tap", apply_game_action(g.b, {0, mana_action{ac, 1, 0}}), true); EXPECT("mana", tm(g, 0), 0);)
  // Restless Vinestalk's trigger, target gets protection from green, source leaves
  for (int mode = 0; mode < 3; ++mode) S("Restless Vinestalk", std::cout << (mode == 0 ? " no protection, land there\n" : mode == 1 ? " protection from green, land there\n" : " protection from green, land gone\n");
    lands(g, 0, 8); const int v = fld(g, 0, "Restless Vinestalk"); const int w = fld(g, 1, "Worldspine Wurm"); EXPECT("animate", g.act(0, v, 1), true); g.drive(); g.want = {at(w)}; EXPECT("att", g.attack({v}), true); EXPECT("trg", T(g), true); EXPECT("target", g.b.priority.stack.back().targets.at(0).permanent_id, w);
    if (mode) { continuous_effect x; x.target_id = w; x.change.operation = continuous_operation::grant_protection; x.change.shield.colors = color_bit(card_color::green); add_continuous_effect(g.b, x); }
    if (mode == 2) { EXPECT("swords", g.play(1, "Swords to Plowshares", {at(v)}), true); down(g, 1); EXPECT("land gone", alive(g, v), false); }
    g.drive(); EXPECT("Wurm", pt(g, w), mode ? "15/15" : "3/3");)
  // counters choice
}
PROBE_MAIN
