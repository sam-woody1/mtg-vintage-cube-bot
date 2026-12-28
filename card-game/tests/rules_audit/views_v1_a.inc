#include <fstream>
#ifndef GAMES
#define GAMES 14
#endif
#ifndef SEED0
#define SEED0 1
#endif
#include "leaving_h.h"
// Random cube games. At every decision each card a player can't know is replaced, for both players: neither view may change.
static std::string text(const Battle& b, int a) { std::string o = format_player_view(view_for(b, a)); for (auto& x : legal_game_actions(b, a)) o += format_game_action(x) + "\n"; return o; }
void run(D deck, D all) {
  std::vector<card> cube; { std::set<std::string> n; for (auto& c : all) if (!c.is_face && !c.token && n.insert(c.card_name).second) cube.push_back(c); }
  (void)deck;
  // extra weight for the cards that deal with hidden things
  const std::set<std::string> hot{"Brainstorm","Show and Tell","Balance","Memory Jar","Timetwister","Doomsday","Shelldock Isle","Headliner Scarlett","Abhorrent Oculus","Tamiyo, Collector of Tales","Karn, Scion of Urza","Phyrexian Revoker","Anointed Peacekeeper","Deep-Cavern Bat","Bolas's Citadel","Jace, the Mind Sculptor","Goblin Welder","Dauthi Voidwalker","Elite Spellbinder","Tidehollow Sculler","Thoughtseize","Gitaxian Probe","Mishra's Bauble","Urza's Bauble","Oath of Druids","Sneak Attack","Fallen Shinobi","Kaito, Bane of Nightmares","Phyrexian Metamorph","Mox Diamond","Chrome Mox","Cloak and Dagger, Entwined"};
  std::vector<card> hots; for (auto& c : cube) if (hot.count(c.card_name)) hots.push_back(c);
  long steps = 0, checked = 0, diff = 0; std::map<std::string, int> kinds; 
  for (unsigned seed = SEED0; seed < SEED0 + GAMES; ++seed) {
    std::mt19937 r(seed); std::vector<card> d[2]; { std::vector<const card*> h, c; for (auto& x : hots) h.push_back(&x); for (auto& x : cube) if (!hot.count(x.card_name)) c.push_back(&x); for (auto* p : {&h, &c}) for (std::size_t i = p->size(); i > 1; --i) std::swap((*p)[i - 1], (*p)[r() % i]);   // one of each card, as in a cube
      for (auto& x : d) for (int i = 0; i < 28; ++i) { auto& from = i % 2 ? h : c; auto& pile = from.empty() ? c : from; x.push_back(*pile.back()); pile.pop_back(); }
      for (auto& x : d) for (auto& c : cube) if (c.card_name == "Island" || c.card_name == "Swamp") for (int i = 0; i < 4; ++i) x.push_back(c); }
    Battle b; start_battle(b, d[0], d[1], seed, seed % 2);
    try {
    for (int n = 0; n < 700 && b.step != turn_step::game_over; ++n) {
      const auto k = current_decision(b); ++steps;
      if (k.player >= 0) {
        if (k.kind == decision_kind::priority && r() % 2) b.players[k.player].mana = mana_pool{6, 6, 6, 6, 6, 6};
        for (int a = 0; a < 2; ++a) { const int o = 1 - a;

        // A move barred to end a loop depends on the whole position being the same, hidden cards too (endless_loops.h).
                if (!b.barred_results && (n % 2 == 0 || k.kind != decision_kind::priority)) {
          Battle c = b; ++checked; const auto kh = known_hand_cards(b, a); auto K = [](const std::vector<int>& v, int id) { return std::count(v.begin(), v.end(), id) > 0; };
          std::set<int> shown; if (auto v = hand_choice_for(b, a)) for (auto& e : v->cards) shown.insert(e.object_id); if (auto v = event_choice_for(b, a)) if (v->kind == event_choice_kind::exiled_card) for (auto& e : v->options) shown.insert(e.source_id); if (auto v = library_look_for(b, a)) for (auto& e : v->cards) shown.insert(e.object_id);
          auto rnd = [&] { return card_ref{cube[r() % cube.size()]}; };
          for (auto& e : c.players[o].hand) if (!K(kh, e.id) && !shown.count(e.id)) e.source = rnd();
          const auto lo = known_library_cards(b, a, o); for (auto& e : c.players[o].library) if (!K(lo, e.id) && !shown.count(e.id)) e.source = rnd();
          const auto la = known_library_cards(b, a, a); std::vector<int> mine; auto& L = c.players[a].library; if (!library_search_for(b, a)) { for (int i = 0; i < int(L.size()); ++i) if (!K(la, L[i].id) && !shown.count(L[i].id)) mine.push_back(i); for (int i = int(mine.size()) - 1; i > 0; --i) std::swap(L[mine[i]].source, L[mine[r() % (i + 1)]].source); }
          for (auto& e : c.exile) if (!may_look_at_exiled(b, a, e) && !e.remembered_by[a] && e.identity.owner != a) e.source = rnd();
          for (auto& e : c.players[o].battlefield) if (e.manifested) e.whole_card = rnd();
          c.players[o].library_seen_by[o].clear(); c.next_card_id += 7; auto x = text(b, a), y = text(c, a);
          if (x != y) { ++diff; if (++kinds[std::to_string(int(k.kind))] <= 4) { std::size_t i = 0; while (i < x.size() && i < y.size() && x[i] == y[i]) ++i; i = i > 80 ? i - 80 : 0; std::cout << "DIFF seed " << seed << " n " << n << " kind " << int(k.kind) << " step " << int(b.step) << " top " << (b.priority.stack.empty() ? "-" : b.priority.stack.back().source->card_name) << "\n  was " << x.substr(i, 260) << "\n  now " << y.substr(i, 260) << "\n"; } }
        } }
      }
      auto acts = legal_game_actions(b); if (acts.empty()) { std::cout << "no actions\n"; break; }
      std::size_t p = r() % acts.size(); if (std::holds_alternative<mulligan_action>(acts[p].payload)) p = 0; if (acts.size() > 1 && k.kind == decision_kind::priority && p == 0) p = r() % acts.size();
      if (!apply_game_action(b, acts[p])) { std::cout << "refused\n"; break; }
    } } catch (const std::exception& e) { std::cout << "exception " << e.what() << " seed " << seed << "\n"; }
  }
  S("Random games: replacing every card a player can't know changes nothing in their view", EXPECT("offers that changed", diff, 0L); EXPECT("decisions checked", checked > 300, true);)
}
PROBE_MAIN
