// Helpers for the combination probes (combo_*.inc).
using D = const std::vector<card>&;
#define NEW(n) G g(deck, all); g.empty_hands(); std::cout << std::unitbuf << "-- " n "\n"
#define SAY(x) std::cout << "     " << #x << " = " << (x) << "\n"
inline const card& FACE(G& g, const std::string& name) { auto i = std::find_if(g.all.begin(), g.all.end(), [&](const card& e) { return e.card_name == name; }); if (i == g.all.end()) throw std::runtime_error("no " + name); return *i; }
inline int fld(G& g, int p, const char* n) { const int i = put_on_battlefield(g.b, p, FACE(g, n)); auto& e = g.b.players[p].battlefield[i]; e.summoning_sick = false; return e.id; }
inline permanent& ob(G& g, int id) { auto* o = find_permanent(g.b, id); if (!o) throw std::runtime_error("gone " + std::to_string(id)); return *o; }
inline bool alive(G& g, int id) { return find_permanent(g.b, id) != nullptr; }
inline int wal(G& g, int p, const char* n, int l) { const int id = fld(g, p, n); ob(g, id).counters["loyalty"] = l; return id; }
inline int cnt(const G& g, int p, const std::string& n) { int k = 0; for (auto& e : g.b.players[p].battlefield) k += e.source->card_name == n; return k; }
inline int fst(const G& g, int p, const std::string& n) { for (auto& e : g.b.players[p].battlefield) if (e.source->card_name == n) return e.id; return 0; }
inline int bf(const G& g, int p) { return int(g.b.players[p].battlefield.size()); }
inline int cou(G& g, int id, const char* k) { auto* o = find_permanent(g.b, id); return o ? o->counter_count(k) : -1; }
inline int ctl(G& g, int id) { auto* o = find_permanent(g.b, id); return o ? o->controller : -1; }
inline int inh(G& g, int p, const char* n) { return g.b.players[p].hand[put_in_hand(g.b, p, g.get(n))].id; }
inline void lands(G& g, int p, int k, const char* n = "Forest") { for (int i = 0; i < k; ++i) g.lib(p, n); }
inline void show(G& g, const char* w = "") { std::cout << "     " << w << " step " << int(g.b.step) << " life " << g.life(0) << "/" << g.life(1) << " win " << g.b.winner << "\n";
  for (int p : {0, 1}) { std::cout << "       P" << p << ":"; for (auto& e : g.b.players[p].battlefield) { std::cout << " [" << e.id << " " << e.source->card_name << (e.tapped ? " T" : ""); if (current_has_type(g.b, e, card_type::creature)) std::cout << " " << g.power(e.id) << "/" << g.tough(e.id); for (auto& c : e.counters) std::cout << " " << c.first << c.second; std::cout << "]"; }
    std::cout << " hand"; for (auto& c : g.b.players[p].hand) std::cout << " " << c.source->card_name << ","; std::cout << " gy"; for (auto& c : g.b.players[p].graveyard) std::cout << " " << c.source->card_name << ","; std::cout << "\n"; }
  std::cout << "       exile"; for (auto& c : g.b.exile) std::cout << " " << c.source->card_name << "(" << c.identity.owner << "),"; std::cout << " stack " << g.b.priority.stack.size() << " pend " << g.b.priority.pending.size() << " dec " << int(current_decision(g.b).kind) << " by " << current_decision(g.b).player << "\n"; }
inline int list(G& g, const std::string& sub, bool print = true) { int k = 0; for (auto& a : legal_game_actions(g.b)) { const auto f = format_game_action(a); if (f.find(sub) != std::string::npos) { ++k; if (print && k < 14) std::cout << "       > " << f << "\n"; } } return k; }
inline void mana(G& g, int p) { g.b.players[p].mana = lots(); }
inline void settle(G& g) { check_state_based_actions(g.b); if (g.b.step != turn_step::game_over) engine_detail::grant_priority(g.b, g.b.active_player); g.drive(); }
inline void die(G& g, int id) { engine_detail::move_card(g.b, id, {zone::graveyard}); settle(g); }
// passes until stack has k items
inline void upto(G& g, std::size_t k) { for (int i = 0; i < 60 && g.b.priority.stack.size() > k; ++i) if (!g.tick()) break; }
inline bool yes(G& g, bool on) { g.accept = on; return on; }
inline std::string nm(G& g, int id) { auto* o = find_permanent(g.b, id); return o ? o->source->card_name : "gone"; }
inline int newest(const G& g, int p) { return g.b.players[p].battlefield.empty() ? 0 : g.b.players[p].battlefield.back().id; }
// copy choice: take the option with this name (copy choices are 1-based)
inline std::function<bool(const game_action&)> copying(G& g, std::string name) { return [&g, name](const game_action& a) { if (auto* r = std::get_if<replacement_action>(&a.payload)) { const auto v = zone_choice_for(g.b, a.player); return v && r->choice > 0 && std::size_t(r->choice) <= v->options.size() && v->options[r->choice - 1].source_name == name; } return false; }; }
inline void nextturn(G& g, int p, turn_step s = turn_step::main1) { const int t = g.b.turn_number; for (int i = 0; i < 500 && !(g.b.turn_number > t && g.b.active_player == p && g.b.step == s) && g.b.step != turn_step::game_over; ++i) if (!g.tick()) g.advance_one_plain(); }
inline int newestn(const G& g, int p, const std::string& n) { int r = 0; for (auto& e : g.b.players[p].battlefield) if (e.source->card_name == n) r = std::max(r, e.id); return r; }
inline std::string what(G& g, int id) { auto* o = find_permanent(g.b, id); if (!o) return "gone"; std::string s = o->source->card_name + " " + std::to_string(g.power(id)) + "/" + std::to_string(g.tough(id)) + " c" + std::to_string(o->controller); for (auto t : current_characteristics(g.b, *o).types) s += " t" + std::to_string(int(t)); for (auto& c : o->counters) s += " " + c.first + "=" + std::to_string(c.second); return s; }
// takes the first legal action whose text contains sub (after giving mana)
inline bool take(G& g, int p, const std::string& sub, bool m = true, std::function<bool(const game_action&)> also = {}) { if (m) mana(g, p); if (priority_player(g.b) == 1 - p) pass_priority(g.b, 1 - p); for (auto& a : legal_game_actions(g.b)) if (a.player == p && format_game_action(a).find(sub) != std::string::npos && (!also || also(a))) { return apply_game_action(g.b, a); } return false; }
inline std::function<bool(const game_action&)> pick(std::vector<int> ids) { return [ids](const game_action& a) { auto* p = std::get_if<permanent_choice_action>(&a.payload); if (!p) return false; auto x = p->object_ids; auto y = ids; std::sort(x.begin(), x.end()); std::sort(y.begin(), y.end()); return x == y; }; }
