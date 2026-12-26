#include "fights_util.h"
#undef NEW
#define NEW(n) G g(deck, all); g.empty_hands(); std::cout << std::unitbuf << "-- " n "\n"
#define S(n, ...) try { NEW(n); __VA_ARGS__ } catch (const std::exception& e) { std::cout << "DIFF exception " << e.what() << "\n"; ++failed; }
inline void turn_of(G& g, int p) { g.b.active_player = p; engine_detail::grant_priority(g.b, p); }
inline void wv(G& g) { fld(g, 1, "Dauthi Voidwalker"); g.play(0, "Yawgmoth's Will"); g.drive(); }  // my Will + their Voidwalker: every card of mine asks
inline std::string pt(G& g, int id) { return alive(g, id) ? std::to_string(g.power(id)) + "/" + std::to_string(g.tough(id)) : "gone"; }
inline bool kw(G& g, int id, keyword k) { auto* o = find_permanent(g.b, id); return o && current_has_keyword(g.b, *o, k); }
inline bool ty(G& g, int id, card_type k) { auto* o = find_permanent(g.b, id); return o && current_has_type(g.b, *o, k); }
inline bool st(G& g, int id, const char* k) { auto* o = find_permanent(g.b, id); return o && current_has_subtype(g.b, *o, k); }
inline int hc(const G& g, int p, const std::string& n) { int k = 0; for (auto& c : g.b.players[p].hand) k += c.source->card_name == n; return k; }
inline bool sub(const game_action& a, const std::string& s) { return format_game_action(a).find(s) != std::string::npos; }
inline std::function<bool(const game_action&)> has(std::string s) { return [s](const game_action& a) { return sub(a, s); }; }
inline bool take_id(G& g, int p, const std::string& s, int id, bool m = true) { return take(g, p, s + std::to_string(id), m); }
inline int oncount(const G& g) { return int(g.b.priority.stack.size()); }
inline bool copyof(G& g, int p, const char* tn, const char* spell = "Phyrexian Metamorph") { g.prefer = copying(g, tn); const bool ok = g.play(p, spell); g.drive(); g.prefer = {}; return ok; }
inline int manif(G& g, int p, const std::string& n) { // p has Oculus; manifests n in the opponent's upkeep, then goes to p's next main phase
  fld(g, p, "Abhorrent Oculus"); lands(g, 1 - p, 6); lands(g, p, 5); turn_of(g, p); g.b.players[p].library.insert(g.b.players[p].library.end(), engine_detail::make_card_instance(g.b, p, g.get("Mountain"))); g.lib(p, n);
  g.prefer = [&g](const game_action& a) { auto* e = std::get_if<game_event_action>(&a.payload); return e && e->choice == 0; };
  nextturn(g, 1 - p); g.prefer = {}; if (alive(g, 1)) {} nextturn(g, p); for (auto& e : g.b.players[p].battlefield) if (e.manifested) { if (e.whole_card->card_name != n) std::cout << "  !! manifested " << e.whole_card->card_name << "\n"; return e.id; } throw std::runtime_error("no manifest"); }
inline bool lookh(const game_action& a) { auto* l = std::get_if<look_action>(&a.payload); return l && !l->choice.hand.empty(); }
inline int seen(const G& g, int viewer) { return int(known_hand_cards(g.b, viewer).size()); }
