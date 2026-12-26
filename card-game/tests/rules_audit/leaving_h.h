#include "samples2_h.h"
inline bool T(G& g) { for (int i = 0; i < 60; ++i) { const auto d = current_decision(g.b); if (d.kind == decision_kind::priority && g.b.priority.pending.empty() && !g.b.priority.stack.empty() && g.b.priority.stack.back().kind != stack_entry_kind::spell) return true; if (!g.tick()) break; } std::cout << "  !! no trigger on the stack\n"; return false; }
inline void re(G& g) { check_state_based_actions(g.b); if (!pending_game_event(g.b) && g.b.step != turn_step::game_over) grant_priority(g.b, g.b.active_player); }
inline void gone(G& g, int id, zone z = zone::exile) { const auto r = move_card(g.b, id, {z}); (void)r; re(g); }
