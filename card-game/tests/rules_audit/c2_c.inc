using D = const std::vector<card>&;
void run(D deck, D all) {
    for (std::string n : {"Grief", "Deep-Cavern Bat", "Concealing Curtains", "Duress", "Collective Brutality", "Archon of Cruelty"}) {
      G g(deck, all); g.empty_hands();
      put_in_hand(g.b, 1, g.get("Counterspell")); g.b.players[1].protection_from_everything = true;
      cost_choice c; if (n == "Collective Brutality") c.modes = {1};
      const bool ok = g.play(0, n, n == "Collective Brutality" ? std::vector<target>{pl(1)} : std::vector<target>{}, c); g.drive();
      if (n == "Concealing Curtains") { g.b.players[0].battlefield.back().summoning_sick = false; g.act(0, g.first(0, n), 1); g.drive(); }
      std::cout << n << " cast " << ok << "\n"; EXPECT(n + " vs protected opponent, hand kept", g.hand(1), 1); }
    { G g(deck, all); g.empty_hands();   // token copy of DFC
      const int st = g.field(1, "Reckless Stormseeker"); (void)st;
      EXPECT("FI", g.play(0, "Fractured Identity", {at(st)}), true); g.drive();
      EXPECT("token", g.count(0, "Reckless Stormseeker"), 1);
      EXPECT("day", g.b.time_of_day == Battle::day_night::day, true);
      g.b.players[0].spells_cast_this_turn = 0;   // as if a turn passed without spells
      for (int i = 0; i < 60 && g.b.turn_number < 4; ++i) { g.empty_hands(); if (!g.tick()) g.advance_one_plain(); if (g.b.step == turn_step::end && g.b.time_of_day == Battle::day_night::night) break; }
      EXPECT("night fell", g.b.time_of_day == Battle::day_night::night, true);
      EXPECT("token copy of Reckless Stormseeker is double-faced and transforms (707.8a)", g.count(0, "Storm-Charged Slasher"), 1); }
    { G g(deck, all); g.empty_hands();   // Barrowgoyf small library
      const int go = g.field(0, "Barrowgoyf"); g.grave(1, "Dark Confidant"); g.grave(1, "Ponder"); g.grave(1, "Entomb");
      g.b.players[0].library.clear(); g.lib(0, "Ponder"); g.lib(0, "Griselbrand");
      g.attack({go}); g.combat_done();
      EXPECT("Barrowgoyf with 2 cards left can't mill 3 (701.17b): library", int(g.b.players[0].library.size()), 2); }
    { G g(deck, all); g.empty_hands();   // Chain of Smog + Witch
      g.field(0, "Sedgemoor Witch"); int n = 0;
      g.prefer = [&](const game_action& a) { auto* o = std::get_if<optional_action>(&a.payload); return o && o->accept == (n++ < 5); };
      EXPECT("chain", g.play(0, "Chain of Smog", {pl(0)}), true); g.accept = true; g.drive();
      std::cout << "chain pests " << g.count(0, "Pest") << " n " << n << "\n"; }
    { G g(deck, all); g.empty_hands();   // Thor X
      const int th = g.field(0, "Thor, God of Thunder"); (void)th; g.want = {pl(1)}; const int l = g.life(1);
      cost_choice c; c.x = 3; EXPECT("twist", g.play(0, "Mind Twist", {pl(1)}, c), true); g.drive(); EXPECT("Thor: X=3 Mind Twist has MV 4", l - g.life(1), 4);
      const int em = g.field(0, "Emeritus of Conflict"); engine_detail::become_prepared(*find_permanent(g.b, em)); g.want = {pl(1)};
      g.b.players[0].mana = lots(); EXPECT("prepared bolt", apply_game_action(g.b, {0, prepared_cast_action{em, {pl(1)}}}), true); g.drive();
      EXPECT("bolt 3 + Thor 1", l - g.life(1), 8);
      g.want = {pl(1)}; const int e2 = put_in_hand(g.b, 0, g.get("Brazen Borrower")); cost_choice ad; ad.adventure = true;
      g.field(1, "Mox Jet"); g.b.players[0].mana = lots();
      EXPECT("petty theft", apply_game_action(g.b, {0, play_action{g.b.players[0].hand[e2].id, {at(g.first(1, "Mox Jet"))}, ad}}), true); g.drive();
      EXPECT("Thor sees Petty Theft (noncreature, MV 2)", l - g.life(1), 10); }
    { G g(deck, all); g.empty_hands();   // FOMO
      for (auto n : {"Dark Confidant", "Ponder", "Entomb", "Mox Jet"}) g.grave(0, n);
      const int fo = g.field(0, "Fear of Missing Out"); g.want = {at(fo), at(fo)};
      g.attack({fo}); g.combat_done(); EXPECT("untapped", find_permanent(g.b, fo)->tapped, false);
      g.to(turn_step::begin_combat); EXPECT("second attack", g.attack({fo}), true); EXPECT("no second trigger", int(g.b.priority.stack.size()), 0);
      g.combat_done(); EXPECT("two hits", 20 - g.life(1), 4); g.to(turn_step::main2); EXPECT("then main 2", g.b.step == turn_step::main2, true); }
    { G g(deck, all); g.empty_hands();   // Citadel
      const int ci = g.field(0, "Bolas's Citadel"); for (int i = 0; i < 9; ++i) g.field(0, "Mox Jet");
      activation_payment p; for (auto& x : g.b.players[0].battlefield) if (!x.source->has_type(card_type::land)) p.choice.sacrifice_ids.push_back(x.id);
      EXPECT("ten nonlands", int(p.choice.sacrifice_ids.size()), 10);
      EXPECT("Citadel sacrifices itself among ten", g.act(0, ci, 1, {}, p), true); g.drive(); EXPECT("10 life", 20 - g.life(1), 10); }
    { G g(deck, all); g.empty_hands();   // Citadel Life//Death
      g.field(0, "Bolas's Citadel"); g.grave(0, "Griselbrand"); g.lib(0, "Life"); const int l = g.life(0); int back = 0; const graveyard_cast_action* act = nullptr; auto acts = legal_game_actions(g.b, 0);
      for (auto& a : acts) if (auto* c = std::get_if<graveyard_cast_action>(&a.payload)) if (c->choice.back_face) { ++back; act = c; }
      EXPECT("Citadel offers Death", back > 0, true); if (act) { apply_game_action(g.b, {0, *act}); g.drive(); EXPECT("Death: 2 life + 8", l - g.life(0), 10); } }
    { G g(deck, all); g.empty_hands();   // Hawkeye
      const int ha = g.field(0, "Hawkeye, Master Marksman"); const int blk = g.field(1, "Dark Confidant"); g.pay = true; g.trace = false;
      put_in_hand(g.b, 0, g.get("Ponder"));
      g.to(turn_step::declare_attackers); apply_game_action(g.b, {0, attack_action{{ha}}});
      g.b.players[0].mana = pool_of(0,0,0,0,0,3); int most = 0;
      g.prefer = [&](const game_action& a) { auto* t = std::get_if<trigger_action>(&a.payload); if (t && t->modes.size() == 3) { most = 3; return true; } return false; };
      g.drive(); EXPECT("Hawkeye 3 modes offered", most, 3); EXPECT("opp or self took 2", 40 - g.life(0) - g.life(1), 2); (void)blk; }
    { G g(deck, all); g.empty_hands();   // Inti + Ivora + Hymn
      const int inti = g.field(1, "Inti, Seneschal of the Sun"); const int iv = g.field(1, "Ivora, Insatiable Heir"); (void)inti;
      put_in_hand(g.b, 1, g.get("Ponder")); put_in_hand(g.b, 1, g.get("Entomb")); const int ex = int(g.b.exile.size());
      g.play(0, "Hymn to Tourach", {pl(1)}); g.drive(); EXPECT("Inti once", int(g.b.exile.size()) - ex, 1); EXPECT("Ivora twice", g.counters(iv, "+1/+1"), 2); }
    { G g(deck, all); g.empty_hands();   // Laelia delve, evoke etc
      const int la = g.field(0, "Laelia, the Blade Reforged"); cost_choice c; for (int i = 0; i < 6; ++i) c.delve_ids.push_back(g.grave(0, "Ponder"));
      EXPECT("dig", g.play(0, "Dig Through Time", {}, c), true); g.drive(); EXPECT("Laelia: delve 6 = one counter", g.counters(la, "+1/+1"), 1); }
    { G g(deck, all); g.empty_hands();   // YWill twister
      g.play(0, "Yawgmoth's Will"); g.drive(); const int t = g.grave(0, "Timetwister"); g.grave(0, "Mox Jet"); g.b.players[0].mana = lots();
      EXPECT("cast twister", apply_game_action(g.b, {0, graveyard_cast_action{t}}), true); g.drive(); EXPECT("hand 7", g.hand(0), 7); EXPECT("twister exiled", g.in_exile("Timetwister") > 0, true); EXPECT("gy empty", int(g.b.players[0].graveyard.size()), 0); }
    { G g(deck, all); g.empty_hands();   // Griselbrand life 7 / 6
      const int gr = g.field(0, "Griselbrand"); g.b.players[0].life = 6; EXPECT("6 life", g.act(0, gr, 1), false); g.b.players[0].life = 7; EXPECT("7 life", g.act(0, gr, 1), true); g.drive(); EXPECT("lost", g.b.step == turn_step::game_over && g.b.winner == 1, true); }
}
PROBE_MAIN
