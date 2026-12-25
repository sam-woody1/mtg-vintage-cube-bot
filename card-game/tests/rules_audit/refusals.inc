// Actions the rules don't allow: each is refused and leaves the game as it was.
using D = const std::vector<card>&;
#define NEW(n) G g(deck, all); g.empty_hands(); std::cout << "-- " n "\n"
#define REFUSED(what, expr) do { const auto before_ = snapshot(g.b); EXPECT(what, bool(expr), false); \
    if (snapshot(g.b) != before_) { ++failed; std::cout << "DIFF " << what << ": the refused action changed the game\n"; } } while (0)
std::string snapshot(const Battle& b) {
    std::ostringstream out;
    for (const auto& p : b.players) {
        out << p.life << ' ' << p.mana.total() << ' ' << p.library.size() << ' ' << p.graveyard.size() << '|';
        for (const auto& each : p.hand) out << each.id << ' ';
        for (const auto& each : p.battlefield)
            out << each.id << each.tapped << each.attacking << each.blocking_id << ' ' << each.counters.size() << ' ';
    }
    out << b.priority.stack.size() << ' ' << b.exile.size() << ' ' << static_cast<int>(b.step) << b.combat_declared << b.next_object_id;
    return out.str();
}
void run(D deck, D all) {
    const auto field = [](G& g, int player, const char* name) {
        const int index = put_on_battlefield(g.b, player, g.get(name));
        return g.b.players[player].battlefield[index].id;
    };
    const auto hand = [](G& g, int player, const char* name) {
        return g.b.players[player].hand[put_in_hand(g.b, player, g.get(name))].id;
    };
    const auto index_of = [](const G& g, int player, int id) {
        const auto& cards = g.b.players[player].battlefield;
        for (std::size_t i = 0; i < cards.size(); ++i) if (cards[i].id == id) return int(i);
        return -1;
    };
    const auto cast = [](G& g, int id, cost_choice choice, std::vector<target> targets = {}, std::optional<mana_pool> paid = {}) {
        return apply_game_action(g.b, {0, play_action{id, targets, choice, paid}});
    };
    { NEW("attacks");
      const int bear = field(g, 0, "Grizzly Bear"), ring = field(g, 0, "Sol Ring"), tapped = field(g, 0, "Grizzly Bear");
      find_permanent(g.b, tapped)->tapped = true;
      const int i = index_of(g, 0, bear), j = index_of(g, 0, ring);
      REFUSED("in the main phase", declare_attackers(g.b, {i}));
      g.to(turn_step::declare_attackers);
      REFUSED("a noncreature", declare_attackers(g.b, {j}));
      REFUSED("a tapped creature", declare_attackers(g.b, {index_of(g, 0, tapped)}));
      REFUSED("index -1", declare_attackers(g.b, {-1}));
      REFUSED("an index past the end", declare_attackers(g.b, {99}));
      REFUSED("the same creature twice", declare_attackers(g.b, {i, i}));
      EXPECT("the Bear", declare_attackers(g.b, {i}), true);
      REFUSED("a second declaration", declare_attackers(g.b, {}));
    }
    { NEW("blocks");
      const int first = field(g, 0, "Grizzly Bear"), home = field(g, 0, "Grizzly Bear");
      const int blocker = field(g, 1, "Grizzly Bear"), ring = field(g, 1, "Sol Ring"), tapped = field(g, 1, "Grizzly Bear");
      find_permanent(g.b, tapped)->tapped = true;
      EXPECT("attack", g.attack({first}), true);
      REFUSED("before the step", declare_blockers(g.b, {{index_of(g, 1, blocker), first}}));
      g.to(turn_step::declare_blockers);
      REFUSED("a noncreature", declare_blockers(g.b, {{index_of(g, 1, ring), first}}));
      REFUSED("a tapped creature", declare_blockers(g.b, {{index_of(g, 1, tapped), first}}));
      REFUSED("a creature that isn't attacking", declare_blockers(g.b, {{index_of(g, 1, blocker), home}}));
      REFUSED("an attacker that isn't there", declare_blockers(g.b, {{index_of(g, 1, blocker), 9999}}));
      REFUSED("index -1", declare_blockers(g.b, {{-1, first}}));
      REFUSED("an index past the end", declare_blockers(g.b, {{99, first}}));
      REFUSED("one creature twice", declare_blockers(g.b, {{index_of(g, 1, blocker), first}, {index_of(g, 1, blocker), first}}));
      EXPECT("the Bear", declare_blockers(g.b, {{index_of(g, 1, blocker), first}}), true);
      REFUSED("a second declaration", declare_blockers(g.b, {})); }
    { NEW("combat damage of a creature blocked by two");
      const int big = field(g, 0, "Vaultborn Tyrant");
      const int one = field(g, 1, "Grizzly Bear"), two = field(g, 1, "Grizzly Bear"), other = field(g, 1, "Grizzly Bear");
      EXPECT("attack", g.attack({big}), true);
      g.to(turn_step::declare_blockers);
      EXPECT("blocked", declare_blockers(g.b, {{index_of(g, 1, one), big}, {index_of(g, 1, two), big}}), true);
      g.to(turn_step::combat_damage);
      const auto pending = pending_combat_damage(g.b);
      EXPECT("a choice", int(pending.size()), 1);
      const int all_damage = pending.empty() ? 0 : pending[0].damage;
      const bool trample = !pending.empty() && pending[0].can_damage_defender;
      const auto assign = [&](int a, int c, int player, int second) {
          return assign_combat_damage(g.b, 0, {{big, {{one, a}, {second, c}}, player}});
      };
      REFUSED("too little", assign(2, 2, 0, two));
      REFUSED("too much", assign(all_damage, 2, 0, two));
      REFUSED("a negative amount", assign(all_damage + 2, -2, 0, two));
      REFUSED("a negative amount to the player", assign(all_damage, 2, -2, two));
      REFUSED("more than all to the player", assign(0, 0, all_damage + 1, two));
      REFUSED("a creature that isn't blocking", assign(2, all_damage - 2, 0, other));
      REFUSED("the player before the blockers have lethal damage", assign(1, 1, all_damage - 2, two));
      REFUSED("no assignment", assign_combat_damage(g.b, 0, {}));
      REFUSED("by the other player", assign_combat_damage(g.b, 1, {{big, {{one, 2}, {two, all_damage - 2}}, 0}}));
      if (!trample) REFUSED("the player without trample", assign(2, 2, all_damage - 4, two));
      EXPECT("a right one", assign(2, all_damage - 2, 0, two), true); }
    { NEW("activations");
      const int demon = field(g, 0, "Griselbrand"), theirs = field(g, 1, "Griselbrand");
      const std::vector<target> none;
      REFUSED("player -1", activate_ability(g.b, -1, demon, 1, none));
      REFUSED("player 2", activate_ability(g.b, 2, demon, 1, none));
      REFUSED("without priority", activate_ability(g.b, 1, theirs, 1, none));
      REFUSED("ability 0", activate_ability(g.b, 0, demon, 0, none));
      REFUSED("ability -1", activate_ability(g.b, 0, demon, -1, none));
      REFUSED("an ability it doesn't have", activate_ability(g.b, 0, demon, 7, none));
      REFUSED("an object that isn't there", activate_ability(g.b, 0, 9999, 1, none));
      REFUSED("the opponent's creature", activate_ability(g.b, 0, theirs, 1, none));
      EXPECT("his own", activate_ability(g.b, 0, demon, 1, none), true); }
    { NEW("crew");
      const int copter = field(g, 0, "Smuggler's Copter"), bear = field(g, 0, "Grizzly Bear"), tapped = field(g, 0, "Grizzly Bear"),
                ring = field(g, 0, "Sol Ring"), theirs = field(g, 1, "Grizzly Bear");
      find_permanent(g.b, tapped)->tapped = true;
      const auto crew = [&](std::vector<int> ids) {
          activation_payment p;
          p.choice.tap_ids = ids;
          for (int ability = 1; ability <= 3; ++ability)
              if (apply_game_action(g.b, {0, activate_action{copter, ability, {}, p}})) return true;
          return false;
      };
      REFUSED("nobody", crew({}));
      REFUSED("a noncreature", crew({ring}));
      REFUSED("a tapped creature", crew({tapped}));
      REFUSED("the opponent's creature", crew({theirs}));
      REFUSED("an object that isn't there", crew({9999}));
      REFUSED("the same creature twice", crew({bear, bear}));
      EXPECT("the Bear", crew({bear}), true); }
    { NEW("mana that isn't there");
      const int bolt = hand(g, 0, "Lightning Bolt"), ring = hand(g, 0, "Sol Ring");
      auto& mana = g.b.players[0].mana;
      mana = pool_of(1, 0, 0, 0, 0, 0);
      REFUSED("Bolt for white", cast(g, bolt, {}, {pl(1)}));
      REFUSED("Bolt for red that isn't in the pool", cast(g, bolt, {}, {pl(1)}, pool_of(0, 0, 0, 1, 0, 0)));
      for (const auto& other : {pool_of(0, 1, 0, 0, 0, 0), pool_of(0, 0, 1, 0, 0, 0), pool_of(0, 0, 0, 1, 0, 0),
                                pool_of(0, 0, 0, 0, 1, 0), pool_of(0, 0, 0, 0, 0, 1), pool_of(2, 0, 0, 0, 0, 0), pool_of(2, -1, 0, 0, 0, 0)})
          REFUSED("Sol Ring for mana that isn't in the pool", cast(g, ring, {}, {}, other));
      mana = pool_of(0, 1, 0, 0, 0, 0);
      REFUSED("Sol Ring for white that isn't in the pool", cast(g, ring, {}, {}, pool_of(1, 0, 0, 0, 0, 0)));
      EXPECT("Sol Ring for blue", cast(g, ring, {}, {}, pool_of(0, 1, 0, 0, 0, 0)), true); }
    { NEW("X, repeats and costs that a card doesn't have");
      const int bear = hand(g, 0, "Grizzly Bear"), ballista = hand(g, 0, "Walking Ballista"), dismember = hand(g, 0, "Dismember"),
                creature = field(g, 1, "Grizzly Bear");
      auto& p = g.b.players[0];
      p.mana = lots();
      cost_choice x; x.x = 2;
      REFUSED("X for a card without X", cast(g, bear, x));
      cost_choice minus; minus.x = -1;
      REFUSED("X = -1", cast(g, ballista, minus));
      cost_choice kicked; kicked.kicked = true;
      REFUSED("a kicker it doesn't have", cast(g, bear, kicked));
      cost_choice option; option.option = 1;
      REFUSED("an alternative cost it doesn't have", cast(g, bear, option));
      cost_choice replicate; replicate.replicate = 1;
      REFUSED("replicate it doesn't have", cast(g, bear, replicate));
      cost_choice adventure; adventure.adventure = true;
      REFUSED("an adventure it doesn't have", cast(g, bear, adventure));
      cost_choice back; back.back_face = true;
      REFUSED("a back face it doesn't have", cast(g, bear, back));
      cost_choice fodder; fodder.sacrifice_ids = {creature};
      REFUSED("a sacrifice it doesn't ask for", cast(g, bear, fodder));
      cost_choice delve; delve.delve_ids = {g.grave(0, "Forest")};
      REFUSED("delve it doesn't have", cast(g, bear, delve));
      cost_choice life; life.phyrexian_life = {true, true};
      p.life = 3;
      REFUSED("4 life with 3 left", cast(g, dismember, life, {at(creature)}));
      p.life = 4;
      cost_choice one; one.phyrexian_life = {true};
      REFUSED("one answer for two Phyrexian symbols", cast(g, dismember, one, {at(creature)}));
      cost_choice three; three.phyrexian_life = {true, true, true};
      REFUSED("three answers for two Phyrexian symbols", cast(g, dismember, three, {at(creature)}));
      p.mana = pool_of(0, 0, 0, 0, 0, 1);
      EXPECT("4 life with 4 left", cast(g, dismember, life, {at(creature)}), true); }
    { NEW("cards exiled or discarded to pay");
      const int force = hand(g, 0, "Force of Will"), blue = hand(g, 0, "Brainstorm"), red = hand(g, 0, "Lightning Bolt");
      EXPECT("something to counter", g.play(0, "Sol Ring"), true);
      const int spell = g.b.priority.stack.back().id;
      g.b.players[0].mana = {};
      const auto pitch = [&](std::vector<int> ids) {
          cost_choice choice; choice.option = 1; choice.pitch_ids = ids;
          return cast(g, force, choice, {onstack(spell)});
      };
      REFUSED("nothing", pitch({}));
      REFUSED("a red card", pitch({red}));
      REFUSED("itself", pitch({force}));
      REFUSED("a card that isn't there", pitch({9999}));
      REFUSED("two cards", pitch({blue, red}));
      EXPECT("a blue card", pitch({blue}), true);
      EXPECT("1 life", g.life(0), 19); }
    { NEW("delve: more than the generic cost, and one card twice");
      const int dig = hand(g, 0, "Dig Through Time");
      std::vector<int> graves;
      for (int i = 0; i < 8; ++i) graves.push_back(g.grave(0, "Forest"));
      const int theirs = g.grave(1, "Forest");
      g.b.players[0].mana = pool_of(0, 2, 0, 0, 0, 0);
      const auto delve = [&](std::vector<int> ids) { cost_choice choice; choice.delve_ids = ids; return cast(g, dig, choice); };
      REFUSED("eight cards for {6}", delve(graves));
      REFUSED("one card twice", delve({graves[0], graves[0], graves[1], graves[2], graves[3], graves[4]}));
      REFUSED("the opponent's card", delve({theirs, graves[0], graves[1], graves[2], graves[3], graves[4]}));
      REFUSED("five cards and no mana for the sixth", delve({graves[0], graves[1], graves[2], graves[3], graves[4]}));
      EXPECT("six cards", delve({graves[0], graves[1], graves[2], graves[3], graves[4], graves[5]}), true); }
    { NEW("targets");
      const int bolt = hand(g, 0, "Lightning Bolt"), bear = field(g, 1, "Grizzly Bear"), ring = field(g, 1, "Sol Ring"),
                dead = g.grave(1, "Grizzly Bear");
      g.b.players[0].mana = lots();
      REFUSED("no target", cast(g, bolt, {}));
      REFUSED("two targets", cast(g, bolt, {}, {at(bear), pl(1)}));
      REFUSED("an artifact", cast(g, bolt, {}, {at(ring)}));
      REFUSED("a card in a graveyard", cast(g, bolt, {}, {gy(dead)}));
      REFUSED("player 2", cast(g, bolt, {}, {pl(2)}));
      target both = pl(1); both.graveyard_id = dead;
      REFUSED("a player and a card at once", cast(g, bolt, {}, {both}));
      target mixed = pl(1); mixed.stack_id = 5;
      REFUSED("a player and a spell at once", cast(g, bolt, {}, {mixed}));
      target exile = pl(1); exile.exile_id = 5;
      REFUSED("a player and an exiled card at once", cast(g, bolt, {}, {exile}));
      target place; place.player_index = 1; place.permanent_index = 0;
      REFUSED("a battlefield position", cast(g, bolt, {}, {place}));
      EXPECT("the Bear", cast(g, bolt, {}, {at(bear)}), true); }
    { NEW("the wrong kind of action, player or request");
      field(g, 0, "Grizzly Bear");
      REFUSED("keep after the opening hand", apply_game_action(g.b, {0, keep_action{}}));
      REFUSED("mulligan after the opening hand", apply_game_action(g.b, {0, mulligan_action{}}));
      REFUSED("a pass by the player without priority", apply_game_action(g.b, {1, pass_action{}}));
      REFUSED("a discard", apply_game_action(g.b, {0, discard_action{{}}}));
      REFUSED("no blocks", apply_game_action(g.b, {1, block_action{}}));
      REFUSED("no attack in the main phase", apply_game_action(g.b, {0, attack_action{}}));
      REFUSED("a search", apply_game_action(g.b, {0, search_action{0, std::nullopt}}));
      EXPECT("Brainstorm", g.play(0, "Brainstorm") && pass_pair(g.b), true);
      const auto request = hand_choice_for(g.b, 0);
      EXPECT("a choice of cards", request.has_value(), true);
      const auto& cards = g.b.players[0].hand;
      if (request && cards.size() >= 3) {
          REFUSED("another request", choose_hand_cards(g.b, 0, request->request_id + 1, {cards[0].id, cards[1].id}));
          REFUSED("the other player", choose_hand_cards(g.b, 1, request->request_id, {cards[0].id, cards[1].id}));
          REFUSED("one card", choose_hand_cards(g.b, 0, request->request_id, {cards[0].id}));
          REFUSED("three cards", choose_hand_cards(g.b, 0, request->request_id, {cards[0].id, cards[1].id, cards[2].id}));
          REFUSED("one card twice", choose_hand_cards(g.b, 0, request->request_id, {cards[0].id, cards[0].id}));
          REFUSED("a card that isn't there", choose_hand_cards(g.b, 0, request->request_id, {cards[0].id, 9999}));
          REFUSED("a pass", apply_game_action(g.b, {0, pass_action{}}));
          EXPECT("two cards", choose_hand_cards(g.b, 0, request->request_id, {cards[0].id, cards[1].id}), true);
      } }
    { NEW("a search");
      const int wanted = g.lib(0, "Sol Ring"), dead = g.grave(0, "Sol Ring"), theirs = g.lib(1, "Sol Ring");
      EXPECT("Demonic Tutor", g.play(0, "Demonic Tutor") && pass_pair(g.b), true);
      const auto view = library_search_for(g.b, 0);
      EXPECT("a search", view.has_value(), true);
      if (view) {
          REFUSED("another request", choose_library_card(g.b, 0, view->request_id + 1, wanted));
          REFUSED("the other player", choose_library_card(g.b, 1, view->request_id, wanted));
          REFUSED("nothing", choose_library_card(g.b, 0, view->request_id, std::nullopt));
          REFUSED("a card in the graveyard", choose_library_card(g.b, 0, view->request_id, dead));
          REFUSED("the opponent's card", choose_library_card(g.b, 0, view->request_id, theirs));
          EXPECT("the Ring", choose_library_card(g.b, 0, view->request_id, wanted), true);
      } }
}
PROBE_MAIN
#undef NEW
#undef REFUSED
