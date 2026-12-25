void probe() {
    std::cout << std::boolalpha;
    const auto wasp = [](G& g, int k) { CHECK(g.cast(0, "The Wondrous Wasp", pool_of(0,1,0,0,0,1))); CHECK(pass_pair(g.b)); CHECK(choose_trigger(g.b, 0, 0, {g.at(k)})); resolve_pending(g.b); return g.first(0, "The Wondrous Wasp"); };
    const auto kill = [](G& g, int w) { CHECK(g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,1), {g.at(w)})); resolve_pending(g.b); show("Wasp gone", true, g.o(w) == nullptr); };
    { G g; const int k = g.field(0, "Kaito, Bane of Nightmares"); g.o(k)->counters["loyalty"] = 4; const int w = wasp(g, k); show("Kaito with Wasp: still a creature (613.6)", true, current_has_type(g.b, *g.o(k), card_type::creature)); kill(g, w); show("Kaito after Wasp died: creature again", true, current_has_type(g.b, *g.o(k), card_type::creature)); }
    { G g; const int a = g.field(1, "Adeline, Resplendent Cathar"); g.field(1, "Grizzly Bear"); show("Adeline power", 2, g.power(a)); const int w = wasp(g, a); show("with Wasp", 0, g.power(a)); kill(g, w); show("Adeline's power after Wasp died", 2, g.power(a)); }
    { G g; const int t = g.field(1, "Thalia, Guardian of Thraben"); const int w = wasp(g, t); kill(g, w); show("a noncreature spell for its printed cost with Thalia back", false, g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {target{1}}));
      const int t0 = g.b.turn_number; while (g.b.turn_number == t0) advance_one(g.b); advance_to(g.b, turn_step::main1); show("next turn: taxed again", false, g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {target{1}})); }
    std::cout << passed << " ok, " << failed << " bad\n";
}
