void probe() {
    std::cout << std::boolalpha;
    {   // lifelink from a counter, source gone: last known information (702.15c)
        G g; const int b = g.field(0, "Walking Ballista"); g.o(b)->counters["+1/+1"] = 1; g.o(b)->counters["lifelink"] = 1;
        CHECK(g.act(0, b, 2, {target{1}}) || g.act(0, b, 1, {target{1}})); show("ballista died paying", true, !g.o(b)); resolve_pending(g.b); show("damage", 19, g.life(1)); show("lifelink by last known information", 21, g.life(0)); }
    {   // the same while it is still there: control
        G g; const int b = g.field(0, "Walking Ballista"); g.o(b)->counters["+1/+1"] = 2; g.o(b)->counters["lifelink"] = 1; CHECK(g.act(0, b, 2, {target{1}}) || g.act(0, b, 1, {target{1}})); resolve_pending(g.b); show("control: lifelink", 21, g.life(0)); }
    {   // Kaito stops being a creature mid-combat (506.4): own Wasp
        G g; const int k = g.field(0, "Kaito, Bane of Nightmares"); g.o(k)->counters["loyalty"] = 4; const int bear = g.field(0, "Grizzly Bear"); CHECK(g.attack({k, bear})); CHECK(g.cast(0, "The Wondrous Wasp", pool_of(0,1,0,0,0,1))); CHECK(pass_pair(g.b)); CHECK(choose_trigger(g.b, 0, 0, {g.at(k)})); resolve_pending(g.b);
        show("Kaito is still a creature (613.6)", true, current_has_type(g.b, *g.o(k), card_type::creature)); show("Kaito still attacking", true, g.o(k)->attacking); }
    {   // who controls the monarch's combat damage trigger (726.2)
        G g; engine_detail::become_monarch(g.b, 1); const int a = g.field(0, "Norman Osborn"); CHECK(g.attack({a})); CHECK(g.to_blocks()); g.block_({}); CHECK(pass_pair(g.b)); 
        int ctl = -1; for (auto& e : g.b.priority.pending) if (e.source->card_name == engine_detail::monarch_rules_name) ctl = e.controller; for (auto& e : g.b.priority.stack) if (e.source->card_name == engine_detail::monarch_rules_name) ctl = e.controller;
        show("controller of the monarch steal trigger (the player who was the monarch)", 1, ctl); }
    {   // 0 power deals nothing and triggers nothing; blocked by a 0-power blocker
        G g; const int n = g.field(0, "Noble Hierarch"); g.o(n)->counters["-1/-1"] = 0; const int h2 = g.field(0, "Birds of Paradise"); engine_detail::become_monarch(g.b, 1); CHECK(g.attack({h2, n})); CHECK(g.to_blocks()); g.block_({}); CHECK(pass_pair(g.b)); resolve_pending(g.b); show("0-power attackers don't take the monarchy", 1, g.b.monarch); show("life", 20, g.life(1)); }
    {   // extra combat: tokens, "at the beginning of combat" again, must attack again, first strike in both
        G g; for (const char* n : {"Lightning Bolt", "Forest", "Grizzly Bear", "Sol Ring"}) add_to_graveyard(g.b, 0, g.get(n)); const int f = g.field(0, "Fear of Missing Out"), oc = g.field(0, "Ocelot Pride"); g.field(0, "Goblin Rabblemaster");
        advance_to(g.b, turn_step::begin_combat); resolve_pending(g.b); show("one goblin", 1, g.count(0, "Goblin")); const int gob = g.first(0, "Goblin"); CHECK(g.attack({f, oc, gob})); CHECK(trigger_choice_player(g.b) == 0 && choose_trigger(g.b, 0, 0, {g.at(oc)})); resolve_pending(g.b); show("Ocelot untapped, still attacking", true, !g.o(oc)->tapped && g.o(oc)->attacking);
        CHECK(g.to_blocks()); g.block_({}); CHECK(pass_pair(g.b)); CHECK(pass_pair(g.b)); show("1+2+1", 16, g.life(1)); CHECK(pass_pair(g.b)); CHECK(g.b.step == turn_step::end_combat); CHECK(pass_pair(g.b)); show("second combat", true, g.b.step == turn_step::begin_combat); resolve_pending(g.b); show("second goblin", 2, g.count(0, "Goblin")); CHECK(pass_pair(g.b));
        show("new goblin must attack", false, declare_attackers(g.b, {})); const int gob2 = g.b.players[0].battlefield.back().id; CHECK(declare_attackers(g.b, {g.idx(gob2), g.idx(oc)})); CHECK(g.to_blocks()); g.block_({}); CHECK(pass_pair(g.b)); show("first-strike step again", 15, g.life(1)); CHECK(pass_pair(g.b)); show("then regular", 14, g.life(1)); CHECK(pass_pair(g.b)); CHECK(pass_pair(g.b)); show("then main 2", true, g.b.step == turn_step::main2); }
    {   // an illegal declaration changes nothing (508.1, 734.1)
        G g; const int a = g.field(0, "Grizzly Bear"), cc = g.field(0, "Sylvan Caryatid"); advance_to(g.b, turn_step::declare_attackers); show("defender can't attack", false, declare_attackers(g.b, {g.idx(a), g.idx(cc)})); show("bear untouched", true, !g.o(a)->tapped && !g.o(a)->attacking && g.o(a)->attacked_turn == 0); show("same creature twice", false, declare_attackers(g.b, {g.idx(a), g.idx(a)})); show("own planeswalker/none", false, declare_attackers(g.b, {g.idx(a)}, {999999})); }
    {   // blocker killed by first strike deals no damage; blocked stays blocked after a bounce; attack continues if untapped/tapped (506.4b)
        G g; const int t = g.field(0, "Thalia, Guardian of Thraben"), b1 = g.field(1, "Grizzly Bear"); CHECK(g.attack({t})); CHECK(g.to_blocks()); CHECK(g.block_({{b1, t}})); CHECK(pass_pair(g.b)); CHECK(!g.o(b1)); CHECK(pass_pair(g.b)); show("Thalia unhurt", 0, g.o(t) ? g.o(t)->damage_marked : -1); }
    {   // turn of control: creature that came under control this turn can't attack; tokens; haste from Lavaspur etc: Reckless Stormseeker
        G g; const int b = g.field(0, "Grizzly Bear"); g.o(b)->summoning_sick = true; g.field(0, "Reckless Stormseeker"); advance_to(g.b, turn_step::begin_combat); CHECK(trigger_choice_player(g.b) == 0 && choose_trigger(g.b, 0, 0, {g.at(b)})); resolve_pending(g.b); show("haste given", true, g.attack({b})); show("day", true, g.b.time_of_day == Battle::day_night::day); }
    {   // day -> night when the active player cast nothing on their turn; the check precedes untap
        G g; const int s = g.field(1, "Reckless Stormseeker"); auto next = [&] { const int t = g.b.turn_number; for (int i = 0; i < 60 && g.b.turn_number == t; ++i) { if (trigger_choice_player(g.b) >= 0) { const int p = trigger_choice_player(g.b); choose_trigger(g.b, p, 0, {target{p, 0}}); continue; } advance_one(g.b); } }; next(); show("night after a turn without spells", true, g.b.time_of_day == Battle::day_night::night); show("transformed", std::string("Storm-Charged Slasher"), g.o(s)->source->card_name); }
    std::cout << passed << " ok, " << failed << " bad\n";
}
