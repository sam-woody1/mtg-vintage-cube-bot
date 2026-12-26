#include "combo_util.h"
#undef NEW
#define NEW(n) G g(deck, all); g.empty_hands(); std::cout << std::unitbuf << "-- " n "\n"
#define IN(n) try { NEW(n)
#define OUT } catch (const std::exception& e) { std::cout << "DIFF exception " << e.what() << "\n"; }
inline bool kw(G& g, int id, keyword k) { auto* o = find_permanent(g.b, id); return o && current_has_keyword(g.b, *o, k); }
inline bool ty(G& g, int id, card_type k) { auto* o = find_permanent(g.b, id); return o && current_has_type(g.b, *o, k); }
inline bool st(G& g, int id, const char* k) { auto* o = find_permanent(g.b, id); return o && current_has_subtype(g.b, *o, k); }
inline std::string pt(G& g, int id) { return alive(g, id) ? std::to_string(g.power(id)) + "/" + std::to_string(g.tough(id)) : "gone"; }
inline void turn_of(G& g, int p) { g.b.active_player = p; engine_detail::grant_priority(g.b, p); }
inline int oko(G& g, int p, int x) { const int o = wal(g, p, "Oko, Thief of Crowns", 4); const bool ok = g.act(p, o, 2, {at(x)}); g.drive(); if (!ok) std::cout << "  !! oko refused\n"; return o; }
inline bool copyof(G& g, int p, const char* target_name, const char* spell = "Phyrexian Metamorph") { g.prefer = copying(g, target_name); const bool ok = g.play(p, spell); g.drive(); g.prefer = {}; return ok; }
inline int top(G& g) { return g.b.priority.stack.empty() ? 0 : g.b.priority.stack.back().id; }
inline bool tide(G& g, int p) { g.want = {onstack(top(g))}; const bool ok = g.play(p, "Tishana's Tidebinder"); g.drive(); return ok; }
inline void cleanup(G& g) { for (int p : {0, 1}) lands(g, p, 4); const int t = g.b.turn_number; for (int i = 0; i < 300 && g.b.turn_number == t; ++i) if (!g.tick()) g.advance_one_plain(); }
inline void acts(G& g, int id) { list(g, " " + std::to_string(id)); }
