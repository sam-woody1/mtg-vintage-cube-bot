using D = const std::vector<card>&;
void run(D deck, D all) {
    { G g(deck, all); g.empty_hands();   // protected opponent
      g.play(0, "Duress"); g.drive();
      put_in_hand(g.b, 1, g.get("Counterspell")); g.b.players[1].protection_from_everything = true;   // The One Ring's effect
      EXPECT("Thoughtseize on a protected opponent refused", g.play(0, "Thoughtseize", {pl(1)}), false);
      const bool cast = g.play(0, "Duress"); g.drive();
      EXPECT("Duress castable with the only opponent protected (One Ring)", cast, false);
      EXPECT("card kept", g.hand(1), 1);
      g.play(0, "Deep-Cavern Bat"); g.drive();
      EXPECT("Bat's 'target opponent' can't touch a protected opponent: hand", g.hand(1), 1);
      const int cu = g.field(0, "Concealing Curtains"); g.act(0, cu, 1); g.drive();
      EXPECT("Revealing Eye likewise", g.hand(1), 1);
      g.play(0, "Grief"); g.drive(); EXPECT("Grief likewise", g.hand(1), 1); }
    { G g(deck, all); g.empty_hands();   // real One Ring + Plunderer
      g.field(1, "Generous Plunderer");
      const bool r = g.play(0, "The One Ring"); g.drive(); EXPECT("ring", r, true);
      EXPECT("protected", g.b.players[0].protection_from_everything, true);
      while (!(g.b.active_player == 1 && g.b.step == turn_step::draw)) if (!g.tick()) g.advance_one_plain();
      EXPECT("Plunderer vs The One Ring: own Treasure still made", g.count(1, "Treasure"), 1);
      EXPECT("no Treasure for the protected player", g.count(0, "Treasure"), 0); }
    { G g(deck, all); g.empty_hands();   // copy of Emeritus of Conflict
      const int em = g.field(0, "Emeritus of Conflict"); const int im = g.field(1, "Dark Confidant"); (void)im;
      g.want = {};
      g.prefer = [&](const game_action& a) { auto* r = std::get_if<replacement_action>(&a.payload); return r && r->choice > 0; };
      EXPECT("clone", g.play(0, "Phyrexian Metamorph"), true); g.drive();
      EXPECT("two Emeriti", g.count(0, "Emeritus of Conflict"), 2);
      g.play(0, "Dark Ritual"); g.drive(); g.play(0, "Dark Ritual"); g.drive(); g.play(0, "Dark Ritual"); g.drive();
      int prep = 0; for (auto& x : g.b.players[0].battlefield) prep += x.prepared;
      std::cout << "spells " << g.b.players[0].spells_cast_this_turn << " em prepared " << find_permanent(g.b, em)->prepared << "\n";
      EXPECT("original and its copy both become prepared on the 3rd spell", prep, 2); }
    { G g(deck, all); g.empty_hands();   // Barrowgoyf with Voidwalker
      const int go = g.field(0, "Barrowgoyf"); g.grave(1, "Dark Confidant"); g.grave(1, "Ponder"); g.grave(1, "Entomb");
      g.field(1, "Dauthi Voidwalker");
      g.lib(0, "Griselbrand"); g.lib(0, "Dark Ritual"); g.lib(0, "Griselbrand");
      EXPECT("goyf power", g.power(go), 3);
      g.prefer = [&](const game_action& a) { auto* r = std::get_if<look_action>(&a.payload); return r && r->choice.hand.size() == 1; };
      g.attack({go}); g.combat_done();
      EXPECT("Barrowgoyf: milled creature exiled by Voidwalker still goes to hand (701.17c)", g.in_hand(0, "Griselbrand"), true); }
    { G g(deck, all); g.empty_hands();   // Barrowgoyf + Moonshadow
      const int go = g.field(0, "Barrowgoyf"); g.grave(1, "Dark Confidant"); 
      g.play(0, "Moonshadow"); g.drive(); const int m = g.first(0, "Moonshadow");
      EXPECT("Moonshadow counters", g.counters(m, "-1/-1"), 6);
      g.lib(0, "Griselbrand");
      g.prefer = [&](const game_action& a) { auto* r = std::get_if<look_action>(&a.payload); return r && r->choice.hand.size() == 1; };
      g.attack({go}); g.combat_done();
      EXPECT("in hand", g.in_hand(0, "Griselbrand"), true);
      EXPECT("Moonshadow saw the milled creature", g.counters(m, "-1/-1"), 5);
      g.prefer = nullptr;
      g.b.players[0].hand.clear(); put_in_hand(g.b, 0, g.get("Dark Confidant")); put_in_hand(g.b, 0, g.get("Mox Jet"));
      g.to(turn_step::main2);
      g.play(1, "Dark Ritual");  g.drive();
      g.b.players[0].hand.clear(); put_in_hand(g.b, 0, g.get("Dark Confidant")); put_in_hand(g.b, 0, g.get("Mox Jet"));
      EXPECT("hymn self", g.play(0, "Hymn to Tourach", {pl(0)}), true); g.drive();
      EXPECT("two permanent cards discarded at once: one counter", g.counters(m, "-1/-1"), 4); 
      g.grave(0, "Dark Confidant"); g.field(0, "Mox Pearl"); 
      g.play(0, "Bone Shards"); }
    { G g(deck, all); g.empty_hands();   // Headliner
      g.play(0, "Headliner Scarlett"); g.want = {pl(1)}; g.drive();
      const int sc = g.first(0, "Headliner Scarlett");
      g.play(1, "Orcish Bowmasters"); g.want = {pl(0)}; g.drive();
      const int bow = g.first(1, "Orcish Bowmasters"); EXPECT("bow", bow > 0, true);
      g.attack({sc}); g.drive(); g.to(turn_step::declare_blockers);
      EXPECT("a creature that entered later can't block either (611.2c)", apply_game_action(g.b, {1, block_action{{{bow, sc}}}}), false); }
    { G g(deck, all); g.empty_hands();   // tutor
      g.play(0, "Demonic Tutor"); for (int i = 0; i < 5 && library_search_player(g.b) < 0; ++i) g.tick();
      bool none = false; for (auto& a : legal_game_actions(g.b)) if (auto* s = std::get_if<search_action>(&a.payload)) if (!s->object_id) none = true;
      EXPECT("Demonic Tutor may 'fail to find' (701.23)", none, false); }
    { G g(deck, all); g.empty_hands();   // colors of split
      put_in_hand(g.b, 0, g.get("Life")); const int li = g.b.players[0].hand[0].id;
      cost_choice c; c.option = 1; c.pitch_ids = {li};
      EXPECT("Grief evoked by exiling Life // Death (black and green)", g.play(0, "Grief", {}, c), true); g.drive(); }
    { G g(deck, all); g.empty_hands();   // Life + summoning sick land
      const int f = put_in_hand(g.b, 0, g.get("Bayou")); const int fid = g.b.players[0].hand[f].id;
      EXPECT("land", apply_game_action(g.b, {0, play_action{fid}}), true);
      const int bay = g.first(0, "Bayou"); g.play(0, "Life"); g.drive();
      EXPECT("land is 1/1", g.power(bay), 1); g.b.players[0].mana = {};
      EXPECT("animated land played this turn can't tap for mana", apply_game_action(g.b, {0, mana_action{bay, 0, 0}}), false); }
}
PROBE_MAIN
