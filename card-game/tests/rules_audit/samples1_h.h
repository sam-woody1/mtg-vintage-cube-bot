#include "leftovers_util.h"
using namespace engine_detail;
inline void pool(G& g, int p, int w, int u, int b, int r, int gr, int c) { g.b.players[p].mana = pool_of(w, u, b, r, gr, c); }
inline void prio(G& g, int p) { if (priority_player(g.b) == 1 - p) pass_priority(g.b, 1 - p); }
// cast with exactly the pool given
inline bool castx(G& g, int p, int id, std::vector<target> t = {}, cost_choice c = {}) { prio(g, p); return apply_game_action(g.b, {p, play_action{id, t, c}}); }
inline bool can(G& g, int p, int id, std::vector<target> t = {}, cost_choice c = {}) { G h = g; h.b.players[p].mana = lots(); prio(h, p); return is_legal_game_action(h.b, {p, play_action{id, t, c}}); }
inline bool canx(G& g, int p, int id, std::vector<target> t = {}, cost_choice c = {}) { G h = g; prio(h, p); return is_legal_game_action(h.b, {p, play_action{id, t, c}}); }
inline bool cana(G& g, int p, int id, int k, std::vector<target> t = {}, cost_choice c = {}, bool m = true) { G h = g; if (m) h.b.players[p].mana = lots(); prio(h, p); activation_payment q; q.choice = c; return is_legal_game_action(h.b, {p, activate_action{id, k, t, q}}); }
inline bool acta(G& g, int p, int id, int k, std::vector<target> t = {}, cost_choice c = {}, bool m = true) { if (m) g.b.players[p].mana = lots(); prio(g, p); activation_payment q; q.choice = c; return apply_game_action(g.b, {p, activate_action{id, k, t, q}}); }
inline bool canm(G& g, int p, int id, int k) { G h = g; prio(h, p); return is_legal_game_action(h.b, {p, mana_action{id, k}}); }
inline int inh1(G& g, int p, const std::string& n) { return hid(g, p, n); }
inline std::string topn(G& g, int p, int k = 0) { auto& l = g.b.players[p].library; return int(l.size()) > k ? l[l.size() - 1 - k].source->card_name : "-"; }
inline bool inlib(G& g, int p, const std::string& n) { for (auto& c : g.b.players[p].library) if (c.source->card_name == n) return true; return false; }
inline int libn(G& g, int p) { return int(g.b.players[p].library.size()); }
inline int gyn(G& g, int p) { return int(g.b.players[p].graveyard.size()); }
inline std::string cname(G& g, int id) { auto l = locate_card(g.b, id); return l ? definition_at(g.b, *l).card_name : "?"; }
// stop at the first decision of this kind (passing priority on the way)
inline bool until(G& g, decision_kind k) { for (int i = 0; i < 80; ++i) { if (current_decision(g.b).kind == k) return true; if (!g.tick()) return false; } return false; }
inline void look(G& g) { std::cout << "     decision " << int(current_decision(g.b).kind) << " by " << current_decision(g.b).player << "\n"; int k = 0; for (auto& a : legal_game_actions(g.b)) if (k++ < 25) std::cout << "       > " << format_game_action(a) << "\n"; }
// scry/surveil: bin everything
inline std::function<bool(const game_action&)> binall() { return [](const game_action& a) { auto* l = std::get_if<look_action>(&a.payload); return l && l->choice.top.empty() && !l->choice.graveyard.empty(); }; }
// a library search takes this card
inline std::function<bool(const game_action&)> finding(G& g, std::string n) { return [&g, n](const game_action& a) { auto* s = std::get_if<search_action>(&a.payload); return s && s->object_id && cname(g, *s->object_id) == n; }; }
inline bool offers(G& g, const std::string& n) { for (auto& a : legal_game_actions(g.b)) if (finding(g, n)(a)) return true; return false; }
// play a land from hand, paying life when asked or not; type: the basic land type chosen; bin: surveil to the graveyard
inline std::function<bool(const game_action&)> entry(G& g, bool pay, std::string type = "", bool bin = false) { return [&g, pay, type, bin](const game_action& a) { if (bin && binall()(a)) return true; auto* r = std::get_if<replacement_action>(&a.payload); if (!r) return false; auto v = zone_choice_for(g.b, a.player); if (!v) return false; if (v->life_cost) return r->choice == (pay ? 1 : 0); return !type.empty() && std::size_t(r->choice) < v->options.size() && v->options[r->choice].source_name == type; }; }
inline bool land(G& g, int p, const char* n, bool pay = true, std::string type = "", bool bin = false) { g.b.players[p].lands_played_this_turn = 0; const int id = inh(g, p, n); g.prefer = entry(g, pay, type, bin); const bool ok = castx(g, p, id); g.drive(); g.prefer = {}; return ok; }
inline std::function<bool(const game_action&)> col(card_color c) { return [c](const game_action& x) { auto* q = std::get_if<color_action>(&x.payload); return q && q->color == color_bit(c); }; }
inline void clr(G& g, int p) { g.b.players[p].hand.clear(); }
#define T(x) EXPECT(#x, bool(x), true)
#define F(x) EXPECT(#x, bool(x), false)
template <class Fn> cost_choice CC(Fn f) { cost_choice c; f(c); return c; }
#define CH(...) CC([&](cost_choice& c) { __VA_ARGS__; })
inline int tapped(G& g, int p, const std::string& n) { int k = 0; for (auto& e : g.b.players[p].battlefield) k += e.source->card_name == n && e.tapped; return k; }
inline bool on(G& g, int p, const std::string& n) { return cnt(g, p, n) > 0; }
