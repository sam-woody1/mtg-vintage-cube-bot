// Bugs found by playing the same situations in Forge, by reading the cards' official rulings, and by
// playing every pair of cards (see tools/forge_compare/README.md). One section per bug.
using D = const std::vector<card>&;
#define NEW(n) G g(deck, all); g.empty_hands(); std::cout << "-- " n "\n"
void run(D deck, D all) {
    const auto face = [&](const std::string& name) -> const card& {   // a card, a token or a back face
        return *std::find_if(all.begin(), all.end(), [&](const card& each) { return each.card_name == name; });
    };
    const auto field = [&](G& g, int player, const char* name) {
        return g.b.players[player].battlefield[put_on_battlefield(g.b, player, face(name))].id;
    };
    const auto count = [](const G& g, int player, const std::string& name) {
        const auto& all = g.b.players[player].battlefield;
        return std::count_if(all.begin(), all.end(), [&](const permanent& each) { return each.source->card_name == name; });
    };
    { NEW("\"up to X targets\" lists fewer than X too");
      field(g, 0, "Sol Ring");
      const int mine = g.b.players[0].hand[put_in_hand(g.b, 0, g.get("Pest Infestation"))].id;
      g.b.players[0].mana = pool_of(0, 0, 0, 0, 1, 6);
      std::set<std::pair<int, int>> ways;   // X, targets chosen
      for (const auto& action : legal_game_actions(g.b))
          if (const auto* cast = std::get_if<play_action>(&action.payload); cast && cast->object_id == mine)
              ways.insert({cast->choice.x, static_cast<int>(std::count_if(cast->targets.begin(), cast->targets.end(),
                                                                       [](const target& each) { return each.permanent_id != 0; }))});
      for (int x = 0; x <= 3; ++x) {
          EXPECT("no target", ways.count({x, 0}), std::size_t{1});
          EXPECT("the Sol Ring", ways.count({x, 1}), std::size_t{x > 0});
      } }
    { NEW("Wan Shi Tong sees itself put into a library (rule 603.10a)");
      const int owl = field(g, 0, "Wan Shi Tong, All-Knowing");
      engine_detail::move_card(g.b, owl, {zone::library});
      check_state_based_actions(g.b);
      engine_detail::grant_priority(g.b, 0);
      g.drive();
      EXPECT("two Spirits", count(g, 0, "Colorless Spirit"), 2); }
    { NEW("Wan Shi Tong put into a graveyard sees nothing");
      const int owl = field(g, 0, "Wan Shi Tong, All-Knowing");
      engine_detail::move_card(g.b, owl, {zone::graveyard});
      check_state_based_actions(g.b);
      engine_detail::grant_priority(g.b, 0);
      g.drive();
      EXPECT("no Spirits", count(g, 0, "Colorless Spirit"), 0); }
    const auto object = [](G& g, int id) -> permanent& { return *find_permanent(g.b, id); };
    const auto walker = [&](G& g, int player, const char* name, int loyalty) {
        const int id = field(g, player, name);
        object(g, id).counters["loyalty"] = loyalty;
        return id;
    };
    const auto first = [](const G& g, int player, const std::string& name) {
        for (const auto& each : g.b.players[player].battlefield) if (each.source->card_name == name) return each.id;
        return 0;
    };
    const auto exact = [](G& g, int player, int source, int index, std::vector<target> targets, mana_pool mana, int x = 0) {
        g.b.players[player].mana = mana;
        if (priority_player(g.b) == 1 - player) pass_priority(g.b, 1 - player);
        activation_payment payment;
        payment.choice.x = x;
        return apply_game_action(g.b, {player, activate_action{source, index, targets, payment}});
    };
    { NEW("escape may exile the cards its other costs discard or sacrifice (Underworld Breach)");
      field(g, 0, "Underworld Breach");
      const int shards = g.grave(0, "Bone Shards"), one = g.grave(0, "Forest"), two = g.grave(0, "Forest");
      const int bear = field(g, 1, "Grizzly Bear"), elf = field(g, 0, "Llanowar Elves");
      const int card = g.b.players[0].hand[put_in_hand(g.b, 0, g.get("Mountain"))].id;
      g.b.players[0].mana = lots();
      int listed = 0;
      for (const auto& action : legal_game_actions(g.b)) listed += std::holds_alternative<graveyard_cast_action>(action.payload);
      EXPECT("listed", listed > 0, true);
      for (const bool discard : {true, false}) {
          G h = g;
          graveyard_cast_action cast{shards, {at(bear)}};
          for (int option : {1, 2}) {
              cast.choice.additional_choice = option;
              cast.choice.sacrifice_ids.clear();
              cast.choice.discard_ids.clear();
              (discard ? cast.choice.discard_ids : cast.choice.sacrifice_ids) = {discard ? card : elf};
              cast.choice.exile_ids = {one, two, discard ? card : elf};
              if (is_legal_game_action(h.b, {0, cast})) break;
          }
          EXPECT("cast", apply_game_action(h.b, {0, cast}), true);
          EXPECT("the card that paid is exiled", h.in_exile(discard ? "Mountain" : "Llanowar Elves") != 0, true);
          EXPECT("nothing left in the graveyard", int(h.b.players[0].graveyard.size()), 0);
          h.drive();
          EXPECT("the Bear dies", find_permanent(h.b, bear) == nullptr, true);
      } }
    { NEW("\"create a token. When you do\" triggers once for each token (rule 603.12a)");
      const int ajani = walker(g, 0, "Ajani, Nacatl Avenger", 5);
      walker(g, 0, "Elspeth, Storm Slayer", 5);
      field(g, 0, "Goblin Rabblemaster");
      EXPECT("0", g.act(0, ajani, 2), true);
      g.want = {pl(1), pl(1)};
      g.drive();
      EXPECT("two Cats", count(g, 0, "White Cat Warrior") + count(g, 0, "Cat Warrior"), 2);
      EXPECT("twice the number of creatures", g.life(1), 20 - 2 * 3); }
    { NEW("a prepared permanent that becomes a copy of something else keeps its prepare spell (rule 723.3c)");
      const int artist = field(g, 0, "Emeritus of Conflict");
      engine_detail::become_prepared(object(g, artist));
      object(g, artist).uncopied = object(g, artist).source;
      object(g, artist).source = card_ref{g.get("Sol Ring")};
      object(g, artist).copied = true;
      g.b.players[0].mana = lots();
      bool listed = false;
      for (const auto& action : legal_game_actions(g.b)) listed |= std::holds_alternative<prepared_cast_action>(action.payload);
      EXPECT("listed", listed, true);
      EXPECT("cast", apply_game_action(g.b, {0, prepared_cast_action{artist, {pl(1)}}}), true);
      g.drive();
      EXPECT("Lightning Bolt", g.life(1), 17); }
    { NEW("an earthbent land comes back under your control (Badgermole Cub)");
      const int land = field(g, 0, "Blood Crypt");
      object(g, land).identity.owner = 1;
      g.want = {at(land)};
      EXPECT("cast", g.play(0, "Badgermole Cub"), true);
      g.drive();
      EXPECT("animated", g.power(land), 1);
      EXPECT("Bolt it", g.play(0, "Lightning Bolt", {at(land)}), true);
      g.drive();
      EXPECT("yours", count(g, 0, "Blood Crypt"), 1); }
    { NEW("a player who targets themself with Thoughtseize still shows their hand");
      put_in_hand(g.b, 0, g.get("Forest"));
      EXPECT("cast", g.play(0, "Thoughtseize", {pl(0)}), true);
      g.drive();
      EXPECT("the opponent saw the Forest", int(g.b.players[0].hand_seen_by_opponent.size()), 1); }
    { NEW("Flash: a reduced cost of {0} may be left unpaid");
      put_in_hand(g.b, 0, g.get("Phyrexian Revoker"));
      EXPECT("cast", g.play(0, "Flash"), true);
      g.pay = false;
      bool asked = false;
      for (int i = 0; i < 60; ++i) {
          asked |= current_decision(g.b).kind == decision_kind::mana_payment;
          if (!g.tick()) break;
      }
      EXPECT("asked", asked, true);
      EXPECT("sacrificed", g.in_grave(0, "Phyrexian Revoker"), 1); }
    { NEW("every token of a doubled copy becomes a creature (Ultron)");
      field(g, 0, "Ultron, Artificial Malevolence");
      walker(g, 0, "Elspeth, Storm Slayer", 5);
      EXPECT("cast", g.play(0, "Sol Ring"), true);
      g.pay = true;
      for (int i = 0; i < 60; ++i) { g.b.players[0].mana = lots(); if (!g.tick()) break; }
      int creatures = 0;
      for (const auto& each : g.b.players[0].battlefield)
          creatures += each.source->card_name == "Sol Ring" && g.power(each.id) == 2 && current_has_type(g.b, each, card_type::creature);
      EXPECT("three Sol Rings", count(g, 0, "Sol Ring"), 3);
      EXPECT("both tokens are 2/2 creatures", creatures, 2); }
    { NEW("an emblem is colorless, unlike its planeswalker (Chandra, Torch of Defiance)");
      const int chandra = walker(g, 0, "Chandra, Torch of Defiance", 7), mother = field(g, 1, "Mother of Runes"), demon = field(g, 1, "Griselbrand");
      EXPECT("emblem", g.act(0, chandra, 4), true);
      g.drive();
      g.prefer = [](const game_action& action) { const auto* color = std::get_if<color_action>(&action.payload); return color && color->color == color_bit(card_color::red); };
      EXPECT("protection", g.act(1, mother, 1, {at(demon)}), true);
      g.drive();
      EXPECT("from red", current_characteristics(g.b, object(g, demon)).protections.size(), std::size_t{1});
      g.want = {at(demon)};
      EXPECT("a spell", g.play(0, "Brainstorm"), true);
      g.drive();
      EXPECT("5 damage", object(g, demon).damage_marked, 5); }
    { NEW("no mana was spent on a copied converge spell (rule 707.10)");
      for (int i = 0; i < 12; ++i) g.lib(0, "Forest");
      field(g, 0, "Grizzly Bear");
      const int one = g.b.players[0].hand[put_in_hand(g.b, 0, g.get("Together as One"))].id;
      g.b.players[0].mana = pool_of(2, 1, 1, 1, 1, 0);
      EXPECT("cast", apply_game_action(g.b, {0, play_action{one, {pl(0), pl(1)}}}), true);
      const int before = g.hand(0);
      target on_stack;
      on_stack.stack_id = g.b.priority.stack.back().id;
      g.want = {on_stack};
      EXPECT("Lutri", g.play(0, "Lutri, the Spellchaser"), true);
      g.drive();
      EXPECT("only the original gains life", g.life(0), 25);
      EXPECT("and deals damage", g.life(1), 15);
      EXPECT("and draws", g.hand(0) - before, 5); }
    { NEW("\"untap up to three lands\" includes the opponent's, and none is a choice (Frantic Search)");
      const int mine = field(g, 0, "Forest"), theirs = field(g, 1, "Gaea's Cradle");
      object(g, mine).tapped = object(g, theirs).tapped = true;
      EXPECT("cast", g.play(0, "Frantic Search"), true);
      for (int i = 0; i < 60 && current_decision(g.b).kind != decision_kind::permanent_choice; ++i) if (!g.tick()) break;
      const auto view = permanent_choice_for(g.b, 0);
      EXPECT("asked", view.has_value(), true);
      if (view) {
          EXPECT("both lands", view->options.size(), std::size_t{2});
          EXPECT("or none", view->min, 0);
          EXPECT("the Cradle", choose_permanents(g.b, 0, view->request_id, {theirs}), true);
          EXPECT("untapped", object(g, theirs).tapped, false);
          EXPECT("the Forest isn't", object(g, mine).tapped, true);
      } }
    { NEW("\"until your next end step\" is over as that step begins (Inti)");
      temporary_cast_spec terms;
      g.b.exile.push_back(engine_detail::make_card_instance(g.b, 0, g.get("Lightning Bolt")));
      temporary_cast_permission permission;
      permission.player = 0;
      permission.object_id = g.b.exile.back().id;
      permission.terms.until_end_step_of = 0;
      permission.before_end_step = true;
      permission.turns_started = g.b.players[0].turns_started;
      g.b.cast_permissions.push_back(permission);
      (void)terms;
      g.to(turn_step::main2);
      EXPECT("in the second main phase", g.b.cast_permissions.size(), std::size_t{1});
      g.to(turn_step::end);
      EXPECT("not in the end step", g.b.cast_permissions.size(), std::size_t{0}); }
    { NEW("\"can't be blocked this turn\" isn't an ability that can be lost (Creeping Tar Pit)");
      const int pit = field(g, 0, "Creeping Tar Pit"), oko = walker(g, 0, "Oko, Thief of Crowns", 4), bear = field(g, 1, "Grizzly Bear");
      object(g, pit).summoning_sick = false;
      EXPECT("animate", g.act(0, pit, 1), true);
      g.drive();
      EXPECT("Elk", g.act(0, oko, 2, {at(pit)}), true);
      g.drive();
      EXPECT("attack", g.attack({pit}), true);
      g.to(turn_step::declare_blockers);
      EXPECT("no block", apply_game_action(g.b, {1, block_action{{{bear, pit}}}}), false); }
    { NEW("Oath of Druids targets the opponent (Leovold sees it)");
      field(g, 0, "Oath of Druids"); field(g, 1, "Leovold, Emissary of Trest"); field(g, 1, "Grizzly Bear");
      g.accept = true;
      const int before = g.hand(1);
      g.to(turn_step::end);
      for (int i = 0; i < 400 && !(g.b.active_player == 0 && g.b.step == turn_step::draw); ++i) if (!g.tick()) g.advance_one_plain();
      EXPECT("one card for the turn, one for Leovold", g.hand(1) - before, 2); }
    { NEW("proliferate: a chosen player gets one of every kind of counter they have (rule 701.34a)");
      for (const bool yes : {true, false}) {
          G h = g;
          const int bloom = field(h, 0, "Cankerbloom");
          h.b.players[0].poison = 5; h.b.players[0].energy = 2; h.b.players[1].poison = 1; h.b.players[1].energy = 1;
          h.accept = yes;
          EXPECT("activate", h.act(0, bloom, 3), true);
          h.drive();
          EXPECT("my poison", h.b.players[0].poison, yes ? 6 : 5); EXPECT("my energy", h.b.players[0].energy, yes ? 3 : 2);
          EXPECT("their poison", h.b.players[1].poison, yes ? 2 : 1); EXPECT("their energy", h.b.players[1].energy, yes ? 2 : 1);
      }
      const int bloom = field(g, 0, "Cankerbloom");
      g.b.players[0].energy = 2; g.b.players[1].poison = 1;
      EXPECT("activate", g.act(0, bloom, 3), true);
      g.drive();
      EXPECT("clear choices aren't asked", g.b.players[0].energy * 10 + g.b.players[1].poison, 32); }
    { NEW("Tamiyo stops a sacrifice an opponent's Goblin Welder asks for; the card still returns");
      walker(g, 1, "Tamiyo, Collector of Tales", 5);
      const int welder = field(g, 0, "Goblin Welder"), ring = field(g, 1, "Sol Ring"), jet = g.grave(1, "Mox Jet");
      object(g, welder).summoning_sick = false;
      EXPECT("weld", g.act(0, welder, 1, {at(ring), gy(jet)}), true);
      g.drive();
      EXPECT("Sol Ring stays", find_permanent(g.b, ring) != nullptr, true);
      EXPECT("Mox Jet returns", count(g, 1, "Mox Jet"), 1); }
    { NEW("a copy of Enduring Innocence returns as an enchantment and nothing else");
      field(g, 0, "Enduring Innocence");
      g.prefer = [](const game_action& action) {
          const auto* choice = std::get_if<replacement_action>(&action.payload);
          return choice && format_game_action(action) != "";
      };
      const int copy = field(g, 0, "Phyrexian Metamorph");
      object(g, copy).uncopied = object(g, copy).source;
      object(g, copy).source = card_ref{engine_detail::copiable_values(g.get("Enduring Innocence"), false)};
      object(g, copy).copied = true;
      EXPECT("Bolt it", g.play(0, "Lightning Bolt", {at(copy)}), true);
      g.prefer = [](const game_action& action) {   // not as a copy this time
          const auto* choice = std::get_if<optional_action>(&action.payload);
          return choice && !choice->accept;
      };
      g.drive();
      for (const auto& each : g.b.players[0].battlefield)
          if (each.source->card_name == "Phyrexian Metamorph")
              EXPECT("an enchantment only", current_characteristics(g.b, each).types == std::vector<card_type>{card_type::enchantment}, true); }
    { NEW("cost reductions cover the mana chosen for X");
      field(g, 0, "Zirda, the Dawnwaker");
      const int lamp = field(g, 0, "Candelabra of Tawnos");
      std::vector<target> lands;
      for (int i = 0; i < 3; ++i) { const int land = field(g, 0, "Forest"); object(g, land).tapped = true; lands.push_back(at(land)); }
      { G h = g; EXPECT("X = 3 for {1}", exact(h, 0, lamp, 1, lands, pool_of(0, 0, 0, 0, 0, 1), 3), true); }
      { G h = g; EXPECT("not for nothing", exact(h, 0, lamp, 1, {lands[0]}, {}, 1), false); }
      g.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 1);
      int most = 0;
      for (const auto& action : legal_game_actions(g.b))
          if (const auto* use = std::get_if<activate_action>(&action.payload); use && use->object_id == lamp) most = std::max(most, use->payment.choice.x);
      EXPECT("listed too", most, 3); }
    { NEW("Anointed Peacekeeper's controller sees the hand before naming a card, prepare spells too");
      put_in_hand(g.b, 1, g.get("Emeritus of Abundance"));
      EXPECT("cast", g.play(0, "Anointed Peacekeeper"), true);
      for (int i = 0; i < 20 && current_decision(g.b).kind != decision_kind::replacement; ++i) if (!g.tick()) break;
      EXPECT("the hand is known", known_hand_cards(g.b, 0).size(), std::size_t{1});
      const auto choice = zone_choice_for(g.b, 0);
      for (const char* name : {"Emeritus of Abundance", "Regrowth"})
          EXPECT(name, choice && std::any_of(choice->options.begin(), choice->options.end(),
                                             [&](const auto& each) { return each.source_name == name; }), true); }
    { NEW("Animate Dead and Necromancy attach to a creature that makes a choice as it enters");
      for (const char* aura : {"Animate Dead", "Necromancy"}) {
          G h = g;
          const int nemesis = h.grave(0, "True-Name Nemesis");
          const bool dead = std::string(aura) == "Animate Dead";
          h.want = {gy(nemesis)};
          h.prefer = [](const game_action& action) {   // protection from the opponent
              const auto* choice = std::get_if<replacement_action>(&action.payload);
              return choice && choice->choice == 1;
          };
          EXPECT("cast", h.play(0, aura, dead ? std::vector<target>{gy(nemesis)} : std::vector<target>{}), true);
          h.drive();
          const int creature = first(h, 0, "True-Name Nemesis"), attached = first(h, 0, aura);
          EXPECT("the creature is there", creature != 0, true);
          EXPECT("with the Aura on it", attached != 0 && object(h, attached).attached_to == creature, true);
          if (attached == 0) continue;
          engine_detail::move_card(h.b, attached, {zone::graveyard});
          check_state_based_actions(h.b);
          engine_detail::grant_priority(h.b, 0);
          h.drive();
          EXPECT("and leaves with it", first(h, 0, "True-Name Nemesis"), 0);
      } }
    { NEW("only the printed waterbend cost can be paid by tapping (Aang's Iceberg)");
      object(g, field(g, 0, "Anointed Peacekeeper")).chosen_name = "Aang's Iceberg";
      const int ice = field(g, 0, "Aang's Iceberg");
      std::vector<int> rings;
      for (int i = 0; i < 5; ++i) rings.push_back(field(g, 0, "Sol Ring"));
      for (int taps : {5, 3}) {
          activation_payment payment;
          payment.choice.tap_ids.assign(rings.begin(), rings.begin() + taps);
          g.b.players[0].mana = pool_of(0, 0, 0, 0, 0, 5 - taps);
          EXPECT("only three taps", apply_game_action(g.b, {0, activate_action{ice, 2, {}, payment}}), taps == 3);
      } }
    { NEW("\"another creature or an artifact\" can be the source itself if it is an artifact (Gut)");
      const int gut = field(g, 0, "Gut, True Soul Zealot");
      object(g, gut).summoning_sick = false;
      { G h = g; EXPECT("attack", h.attack({gut}), true); h.drive(); EXPECT("nothing to sacrifice", count(h, 0, "Black Skeleton"), 0); }
      card metal = g.get("Gut, True Soul Zealot");
      metal.types.push_back(card_type::artifact);
      object(g, gut).source = card_ref{metal};
      EXPECT("attack", g.attack({gut}), true);
      g.drive();
      EXPECT("Gut is sacrificed", find_permanent(g.b, gut) == nullptr, true); }
    { NEW("an Equipment that stops being one falls off (rule 704.5p)");
      const int clamp = field(g, 0, "Skullclamp"), bear = field(g, 0, "Grizzly Bear");
      EXPECT("equip", g.act(0, clamp, 1, {at(bear)}), true);
      g.drive();
      EXPECT("attached", object(g, clamp).attached_to, bear);
      object(g, clamp).source = card_ref{g.get("Sol Ring")};
      check_state_based_actions(g.b);
      EXPECT("a Sol Ring isn't", object(g, clamp).attached_to, 0); }
    { NEW("cards whose place in a library was seen are recorded for whoever saw them");
      const auto known = [&](const G& g, int viewer, int owner) { return int(known_library_cards(g.b, viewer, owner).size()); };
      { G h = g; const int bear = field(h, 1, "Grizzly Bear"); EXPECT("Oust", h.play(0, "Oust", {at(bear)}), true); h.drive();
        EXPECT("its owner", known(h, 1, 1), 1); EXPECT("the caster", known(h, 0, 1), 1); }
      { G h = g; h.lib(0, "Black Lotus"); h.lib(0, "Forest"); EXPECT("Vampiric Tutor", h.play(0, "Vampiric Tutor"), true); h.drive();
        EXPECT("the searcher", known(h, 0, 0), 1); EXPECT("not the opponent", known(h, 1, 0), 0); }
      { G h = g; h.lib(0, "Black Lotus"); h.lib(0, "Forest"); EXPECT("Mystical Tutor", h.play(0, "Enlightened Tutor"), true); h.drive();
        EXPECT("the searcher", known(h, 0, 0), 1); EXPECT("and the opponent", known(h, 1, 0), 1); }
      { G h = g; for (int i = 0; i < 5; ++i) h.lib(0, "Forest"); h.prefer = [](const game_action& action) { const auto* look = std::get_if<look_action>(&action.payload); return look && look->choice.hand.size() == 1; };
        EXPECT("Once Upon a Time", h.play(0, "Once Upon a Time"), true); h.drive();
        EXPECT("the revealed land", int(h.b.players[0].hand_seen_by_opponent.size()), 1); } }
    { NEW("a spell has left the hand or graveyard before its targets are chosen (rules 601.2a, 601.2c)");
      const auto listed = [](const G& g, int target_id) {
          for (const auto& action : legal_game_actions(g.b)) {
              const std::vector<target>* targets = nullptr;
              if (const auto* each = std::get_if<play_action>(&action.payload)) targets = &each->targets;
              if (const auto* each = std::get_if<graveyard_cast_action>(&action.payload)) targets = &each->targets;
              if (targets && !targets->empty() && targets->front().permanent_id == target_id) return true;
          }
          return false;
      };
      for (int others : {1, 2}) {   // Carnage Interpreter is 5/5 with one or fewer cards in hand
          G h = g;
          const int robot = field(h, 0, "Carnage Interpreter");
          for (int i = 0; i < others; ++i) put_in_hand(h.b, 0, h.get("Forest"));
          G listing = h;
          put_in_hand(listing.b, 0, listing.get("Exorcise"));
          listing.b.players[0].mana = lots();
          EXPECT("Exorcise is listed for it", listed(listing, robot), others == 1);
          EXPECT("Exorcise it", h.play(0, "Exorcise", {at(robot)}), others == 1);
      }
      for (bool another : {false, true}) {   // the sorcery being cast no longer counts for a Lhurgoyf
          G h = g;
          const int goyf = field(h, 1, "Barrowgoyf");
          for (const char* name : {"Forest", "Sol Ring", "Grizzly Bear"}) h.grave(1, name);
          if (another) h.grave(1, "Ponder");
          h.grave(0, "Exorcise");
          EXPECT("4 power with the sorcery", h.power(goyf), 4);
          h.b.players[0].graveyard_play_turn = h.b.turn_number;
          h.b.players[0].mana = lots();
          EXPECT("cast from the graveyard", listed(h, goyf), another);
      } }
}
PROBE_MAIN
#undef NEW
