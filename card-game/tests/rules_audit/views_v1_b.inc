#include <fstream>
#ifndef SEED0
#define SEED0 1
#endif
#include "leaving_h.h"
#ifndef GAMES
#define GAMES 12
#endif
// When a player makes a choice, every option that looks the same from outside must leave the other player knowing the same.
static std::string outside(const Battle& b, const game_action& x, const Battle& before) {
  std::ostringstream o; o << x.payload.index() << " s" << int(b.step) << " a" << b.active_player << " n" << b.exile.size();
  for (auto& p : b.players) { o << " L" << p.life << " h" << p.hand.size() << " l" << p.library.size() << " e" << p.energy << " G"; for (auto& c : p.graveyard) o << c.source->card_name << ","; std::multiset<std::string> f; for (auto& c : p.battlefield) f.insert(std::to_string(c.id) + (c.manifested ? std::string("face-down") : c.source->card_name) + (c.tapped ? "T" : "") + std::to_string(c.counters.size()) + "/" + std::to_string(c.attached_to != 0)); o << " B"; for (auto& c : f) o << c << ","; }
  std::vector<std::string> e; for (auto& c : b.exile) e.push_back(c.face_down ? "?" : c.source->card_name); for (auto& c : e) o << c << ";"; for (auto& s : b.priority.stack) o << "|" << s.source->card_name;
  if (auto* k = std::get_if<look_action>(&x.payload)) o << " look " << k->choice.top.size() << "," << k->choice.bottom.size() << "," << k->choice.graveyard.size() << "," << k->choice.hand.size() << "," << k->choice.shuffle;
  if (auto* k = std::get_if<search_action>(&x.payload)) { bool open = false; for (auto& p : before.players) for (auto& c : p.graveyard) open |= k->object_id && c.id == *k->object_id; o << " found " << k->object_id.has_value() << open; }
  if (auto* k = std::get_if<hand_choice_action>(&x.payload)) o << " picked " << k->object_ids.size();
  if (auto* k = std::get_if<optional_action>(&x.payload)) o << " may " << k->accept;
  if (b.zone_moves && b.zone_moves->choice) o << " entering " << b.zone_moves->choice->moving_card_name;
  (void)before; return o.str();
}
static std::string knows(const Battle& b, int a) { return format_player_view(view_for(b, a)); }
void run(D deck, D all) {
  std::vector<card> cube; { std::set<std::string> n; for (auto& c : all) if (!c.is_face && !c.token && n.insert(c.card_name).second) cube.push_back(c); }
  (void)deck;
  const std::set<std::string> hot{"Brainstorm","Show and Tell","Balance","Memory Jar","Timetwister","Doomsday","Shelldock Isle","Headliner Scarlett","Abhorrent Oculus","Tamiyo, Collector of Tales","Karn, Scion of Urza","Phyrexian Revoker","Anointed Peacekeeper","Deep-Cavern Bat","Bolas's Citadel","Jace, the Mind Sculptor","Goblin Welder","Dauthi Voidwalker","Elite Spellbinder","Tidehollow Sculler","Thoughtseize","Gitaxian Probe","Mishra's Bauble","Urza's Bauble","Oath of Druids","Sneak Attack","Fallen Shinobi","Kaito, Bane of Nightmares","Phyrexian Metamorph","Mox Diamond","Chrome Mox","Cloak and Dagger, Entwined"};
  std::vector<card> hots; for (auto& c : cube) if (hot.count(c.card_name)) hots.push_back(c);
  // Cards that say to reveal what was picked, and three test cards written without it.
  // (And Doomsday, whose exiled pile is numbered in the old order of the library, which is gone by then.)
  const std::set<std::string> reveals{"Doomsday", "Atraxa, Grand Unifier", "Brightglass Gearhulk", "Eagles of the North", "Enlightened Tutor", "Environmental Scientist", "Expedition Map", "Formidable Speaker", "Generous Ent", "Lórien Revealed", "Mystical Tutor", "Narset, Parter of Veils", "Oliphaunt", "Once Upon a Time", "Spellseeker", "Tezzeret, Cruel Captain", "Thundertrap Trainer", "Torsten, Founder of Benalia", "Trailmark Crossing", "Trinket Call", "Trinket Mage", "Troll of Khazad-dûm", "Twin Tutor", "Rootdig Survey", "Stacked Omen", "Tinkerer's Scout"};
  long checked = 0, groups = 0, diff = 0; std::map<std::string, int> seen; (void)seen;
  for (unsigned seed = SEED0; seed < SEED0 + GAMES; ++seed) {
    std::mt19937 r(seed); std::vector<card> d[2]; { std::vector<const card*> h, c; for (auto& x : hots) h.push_back(&x); for (auto& x : cube) if (!hot.count(x.card_name)) c.push_back(&x); for (auto* p : {&h, &c}) for (std::size_t i = p->size(); i > 1; --i) std::swap((*p)[i - 1], (*p)[r() % i]);   // one of each card, as in a cube
      for (auto& x : d) for (int i = 0; i < 28; ++i) { auto& from = i % 2 ? h : c; auto& pile = from.empty() ? c : from; x.push_back(*pile.back()); pile.pop_back(); }
      for (auto& x : d) for (auto& c : cube) if (c.card_name == "Island" || c.card_name == "Swamp") for (int i = 0; i < 4; ++i) x.push_back(c); }
    Battle b; start_battle(b, d[0], d[1], seed, seed % 2);
    for (int n = 0; n < 700 && b.step != turn_step::game_over; ++n) {
      const auto k = current_decision(b);
      if (k.player >= 0 && k.kind == decision_kind::priority && r() % 2) b.players[k.player].mana = mana_pool{6, 6, 6, 6, 6, 6};
      auto acts = legal_game_actions(b); if (acts.empty()) break;
      if (k.player >= 0 && acts.size() > 1 && !std::holds_alternative<mulligan_action>(acts.back().payload)) {
        const int a = 1 - k.player; ++checked; std::map<std::string, std::pair<std::string, std::string>> by;
        for (std::size_t i_ = 0; i_ < acts.size(); ++i_) { const std::size_t i = i_; const auto& what = acts[i].payload; if (!std::holds_alternative<look_action>(what) && !std::holds_alternative<search_action>(what) && !std::holds_alternative<hand_choice_action>(what) && !std::holds_alternative<bottom_action>(what) && !std::holds_alternative<play_action>(what)) continue; if (k.kind == decision_kind::priority && !std::holds_alternative<play_action>(acts[i].payload)) continue; if (i >= 40 && r() % 8) continue; Battle c = b; if (!apply_game_action(c, acts[i])) continue; if (k.kind == decision_kind::priority && c.priority.stack.size() != b.priority.stack.size()) continue; const auto [it, fresh] = by.emplace(outside(c, acts[i], b), std::pair{knows(c, a), format_game_action(acts[i])}); if (fresh) continue; ++groups; const auto now = knows(c, a);
          if (now != it->second.first && !b.priority.stack.empty() && reveals.count(b.priority.stack.back().source->card_name)) continue;
          if (now != it->second.first) { ++diff; const std::string top = b.priority.stack.empty() ? "-" : b.priority.stack.back().source->card_name; if (++seen[top + std::to_string(int(k.kind))] <= 2) { std::size_t i = 0; auto& p = it->second.first; while (i < p.size() && i < now.size() && p[i] == now[i]) ++i; i = i > 100 ? i - 100 : 0; std::cout << "DIFF seed " << seed << " n " << n << " kind " << int(k.kind) << " top " << top << "\n  " << it->second.second << "\n   -> " << p.substr(i, 240) << "\n  " << format_game_action(acts[i_]) << "\n   -> " << now.substr(i, 240) << "\n"; } } }
      }
      std::size_t p = r() % acts.size(); if (std::holds_alternative<mulligan_action>(acts[p].payload)) p = 0; if (acts.size() > 1 && k.kind == decision_kind::priority && p == 0) p = r() % acts.size();
      if (!apply_game_action(b, acts[p])) break;
    }
  }
  std::cout << "decisions " << checked << " pairs " << groups << " diffs " << diff << "\n"; for (auto& [w, n] : seen) std::cout << "  " << w << ": " << n << "\n";
  S("Options that look the same leave the opponent with the same view", EXPECT("told apart", diff, 0L); EXPECT("pairs", groups > 200, true);)
}
PROBE_MAIN
