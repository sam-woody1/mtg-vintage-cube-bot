static bool assign(G& g, int att, std::vector<blocker_damage> bl, int def) { return assign_combat_damage(g.b, g.b.active_player, {{att, bl, def}}); }
static int walker(G& g, int p, const std::string& n, int loy) { const int w = g.field(p, n); g.o(w)->counters["loyalty"] = loy; return w; }
void probe() {
    std::cout << std::boolalpha;
    {   // tokens entering attacking may attack a planeswalker (508.4, Adeline's text)
        G g; const int ad = g.field(0, "Adeline, Resplendent Cathar"), jace = walker(g, 1, "Jace, the Mind Sculptor", 3);
        CHECK(g.attack({ad}, {jace})); 
        std::cout << "  decision before resolving: legal actions " << legal_game_actions(g.b).size() << "\n";
        bool asked = false; while (!g.b.priority.stack.empty() && pass_pair(g.b)) asked |= current_decision(g.b).kind != decision_kind::priority;
        if (const auto v = zone_choice_for(g.b, 0)) apply_game_action(g.b, {0, replacement_action{v->id, 0}});   // the player
        resolve_pending(g.b);
        const int tok = g.b.players[0].battlefield.back().id; show("token attacking", true, tok && g.o(tok)->attacking);
        show("its controller was asked what it attacks", true, asked);
        std::cout << "  token attacks walker " << (tok ? g.o(tok)->attacking_planeswalker : -1) << " (Jace is " << jace << ")\n";
        CHECK(g.to_blocks()); CHECK(g.block_({})); CHECK(pass_pair(g.b));
        show("Adeline (power 2) hits Jace: loyalty", 1, g.cnt(jace, "loyalty"));
    }
    {   // combat damage to a planeswalker triggers "player or planeswalker"
        G g; const int frog = g.field(0, "Psychic Frog"), jace = walker(g, 1, "Jace, the Mind Sculptor", 3);
        CHECK(g.attack({frog}, {jace})); CHECK(g.to_blocks()); CHECK(g.block_({}));
        const auto h = g.b.players[0].hand.size(); CHECK(pass_pair(g.b)); resolve_pending(g.b);
        show("Psychic Frog draws for damage to a planeswalker", h + 1, g.b.players[0].hand.size()); show("Jace", 2, g.cnt(jace, "loyalty"));
    }
    {   G g; const int f = g.field(0, "Flitterwing Nuisance"), jace = walker(g, 1, "Jace, the Mind Sculptor", 4);
        CHECK(g.act(0, f, 1, {}, pool_of(0,1,0,0,0,2))); resolve_pending(g.b);
        CHECK(g.attack({f}, {jace})); CHECK(g.to_blocks()); CHECK(g.block_({}));
        const auto h = g.b.players[0].hand.size(); CHECK(pass_pair(g.b)); resolve_pending(g.b);
        show("Flitterwing's trigger draws for damage to a planeswalker", h + 1, g.b.players[0].hand.size());
    }
    {   // attacked planeswalker leaves: no damage anywhere, trample or not (506.4c, 702.19f)
        G g; const int t = g.field(0, "Surrak, Elusive Hunter"), jace = walker(g, 1, "Jace, the Mind Sculptor", 3), bear = g.field(1, "Grizzly Bear");
        CHECK(g.attack({t}, {jace})); CHECK(g.cast(0, "Get Lost", pool_of(1,0,0,0,0,1), {g.at(jace)})); CHECK(pass_pair(g.b)); 
        CHECK(g.to_blocks()); CHECK(g.block_({{bear, t}})); CHECK(pass_pair(g.b)); assign_default_damage(g.b);
        show("no damage to the player", 20, g.life(1)); show("still blocked: bear died", true, g.o(bear) == nullptr);
    }
    {   // trample + removed blocker, attacking player: all to the player; without trample none
        G g; const int t = g.field(0, "Surrak, Elusive Hunter"), v = g.field(0, "Grizzly Bear"), b1 = g.field(1, "Grizzly Bear"), b2 = g.field(1, "Grizzly Bear");
        CHECK(g.attack({t, v})); CHECK(g.to_blocks()); CHECK(g.block_({{b1, t}, {b2, v}}));
        CHECK(g.cast(0, "Fiery Confluence", pool_of(0,0,0,2,0,2), {}, [] { cost_choice c; c.modes = {1,1,1}; return c; }()) == false);   // sorcery
        CHECK(g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {g.at(b1)})); CHECK(pass_pair(g.b));
        CHECK(g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {g.at(b2)})); CHECK(pass_pair(g.b));
        CHECK(pass_pair(g.b)); show("only the trampler's 4", 16, g.life(1));
    }
    {   // damage split freely between two blockers (no order); deathtouch+trample not combined here
        G g; const int t = g.field(0, "Grizzly Bear"), b1 = g.field(1, "Grizzly Bear"), b2 = g.field(1, "Grizzly Bear"); g.o(t)->counters["+1/+1"] = 2;
        CHECK(g.attack({t})); CHECK(g.to_blocks()); CHECK(g.block_({{b1, t}, {b2, t}})); CHECK(pass_pair(g.b));
        show("4 damage 1/3 legal", true, assign(g, t, {{b1, 1}, {b2, 3}}, 0)); show("b1 alive, b2 dead", true, g.o(b1) && !g.o(b2)); show("attacker took 4", true, !g.o(t));
    }
    {   // losing double strike / all abilities after the first-strike step (702.4c), Fury 3/3 
        G g; const int fury = g.field(0, "Fury"); const auto n0 = g.life(1);
        CHECK(g.attack({fury})); CHECK(g.to_blocks()); CHECK(g.block_({})); CHECK(pass_pair(g.b)); show("first strike 3", n0 - 3, g.life(1));
        CHECK(g.cast(1, "The Wondrous Wasp", pool_of(0,1,0,0,0,1))); CHECK(pass_pair(g.b)); 
        if (trigger_choice_player(g.b) == 1) CHECK(choose_trigger(g.b, 1, 0, {g.at(fury)})); resolve_pending(g.b);
        CHECK(pass_pair(g.b)); show("no second hit", n0 - 3, g.life(1)); 
    }
    {   // gaining first strike after the first-strike step doesn't stop regular damage (702.7c)
        G g; const int bear = g.field(0, "Grizzly Bear"), oc = g.field(0, "Ocelot Pride"); 
        CHECK(g.attack({bear, oc})); CHECK(g.to_blocks()); CHECK(g.block_({})); CHECK(pass_pair(g.b)); show("ocelot first", 19, g.life(1));
        CHECK(g.cast(0, "The Wandering Emperor", pool_of(2,0,0,0,0,2))); CHECK(pass_pair(g.b)); const int e = g.first(0, "The Wandering Emperor");
        CHECK(g.act(0, e, 1, {g.at(bear)})); CHECK(pass_pair(g.b)); show("bear has first strike", true, g.kw(bear, keyword::first_strike));
        CHECK(pass_pair(g.b)); show("bear 3 regular damage, ocelot none", 16, g.life(1));
    }
    {   // ninjutsu during the first-strike damage step; ninja enters unblocked and hits in the regular step
        G g; const int oc = g.field(0, "Ocelot Pride"), jace = walker(g, 1, "Jace, the Mind Sculptor", 6);
        CHECK(g.attack({oc}, {jace})); CHECK(g.to_blocks()); CHECK(g.block_({})); CHECK(pass_pair(g.b)); show("jace 5", 5, g.cnt(jace, "loyalty"));
        const int i = put_in_hand(g.b, 0, g.get("Kaito, Bane of Nightmares")); const int cid = g.b.players[0].hand[i].id;
        activation_payment pay; pay.choice.return_ids = {oc}; CHECK(g.act(0, cid, 1, {}, pool_of(0,1,1,0,0,1), pay)); resolve_pending(g.b);
        const int k = g.first(0, "Kaito, Bane of Nightmares"); show("Kaito attacks the same planeswalker (702.49c)", jace, k ? g.o(k)->attacking_planeswalker : -1);
        CHECK(pass_pair(g.b)); show("Kaito deals 3 in the regular step", 2, g.cnt(jace, "loyalty"));
        // no ninjutsu left; Kaito damaged? cleanup
    }
    {   // Kaito attacks and is blocked: damage removes loyalty and is marked
        G g; const int k = walker(g, 0, "Kaito, Bane of Nightmares", 4), bear = g.field(1, "Grizzly Bear");
        CHECK(g.attack({k})); CHECK(g.to_blocks()); CHECK(g.block_({{bear, k}})); CHECK(pass_pair(g.b));
        show("Kaito as a creature only (205.1a) keeps loyalty 4", 4, g.cnt(k, "loyalty")); show("2 damage marked", 2, g.o(k) ? g.o(k)->damage_marked : -1);
    }
    {   // Kaito loses his abilities while attacking: he stops being a creature and leaves combat (506.4)
        G g; const int k = walker(g, 0, "Kaito, Bane of Nightmares", 4);
        CHECK(g.attack({k})); CHECK(g.cast(1, "The Wondrous Wasp", pool_of(0,1,0,0,0,1))); CHECK(pass_pair(g.b));
        // hexproof: the Wasp's trigger can't target him
        std::cout << "  wasp trigger can target Kaito: " << (trigger_choice_player(g.b) == 1 && choose_trigger(g.b, 1, 0, {g.at(k)})) << " (hexproof: 0)\n";
    }
    {   // menace, three-or-more blockers, shadow, power<=2, only-flying blockers
        G g; const int troll = g.field(0, "Troll of Khazad-dûm"), d = g.field(0, "Dauthi Voidwalker"), qb = g.field(0, "Questing Beast"), men = g.field(0, "Broadside Bombardiers");
        std::vector<int> bs; for (int i = 0; i < 3; ++i) bs.push_back(g.field(1, "Grizzly Bear")); const int big = g.field(1, "Surrak, Elusive Hunter"), bb = g.field(1, "Brazen Borrower"), dv = g.field(1, "Dauthi Voidwalker");
        CHECK(g.attack({troll, d, qb, men})); CHECK(g.to_blocks());
        show("troll by 2", false, g.block_({{bs[0], troll}, {bs[1], troll}})); show("shadow by bear", false, g.block_({{bs[0], d}})); show("shadow creature blocks a non-shadow one", false, g.block_({{dv, qb}}));
        show("QB by power 2", false, g.block_({{bs[0], qb}})); show("Borrower blocks a ground creature", false, g.block_({{bb, qb}})); show("menace by 1", false, g.block_({{bs[0], men}}));
        show("shadow by shadow, QB by 4/3, troll by 3", true, g.block_({{dv, d}, {big, qb}, {bs[0], troll}, {bs[1], troll}, {bs[2], troll}}));
    }
    {   // must attack: Goblin tokens; a tapped or defender one doesn't; may attack a planeswalker instead
        G g; const int rab = g.field(0, "Goblin Rabblemaster"), jace = walker(g, 1, "Jace, the Mind Sculptor", 3); (void)rab;
        advance_to(g.b, turn_step::begin_combat); resolve_pending(g.b); const int gob = g.first(0, "Goblin");
        CHECK(gob != 0); advance_to(g.b, turn_step::declare_attackers); show("attacking with nothing", false, declare_attackers(g.b, {}));
        show("goblin at Jace", true, declare_attackers(g.b, {g.idx(gob)}, {jace}));
    }
    {   // Questing Beast vs protection, prevention and The One Ring
        G g; const int qb = g.field(0, "Questing Beast"), tnn = g.field(1, "True-Name Nemesis"); g.o(tnn)->chosen_player = 0;
        CHECK(g.attack({qb})); CHECK(g.to_blocks()); CHECK(g.block_({{tnn, qb}})); CHECK(pass_pair(g.b)); show("TNN dies to unpreventable damage", true, !g.o(tnn));
        G h; const int q2 = h.field(0, "Questing Beast"), bp = h.field(1, "Black Panther, Hope Enduring"); h.b.players[1].protection_from_everything = true; const int b2 = h.field(0, "Grizzly Bear");
        CHECK(h.attack({q2, b2})); CHECK(h.to_blocks()); CHECK(h.block_({{bp, b2}})); CHECK(pass_pair(h.b)); assign_default_damage(h.b); if (h.b.step == turn_step::combat_damage) pass_pair(h.b);
        show("One Ring player hit for 4", 16, h.life(1));
    }
    std::cout << passed << " ok, " << failed << " bad\n";
}
