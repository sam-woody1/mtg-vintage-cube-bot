static void fill(G& g, int p, int n) { while ((int)g.b.players[p].hand.size() < n) put_in_hand(g.b, p, g.get("Forest")); }
static void next_turn(G& g) { const int t = g.b.turn_number; for (int i = 0; i < 80 && g.b.turn_number == t && g.b.step != turn_step::game_over; ++i) {
    if (g.b.step == turn_step::cleanup && priority_player(g.b) < 0 && g.b.players[g.b.active_player].hand.size() > 7) { std::vector<int> v; for (size_t k = 7; k < g.b.players[g.b.active_player].hand.size(); ++k) v.push_back((int)k); discard_to_hand_size(g.b, v); }
    advance_one(g.b); } }
void probe() {
    std::cout << std::boolalpha;
    {   // discard at cleanup triggers -> priority in cleanup -> another cleanup step, with its own discard
        G g; const int iv = g.field(0, "Ivora, Insatiable Heir"); g.field(1, "Faerie Mastermind"); const int fm = g.first(1, "Faerie Mastermind");
        const int beast = g.field(0, "Grizzly Bear");
        fill(g, 0, 9); advance_to(g.b, turn_step::cleanup);
        show("no priority before the discard", -1, priority_player(g.b)); show("decision is discard", true, current_decision(g.b).kind == decision_kind::discard);
        show("advance not possible with 9 cards", true, (advance_step(g.b), g.b.step == turn_step::cleanup));
        CHECK(discard_to_hand_size(g.b, {0, 1}));
        g.o(beast)->damage_marked = 1;
        for (int i = 0; i < 2 && trigger_choice_player(g.b) == 0; ++i) CHECK(choose_trigger(g.b, 0, 0));
        show("priority in the cleanup step", 0, priority_player(g.b));
        g.b.players[1].mana = pool_of(0,1,0,0,0,3); pass_priority(g.b, 0); CHECK(activate_ability(g.b, 1, fm, 1));   // each draws
        while (!g.b.priority.stack.empty()) if (!pass_pair(g.b)) break;
        show("Ivora has 2 counters", 2, g.cnt(iv, "+1/+1")); show("hand 8", 8, (int)g.b.players[0].hand.size());
        const int turn = g.b.turn_number; CHECK(pass_pair(g.b)); show("another cleanup step, discard due", true, g.b.step == turn_step::cleanup && g.b.turn_number == turn && current_decision(g.b).kind == decision_kind::discard);
        CHECK(discard_to_hand_size(g.b, {0})); resolve_pending(g.b); if (priority_player(g.b) >= 0) pass_pair(g.b); if (g.b.step == turn_step::cleanup) advance_step(g.b);
        show("then the next turn", 1, g.b.active_player); show("damage wore off", 0, g.o(beast)->damage_marked);
    }
    {   // "until end of turn" ends in the first cleanup: Yawgmoth's Will isn't usable in a cleanup priority window (514.2)
        G g; g.field(0, "Ivora, Insatiable Heir"); add_to_graveyard(g.b, 0, g.get("Lightning Bolt")); const int bolt = g.b.players[0].graveyard.back().id;
        CHECK(g.cast(0, "Yawgmoth's Will", pool_of(0,0,1,0,0,2))); resolve_pending(g.b); fill(g, 0, 8);
        advance_to(g.b, turn_step::cleanup); CHECK(discard_to_hand_size(g.b, {0})); 
        show("discarded card was exiled (514.1 before 514.2)", true, !g.b.exile.empty() && g.b.exile.back().source->card_name == "Forest");
        show("priority in cleanup", 0, priority_player(g.b)); g.b.players[0].mana = pool_of(0,0,0,1,0,0);
        show("casting Bolt from the graveyard after 'until end of turn' ended", false, cast_from_graveyard(g.b, 0, bolt, {target{1}}));
    }
    {   // "Damage can't be prevented this turn" likewise; saddled
        G g; CHECK(g.cast(0, "Impractical Joke", pool_of(0,0,0,1,0,0), {target{}})); resolve_pending(g.b); g.field(0, "Ivora, Insatiable Heir"); fill(g, 0, 8); const int bp = g.field(1, "Black Panther, Hope Enduring");
        advance_to(g.b, turn_step::cleanup); CHECK(discard_to_hand_size(g.b, {0})); CHECK(g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {g.at(bp)})); 
        pass_pair(g.b); show("Panther's prevention works again in cleanup", true, g.o(bp) != nullptr);
    }
    {   // extra turns: most recent first, then the usual order (500.7)
        G g; const int me = g.b.active_player; CHECK(g.cast(me, "Time Warp", pool_of(0,2,0,0,0,3), {target{1 - me}})); resolve_pending(g.b);
        CHECK(g.cast(me, "Time Walk", pool_of(0,1,0,0,0,1))); resolve_pending(g.b);
        std::string order; for (int i = 0; i < 5; ++i) { next_turn(g); order += std::to_string(g.b.active_player); } show("order after 0", std::string("01101").substr(0,5), order);
    }
    {   // first turn: no draw step; second player's first turn draws
        Battle b = started_battle(G::deck()); const auto n = b.players[0].hand.size(); std::string steps; advance_to(b, turn_step::main1); show("first player didn't draw", n, b.players[0].hand.size());
        G g; const auto m = g.b.players[1].hand.size(); next_turn(g); advance_to(g.b, turn_step::main1); show("second player drew", m + 1, g.b.players[1].hand.size());
    }
    {   // end-step trigger created during the end step waits for the next one (513.2): Flickerwisp flashed? use monarch at end step
        G g; g.b.monarch = -1; advance_to(g.b, turn_step::end); const auto h = g.b.players[0].hand.size(); engine_detail::become_monarch(g.b, 0); pass_pair(g.b); 
        show("no monarch draw for a monarch made during the end step", h, g.b.players[0].hand.size());
    }
    {   // stun, exert, "doesn't untap"
        G g; const int v = g.field(0, "Mana Vault"), bear = g.field(0, "Grizzly Bear"); g.o(v)->tapped = g.o(bear)->tapped = true; g.o(bear)->counters["stun"] = 1;
        next_turn(g); next_turn(g); show("vault stays, stun removed and tapped", true, g.o(v)->tapped && g.o(bear)->tapped && g.cnt(bear, "stun") == 0);
        G h; const int stunned = h.field(0, "Grizzly Bear"); h.o(stunned)->tapped = true; h.o(stunned)->counters["stun"] = 1;   // no Vault, whose upkeep question would wait
        for (int i = 0; i < 4; ++i) next_turn(h);
        show("bear untaps", false, h.o(stunned)->tapped);
    }
    {   // saga: precombat main only, sacrificed after the last chapter resolves; animated land damage resets
        G g; const int s = g.field(0, "Fable of the Mirror-Breaker"); g.o(s)->counters["lore"] = 1; next_turn(g); next_turn(g); show("no lore until main1", 1, g.cnt(s, "lore"));
        advance_to(g.b, turn_step::main1); show("lore at precombat main", 2, g.cnt(s, "lore")); 
    }
    {   // firebending mana lasts through combat, empties as end of combat ends
        G g; const int d = g.field(0, "Ember Dancer"); CHECK(g.attack({d})); resolve_pending(g.b); show("RR", 2, g.b.players[0].mana.red);
        g.b.players[0].mana.green = 1; CHECK(g.to_blocks()); show("RR stays, G gone", 20, g.b.players[0].mana.red * 10 + g.b.players[0].mana.green); g.block_({}); pass_pair(g.b); show("damage step", 2, g.b.players[0].mana.red);
        pass_pair(g.b); show("end of combat", true, g.b.step == turn_step::end_combat && g.b.players[0].mana.red == 2); pass_pair(g.b); show("main2: gone", 0, g.b.players[0].mana.red);
    }
    {   // no attackers: skip to end of combat (508.8)
        G g; advance_to(g.b, turn_step::declare_attackers); CHECK(declare_attackers(g.b, {})); pass_pair(g.b); show("end of combat next", true, g.b.step == turn_step::end_combat);
    }
    {   // empty library: loses at the next check, not mid-resolution; 10 poison
        G g; g.b.players[0].library.clear(); add_to_graveyard(g.b, 0, g.get("Forest"));
        CHECK(g.cast(0, "Ancestral Recall", pool_of(0,1,0,0,0,0), {target{0}})); pass_pair(g.b); show("drew from empty: loses", 1, g.b.winner);
        G h; h.b.players[1].library.clear(); next_turn(h); advance_to(h.b, turn_step::main1); show("draw step with an empty library loses", 0, h.b.winner);
    }
    {   // simultaneous dies: watcher leaving at the same time sees the others
        G g; const int w = g.field(0, "Tidal Sentry"); g.field(0, "Grizzly Bear"); g.field(1, "Grizzly Bear"); (void)w;
        CHECK(g.cast(0, "Toxic Deluge", pool_of(0,0,1,0,0,2), {}, [] { cost_choice c; c.x = 2; return c; }())); resolve_pending(g.b); resolve_pending(g.b);
        show("Sentry saw both others die with it: 20-2+2", 20, g.life(0));
    }
    {   // monarch: combat damage steals, planeswalker damage doesn't; draw at end step
        G g; engine_detail::become_monarch(g.b, 1); const int a = g.field(0, "Fury"); CHECK(g.attack({a})); CHECK(g.to_blocks()); g.block_({}); pass_pair(g.b); resolve_pending(g.b); show("attacker is monarch after first strike damage", 0, g.b.monarch);
        const auto h = g.b.players[0].hand.size(); advance_to(g.b, turn_step::end); resolve_pending(g.b); show("draws", h + 1, g.b.players[0].hand.size());
    }
    std::cout << passed << " ok, " << failed << " bad\n";
}
