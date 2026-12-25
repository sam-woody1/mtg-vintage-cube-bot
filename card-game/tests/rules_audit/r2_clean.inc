static void fill(G& g, int p, int n) { while ((int)g.b.players[p].hand.size() < n) put_in_hand(g.b, p, g.get("Forest")); }
void probe() {
    std::cout << std::boolalpha;
    for (int mode = 0; mode < 3; ++mode) {
        G g; add_to_graveyard(g.b, 1, g.get("Grizzly Bear")); const int dead = g.b.players[1].graveyard.back().id;
        add_to_graveyard(g.b, 0, g.get("Lightning Bolt")); const int bolt = g.b.players[0].graveyard.back().id;
        if (mode == 0) { CHECK(g.cast(0, "Yawgmoth's Will", pool_of(0,0,1,0,0,2))); resolve_pending(g.b); }
        if (mode == 1) { CHECK(g.cast(0, "Impractical Joke", pool_of(0,0,0,1,0,0), {target{}})); resolve_pending(g.b); }
        const int bp = g.field(1, "Black Panther, Hope Enduring");
        advance_to(g.b, turn_step::end);
        CHECK(g.cast(0, "Necromancy", pool_of(0,0,1,0,0,2))); CHECK(pass_pair(g.b));
        if (trigger_choice_player(g.b) == 0) { target t; t.graveyard_id = dead; t.player_index = -1; bool ok = choose_trigger(g.b, 0, 0, {t}); CHECK(ok); } resolve_pending(g.b);
        std::cout << "  bear returned " << (g.first(0, "Grizzly Bear") != 0) << "\n";
        advance_to(g.b, turn_step::cleanup);
        show("cleanup trigger on the stack, active player has priority", 0, priority_player(g.b));
        if (mode == 0) { g.b.players[0].mana = pool_of(0,0,0,1,0,0); show("Bolt castable from graveyard once 'until end of turn' ended", false, cast_from_graveyard(g.b, 0, bolt, {target{1}})); }
        else { CHECK(g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {g.at(bp)})); pass_pair(g.b);
               show(mode == 1 ? "after Joke: Panther's prevention works again in cleanup" : "control: Panther survives", true, g.o(bp) != nullptr); }
        resolve_pending(g.b); show("sacrificed", 0, g.count(0, "Grizzly Bear"));
    }
    {   // discarding a card that is exiled instead is still a discard (701.9c)
        G g; const int iv = g.field(0, "Ivora, Insatiable Heir"); g.field(1, "Dauthi Voidwalker"); const int frog = g.field(0, "Psychic Frog");
        const int i = put_in_hand(g.b, 0, g.get("Forest")); activation_payment pay; pay.choice.discard_ids = {g.b.players[0].hand[i].id};
        CHECK(g.act(0, frog, 1, {}, {}, pay)); resolve_pending(g.b); show("discarded card exiled by Dauthi Voidwalker", 1, (int)g.b.exile.size());
        show("Ivora: whenever you discard", 1, g.cnt(iv, "+1/+1"));
    }
    {   G g; const int bear = g.field(0, "Grizzly Bear"); g.o(bear)->tapped = true; g.o(bear)->counters["stun"] = 1; std::string s;
        for (int i = 0; i < 4; ++i) { const int t = g.b.turn_number; while (g.b.turn_number == t) advance_one(g.b); s += g.o(bear)->tapped ? 'T' : 'U'; } show("stun: tapped, tapped, tapped, untapped", std::string("TTTU"), s); }
    std::cout << passed << " ok, " << failed << " bad\n"; (void)fill;
}
