// Exact amounts of single cards, one block for each card row that a mutation (tools/mutate-cards.mjs --auto)
// could change without any other test noticing.
using D = const std::vector<card>&;
#define NEW(n) G g(deck, all); g.empty_hands(); std::cout << "-- " n "\n"
void run(D deck, D all) {
    // Cards of a hand that can't be cast by accident.
    const auto hold = [](G& g, int player, std::initializer_list<const char*> names) {
        for (const char* name : names) put_in_hand(g.b, player, g.get(name));
    };
    const auto known = [](G& g, int player) { for (int i = 0; i < 6; ++i) g.lib(player, "Grizzly Bear"); };
    const auto graves = [](G& g, int player) { return int(g.b.players[player].graveyard.size()); };
    // Passes until the resolving effect shows a player some cards of their library; how many.
    const auto looked_at = [](G& g) {
        for (int i = 0; i < 40; ++i) {
            for (int player = 0; player < 2; ++player)
                if (const auto look = library_look_for(g.b, player)) return int(look->cards.size());
            if (!g.tick()) break;
        }
        return 0;
    };
    { NEW("Mana Crypt deals damage (it isn't a loss of life): protection from everything stops it");
      g.field(0, "Mana Crypt"); int least = 20;
      for (int turn = 0; turn < 14; ++turn) {
          const int now = g.b.turn_number;
          for (int i = 0; i < 90 && g.b.turn_number == now; ++i) {
              g.b.players[0].protection_from_everything = true;
              if (!g.tick()) g.advance_one_plain();
              g.empty_hands();
          }
          least = std::min(least, g.life(0));
      }
      EXPECT("seven upkeeps without a loss", least, 20); }
    { NEW("The One Ring put onto the battlefield without being cast");
      hold(g, 0, {"The One Ring"}); g.play(0, "Show and Tell"); g.drive();
      EXPECT("it entered", g.count(0, "The One Ring"), 1);
      EXPECT("no protection", g.b.players[0].protection_from_everything, false); }
    { NEW("Coalition Relic");
      const int relic = g.field(0, "Coalition Relic"); int options = 0;
      for (const auto& a : legal_game_actions(g.b, 0)) if (const auto* m = std::get_if<mana_action>(&a.payload)) options += m->object_id == relic;
      EXPECT("mana of five colors", options, 5);
      find_permanent(g.b, relic)->counters["charge"] = 2;
      g.to(turn_step::end); const int now = g.b.turn_number;
      for (int i = 0; i < 200 && !(g.b.turn_number == now + 2 && g.b.step == turn_step::draw); ++i) if (!g.tick()) g.advance_one_plain();
      EXPECT("the counters are still there in the draw step", g.counters(relic, "charge"), 2);
      for (int i = 0; i < 20 && g.b.step != turn_step::main1; ++i) if (!g.tick()) g.advance_one_plain();
      g.drive(); EXPECT("gone in the main phase", g.counters(relic, "charge"), 0); EXPECT("two mana", g.b.players[0].mana.total(), 2); }
    { NEW("The Mightstone and Weakstone: -5/-5");
      const int big = g.field(1, "Griselbrand"); g.want = {at(big)}; g.play(0, "The Mightstone and Weakstone"); g.drive();
      EXPECT("power", g.power(big), 2); EXPECT("toughness", g.tough(big), 2); }
    { NEW("Umezawa's Jitte: +2/+2");
      const int bear = g.field(0, "Grizzly Bear"), jitte = g.field(0, "Umezawa's Jitte");
      g.act(0, jitte, 5, {at(bear)}); g.drive(); find_permanent(g.b, jitte)->counters["charge"] = 1;
      EXPECT("used", g.act(0, jitte, 2), true); g.drive(); EXPECT("power", g.power(bear), 4); EXPECT("toughness", g.tough(bear), 4); }
    { NEW("Vivi Ornitier: only during your turn");
      const int vivi = g.field(1, "Vivi Ornitier"), mine = g.field(0, "Vivi Ornitier");
      find_permanent(g.b, vivi)->counters["+1/+1"] = find_permanent(g.b, mine)->counters["+1/+1"] = 1;
      const auto offered = [&](int player, int id) { engine_detail::grant_priority(g.b, player);
          for (const auto& a : legal_game_actions(g.b, player)) if (const auto* m = std::get_if<mana_action>(&a.payload); m && m->object_id == id) return true;
          return false; };
      EXPECT("mine on my turn", offered(0, mine), true); EXPECT("theirs on my turn", offered(1, vivi), false); }
    { NEW("Chrome Mox exiles one card"); hold(g, 0, {"Ponder", "Lightning Bolt", "Preordain"}); g.play(0, "Chrome Mox"); g.drive();
      EXPECT("exiled", int(g.b.exile.size()), 1); EXPECT("left", g.hand(0), 2); }
    { NEW("Stoneforge Mystic puts one Equipment"); hold(g, 0, {"Skullclamp", "Umezawa's Jitte"}); const int s = g.field(0, "Stoneforge Mystic");
      EXPECT("used", g.act(0, s, 2), true); g.drive(); EXPECT("one", g.count(0, "Skullclamp") + g.count(0, "Umezawa's Jitte"), 1); }
    { NEW("The Wandering Emperor makes one Samurai"); const int w = g.field(0, "The Wandering Emperor"); find_permanent(g.b, w)->counters["loyalty"] = 4;
      const int before = int(g.b.players[0].battlefield.size()); EXPECT("used", g.act(0, w, 2), true); g.drive();
      EXPECT("tokens", int(g.b.players[0].battlefield.size()) - before, 1); }
    { NEW("Aang's Iceberg scries two"); known(g, 0); const int ice = g.field(0, "Aang's Iceberg"); EXPECT("used", g.act(0, ice, 2), true); EXPECT("cards", looked_at(g), 2); }
    { NEW("Palantír scries two"); known(g, 0); g.field(0, "Palantír of Orthanc"); g.to(turn_step::end); EXPECT("cards", looked_at(g), 2); }
    { NEW("Kaito, Bane of Nightmares surveils two"); known(g, 0); const int k = g.field(0, "Kaito, Bane of Nightmares"); find_permanent(g.b, k)->counters["loyalty"] = 4;
      EXPECT("used", g.act(0, k, 3), true); EXPECT("cards", looked_at(g), 2); }
    { NEW("Jace, Vryn's Prodigy draws one and discards one"); known(g, 0); hold(g, 0, {"Ponder", "Preordain"}); const int j = g.field(0, "Jace, Vryn's Prodigy");
      EXPECT("used", g.act(0, j, 1), true); g.drive(); EXPECT("hand", g.hand(0), 2); EXPECT("graveyard", graves(g, 0), 1); }
    { NEW("Urza exiles one card"); known(g, 0); const int u = g.field(0, "Urza, Lord High Artificer"); EXPECT("used", g.act(0, u, 2), true); g.drive(); EXPECT("exiled", int(g.b.exile.size()), 1); }
    { NEW("Flash: the creature's cost is reduced by {2}"); hold(g, 0, {"Griselbrand"}); g.play(0, "Flash"); int total = -1;
      for (int i = 0; i < 20 && total < 0; ++i) { if (const auto view = mana_payment_for(g.b, 0)) total = view->cost.mana_value(); else if (!g.tick()) break; }
      EXPECT("to pay for {4}{B}{B}{B}{B}", total, 6); }
    { NEW("Does Machines: mills two, draws two, discards two"); known(g, 0); hold(g, 0, {"Ponder", "Preordain", "Brainstorm"}); g.play(0, "Does Machines"); g.drive();
      EXPECT("hand", g.hand(0), 3); EXPECT("graveyard", graves(g, 0), 4); }
    { NEW("Does Machines, level 3: a Vehicle becomes 0/0 with three counters"); const int m = g.field(0, "Does Machines"); find_permanent(g.b, m)->class_level = 3;
      const int copter = g.field(0, "Smuggler's Copter"); g.want = {at(copter)}; g.to(turn_step::begin_combat); g.drive();
      EXPECT("power", g.power(copter), 3); EXPECT("toughness", g.tough(copter), 3); }
    { NEW("Archon of Cruelty attacks: discard one"); known(g, 0); hold(g, 1, {"Ponder", "Preordain", "Brainstorm"}); const int a = g.field(0, "Archon of Cruelty"); find_permanent(g.b, a)->summoning_sick = false;
      EXPECT("attacks", g.attack({a}), true); g.drive(); EXPECT("opponent's hand", g.hand(1), 2); EXPECT("life", g.life(1), 17); EXPECT("mine", g.life(0), 23); EXPECT("drew", g.hand(0), 1); }
    for (int mode = 1; mode <= 3; ++mode) { NEW("Sheoldred's Edict: one permanent");
      for (int i = 0; i < 2; ++i) { g.field(1, "Grizzly Bear"); g.field(1, "Doombot"); }
      g.field(1, "Oko, Thief of Crowns"); g.field(1, "Jace, the Mind Sculptor");
      for (auto& each : g.b.players[1].battlefield) if (each.source->has_type(card_type::planeswalker)) each.counters["loyalty"] = 3;
      cost_choice c; c.modes = {mode}; EXPECT("cast", g.play(0, "Sheoldred's Edict", {}, c), true); g.drive();
      EXPECT("creature cards", g.count(1, "Grizzly Bear"), mode == 1 ? 1 : 2); EXPECT("tokens", g.count(1, "Doombot"), mode == 2 ? 1 : 2);
      EXPECT("planeswalkers", g.count(1, "Oko, Thief of Crowns") + g.count(1, "Jace, the Mind Sculptor"), mode == 3 ? 1 : 2); }
    { NEW("Chain of Smog: two cards"); hold(g, 1, {"Ponder", "Preordain", "Brainstorm", "Duress"}); g.accept = false; g.play(0, "Chain of Smog", {pl(1)}); g.drive(); EXPECT("left", g.hand(1), 2); }
    { NEW("Fear of Missing Out: one for one"); known(g, 0); hold(g, 0, {"Ponder", "Preordain", "Brainstorm"}); g.play(0, "Fear of Missing Out"); g.drive();
      EXPECT("hand", g.hand(0), 3); EXPECT("graveyard", graves(g, 0), 1); }
    { NEW("Inti discards one"); known(g, 0); hold(g, 0, {"Ponder", "Preordain", "Brainstorm"}); const int i = g.field(0, "Inti, Seneschal of the Sun"); find_permanent(g.b, i)->summoning_sick = false;
      EXPECT("attacks", g.attack({i}), true); g.drive(); EXPECT("hand", g.hand(0), 2); EXPECT("graveyard", graves(g, 0), 1); }
    { NEW("Damage amounts"); const int wurm = g.field(1, "Worldspine Wurm"); const auto marked = [&] { return std::exchange(find_permanent(g.b, wurm)->damage_marked, 0); };
      const int c = g.field(0, "Chandra, Torch of Defiance"); find_permanent(g.b, c)->counters["loyalty"] = 4;
      EXPECT("Chandra -3", g.act(0, c, 3, {at(wurm)}), true); g.drive(); EXPECT("4", marked(), 4);
      cost_choice one; one.modes = {1}; EXPECT("Abrade", g.play(0, "Abrade", {at(wurm)}, one), true); g.drive(); EXPECT("3", marked(), 3);
      EXPECT("Impractical Joke", g.play(0, "Impractical Joke", {at(wurm)}), true); g.drive(); EXPECT("3", marked(), 3); }
    { NEW("Through the Breach puts one creature"); hold(g, 0, {"Griselbrand", "Worldspine Wurm"}); g.play(0, "Through the Breach"); g.drive(); EXPECT("creatures", int(g.b.players[0].battlefield.size()), 1); EXPECT("hand", g.hand(0), 1); }
    { NEW("Badgermole Cub on a land that is already a creature: base 0/0");
      const int land = g.field(0, "Creeping Tar Pit"); EXPECT("animated", g.act(0, land, 1), true); g.drive(); EXPECT("3/2", g.power(land), 3);
      g.want = {at(land)}; g.play(0, "Badgermole Cub"); g.drive(); EXPECT("power", g.power(land), 1); EXPECT("toughness", g.tough(land), 1); }
    { NEW("Smuggler's Copter blocks: draw one, discard one"); known(g, 1); hold(g, 1, {"Ponder", "Preordain", "Brainstorm"});
      const int copter = g.field(1, "Smuggler's Copter"), pilot = g.field(1, "Grizzly Bear"), wurm = g.field(0, "Griselbrand"); find_permanent(g.b, wurm)->summoning_sick = false;
      // a ground attacker, so the Copter can block it
      const int ground = g.field(0, "Grizzly Bear"); find_permanent(g.b, ground)->summoning_sick = false;
      EXPECT("attacks", g.attack({ground}), true); activation_payment crew; crew.choice.tap_ids = {pilot}; EXPECT("crewed", g.act(1, copter, 3, {}, crew), true); g.drive();
      g.to(turn_step::declare_blockers); EXPECT("blocks", apply_game_action(g.b, {1, block_action{{{copter, ground}}}}), true); g.drive();
      EXPECT("hand", g.hand(1), 3); EXPECT("graveyard", graves(g, 1), 1); }
    { NEW("The Ruinous Wrecking Crew, X=1: discard one, draw one"); known(g, 0); hold(g, 0, {"Ponder", "Preordain", "Brainstorm"}); cost_choice x; x.x = 1;
      g.prefer = [](const game_action& a) { const auto* t = std::get_if<trigger_action>(&a.payload); return t && t->modes == std::vector<int>{1}; };
      g.play(0, "The Ruinous Wrecking Crew", {}, x); g.drive(); EXPECT("hand", g.hand(0), 3); EXPECT("graveyard", graves(g, 0), 1); }
    { NEW("Territorial Kavu: discard one, draw one"); known(g, 0); hold(g, 0, {"Ponder", "Preordain", "Brainstorm"}); g.field(0, "Badlands"); g.field(0, "Tropical Island"); const int k = g.field(0, "Territorial Kavu"); find_permanent(g.b, k)->summoning_sick = false;
      g.prefer = [](const game_action& a) { const auto* t = std::get_if<trigger_action>(&a.payload); return t && t->modes == std::vector<int>{1}; };
      EXPECT("attacks", g.attack({k}), true); g.drive(); EXPECT("hand", g.hand(0), 3); EXPECT("graveyard", graves(g, 0), 1); }
    { NEW("Arwen: one counter of each kind on both"); const int a = g.field(0, "Arwen, Mortal Queen"), bear = g.field(0, "Grizzly Bear"); find_permanent(g.b, a)->counters["indestructible"] = 1;
      EXPECT("used", g.act(0, a, 1, {at(bear)}), true); g.drive();
      for (int id : {a, bear}) { EXPECT("+1/+1", g.counters(id, "+1/+1"), 1); EXPECT("lifelink", g.counters(id, "lifelink"), 1); } }
    { NEW("Pinnacle Emissary makes one Drone"); g.field(0, "Pinnacle Emissary"); const int before = int(g.b.players[0].battlefield.size()); g.play(0, "Sol Ring"); g.drive();
      EXPECT("the Ring and one token", int(g.b.players[0].battlefield.size()) - before, 2); }
    { NEW("Oko makes one Food"); const int o = g.field(0, "Oko, Thief of Crowns"); find_permanent(g.b, o)->counters["loyalty"] = 4; EXPECT("used", g.act(0, o, 1), true); g.drive(); EXPECT("Food", g.count(0, "Food"), 1); }
    { NEW("Uro enters: one land"); known(g, 0); hold(g, 0, {"Taiga", "Bayou", "Badlands"}); g.play(0, "Uro, Titan of Nature's Wrath"); g.drive();
      EXPECT("lands", int(g.b.players[0].battlefield.size()), 1); EXPECT("life", g.life(0), 23); }
    { NEW("Uro attacks: one land"); known(g, 0); hold(g, 0, {"Taiga", "Bayou", "Badlands"}); const int u = g.field(0, "Uro, Titan of Nature's Wrath"); find_permanent(g.b, u)->summoning_sick = false;
      EXPECT("attacks", g.attack({u}), true); g.drive(); EXPECT("Uro and a land", int(g.b.players[0].battlefield.size()), 2); EXPECT("life", g.life(0), 23); EXPECT("hand", g.hand(0), 3); }
    { NEW("Norman Osborn connives"); known(g, 0); hold(g, 0, {"Ponder", "Preordain", "Brainstorm"}); const int n = g.field(0, "Norman Osborn"); find_permanent(g.b, n)->summoning_sick = false;
      EXPECT("attacks", g.attack({n}), true); g.combat_done(); EXPECT("hand", g.hand(0), 3); EXPECT("graveyard", graves(g, 0), 1); EXPECT("a nonland card: a counter", g.counters(n, "+1/+1"), 1); }
    { NEW("Revealing Eye: one card for one"); known(g, 1); hold(g, 1, {"Ponder", "Preordain", "Brainstorm"}); const int e = g.field(0, "Concealing Curtains"); g.want = {pl(1)}; EXPECT("used", g.act(0, e, 1), true); g.drive();
      EXPECT("hand", g.hand(1), 3); EXPECT("graveyard", graves(g, 1), 1); }
    { NEW("Storm-Charged Slasher gives haste too"); const int s = g.field(0, "Reckless Stormseeker"), bear = g.field(0, "Grizzly Bear"); engine_detail::set_time_of_day(g.b, Battle::day_night::night);
      (void)s; g.want = {at(bear)}; g.to(turn_step::begin_combat); g.drive(); const auto* o = find_permanent(g.b, bear);
      EXPECT("power", g.power(bear), 4); EXPECT("trample", current_has_keyword(g.b, *o, keyword::trample), true); EXPECT("haste", current_has_keyword(g.b, *o, keyword::haste), true); }
    { NEW("Avatar Roku makes one Dragon"); int r = 0; for (const auto& c : all) if (c.card_name == "Avatar Roku") { put_on_battlefield(g.b, 0, c); r = g.b.players[0].battlefield.back().id; } const int before = int(g.b.players[0].battlefield.size()); EXPECT("used", g.act(0, r, 1), true); g.drive(); EXPECT("Dragons", int(g.b.players[0].battlefield.size()) - before, 1); }
}
PROBE_MAIN
