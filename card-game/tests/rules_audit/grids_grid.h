#include "leftovers_util.h"
using CC = cost_choice;
struct Way {
  std::string name; bool alt = true; std::optional<mana_cost> fixed{}; int exiles = 0; bool land = false; int inc = 0, red = 0; bool lifemv = false, any = false, hand = false, during = false, own = false, frontonly = false;
  std::function<bool(const card& whole, const card& face, int x, int id)> fits; std::function<int(G&, const std::string&)> place; bool perm = false, gyard = false; char dest = 'g';   // g graveyard, x exile
};
inline int card_action(const card& c, effect_action a) { for (auto& e : c.effects) if (e.action == a && e.event == effect_event::activated) return e.ability_index; return 0; }
inline mana_cost gen(int n) { mana_cost m; m.generic_cost = n; return m; }
inline int exid(const G& g, const std::string& n) { return g.in_exile(n); }
inline mana_pool exact(const mana_cost& c) { mana_pool p = pool_of(c.w_cost + c.phyrexian[0], c.u_cost + c.phyrexian[1], c.b_cost + c.phyrexian[2], c.r_cost + c.phyrexian[3], c.g_cost + c.phyrexian[4], c.colorless_cost + c.generic_cost);
  for (auto& h : c.hybrid) { switch (h.first) { case mana_color::white: ++p.white; break; case mana_color::blue: ++p.blue; break; case mana_color::black: ++p.black; break; case mana_color::red: ++p.red; break; default: ++p.green; } } return p; }
inline std::vector<target> uni(const Battle& b) { std::vector<target> all; for (int s : {1, 0}) all.push_back(target{s}); for (int s : {1, 0}) for (std::size_t i = 0; i < b.players[s].battlefield.size(); ++i) all.push_back(target{s, int(i)}); for (auto& e : b.priority.stack) all.push_back(onstack(e.id)); for (int s : {1, 0}) for (auto& c : b.players[s].graveyard) all.push_back(gy(c.id)); for (auto& c : b.exile) { target t; t.exile_id = c.id; all.push_back(t); } return all; }
inline bool pick_targets(const Battle& b, const card& d, const std::vector<int>& modes, int x, int self, std::vector<target>& out, const std::vector<int>& busy) {
  out.clear(); const casting_card on(self); const auto specs = targets_needed(d, effect_event::cast, 1, 0, modes, counted_target_slots(d, effect_event::cast, 1, x, 0));
  for (std::size_t k = 0; k < specs.size(); ++k) { bool ok = false; for (auto t : uni(b)) { if (self && (t.graveyard_id == self || t.exile_id == self)) continue; if (std::count(busy.begin(), busy.end(), t.graveyard_id) && t.graveyard_id) continue; if (!is_valid_target(b, specs[k], t, 0)) continue; target q = t; if (t.permanent_index >= 0) { q = at(b.players[t.player_index].battlefield[t.permanent_index].id); if (std::count(busy.begin(), busy.end(), q.permanent_id)) continue; }
      bool clash = false; for (std::size_t j = 0; j < k; ++j) if (specs[j].group && specs[j].group == specs[k].group && out[j].permanent_id == q.permanent_id && out[j].graveyard_id == q.graveyard_id && out[j].stack_id == q.stack_id && out[j].player_index == q.player_index) clash = true; if (clash) continue; out.push_back(q); ok = true; break; }
    if (!ok) { if (specs[k].optional || specs[k].group == divided_target_group) out.push_back(target{}); else return false; } }
  return true; }
struct Sig { bool adv, back, kick, buy; int opt, rep, x, add, ex, disc; auto t() const { return std::tie(adv, back, kick, buy, opt, rep, x, add, ex, disc); } bool operator<(const Sig& o) const { return t() < o.t(); } };
inline std::string str(const Sig& s) { std::string r = s.adv ? "adv " : s.back ? "back " : ""; if (s.opt) r += "opt" + std::to_string(s.opt) + " "; if (s.kick) r += "kick "; if (s.buy) r += "buy "; if (s.rep) r += "rep "; if (s.x) r += "x "; if (s.add) r += "add" + std::to_string(s.add) + " "; if (s.ex) r += "ex" + std::to_string(s.ex) + " "; if (s.disc) r += "disc" + std::to_string(s.disc) + " "; return r.empty() ? "plain" : r; }
inline Sig sigof(const CC& c) { return {c.adventure, c.back_face, c.kicked, c.buyback, c.option, c.replicate > 0, c.x > 0, c.additional_choice, int(c.exile_ids.size()), int(c.discard_ids.size())}; }
inline std::string oname(const card& f, int o) { auto* p = f.cost_option_at(o); if (!p) return "?"; const char* n[] = {"alternative", "evoke", "kicker", "delve", "buyback", "dash", "replicate", "multikicker", "squad", "warp", "plot", "miracle", "splice", "overload", "bestow"}; return n[int(p->kind)]; }
inline game_action mk(const Way& w, G& g, int id, const std::vector<target>& t, const CC& c) { if (w.perm) return {0, permitted_cast_action{id, 0, t, std::nullopt, c}}; if (w.gyard) return {0, graveyard_cast_action{id, t, std::nullopt, c}}; return {0, play_action{id, t, c}}; }
struct Stat { int cells = 0, legal = 0, illegal = 0, flags = 0; };
inline bool cond(const Battle& b, const cost_option& o) { switch (o.condition) { case cost_option_condition::none: return true; case cost_option_condition::not_your_turn: return b.active_player != 0; case cost_option_condition::your_turn: return b.active_player == 0; case cost_option_condition::first_spell_this_game: return b.players[0].spells_cast_this_game == 0; case cost_option_condition::control: return true; } return false; }
inline void cell(G& g, const Way& w, const std::string& name, int id, int tax, Stat& st, bool verbose) {
  const Battle base = g.b; const card whole = FACE(g, name); const bool splitc = whole.face == face_kind::split;
  std::string line; const auto flag = [&](const std::string& s) { line += " | " + s; ++st.flags; };
  // offered
  std::map<Sig, int> off; g.b.players[0].mana = lots(); for (auto& a : legal_game_actions(g.b)) { const CC* c = nullptr; int o = 0; if (auto* p = std::get_if<play_action>(&a.payload)) { c = &p->choice; o = p->object_id; } else if (auto* p = std::get_if<graveyard_cast_action>(&a.payload)) { c = &p->choice; o = p->object_id; } else if (auto* p = std::get_if<permitted_cast_action>(&a.payload)) { c = &p->choice; o = p->object_id; } if (c && o == id && c->splice_ids.empty()) ++off[sigof(*c)]; }
  std::set<Sig> legalsigs, seen;
  for (int f = 0; f < 2; ++f) {
    if (f && (!whole.face_card || (whole.face != face_kind::adventure && !castable_back(whole.face)) || whole.face_card->has_type(card_type::land))) continue;
    card face = f ? *whole.face_card : whole;
    if (face.has_type(card_type::land)) continue;
    std::vector<int> opts{0}; bool kick = false, buy = false, cnt = false, countx = false; mana_cost km, bm, rm;
    for (auto& o : face.cost_options) { if (o.kind == cost_option_kind::kicker) { kick = true; km = o.mana; } else if (o.kind == cost_option_kind::buyback) { buy = true; bm = o.mana; } else if (is_counted_cost(o.kind)) { cnt = true; rm = o.mana; countx = o.kind != cost_option_kind::replicate; } else if (o.kind != cost_option_kind::delve && o.kind != cost_option_kind::splice) opts.push_back(o.position); }
    std::vector<int> adds{0}; if (!face.additional_choices.empty()) { adds.clear(); for (auto& a : face.additional_choices) adds.push_back(a.position); }
    for (int o : opts) for (int k = 0; k <= kick; ++k) for (int bu = 0; bu <= buy; ++bu) for (int r = 0; r <= (cnt ? 2 : 0); r += 2) for (int add : adds) for (int x : {0, 2}) {
      const cost_option* opt = face.cost_option_at(o); card d = face; if (opt && opt->kind == cost_option_kind::overload) d = overloaded_definition(face); if (opt && opt->kind == cost_option_kind::bestow) d = bestowed_definition(face);
      mana_cost own = face.cost; if (w.own) { if (!face.cast_from_graveyard) continue; own = face.cast_from_graveyard->cost; } const int esc = w.own ? face.cast_from_graveyard->escape_exiles : w.exiles;
      mana_cost bc = opt ? opt->mana : w.fixed ? *w.fixed : own; if (k) bc += km; if (bu) bc += bm; for (int i = 0; i < r; ++i) bc += rm; bc.generic_cost += w.inc;
      const bool xs = bc.x_count > 0, anyx = face.cost.x_count > 0 || km.x_count > 0 || face.x_life_cost; if (x && !anyx) continue;
      bool ok = true; std::string why;
      if (opt) { const bool altk = opt->kind == cost_option_kind::alternative || opt->kind == cost_option_kind::evoke || opt->kind == cost_option_kind::dash || opt->kind == cost_option_kind::warp || opt->kind == cost_option_kind::overload || opt->kind == cost_option_kind::bestow; if (!altk || !w.alt || (opt->kind == cost_option_kind::warp && !w.hand) || !cond(base, *opt)) ok = false; }
      if (x && !xs && !face.x_life_cost) ok = false; if (k && km.x_count && !x) ok = false;
      if (!w.fits(whole, d, xs ? x : countx ? 0 : 0, id)) ok = false; if (f && w.frontonly) ok = false; if (!w.during && (base.active_player != 0 || !base.priority.stack.empty()) && !d.has_type(card_type::instant) && !d.has_keyword(keyword::flash) && !d.has_keyword(keyword::flash_sacrifice)) ok = false;
      CC c; c.adventure = f && whole.face == face_kind::adventure; c.back_face = f && castable_back(whole.face); c.option = o; c.kicked = k; c.buyback = bu; c.replicate = r; c.additional_choice = add; c.x = x;
      // fill
      auto req = d.additional_sacrifices; int di = w.land ? 1 : 0, ex = esc, li = 0; const auto ad = [&](const additional_cost& a) { if (a.kind == additional_cost_kind::sacrifice) req.push_back({a.filter, false}); else if (a.kind == additional_cost_kind::discard) di += a.amount; else if (a.kind == additional_cost_kind::exile_graveyard) ex += a.amount; else li += a.amount; };
      for (auto& a : d.additional_costs) ad(a); for (auto& a : d.additional_choices) if (a.position == add) ad(a); if (opt) { for (int i = 0; i < opt->sacrifice; ++i) req.push_back({opt->sacrifice_filter, false}); li += opt->life; }
      if (face.x_life_cost) li += x; if (w.lifemv) li += face.cost.mana_value();
      const auto& P = base.players[0]; bool fill = true;
      for (auto& q : req) { bool got = false; for (auto& e : P.battlefield) if (!std::count(c.sacrifice_ids.begin(), c.sacrifice_ids.end(), e.id) && matches_filter(q.filter, permanent_filter_subject(base, e), 0)) { c.sacrifice_ids.push_back(e.id); got = true; break; } fill &= got; }
      if (opt) { for (int i = 0; i < opt->return_to_hand; ++i) { bool got = false; for (auto& e : P.battlefield) if (matches_filter(opt->return_filter, permanent_filter_subject(base, e), 0)) { c.return_ids.push_back(e.id); got = true; break; } fill &= got; }
        for (int i = 0; i < opt->exile_from_hand; ++i) { bool got = false; for (auto& e : P.hand) if (e.id != id && !std::count(c.pitch_ids.begin(), c.pitch_ids.end(), e.id) && matches_filter(opt->exile_filter, card_filter_subject(e.source, 0), 0)) { c.pitch_ids.push_back(e.id); got = true; break; } fill &= got; } }
      if (w.land) for (auto& e : P.hand) if (e.source->has_type(card_type::land)) { c.discard_ids.push_back(e.id); break; }
      for (auto& e : P.hand) if (int(c.discard_ids.size()) < di && e.id != id && !e.source->has_type(card_type::land) && !std::count(c.pitch_ids.begin(), c.pitch_ids.end(), e.id)) c.discard_ids.push_back(e.id);
      for (auto& e : P.graveyard) if (int(c.exile_ids.size()) < ex && e.id != id) c.exile_ids.push_back(e.id);
      if (!fill || int(c.discard_ids.size()) < di || int(c.exile_ids.size()) < ex) { line += " (cannot fill " + str(sigof(c)) + ")"; continue; }
      mana_cost total = xs ? bc.with_x(x) : bc; if (tax && !d.has_type(card_type::creature)) total.generic_cost += tax; for (auto& s : d.statics) if (s.effect == static_effect::domain_cost_reduction) total.generic_cost = std::max(0, total.generic_cost - 5); total.generic_cost = std::max(0, total.generic_cost - w.red);
      if (w.any) { total = gen(total.mana_value()); } c.phyrexian_life.assign(total.phyrexian_count(), false); if (w.any) { c.phyrexian_life.assign(bc.phyrexian_count(), false); } c.hybrid.assign(total.hybrid.size(), 0);
      std::vector<int> busy = c.sacrifice_ids; for (int i : c.return_ids) busy.push_back(i); for (int i : c.exile_ids) busy.push_back(i);
      std::vector<std::vector<int>> ms{{}}; if (d.modes) { ms.clear(); if (d.modes->kicker_picks) ms.push_back({k ? 2 : 1}); else { for (int m = 1; m <= d.modes->count; ++m) { std::vector<int> v; for (int j = 0; j < std::max(1, d.modes->choose_min); ++j) v.push_back((m - 1 + j) % d.modes->count + 1); std::sort(v.begin(), v.end()); ms.push_back(v); } } }
      std::vector<target> T; bool tg = false; for (auto& m : ms) if (pick_targets(base, d, m, countx ? r : x, id, T, busy)) { c.modes = m; tg = true; break; }
      if (!tg) { line += " (no targets " + str(sigof(c)) + ")"; continue; }
      ++st.cells; (ok ? st.legal : st.illegal)++;
      const Sig sg = sigof(c); if (seen.count(sg)) continue; seen.insert(sg);
      g.b = base; g.b.players[0].mana = exact(total); const auto act = mk(w, g, id, T, c); const bool acc = is_legal_game_action(g.b, act);
      const std::string lab = str(sg) + (o ? "[" + oname(face, o) + "]" : "");
      if (ok) legalsigs.insert(sg);
      if (ok && !acc) { g.b.players[0].mana = lots(); flag("REFUSED " + lab + (is_legal_game_action(g.b, act) ? "(ok with lots of mana)" : "")); }
      if (!ok) { g.b.players[0].mana = lots(); if (is_legal_game_action(g.b, act)) flag("ACCEPTED-ILLEGAL " + lab); }
      if (ok != (off.count(sg) > 0)) flag(std::string(ok ? "NOT-OFFERED " : "OFFERED-ILLEGAL ") + lab);
      if (ok && acc) {
        for (int i = 0; i < 6; ++i) { mana_pool p = exact(total); int* s[] = {&p.white, &p.blue, &p.black, &p.red, &p.green, &p.colorless}; if (*s[i] == 0) continue; --*s[i]; g.b.players[0].mana = p; if (is_legal_game_action(g.b, act)) { flag("CHEAPER " + lab); break; } }
        g.b.players[0].mana = exact(total); const int l0 = g.b.players[0].life; const std::size_t ns = g.b.priority.stack.size(); (void)ns; const int cid = engine_detail::identity_at(g.b, *engine_detail::locate_card(g.b, id)).id;
        if (!apply_game_action(g.b, act)) flag("APPLY? " + lab); else { if (g.b.players[0].mana.total()) flag("MANA LEFT " + lab); if (l0 - g.b.players[0].life != li) flag("LIFE " + std::to_string(l0 - g.b.players[0].life) + " not " + std::to_string(li) + " " + lab);
          int sid = 0; for (auto& e : g.b.priority.stack) if (e.physical_card && e.physical_card->id == cid) sid = e.id; if (!sid) flag("NOT ON STACK " + lab); else { engine_detail::move_card(g.b, sid, {zone::graveyard}); bool ing = false, inx = false; for (auto& pl : g.b.players) for (auto& e : pl.graveyard) ing |= e.identity.id == cid; for (auto& e : g.b.exile) inx |= e.identity.id == cid; if ((w.dest == 'x' && !inx) || (w.dest == 'g' && !ing)) flag("DEST " + lab); } }
      }
    }
  }
  for (auto& [s, n] : off) if (!seen.count(s)) line += " (also offered " + str(s) + ")";
  g.b = base; if (verbose || line.find('|') != std::string::npos) std::cout << "   " << name << ":" << line << "\n";
}
inline std::vector<std::string> specials(const G& g) { std::vector<std::string> r; int k = 0; for (auto& c : g.all) { if (c.is_face || c.token || c.has_type(card_type::land)) continue; const bool sp = !c.cost_options.empty() || !c.additional_costs.empty() || !c.additional_choices.empty() || !c.additional_sacrifices.empty() || c.x_life_cost || !c.cost.is_plain() || c.cast_from_graveyard || c.face != face_kind::none || c.modes || c.has_keyword(keyword::improvise) || c.has_keyword(keyword::flash_sacrifice) || c.has_subtype("Aura") || c.has_keyword(keyword::cascade) || std::any_of(c.statics.begin(), c.statics.end(), [](auto& s) { return s.effect == static_effect::domain_cost_reduction; }); if (sp || k++ % 12 == 0) r.push_back(c.card_name); } return r; }
inline void board(G& g) { for (const char* n : {"Plains", "Island", "Swamp", "Mountain", "Forest", "Sol Ring", "Birds of Paradise", "Goblin Bombardment"}) fld(g, 0, n); for (const char* n : {"Grizzly Bear", "Mox Jet", "Forest", "Goblin Bombardment"}) fld(g, 1, n);
  for (const char* n : {"Griselbrand", "Ancestral Recall", "Mox Jet", "Swamp", "Grizzly Bear", "Duress", "Time Walk", "Black Lotus", "Mana Crypt"}) g.grave(0, n); for (const char* n : {"Grizzly Bear", "Ponder", "Forest"}) g.grave(1, n);
  for (const char* n : {"Mountain", "Ponder", "Brainstorm", "Lightning Bolt", "Swords to Plowshares", "Duress", "Birds of Paradise"}) inh(g, 0, n); lands(g, 0, 8, "Plains"); lands(g, 1, 8, "Plains"); }
