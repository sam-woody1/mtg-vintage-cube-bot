#include "leaving_h.h"
static std::string kh(G& g, int viewer) { std::multiset<std::string> s; for (int id : known_hand_cards(g.b, viewer)) s.insert(nid(g, id)); std::string r; for (auto& x : s) r += x + ","; return r; }
static std::string kl(G& g, int viewer, int owner) { std::string r; for (int id : known_library_cards(g.b, viewer, owner)) r += nid(g, id) + ","; return r; }
static std::function<bool(const game_action&)> put(G& g, std::set<std::string> want) { return [&g, want](const game_action& a) { auto* h = std::get_if<hand_choice_action>(&a.payload); if (!h || h->object_ids.size() != want.size()) return false; std::set<std::string> s; for (int i : h->object_ids) s.insert(nid(g, i)); return s == want; }; }
static int look(G& g, int viewer) { int k = 0; for (auto& c : g.b.exile) if (c.face_down) k += may_look_at_exiled(g.b, viewer, c); return k; }
void run(D deck, D all) {
  std::string said[3];
  for (int w = 0; w < 3; ++w) S("Probe my hand, then I Brainstorm: which two went back is hidden", std::cout << " world " << w << "\n"; lands(g, 0, 3); g.lib(1, "Ponder"); g.lib(1, "Preordain"); g.lib(1, "Opt"[0] == 'x' ? "" : "Sol Ring"); inh(g, 1, "Counterspell"); inh(g, 1, "Lightning Bolt"); g.play(0, "Gitaxian Probe", {pl(1)}); g.drive(); EXPECT("probe", kh(g, 0), "Counterspell,Lightning Bolt,"); g.prefer = put(g, w == 0 ? std::set<std::string>{"Counterspell", "Lightning Bolt"} : w == 1 ? std::set<std::string>{"Ponder", "Preordain"} : std::set<std::string>{"Counterspell", "Ponder"}); EXPECT("bs", g.play(1, "Brainstorm"), true); g.drive(); said[w] = kh(g, 0); std::cout << "   P0 is told: " << said[w] << " library " << kl(g, 0, 1) << "\n";)
  EXPECT("Brainstorm worlds look alike to the opponent", said[0] == said[1] && said[1] == said[2], true);
  for (int choice = 0; choice < 3; ++choice) S("An unseen return preserves the same evidence for every choice",
      const int swamp = inh(g, 1, "Swamp"), first = inh(g, 1, "Island"), second = inh(g, 1, "Island");
      reveal_hand(g.b, 0, 1);
      const int other = inh(g, 1, "Sol Ring");
      const int returned[] = {swamp, first, other};
      move_card(g.b, returned[choice], {zone::library});
      const auto view = view_for(g.b, 0).players[1];
      const VS names = {"Island", "Island", "Swamp"};
      EXPECT("previous copies, sorted", view.previous_hand_names == names, true);
      EXPECT("at least two remain", view.previous_hand_min_remaining, 2);
      EXPECT("uncertain copies have no hand objects", view.hand.empty(), true);
      EXPECT("only the viewer gets this memory", view_for(g.b, 1).players[1].previous_hand_names.empty(), true);
      move_card(g.b, second, {zone::library});
      EXPECT("another hidden return", view_for(g.b, 0).players[1].previous_hand_min_remaining, 1);
      reveal_hand(g.b, 0, 1);
      const auto refreshed = view_for(g.b, 0).players[1];
      EXPECT("a full reveal replaces previous evidence", refreshed.previous_hand_names.empty(), true);
      EXPECT("current hand is known again", int(refreshed.hand.size()), 2);
  )
  for (int copy = 0; copy < 2; ++copy) S("Foretelling a seen or unseen copy gives the same information",
      const int seen_card = inh(g, 0, "Delayed Blast Fireball");
      inh(g, 0, "Island");
      reveal_hand(g.b, 1, 0);
      const int unseen_card = inh(g, 0, "Delayed Blast Fireball");
      turn_of(g, 0);
      g.b.players[0].mana = lots();
      EXPECT("foretell", apply_game_action(g.b, {0, plot_action{copy ? seen_card : unseen_card}}), true);
      const auto view = view_for(g.b, 1);
      const VS names = {"Delayed Blast Fireball", "Island"};
      EXPECT("face down in exile", !view.exile.empty() && view.exile.back().name.empty(), true);
      EXPECT("no confirmed object", view.players[0].hand.empty(), true);
      EXPECT("same remembered cards", view.players[0].previous_hand_names == names, true);
      EXPECT("one or more remain", view.players[0].previous_hand_min_remaining, 1);
  )
  S("Public departures and an empty hand",
      const int first = inh(g, 1, "Island"), second = inh(g, 1, "Swamp");
      reveal_hand(g.b, 0, 1);
      const int other = inh(g, 1, "Sol Ring");
      move_card(g.b, first, {zone::library});
      move_card(g.b, other, {zone::graveyard});
      EXPECT("a different name cannot reduce the bound", view_for(g.b, 0).players[1].previous_hand_min_remaining, 1);
      move_card(g.b, second, {zone::graveyard});
      EXPECT("empty hand clears earlier names", view_for(g.b, 0).players[1].previous_hand_names.empty(), true);
  )
  for (int w = 0; w < 2; ++w) S("the same with Jace, the Mind Sculptor 0", lands(g, 0, 3); for (auto n : {"Ponder", "Preordain", "Sol Ring"}) g.lib(1, n); inh(g, 1, "Counterspell"); inh(g, 1, "Lightning Bolt"); g.play(0, "Gitaxian Probe", {pl(1)}); g.drive(); const int j = wal(g, 1, "Jace, the Mind Sculptor", 3); turn_of(g, 1); g.b.step = turn_step::main1; g.prefer = put(g, w ? std::set<std::string>{"Ponder", "Preordain"} : std::set<std::string>{"Counterspell", "Lightning Bolt"}); bool ok = false; for (int i = 1; i < 5 && !ok; ++i) { G h = g; h.act(1, j, i); h.drive(); if (h.hand(1) == 3) ok = g.act(1, j, i); } EXPECT("act", ok, true); g.drive(); said[w] = kh(g, 0); std::cout << "   P0 is told: " << said[w] << "\n";)
  EXPECT("Jace worlds", said[0] == said[1], true);
  for (int w = 0; w < 2; ++w) S("a seen Island and an unseen one: which is played can't be told", const int a = inh(g, 1, "Island"); g.play(0, "Gitaxian Probe", {pl(1)}); g.drive(); const int c = inh(g, 1, "Island"); turn_of(g, 1); g.b.step = turn_step::main1; EXPECT("play", g.cast_id(1, w ? c : a), true); g.drive(); said[w] = kh(g, 0); std::cout << "   P0 is told: " << said[w] << "\n";)
  EXPECT("Island worlds", said[0] == said[1], true);
  S("Memory Jar: seen cards come back known", inh(g, 1, "Sol Ring"); inh(g, 1, "Griselbrand"); g.play(0, "Gitaxian Probe", {pl(1)}); g.drive(); lands(g, 0, 9); lands(g, 1, 9); const int j = fld(g, 0, "Memory Jar"); g.act(0, j, 1); g.drive(); g.to(turn_step::end); g.drive(); EXPECT("back", g.hand(1), 2); EXPECT("known", kh(g, 0), "Griselbrand,Sol Ring,");)
  S("Bolas's Citadel leaves: I have seen my top card", lands(g, 0, 3); g.lib(0, "Griselbrand"); const int c = fld(g, 0, "Bolas's Citadel"); engine_detail::grant_priority(g.b, 0); EXPECT("with", kl(g, 0, 0), "Griselbrand,"); gone(g, c); EXPECT("gone", alive(g, c), false); EXPECT("after", kl(g, 0, 0), "Griselbrand,");)
  S("Citadel, then Memory Lapse on top", lands(g, 0, 3); g.lib(0, "Griselbrand"); fld(g, 0, "Bolas's Citadel"); const int x = inh(g, 0, "Sol Ring"); g.cast_id(0, x); EXPECT("lapse", g.play(1, "Memory Lapse", {onstack(top(g))}), true); g.drive(); EXPECT("both", kl(g, 0, 0), "Sol Ring,Griselbrand,");)
  S("Headliner Scarlett's face-down card, next turn (406.3)", fld(g, 0, "Headliner Scarlett"); lands(g, 0, 6); lands(g, 1, 6); g.b.step = turn_step::main1; nextturn(g, 0); EXPECT("this turn", look(g, 0), 1); EXPECT("not them", look(g, 1), 0); nextturn(g, 1); EXPECT("once allowed, still allowed", look(g, 0), 1); EXPECT("not them", look(g, 1), 0);)
  S("Shelldock Isle leaves: I may still look at its card (406.3)", lands(g, 0, 6); g.play(0, "Shelldock Isle"); g.drive(); EXPECT("hid", look(g, 0), 1); gone(g, fst(g, 0, "Shelldock Isle"), zone::graveyard); EXPECT("after", look(g, 0), 1); EXPECT("not them", look(g, 1), 0);)
  S("Endurance with one card: its place is no secret", g.grave(1, "Lightning Bolt"); g.want = {pl(1)}; g.play(0, "Endurance"); g.drive(); EXPECT("gy", int(g.b.players[1].graveyard.size()), 0); EXPECT("me", kl(g, 0, 1), "Lightning Bolt,"); EXPECT("owner", kl(g, 1, 1), "Lightning Bolt,");)
  S("Tamiyo with a manifested permanent: what may be named", const int t = wal(g, 0, "Tamiyo, Collector of Tales", 5); const int m = fld(g, 0, "Grizzly Bear"); (void)m; g.lib(0, "Sol Ring"); const int id = *move_card(g.b, g.b.players[0].library.back().id, [] { zone_destination d{zone::battlefield, 0}; d.face_down = true; return d; }()); (void)id; lands(g, 0, 6); turn_of(g, 0); g.b.step = turn_step::main1; EXPECT("act", g.act(0, t, 1), true); upk(g, decision_kind::game_event); bool face = false; if (auto v = event_choice_for(g.b, 0)) for (auto& o : v->options) { std::cout << "    " << o.description << "\n"; face |= o.description.find("Face-down") != std::string::npos; } EXPECT("no such card name", face, false);)
}
PROBE_MAIN
