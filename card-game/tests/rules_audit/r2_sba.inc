void probe() {
    std::cout << std::boolalpha;
    {   // 1. deathtouch damage survived thanks to indestructible, indestructible lost later in the turn (704.5h)
        G g; const int arwen = g.field(0, "Arwen, Mortal Queen"), bear = g.field(0, "Grizzly Bear"), strix = g.field(1, "Baleful Strix");
        CHECK(g.attack({arwen})); CHECK(g.to_blocks()); CHECK(g.block_({{strix, arwen}}));
        CHECK(pass_pair(g.b));   // damage
        show("Arwen (indestructible counter) survives 1 deathtouch damage", true, g.o(arwen) != nullptr);
        show("strix died", true, g.o(strix) == nullptr);
        CHECK(g.act(0, arwen, 1, {g.at(bear)}, pool_of(0,0,0,0,0,1))); resolve_pending(g.b);
        show("Arwen (now 3/3, 1 damage) survives losing the counter later", true, g.o(arwen) != nullptr);
    }
    {   // 1b. Doctor Doom blocks a deathtouch attacker with a Doombot; Doombot is destroyed afterwards
        G g; const int doom = g.field(0, "Doctor Doom"), sol = g.field(0, "Walking Ballista"), strix = g.field(1, "Baleful Strix");
        g.o(sol)->counters["+1/+1"] = 2;
        CHECK(g.attack({doom})); CHECK(g.to_blocks()); CHECK(g.block_({{strix, doom}})); CHECK(pass_pair(g.b));
        show("Doom survives", true, g.o(doom) != nullptr);
        CHECK(g.cast(1, "Abrade", pool_of(0,0,0,1,0,1), {g.at(sol)}, [] { cost_choice c; c.modes = {2}; return c; }())); resolve_pending(g.b);
        show("ballista gone", true, g.o(sol) == nullptr);
        show("Doom (3/3, 1 damage) still alive", true, g.o(doom) != nullptr);
    }
    {   // 2. Equipment on a creature that gains protection from its color (704.5n, 702.16d)
        G g; const int lens = g.field(0, "Glimmer Lens"), bear = g.field(0, "Grizzly Bear"), mom = g.field(0, "Mother of Runes");
        CHECK(g.act(0, lens, 1, {g.at(bear)}, pool_of(1,0,0,0,0,1))); resolve_pending(g.b);
        show("white Equipment attached", bear, g.o(lens)->attached_to);
        CHECK(g.act(0, mom, 1, {g.at(bear)})); CHECK(pass_pair(g.b));
        const auto v = color_choice_for(g.b, 0); CHECK(v.has_value()); if (v) CHECK(choose_color(g.b, 0, v->request_id, color_bit(card_color::white)));
        resolve_pending(g.b);
        show("white Equipment unattached from pro-white creature", 0, g.o(lens)->attached_to);
        show("equipping it again is illegal", false, g.act(0, lens, 1, {g.at(bear)}, pool_of(1,0,0,0,0,1)));
    }
    {   // 2b. colorless equipment and Giver of Runes naming colorless; Kaldra
        G g; const int k = g.field(0, "Kaldra Compleat"), bear = g.field(0, "Grizzly Bear"), giver = g.field(0, "Giver of Runes");
        CHECK(g.act(0, k, 1, {g.at(bear)}, pool_of(0,0,0,0,0,7))); resolve_pending(g.b);
        show("Kaldra attached 7/7", 7, g.power(bear));
        CHECK(g.act(0, giver, 1, {g.at(bear)})); CHECK(pass_pair(g.b));
        const auto v = color_choice_for(g.b, 0); if (v) CHECK(choose_color(g.b, 0, v->request_id, 0)); resolve_pending(g.b);
        show("protection from colorless unattaches Kaldra: 2/2", 2, g.power(bear));
    }
    {   // 3. last known counters: +1/+1 and -1/-1 annihilate in the same check as the death (704.8)
        G g; const int blight = g.field(1, "Blightsteel Colossus"), ooze = g.field(0, "The Ooze"), bear = g.field(0, "Grizzly Bear");
        (void)ooze; g.o(bear)->counters["+1/+1"] = 3;
        advance_to(g.b, turn_step::end); advance_to(g.b, turn_step::main1);
        CHECK(g.b.active_player == 1); CHECK(g.attack({blight})); CHECK(g.to_blocks()); CHECK(g.block_({{bear, blight}})); CHECK(pass_pair(g.b));
        assign_default_damage(g.b); resolve_pending(g.b);
        show("bear dead", true, g.o(bear) == nullptr);
        show("The Ooze makes 3 Mutagens for the 3 +1/+1 counters it had", 3, g.count(0, "Mutagen"));
        show("poison from infect trample (11-5)", 6, g.b.players[0].poison);
    }
    {   // 4. Simultaneous deaths: both players at 0
        G g; g.b.players[0].life = 2; g.b.players[1].life = 2; const int b0 = g.field(0, "Grizzly Bear");
        const int s = g.field(1, "Baleful Strix"); (void)s;
        CHECK(g.attack({b0})); CHECK(g.to_blocks()); CHECK(g.block_({})); g.b.players[0].life = 0; CHECK(pass_pair(g.b));
        show("both at 0: a draw", draw_result, g.b.winner);
    }
    {   // 5. lifelink saves at the same time as damage
        G g; g.b.players[1].life = 1; const int a = g.field(0, "Grizzly Bear"), c = g.field(0, "Grizzly Bear"), ocelot = g.field(1, "Aragorn, King of Gondor");
        CHECK(g.attack({a, c})); CHECK(g.to_blocks()); CHECK(g.block_({{ocelot, a}})); CHECK(pass_pair(g.b));
        show("1 life - 2 + 4 lifelink = 3, still playing", 3, g.life(1)); show("no winner", -1, g.b.winner);
    }
    {   // 6. legend rule with a legend that also has lethal damage, and both players
        G g; const int a1 = g.field(0, "Thalia, Guardian of Thraben"), a2 = g.field(0, "Thalia, Guardian of Thraben");
        const int b1 = g.field(1, "Thalia, Guardian of Thraben"); const int b2 = g.field(1, "Thalia, Guardian of Thraben");
        CHECK(g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {target{1}}) == false);  // Thalia tax: no
        (void)a1;(void)a2;(void)b1;(void)b2;
        pass_priority(g.b, 0); 
        for (int i = 0; i < 4; ++i) if (const auto c = event_choice_for(g.b, event_choice_player(g.b)); c) { std::cout << "  legend choice player " << c->player << "\n"; choose_game_event(g.b, c->player, c->id, 1); }
        pass_priority(g.b, 1);
        for (int i = 0; i < 4; ++i) if (const auto c = event_choice_for(g.b, event_choice_player(g.b)); c) { std::cout << "  legend choice player " << c->player << "\n"; choose_game_event(g.b, c->player, c->id, 1); }
        show("each keeps one", true, g.count(0, "Thalia, Guardian of Thraben") == 1 && g.count(1, "Thalia, Guardian of Thraben") == 1);
    }
    {   // 7. counter pairs annihilate; toughness 0 kills the indestructible
        G g; const int prim = g.field(0, "Woodfall Primus"); g.o(prim)->counters["-1/-1"] = 1;
        CHECK(g.cast(0, "Toxic Deluge", pool_of(0,0,1,0,0,2), {}, [] { cost_choice c; c.x = 1; return c; }())); resolve_pending(g.b);
        const int asp = g.field(0, "Luminarch Aspirant");
        advance_to(g.b, turn_step::begin_combat);
        if (trigger_choice_player(g.b) >= 0) CHECK(choose_trigger(g.b, 0, 0, {g.at(prim)})); resolve_pending(g.b); (void)asp;
        show("both counters removed", 0, g.cnt(prim, "+1/+1") + g.cnt(prim, "-1/-1"));
        const int krang = g.field(1, "Blightsteel Colossus"); const int g2 = g.field(1, "Grizzly Bear"); (void)g2;
        CHECK(g.b.step == turn_step::begin_combat);
        advance_to(g.b, turn_step::main2);
        CHECK(g.cast(0, "Toxic Deluge", pool_of(0,0,1,0,0,2), {}, [] { cost_choice c; c.x = 11; return c; }())); resolve_pending(g.b);
        show("X=11 kills indestructible Blightsteel", true, g.o(krang) == nullptr);
        show("Primus persists again", 1, g.count(0, "Woodfall Primus") );
    }
    std::cout << passed << " ok, " << failed << " bad\n";
}
