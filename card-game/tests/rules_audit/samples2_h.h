#include "leftovers_util.h"
using namespace engine_detail;
using VS = std::vector<std::string>;
inline std::string nid(G& g, int id) { for (int p : {0, 1}) { for (auto& e : g.b.players[p].battlefield) if (e.id == id) return e.source->card_name; for (auto* z : {&g.b.players[p].hand, &g.b.players[p].graveyard, &g.b.players[p].library}) for (auto& c : *z) if (c.id == id) return c.source->card_name; } for (auto& c : g.b.exile) if (c.id == id) return c.source->card_name; return "?" + std::to_string(id); }
inline std::string tn(G& g, const target& t) { if (t.stack_id) { for (auto& e : g.b.priority.stack) if (e.id == t.stack_id) return "stack:" + e.source->card_name; return "stack?"; } if (t.graveyard_id) return "gy:" + nid(g, t.graveyard_id); if (t.exile_id) return "ex:" + nid(g, t.exile_id); if (t.permanent_id) return nid(g, t.permanent_id); if (t.permanent_index >= 0) return g.b.players[t.player_index].battlefield[t.permanent_index].source->card_name; return t.player_index < 0 ? "none" : "P" + std::to_string(t.player_index); }
inline std::string join(std::set<std::string> s) { std::string r; for (auto& x : s) r += (r.empty() ? "" : ",") + x; return r; }
// what the current decision offers, as names
inline std::string offer(G& g) {
  std::set<std::string> s; for (auto& a : legal_game_actions(g.b)) {
    if (auto* x = std::get_if<search_action>(&a.payload)) s.insert(x->object_id ? nid(g, *x->object_id) : "-");
    else if (auto* x = std::get_if<hand_choice_action>(&a.payload)) { std::string t; for (int i : x->object_ids) t += (t.empty() ? "" : "+") + nid(g, i); s.insert(t.empty() ? "-" : t); }
    else if (auto* x = std::get_if<permanent_choice_action>(&a.payload)) { std::string t; for (int i : x->object_ids) t += (t.empty() ? "" : "+") + nid(g, i); s.insert(t.empty() ? "-" : t); }
    else if (auto* x = std::get_if<trigger_action>(&a.payload)) { std::string t = "t" + std::to_string(x->pending_index) + ":"; for (auto& i : x->targets) t += tn(g, i) + ";"; s.insert(t); }
    else s.insert(format_game_action(a)); }
  return join(s); }
inline bool offers(G& g, const std::string& n) { const auto o = "," + offer(g) + ","; return o.find("," + n + ",") != std::string::npos; }
inline bool toffers(G& g, const std::string& n) { for (auto& a : legal_game_actions(g.b)) if (auto* x = std::get_if<trigger_action>(&a.payload)) for (auto& t : x->targets) if (tn(g, t) == n) return true; return false; }
inline bool upk(G& g, decision_kind k) { for (int i = 0; i < 200; ++i) { if (current_decision(g.b).kind == k) return true; if (!g.tick()) return false; } return false; }
inline bool pickn(G& g, const std::string& n) { for (auto& a : legal_game_actions(g.b)) { bool ok = false; if (auto* x = std::get_if<search_action>(&a.payload)) ok = x->object_id && nid(g, *x->object_id) == n; else if (auto* x = std::get_if<hand_choice_action>(&a.payload)) { std::multiset<std::string> m; for (int i : x->object_ids) m.insert(nid(g, i)); std::string t; for (auto& e : m) t += (t.empty() ? "" : "+") + e; ok = t == n; } if (ok) return apply_game_action(g.b, a); } std::cout << "  !! no pick " << n << " in " << offer(g) << "\n"; return false; }
inline bool trig(G& g, std::vector<target> ts, std::size_t src_hint = 0) { (void)src_hint; for (auto& a : legal_game_actions(g.b)) if (auto* x = std::get_if<trigger_action>(&a.payload)) if (x->targets.size() == ts.size()) { bool ok = true; for (std::size_t i = 0; i < ts.size(); ++i) ok = ok && g.same(x->targets[i], ts[i]); if (ok) return apply_game_action(g.b, a); } std::cout << "  !! no trigger targets in " << offer(g) << "\n"; return false; }
inline void ex(G& g, int p, int w, int u, int bl, int r, int gr, int c) { g.b.players[p].mana = pool_of(w, u, bl, r, gr, c); }
inline void prio(G& g, int p) { if (priority_player(g.b) == 1 - p) pass_priority(g.b, 1 - p); }
inline bool castx(G& g, int p, int id, std::vector<target> t = {}, cost_choice c = {}) { prio(g, p); return apply_game_action(g.b, {p, play_action{id, t, c}}); }   // pays from the pool as it is
inline bool canx(G& g, int p, int id, std::vector<target> t = {}, cost_choice c = {}) { return is_legal_game_action(g.b, {p, play_action{id, t, c}}); }
inline bool actx(G& g, int p, int src, int i, std::vector<target> t = {}, activation_payment y = {}) { prio(g, p); return apply_game_action(g.b, {p, activate_action{src, i, t, y}}); }
inline bool canact(G& g, int p, int src, int i, std::vector<target> t = {}, activation_payment y = {}) { return is_legal_game_action(g.b, {p, activate_action{src, i, t, y}}); }
inline bool listed(G& g, int p, int id) { for (auto& a : legal_game_actions(g.b)) { if (a.player != p) continue; if (auto* x = std::get_if<play_action>(&a.payload)) if (x->object_id == id) return true; if (auto* x = std::get_if<activate_action>(&a.payload)) if (x->object_id == id) return true; if (auto* x = std::get_if<permitted_cast_action>(&a.payload)) if (x->object_id == id) return true; if (auto* x = std::get_if<graveyard_cast_action>(&a.payload)) if (x->object_id == id) return true; if (auto* x = std::get_if<mana_action>(&a.payload)) if (x->object_id == id) return true; } return false; }
inline std::string acts(G& g, int id) { std::string s; for (auto& a : legal_game_actions(g.b)) { const auto f = format_game_action(a); if ((" " + f + " ").find(" " + std::to_string(id) + " ") != std::string::npos) s += "\n       > " + f; } return s; }
// mana a permanent can make right now: letters
inline std::string mk(G& g, int id) { std::set<std::string> s; for (auto& a : legal_game_actions(g.b)) if (auto* x = std::get_if<mana_action>(&a.payload)) if (x->object_id == id) { Battle c = g.b; const auto o = c.players[a.player].mana; if (!apply_game_action(c, a)) continue; const auto& n = c.players[a.player].mana; std::string t; auto k = [&](int d, char ch) { for (int i = 0; i < d; ++i) t += ch; }; k(n.white - o.white, 'W'); k(n.blue - o.blue, 'U'); k(n.black - o.black, 'B'); k(n.red - o.red, 'R'); k(n.green - o.green, 'G'); k(n.colorless - o.colorless, 'C'); for (auto& r : c.players[a.player].restricted_mana) { (void)r; t += "*"; } s.insert(t); } return join(s); }
inline bool makes(G& g, int id, const std::string& t) { return ("," + mk(g, id) + ",").find("," + t + ",") != std::string::npos; }
inline bool tapfor(G& g, int p, int id, const std::string& t) { prio(g, p); for (auto& a : legal_game_actions(g.b)) if (auto* x = std::get_if<mana_action>(&a.payload)) if (x->object_id == id) { Battle save = g.b; const auto o = g.b.players[p].mana; if (!apply_game_action(g.b, a)) continue; const auto& n = g.b.players[p].mana; std::string s; auto k = [&](int d, char ch) { for (int i = 0; i < d; ++i) s += ch; }; k(n.white - o.white, 'W'); k(n.blue - o.blue, 'U'); k(n.black - o.black, 'B'); k(n.red - o.red, 'R'); k(n.green - o.green, 'G'); k(n.colorless - o.colorless, 'C'); if (s == t) return true; g.b = save; } std::cout << "  !! can't make " << t << "\n"; return false; }
inline int tm(G& g, int p) { return g.b.players[p].mana.total(); }
inline int exn(const G& g, const std::string& n) { int k = 0; for (auto& c : g.b.exile) k += c.source->card_name == n; return k; }
inline int fromtop(const G& g, int p, const std::string& n) { auto& l = g.b.players[p].library; for (std::size_t i = 0; i < l.size(); ++i) if (l[l.size() - 1 - i].source->card_name == n) return int(i) + 1; return 0; }
inline int libn(const G& g, int p, const std::string& n) { int k = 0; for (auto& c : g.b.players[p].library) k += c.source->card_name == n; return k; }
inline cost_choice opt(int o) { cost_choice c; c.option = o; return c; }
inline cost_choice xx(int x) { cost_choice c; c.x = x; return c; }
inline cost_choice md(std::vector<int> m) { cost_choice c; c.modes = m; return c; }
inline cost_choice pitch(int id, int o = 1) { cost_choice c; c.option = o; c.pitch_ids = {id}; return c; }
inline bool tap(G& g, int id) { return ob(g, id).tapped; }
inline void fill(G& g, int p, int k, const char* n = "Forest") { for (int i = 0; i < k; ++i) inh(g, p, n); }
inline bool paylife(G& g, bool on) { g.prefer = [&g, on](const game_action& a) { if (auto* r = std::get_if<replacement_action>(&a.payload)) { auto v = zone_choice_for(g.b, a.player); return v && v->kind == zone_choice_kind::pay_life && (r->choice != 0) == on; } return false; }; return on; }
inline bool tapany(G& g, int p, int id) { prio(g, p); for (auto& a : legal_game_actions(g.b)) if (auto* x = std::get_if<mana_action>(&a.payload)) if (x->object_id == id) return apply_game_action(g.b, a); std::cout << "  !! can't tap\n"; return false; }
inline void abl(G& g, int p, int id) { mana(g, p); prio(g, p); std::set<int> s; for (auto& a : legal_game_actions(g.b)) if (auto* x = std::get_if<activate_action>(&a.payload)) if (x->object_id == id) s.insert(x->ability_index); std::cout << "     abilities of " << nid(g, id) << ":"; for (int i : s) std::cout << " " << i; std::cout << "\n"; }
// entry_choice options are 0-based
inline std::function<bool(const game_action&)> entry(G& g, std::string name, bool life = false) { return [&g, name, life](const game_action& a) { if (auto* r = std::get_if<replacement_action>(&a.payload)) { auto v = zone_choice_for(g.b, a.player); if (!v) return false; if (v->kind == zone_choice_kind::pay_life) return (r->choice != 0) == life; if (v->kind == zone_choice_kind::entry_choice) return v->options[r->choice].source_name == name; } return false; }; }
inline void fixp(G& g) { if (g.b.priority.stack.empty()) grant_priority(g.b, g.b.active_player); }
// passes/chooses until the stack has at most k items and somebody has priority
inline void down(G& g, int k) { for (int i = 0; i < 80 && (oncount(g) > k || !g.b.priority.pending.empty() || current_decision(g.b).kind != decision_kind::priority); ++i) if (!g.tick()) break; }
