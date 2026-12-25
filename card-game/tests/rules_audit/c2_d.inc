using D = const std::vector<card>&;
#define NEW(n) G g(deck, all); g.empty_hands(); std::cout << "-- " n "\n"
void run(D deck, D all) {
    { NEW("Force of Will"); g.play(1, "Ponder"); 
      g.empty_hands(); const int w = g.b.players[1].hand.size(); (void)w; }
    { NEW("FoW"); EXPECT("ritual", g.play(0, "Lightning Bolt", {pl(1)}), true); const int sp = g.b.priority.stack.back().id;
      const int red = g.b.players[1].hand[put_in_hand(g.b, 1, g.get("Lightning Bolt"))].id; const int blue = g.b.players[1].hand[put_in_hand(g.b, 1, g.get("Ponder"))].id; const int fow = g.b.players[1].hand[put_in_hand(g.b, 1, g.get("Force of Will"))].id;
      pass_priority(g.b, 0); g.b.players[1].mana = {}; cost_choice c; c.option = 1; c.pitch_ids = {red};
      EXPECT("pitch red refused", apply_game_action(g.b, {1, play_action{fow, {onstack(sp)}, c}}), false); c.pitch_ids = {fow};
      EXPECT("pitch itself refused", apply_game_action(g.b, {1, play_action{fow, {onstack(sp)}, c}}), false); c.pitch_ids = {blue};
      EXPECT("pitch blue", apply_game_action(g.b, {1, play_action{fow, {onstack(sp)}, c}}), true); g.drive(); EXPECT("life 19", g.life(1), 19); EXPECT("pitched exiled", g.in_exile("Ponder") > 0, true); }
    { NEW("Confluence"); g.play(0, "Dark Confidant"); const int sp = g.b.priority.stack.back().id; const int a = g.field(0, "Thor, God of Thunder");
      g.lib(1, "Ponder"); g.pay = false; cost_choice c; c.modes = {1, 2, 3};
      EXPECT("cast", g.play(1, "Mystic Confluence", {onstack(sp), at(a)}, c), true); g.drive();
      EXPECT("countered", g.in_grave(0, "Dark Confidant"), 1); EXPECT("bounced", g.in_hand(0, "Thor, God of Thunder"), true); EXPECT("drew", g.hand(1), 1);
      c.modes = {3, 3, 3}; g.play(1, "Mystic Confluence", {}, c); }
    { NEW("Show and Tell"); put_in_hand(g.b, 0, g.get("Archon of Cruelty")); put_in_hand(g.b, 1, g.get("Griselbrand")); put_in_hand(g.b, 1, g.get("Entomb"));
      g.prefer = [&](const game_action& a) { auto* h = std::get_if<hand_choice_action>(&a.payload); return h && h->object_ids.size() == 1; }; 
      EXPECT("cast", g.play(0, "Show and Tell"), true); g.drive();
      EXPECT("Archon in", g.count(0, "Archon of Cruelty"), 1); EXPECT("Griselbrand sacrificed to Archon's trigger", g.in_grave(1, "Griselbrand"), 1); EXPECT("life", g.life(0) - g.life(1), 6); }
    { NEW("Time Spiral"); for (int i = 0; i < 7; ++i) { const int x = g.field(0, "Bayou"); find_permanent(g.b, x)->tapped = true; }
      g.prefer = [&](const game_action& a) { auto* h = std::get_if<permanent_choice_action>(&a.payload); return h && h->object_ids.size() == 6; };
      g.play(0, "Time Spiral"); g.drive(); int un = 0; for (auto& x : g.b.players[0].battlefield) un += !x.tapped; EXPECT("untapped 6", un, 6); EXPECT("exiled itself", g.in_exile("Time Spiral") > 0, true); EXPECT("hands", g.hand(0) + g.hand(1), 14); }
    { NEW("Cam"); const int c1 = g.field(1, "Dark Confidant"); g.want = {at(c1)}; g.play(0, "Sewer-veillance Cam"); g.drive(); EXPECT("tapped", find_permanent(g.b, c1)->tapped, true);
      g.want = {at(c1)}; g.act(0, g.first(0, "Sewer-veillance Cam"), 1); g.drive(); EXPECT("untapped as it left", find_permanent(g.b, c1)->tapped, false); EXPECT("drew 2", g.hand(0), 2); }
    { NEW("Does Machines"); g.play(0, "Does Machines"); g.drive(); const int d = g.first(0, "Does Machines"); const int mox = g.field(0, "Mox Jet"); g.act(0, d, 2); g.drive(); g.act(0, d, 3); g.drive();
      EXPECT("level", find_permanent(g.b, d)->class_level, 3); g.want = {at(mox)}; g.to(turn_step::begin_combat); g.drive(); EXPECT("mox 3/3", g.power(mox), 3); EXPECT("robot", current_has_subtype(g.b, *find_permanent(g.b, mox), "Robot"), true);
      const int m2 = g.field(0, "Phyrexian Metamorph"); (void)m2; }
    { NEW("Voidwalker play"); const int v = g.field(0, "Dauthi Voidwalker"); g.play(1, "Thoughtseize", {pl(1)}); }
    { NEW("Voidwalker"); const int v = g.field(0, "Dauthi Voidwalker"); put_in_hand(g.b, 1, g.get("Griselbrand")); put_in_hand(g.b, 1, g.get("Bayou")); g.play(0, "Hymn to Tourach", {pl(1)}); g.drive();
      EXPECT("exiled", g.in_exile("Griselbrand") > 0 && g.in_exile("Bayou") > 0, true);
      g.prefer = [&](const game_action& a) { auto* z = std::get_if<game_event_action>(&a.payload); (void)z; return false; };
      EXPECT("activate", g.act(0, v, 1), true); g.drive(); g.b.players[0].mana = {}; int ok = 0; auto acts = legal_game_actions(g.b, 0); for (auto& a : acts) if (std::get_if<permitted_cast_action>(&a.payload)) { ok += apply_game_action(g.b, a); break; }
      g.drive(); EXPECT("played for free under my control", ok + g.count(0, "Griselbrand") + g.count(0, "Bayou"), 2); }
    { NEW("Bat"); put_in_hand(g.b, 1, g.get("Ponder")); g.play(0, "Deep-Cavern Bat"); g.drive(); EXPECT("exiled", g.hand(1), 0); g.play(1, "Lightning Bolt", {at(g.first(0, "Deep-Cavern Bat"))}); g.drive(); EXPECT("returned", g.in_hand(1, "Ponder"), true); }
    { NEW("Bowmasters"); g.field(0, "Orcish Bowmasters"); g.want.assign(5, pl(1)); const int l = g.life(1); g.next_upkeep_of(1); g.b.players[1].hand.clear(); g.to(turn_step::main1);
      EXPECT("draw step draw doesn't trigger", l - g.life(1), 0); g.play(1, "Night's Whisper"); g.want.assign(5, pl(1)); g.drive(); EXPECT("2 draws + 2 life", l - g.life(1), 4); EXPECT("one Army", g.count(0, "Orc Army"), 1); EXPECT("army 2/2", g.power(g.first(0, "Orc Army")), 2); }
    { NEW("Doom"); g.play(0, "Doctor Doom"); g.drive(); const int d = g.first(0, "Doctor Doom"); EXPECT("Doombots", g.count(0, "Doombot"), 2); g.play(1, "Vindicate", {at(d)}); g.to(turn_step::end); }
    { NEW("Doom indestructible"); g.play(0, "Doctor Doom"); g.drive(); const int d = g.first(0, "Doctor Doom"); g.play(1, "Lightning Bolt", {at(d)}); g.drive(); EXPECT("alive", g.count(0, "Doctor Doom"), 1);
      while (int t = g.first(0, "Doombot")) { g.play(1, "Swords to Plowshares", {at(t)}); g.drive(); } EXPECT("dies once the Doombots leave", g.count(0, "Doctor Doom"), 0); }
    { NEW("Troll"); const int t = g.field(0, "Troll of Khazad-dûm"); std::vector<int> bl; for (int i = 0; i < 3; ++i) bl.push_back(g.field(1, "Dark Confidant")); g.attack({t}); g.drive(); g.to(turn_step::declare_blockers);
      EXPECT("two refused", apply_game_action(g.b, {1, block_action{{{bl[0], t}, {bl[1], t}}}}), false); EXPECT("three ok", apply_game_action(g.b, {1, block_action{{{bl[0], t}, {bl[1], t}, {bl[2], t}}}}), true); }
    { NEW("Push"); const int t = g.field(1, "Archon of Cruelty"); const int four = g.field(1, "Sheoldred, the Apocalypse"); g.play(0, "Fatal Push", {at(four)}); g.drive(); EXPECT("no revolt: MV4 lives", g.count(1, "Sheoldred, the Apocalypse"), 1);
      const int sb = g.field(0, "Aether Spellbomb"); g.act(0, sb, 2); g.drive(); g.play(0, "Fatal Push", {at(four)}); g.drive(); EXPECT("revolt: dies", g.count(1, "Sheoldred, the Apocalypse"), 0); g.play(0, "Fatal Push", {at(t)}); g.drive(); EXPECT("MV8 lives", g.count(1, "Archon of Cruelty"), 1); }
    { NEW("Rain of Filth"); const int l1 = g.field(0, "Bayou"); g.play(0, "Rain of Filth"); g.drive(); g.b.players[0].mana = {}; EXPECT("tap", apply_game_action(g.b, {0, mana_action{l1, 0, 0}}), true); int sac = 0; for (auto& a : legal_game_actions(g.b, 0)) if (auto* m = std::get_if<mana_action>(&a.payload); m && m->object_id == l1) { sac = apply_game_action(g.b, a); break; } EXPECT("tapped land can still be sacrificed", sac, 1); EXPECT("mana 2", g.b.players[0].mana.total(), 2); }
    { NEW("Shallow Grave"); g.grave(0, "Griselbrand"); g.grave(0, "Dark Confidant"); g.grave(0, "Ponder"); g.play(0, "Shallow Grave"); g.drive(); EXPECT("top creature", g.count(0, "Dark Confidant"), 1); EXPECT("haste", current_has_keyword(g.b, *find_permanent(g.b, g.first(0, "Dark Confidant")), keyword::haste), true); g.to(turn_step::end); g.drive(); g.empty_hands(); g.to(turn_step::cleanup); EXPECT("exiled", g.in_exile("Dark Confidant") > 0, true); }
    { NEW("Corpse Dance buyback"); g.grave(0, "Griselbrand"); cost_choice c; c.buyback = true; g.play(0, "Corpse Dance", {}, c); g.drive(); EXPECT("back in hand", g.in_hand(0, "Corpse Dance"), true); EXPECT("Gris", g.count(0, "Griselbrand"), 1); }
    { NEW("Baleful Mastery"); const int t = g.field(1, "Griselbrand"); cost_choice c; c.option = 1; g.play(0, "Baleful Mastery", {at(t)}, c); g.drive(); EXPECT("opp drew", g.hand(1), 1); EXPECT("exiled", g.in_exile("Griselbrand") > 0, true); }
    { NEW("Snuff Out"); const int t = g.field(1, "Griselbrand"); const int u = g.field(1, "Emberwilde Captain"); cost_choice c; c.option = 1; EXPECT("no Swamp", g.play(0, "Snuff Out", {at(u)}, c), false); g.field(0, "Bayou"); EXPECT("black", g.play(0, "Snuff Out", {at(t)}, c), false); EXPECT("ok", g.play(0, "Snuff Out", {at(u)}, c), true); g.drive(); EXPECT("life", g.life(0), 16); }
    { NEW("Doomsday"); g.b.players[0].library.clear(); g.lib(0, "Ponder"); g.lib(0, "Entomb"); g.grave(0, "Mox Jet"); g.b.players[0].life = 7; g.play(0, "Doomsday"); g.drive(); EXPECT("lib 3", int(g.b.players[0].library.size()), 3); EXPECT("life 3", g.life(0), 3); }
    { NEW("Tendrils"); for (int i = 0; i < 3; ++i) { g.play(0, "Dark Ritual"); g.drive(); } g.play(1, "Entomb"); g.drive(); g.play(0, "Tendrils of Agony", {pl(1)}); g.drive(); EXPECT("storm 4", g.life(1), 10); EXPECT("gain", g.life(0), 30); }
    { NEW("Wishclaw"); g.play(0, "Wishclaw Talisman"); g.drive(); const int w = g.first(0, "Wishclaw Talisman"); g.act(0, w, 1); g.drive(); EXPECT("control", g.count(1, "Wishclaw Talisman"), 1); EXPECT("counters", g.counters(w, "wish"), 2); find_permanent(g.b, w)->tapped = false; EXPECT("opponent can't on my turn", g.act(1, w, 1), false); }
    { NEW("Animate Dead"); const int gr = g.grave(1, "Archon of Cruelty"); g.want = {pl(1)}; g.play(0, "Animate Dead", {gy(gr)}); g.drive(); const int a = g.first(0, "Archon of Cruelty"); EXPECT("5/6", g.power(a), 5); g.play(1, "Vindicate", {at(g.first(0, "Animate Dead"))}); EXPECT("life", g.life(1), 17); }
    { NEW("Welder own/other"); const int w = g.field(0, "Goblin Welder"); const int art = g.field(1, "Mox Jet"); const int mine = g.grave(0, "Wishclaw Talisman"); const int theirs = g.grave(1, "Bolas's Citadel");
      EXPECT("different players refused", g.act(0, w, 1, {at(art), gy(mine)}), false); EXPECT("same player", g.act(0, w, 1, {at(art), gy(theirs)}), true); g.drive(); EXPECT("Citadel for them", g.count(1, "Bolas's Citadel"), 1); EXPECT("mox gone", g.in_grave(1, "Mox Jet"), 1); }
    { NEW("Lumberjack"); const int o = g.field(0, "Orcish Lumberjack"); g.field(0, "Bayou"); int n = 0; for (auto& a : legal_game_actions(g.b, 0)) if (auto* m = std::get_if<mana_action>(&a.payload); m && m->object_id == o) ++n; EXPECT("4 outputs", n, 4); }
    { NEW("Batroc"); cost_choice c; c.replicate = 2; const int x = g.field(1, "Dark Confidant"); g.prefer = [&](const game_action& a) { auto* t = std::get_if<trigger_action>(&a.payload); return t && t->targets.size() == 2 && g.same(t->targets[0], pl(1)) && g.same(t->targets[1], at(x)); }; EXPECT("cast", g.play(0, "Batroc the Leaper", {}, c), true); g.drive(); EXPECT("4 to face", g.life(1), 16); EXPECT("4 to creature", g.count(1, "Dark Confidant"), 0); EXPECT("4/4", g.power(g.first(0, "Batroc the Leaper")), 4); }
}
PROBE_MAIN
