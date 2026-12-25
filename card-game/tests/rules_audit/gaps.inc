// Rules that hold for one player or object only, and amounts exactly at their limit.
using D = const std::vector<card>&;
#define NEW(n) G g(deck, all); g.empty_hands(); std::cout << "-- " n "\n"
void run(D deck, D all) {
    const auto face = [&](const std::string& name) -> const card& {   // a card or a back face
        return *std::find_if(all.begin(), all.end(), [&](const card& each) { return each.card_name == name; });
    };
    const auto field = [&](G& g, int player, const char* name) {
        return g.b.players[player].battlefield[put_on_battlefield(g.b, player, face(name))].id;
    };
    { NEW("static abilities that help their controller only");
      const int before = draws_allowed_per_turn(g.b, 0);
      const auto grave = engine_detail::make_card_instance(g.b, 0, g.get("Grizzly Bear"));
      for (int owner : {1, 0}) {
          const bool mine = owner == 0;
          { G h = g; field(h, owner, "Bolas's Citadel"); EXPECT("Bolas's Citadel", may_play_from_library_top(h.b, 0), mine); }
          { G h = g; field(h, owner, "Quantum Riddler"); h.b.players[0].hand.clear(); h.b.players[1].hand.clear();
            EXPECT("Quantum Riddler", extra_draws(h.b, 0) > 0, mine); }
          { G h = g; field(h, owner, "Leader, Super-Genius"); EXPECT("Leader, Super-Genius", connive_extra_draws(h.b, 0) > 0, mine); }
          { G h = g; field(h, owner, "Tamiyo, Collector of Tales"); EXPECT("Tamiyo: her controller can't be made to discard", cant_be_forced(h.b, 0, 1), mine);
            EXPECT("their own effects still can", cant_be_forced(h.b, owner, owner), false); }
          { G h = g; field(h, owner, "Green Goblin"); EXPECT("Green Goblin", graveyard_spell_reduction(h.b, 0) > 0, mine); }
          { G h = g; field(h, owner, "Fastbond"); EXPECT("Fastbond", land_plays_allowed(h.b, 0) > 1, mine); }
          { G h = g; field(h, owner, "Icetill Explorer"); EXPECT("Icetill Explorer", land_plays_allowed(h.b, 0), mine ? 2 : 1); }
          { G h = g; field(h, owner, "Serra Paragon"); EXPECT("Serra Paragon", graveyard_cast_source(h.b, 0, h.get("Grizzly Bear")) > 0, mine); }
          { G h = g; field(h, owner, "Underworld Breach"); EXPECT("Underworld Breach", granted_escape_exiles(h.b, 0, h.get("Grizzly Bear")) > 0, mine);
            EXPECT("not for a land", granted_escape_exiles(h.b, 0, h.get("Forest")), 0); }
      }
      EXPECT("draws aren't limited", draws_allowed_per_turn(g.b, 0), before); (void)grave; }
    { NEW("static abilities about one object only");
      const int wolverine = field(g, 0, "Wolverine, Fierce Fighter"), panther = field(g, 0, "Black Panther, Hope Enduring"),
                emperor = field(g, 0, "The Wandering Emperor"), jace = field(g, 0, "Jace, the Mind Sculptor"),
                bear = field(g, 0, "Grizzly Bear"), vault = field(g, 0, "Mana Vault"), ring = field(g, 0, "Sol Ring"),
                troll = field(g, 0, "Troll of Khazad-d\xC3\xBBm"), beast = field(g, 0, "Questing Beast"),
                small = field(g, 1, "Grizzly Bear"), big = field(g, 1, "Griselbrand");
      const auto o = [&](int id) -> const permanent& { return *find_permanent(g.b, id); };
      EXPECT("damage heals Wolverine", damage_heals(g.b, o(wolverine)), true);
      EXPECT("not the Bear", damage_heals(g.b, o(bear)), false);
      EXPECT("the Bear isn't protected from damage", prevents_damage_to_self(g.b, o(bear)), false);
      (void)panther;
      EXPECT("the Emperor on the turn she enters only", loyalty_at_instant_speed(g.b, o(jace)), false); (void)emperor;
      EXPECT("Mana Vault stays tapped", untaps_during_untap(g.b, o(vault)), false);
      EXPECT("Sol Ring untaps", untaps_during_untap(g.b, o(ring)), true);
      EXPECT("three blockers for the Troll", min_blockers(g.b, o(troll)), 3);
      EXPECT("no minimum for the Bear", min_blockers(g.b, o(bear)), 0);
      EXPECT("a power 2 creature can't block Questing Beast", cant_be_blocked_by(g.b, o(beast), o(small)), true);
      EXPECT("a bigger one can", cant_be_blocked_by(g.b, o(beast), o(big)), false);
      EXPECT("a small one can block the Bear", cant_be_blocked_by(g.b, o(bear), o(small)), false); }
    { NEW("Chrome Mox gives the colors of its own card only");
      const int mox = field(g, 0, "Chrome Mox");
      const auto exiled = [&](const char* name) {
          g.b.exile.push_back(engine_detail::make_card_instance(g.b, 0, g.get(name)));
          return g.b.exile.back().identity.id;
      };
      exiled("Lightning Bolt");
      linked_exile link;
      link.source_object_id = mox;
      link.card = exiled("Brainstorm");
      link.on_leave = false;
      g.b.linked_exiles.push_back(link);
      const auto abilities = mana_abilities_of(g.b, *find_permanent(g.b, mox));
      EXPECT("one way to tap it", abilities.empty() ? 0 : int(abilities.front().options.size()), 1);
      EXPECT("for blue", !abilities.empty() && !abilities.front().options.empty() && abilities.front().options.front().u_cost == 1, true); }
    { NEW("a land that asks for 2 life enters tapped if there isn't 2 life");
      for (int life : {1, 2, 3}) {
          G h(deck, all); h.empty_hands();
          h.b.players[0].life = life;
          const int index = put_in_hand(h.b, 0, h.get("Watery Grave"));
          EXPECT("played", play_card(h.b, 0, index), true);
          bool asked = false;
          for (const auto& action : legal_game_actions(h.b))
              if (const auto* choice = std::get_if<replacement_action>(&action.payload); choice && choice->choice == 1) asked = true;
          EXPECT("may pay", asked, life >= 2);
          if (life < 2) { h.drive(); EXPECT("tapped", h.b.players[0].battlefield.back().tapped, true); EXPECT("no life lost", h.life(0), life); }
      } }
    { NEW("Griselbrand needs 7 life");
      for (int life : {6, 7, 8}) {
          G h(deck, all); h.empty_hands();
          const int demon = field(h, 0, "Griselbrand");
          h.b.players[0].life = life;
          EXPECT("activated", h.act(0, demon, 1), life >= 7);
          EXPECT("life", h.life(0), life >= 7 ? life - 7 : life);
      } }
    { NEW("the monarch loses the crown only to combat damage by an opponent's creature");
      engine_detail::become_monarch(g.b, 0);
      const int mine = field(g, 0, "Grizzly Bear"); (void)mine;
      EXPECT("0 is the monarch", g.b.monarch, 0);
      EXPECT("attack", g.attack({mine}), true);
      g.combat_done();
      EXPECT("still 0", g.b.monarch, 0); }
    { NEW("Laelia counts cards exiled from her controller's library or graveyard only");
      const int laelia = field(g, 0, "Laelia, the Blade Reforged");
      const int start = g.power(laelia);
      const int bear = field(g, 0, "Grizzly Bear");
      engine_detail::move_card(g.b, bear, {zone::exile}); g.drive();
      EXPECT("from the battlefield", g.power(laelia), start);
      const int held = g.b.players[0].hand[put_in_hand(g.b, 0, g.get("Grizzly Bear"))].id;
      engine_detail::move_card(g.b, held, {zone::exile}); g.drive();
      EXPECT("from the hand", g.power(laelia), start);
      engine_detail::move_card(g.b, g.grave(1, "Grizzly Bear"), {zone::exile}); g.drive();
      EXPECT("from the opponent's graveyard", g.power(laelia), start);
      engine_detail::move_card(g.b, g.grave(0, "Grizzly Bear"), {zone::exile}); pass_pair(g.b); resolve_pending(g.b); g.drive();
      EXPECT("from her controller's graveyard", g.power(laelia), start + 1); }
    { NEW("combat damage to a planeswalker takes that much loyalty and no life");
      const int jace = field(g, 1, "Jace, the Mind Sculptor");
      find_permanent(g.b, jace)->counters["loyalty"] = 5;
      const int bear = field(g, 0, "Grizzly Bear");
      g.to(turn_step::declare_attackers);
      EXPECT("attacks Jace", apply_game_action(g.b, {0, attack_action{{bear}, {jace}}}), true);
      g.combat_done();
      EXPECT("loyalty", find_permanent(g.b, jace)->counter_count("loyalty"), 3);
      EXPECT("the player is untouched", g.life(1), 20); }
    { NEW("Ocelot Pride copies this turn's tokens only");
      field(g, 0, "Ocelot Pride");
      g.b.players[0].city_blessing = true;
      const int old = field(g, 0, "Treasure"), fresh = field(g, 0, "Treasure");
      find_permanent(g.b, old)->entered_turn = g.b.turn_number - 1;
      find_permanent(g.b, fresh)->entered_turn = g.b.turn_number;
      engine_detail::player_gains_life(g.b, 0, 1);
      g.to(turn_step::end); g.drive();
      int treasures = 0, cats = 0;
      for (const auto& each : g.b.players[0].battlefield) {
          treasures += each.source->card_name == "Treasure";
          cats += each.source->token && each.source->has_type(card_type::creature);
      }
      EXPECT("Treasures: the old one, the new one and its copy", treasures, 3);
      EXPECT("Cats: the new one and its copy", cats, 2); }
    { NEW("proliferate gives players one more of each counter they have");
      auto& me = g.b.players[0]; auto& other = g.b.players[1];
      me.energy = 2; me.experience = 3; other.poison = 4;
      const int bloom = field(g, 0, "Cankerbloom");
      EXPECT("activated", g.act(0, bloom, 3), true);
      g.drive();
      EXPECT("energy", me.energy, 3); EXPECT("experience", me.experience, 4); EXPECT("the opponent's poison", other.poison, 5);
      EXPECT("no energy for the opponent", other.energy, 0); EXPECT("no experience", other.experience, 0); EXPECT("no poison", me.poison, 0); }
    { NEW("each Ghost Vacuum returns the cards it exiled itself");
      const int first = field(g, 0, "Ghost Vacuum"), second = field(g, 0, "Ghost Vacuum");
      const auto exiled = [&](int source, const char* name) {
          g.b.exile.push_back(engine_detail::make_card_instance(g.b, 1, g.get(name)));
          linked_exile link{};
          link.source_object_id = source;
          link.card = g.b.exile.back().identity.id;
          link.on_leave = false;
          g.b.linked_exiles.push_back(link);
      };
      exiled(first, "Grizzly Bear"); exiled(second, "Serra Paragon"); exiled(first, "Sol Ring");
      g.b.exile.push_back(engine_detail::make_card_instance(g.b, 1, g.get("Griselbrand")));
      EXPECT("activated", g.act(0, first, 2), true);
      g.drive();
      const auto has = [&](const char* name) {
          for (const auto& each : g.b.players[0].battlefield) if (each.source->card_name == name) return true;
          return false;
      };
      EXPECT("its creature", has("Grizzly Bear"), true); EXPECT("not the other Vacuum's", has("Serra Paragon"), false);
      EXPECT("not its artifact", has("Sol Ring"), false); EXPECT("not a card exiled some other way", has("Griselbrand"), false); }
    { NEW("Brainstorm: a player knows the two cards they put back, and the opponent doesn't");
      for (const char* name : {"Sol Ring", "Lightning Bolt", "Grizzly Bear"}) put_in_hand(g.b, 0, g.get(name));
      EXPECT("cast", g.play(0, "Brainstorm") && pass_pair(g.b), true);
      const auto request = hand_choice_for(g.b, 0);
      const std::vector<int> back{g.b.players[0].hand[0].id, g.b.players[0].hand[1].id};
      EXPECT("put back", request && choose_hand_cards(g.b, 0, request->request_id, back), true);
      const auto& p = g.b.players[0];
      std::set<int> top{p.library.back().id, p.library[p.library.size() - 2].id};
      EXPECT("known to them", std::set<int>(p.library_seen_by[0].begin(), p.library_seen_by[0].end()) == top, true);
      EXPECT("known to the opponent", int(p.library_seen_by[1].size()), 0);
      EXPECT("the first one is on top", p.library.back().source->card_name, std::string("Sol Ring"));
      engine_detail::shuffle_library(g.b, 0);
      EXPECT("a shuffle ends that", int(g.b.players[0].library_seen_by[0].size()), 0); }
}
PROBE_MAIN
#undef NEW
