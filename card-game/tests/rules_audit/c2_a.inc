using D = const std::vector<card>&;
void run(D deck, D all) {
    { G g(deck, all); g.empty_hands();   // 1 token vs Voidwalker
      g.field(1, "Dauthi Voidwalker"); g.field(0, "Sedgemoor Witch");
      g.play(0, "Dark Ritual"); g.drive();
      const int pest = g.first(0, "Pest"); EXPECT("pest made", pest > 0, true);
      const int before = g.life(0);
      g.play(1, "Lightning Bolt", {at(pest)}); g.drive();
      EXPECT("Pest token dies under opponent's Voidwalker: life gained", g.life(0) - before, 1); }
    { G g(deck, all); g.empty_hands();   // 2 discard + Voidwalker
      const int iv = g.field(0, "Ivora, Insatiable Heir");
      const int u = g.b.players[0].hand[put_in_hand(g.b, 0, g.get("Unearth"))].id;
      EXPECT("cycled", g.act(0, u, 1), true); g.drive();
      EXPECT("Ivora counter, normal discard", g.counters(iv, "+1/+1"), 1);
      g.field(1, "Dauthi Voidwalker");
      const int u2 = g.b.players[0].hand[put_in_hand(g.b, 0, g.get("Unearth"))].id;
      g.act(0, u2, 1); g.drive();
      EXPECT("Ivora counter when Voidwalker exiles the discard", g.counters(iv, "+1/+1"), 2); }
    { G g(deck, all); g.empty_hands();   // 2b YWill
      const int iv = g.field(0, "Ivora, Insatiable Heir");
      g.play(0, "Yawgmoth's Will"); g.drive();
      const int u = g.b.players[0].hand[put_in_hand(g.b, 0, g.get("Unearth"))].id;
      g.act(0, u, 1); g.drive();
      EXPECT("Ivora counter when Yawgmoth's Will exiles the discard", g.counters(iv, "+1/+1"), 1); }
    { G g(deck, all); g.empty_hands();   // 3 Confidant
      g.field(0, "Dark Confidant"); g.next_upkeep_of(1);
      g.b.players[0].hand.clear(); g.to(turn_step::end); g.lib(0, "Life");
      const int before = g.life(0);
      while (!(g.b.active_player == 0 && g.b.step == turn_step::draw)) { if (!g.tick()) g.advance_one_plain(); }
      EXPECT("Dark Confidant reveals Life // Death (MV 3): life lost", before - g.life(0), 3);
      EXPECT("in hand", g.in_hand(0, "Life"), true);
      bool known = false; for (int id : known_hand_cards(g.b, 1)) for (auto& c : g.b.players[0].hand) if (c.id == id && c.source->card_name == "Life") known = true;
      EXPECT("the opponent saw the revealed card", known, true); }
    { G g(deck, all); g.empty_hands();   // 4 Bronco
      const int br = g.field(0, "Caustic Bronco"); const int big = g.field(0, "Thor, God of Thunder");
      activation_payment p; p.choice.tap_ids = {big}; 
      EXPECT("saddle", g.act(0, br, 2, {}, p), true); g.drive();
      g.lib(0, "Time Warp");
      g.attack({br}); const int l0 = g.life(0), l1 = g.life(1);
      EXPECT("trigger on stack", int(g.b.priority.stack.size()), 1);
      EXPECT("bolt", g.play(1, "Lightning Bolt", {at(br)}), true); g.drive();
      EXPECT("Bronco dead", g.first(0, "Caustic Bronco"), 0);
      EXPECT("saddled Bronco killed in response: opponent loses 5", l1 - g.life(1), 5);
      EXPECT("saddled Bronco killed in response: you lose 0", l0 - g.life(0), 0); }
    { G g(deck, all); g.empty_hands();   // 5 Bombardiers
      const int bo = g.field(0, "Broadside Bombardiers"); const int cu = g.field(0, "Concealing Curtains");
      g.act(0, cu, 1); g.drive();
      EXPECT("eye", find_permanent(g.b, cu)->source->card_name, std::string("Revealing Eye"));
      g.attack({bo}); g.drive();
      activation_payment p; p.choice.sacrifice_ids = {cu}; const int before = g.life(1);
      EXPECT("boast", g.act(0, bo, 1, {pl(1)}, p), true); g.drive();
      EXPECT("boast sacrificing Revealing Eye (MV 1): damage", before - g.life(1), 3); }
    { G g(deck, all); g.empty_hands();   // 6 Laelia vs Lantern
      const int la = g.field(1, "Laelia, the Blade Reforged");
      for (auto n : {"Dark Ritual", "Entomb", "Ponder"}) g.grave(1, n);
      const int sl = g.field(0, "Soul-Guide Lantern");
      EXPECT("lantern", g.act(0, sl, 1), true); g.drive();
      EXPECT("Laelia: whole graveyard exiled at once: counters", g.counters(la, "+1/+1"), 1); }
    { G g(deck, all); g.empty_hands();   // 7 Ragavan + faces
      for (auto n : {"Brazen Borrower", "Life", "Tony Stark"}) {
        G h(deck, all); h.empty_hands();
        const int r = h.field(0, "Ragavan, Nimble Pilferer"); const int v = h.field(1, "Dark Confidant"); (void)v; h.grave(0, "Dark Confidant");
        h.lib(1, n); h.attack({r}); h.combat_done();
        const int ex = h.in_exile(n); EXPECT(std::string("exiled ") + n, ex > 0, true);
        h.to(turn_step::main2); h.b.players[0].mana = lots();
        int faces = 0, front = 0;
        for (auto& a : legal_game_actions(h.b, 0)) if (auto* c = std::get_if<permitted_cast_action>(&a.payload)) { if (c->choice.adventure || c->choice.back_face) ++faces; else ++front; }
        EXPECT(std::string("Ragavan: front castable ") + n, front > 0, true);
        EXPECT(std::string("Ragavan: other half/adventure/face castable ") + n, faces > 0, true);
      } }
    { G g(deck, all); g.empty_hands();   // 8 YWill faces
      g.play(0, "Yawgmoth's Will"); g.drive(); g.field(1, "Dark Confidant");
      g.grave(0, "Brazen Borrower"); g.grave(0, "Life"); g.grave(0, "Griselbrand"); g.grave(0, "Embereth Shieldbreaker"); g.field(1, "Mox Ruby");
      g.b.players[0].mana = lots(); std::map<std::string,int> f, o;
      for (auto& a : legal_game_actions(g.b, 0)) if (auto* c = std::get_if<graveyard_cast_action>(&a.payload)) for (auto& x : g.b.players[0].graveyard) if (x.id == c->object_id) (c->choice.adventure || c->choice.back_face ? o : f)[x.source->card_name]++;
      for (auto n : {"Brazen Borrower", "Life", "Embereth Shieldbreaker"}) { EXPECT(std::string("YWill front ") + n, f[n] > 0, true); EXPECT(std::string("YWill other half ") + n, o[n] > 0, true); } }
}
PROBE_MAIN
