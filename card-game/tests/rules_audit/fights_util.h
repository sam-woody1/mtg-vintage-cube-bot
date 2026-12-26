#include "combo_util.h"
inline void toblocks(G& g) { g.drive(); g.to(turn_step::declare_blockers); }
inline bool blk(G& g, std::vector<block_choice> b) { toblocks(g); const bool ok = apply_game_action(g.b, {1 - g.b.active_player, block_action{b}}); g.drive(); return ok; }
inline void delir(G& g, int p) { for (const char* o : {"Lightning Bolt", "Ponder", "Sol Ring", "Forest"}) g.grave(p, o); }
inline bool attw(G& g, std::vector<int> a, std::vector<int> w) { g.to(turn_step::declare_attackers); return apply_game_action(g.b, {g.b.active_player, attack_action{a, w}}); }
inline void tostack(G& g, std::size_t k = 1) { for (int i = 0; i < 30 && g.b.priority.stack.size() < k; ++i) if (!g.tick()) break; }
inline int top(G& g) { return g.b.priority.stack.back().id; }
inline int hid(G& g, int p, const std::string& n) { for (auto& c : g.b.players[p].hand) if (c.source->card_name == n) return c.id; return 0; }
inline int gid(G& g, int p, const std::string& n) { for (auto& c : g.b.players[p].graveyard) if (c.source->card_name == n) return c.id; return 0; }
inline void turnto(G& g, int p) { g.b.active_player = p; engine_detail::grant_priority(g.b, p); }
inline void topname(G& g, int p) { auto& l = g.b.players[p].library; std::cout << "     top " << (l.empty() ? "-" : l.back().source->card_name) << "\n"; }
using engine_detail::transform_permanent;
