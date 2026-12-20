FILES = {
'tests/cube_stage7o_tests.cpp': [
("""            report(f.bolt(player(1)) && trigger_choice_player(f.b) == 0 && !f.place({}), name,
                   "the second spell triggers it, and a mode must be chosen");""",
"""            report(f.bolt(player(1)) && trigger_choice_player(f.b) == 0 && !f.place({}) && !f.place({}, {1, 2}), name,
                   "the second spell triggers it, and one mode must be chosen");"""),
("""            report(f.b.emblems.size() == 1, name, "the emblem");
            const int charger = f.field(1, "Tusked Charger");""",
"""            report(f.b.emblems.size() == 1 && !find_permanent(f.b, dack), name, "the emblem; Dack is gone");
            const int charger = f.field(1, "Tusked Charger");"""),
("""            report(f.b.exile.size() == exiled + size && f.b.players[1].library.size() == 3 &&
                       f.b.players[1].hand.empty(),""",
"""            report(f.b.exile.size() == exiled + size && f.b.players[1].library.size() == 3 &&
                       f.b.players[1].hand.empty() && !find_permanent(f.b, jace),"""),
("""                       priority_player(f.b) == 0,
                   name, "they go to the graveyard");""",
"""                       priority_player(f.b) == 0 && !find_permanent(f.b, liliana),
                   name, "they go to the graveyard");"""),
("""        report(f.tokens(0, "Otter") == 1 && f.activate(talent, 3, {}, pool_of(0, 1, 0, 0, 0, 5)), name, "level 3");""",
"""        report(!f.activate(talent, 3, {}, pool_of(0, 1, 0, 0, 0, 4)), name, "level 3 costs {5}{U}");
        report(f.tokens(0, "Otter") == 1 && f.activate(talent, 3, {}, pool_of(0, 1, 0, 0, 0, 5)), name, "level 3");"""),
],
}
