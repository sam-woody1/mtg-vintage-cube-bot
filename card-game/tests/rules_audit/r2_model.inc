// Random combats of plain creatures with combat keywords against an independent model of rules 508-510, 702.x, 704.
struct M { int id, side, p, t; std::set<keyword> k; int dmg = 0; bool dt = false, dead = false; int blk = -1; bool blocked = false, atk = false; };
int probe() {
    std::mt19937 r(7); auto R = [&](int n) { return (int)(r() % n); };
    const keyword ks[] = {keyword::first_strike, keyword::double_strike, keyword::trample, keyword::deathtouch, keyword::lifelink, keyword::flying, keyword::reach, keyword::indestructible, keyword::menace, keyword::vigilance, keyword::shadow, keyword::infect};
    int bad = 0, games = 0, blockbad = 0;
    for (int n = 0; n < 4000; ++n) {
        static const G base; G g = base; std::vector<M> m; g.b.players[1].life = 1 + R(20); g.b.players[0].life = 1 + R(20);
        for (int s = 0; s < 2; ++s) for (int i = 0, c = 1 + R(4); i < c; ++i) {
            card d = G::get("Grizzly Bear"); d.keywords.clear(); M x; x.side = s; x.p = R(6); x.t = 1 + R(6); d.power = x.p; d.toughness = x.t; for (keyword k : ks) if (R(6) == 0) { d.keywords.push_back(k); x.k.insert(k); }
            const int ix = put_on_battlefield(g.b, s, d); x.id = g.b.players[s].battlefield[ix].id; m.push_back(x); }
        auto has = [](const M& x, keyword k) { return x.k.count(k) > 0; };
        std::vector<int> at; for (auto& x : m) if (x.side == 0 && R(4)) { at.push_back(x.id); x.atk = true; } if (at.empty()) continue;
        if (!g.attack(at)) { ++bad; std::cout << "attack refused\n"; continue; }
        if (!g.to_blocks()) { ++bad; continue; }
        std::vector<std::pair<int,int>> bl; for (auto& x : m) if (x.side == 1 && R(3)) { x.blk = at[R((int)at.size())]; bl.push_back({x.id, x.blk}); }
        bool legal = true; for (auto& a : m) if (a.atk) { int c = 0; for (auto& x : m) if (x.blk == a.id) { ++c; if (has(a, keyword::flying) && !has(x, keyword::flying) && !has(x, keyword::reach)) legal = false; if (has(a, keyword::shadow) != has(x, keyword::shadow)) legal = false; } if (has(a, keyword::menace) && c == 1) legal = false; }
        const bool acc = g.block_(bl); if (acc != legal) { ++blockbad; std::cout << "block legality differs\n"; } if (!acc) continue; ++games;
        int life[2] = {g.life(0), g.life(1)}, poison[2] = {0, 0}; for (auto& x : m) if (x.blk >= 0) for (auto& a : m) if (a.id == x.blk) a.blocked = true;
        bool any = false; for (auto& x : m) if ((x.atk || x.blk >= 0) && (has(x, keyword::first_strike) || has(x, keyword::double_strike))) any = true;
        bool over = false; if (!pass_pair(g.b)) ++bad;
        for (int step = any ? 0 : 1; step < 2 && !over; ++step) {
            std::map<int, std::pair<std::vector<blocker_damage>, int>> asg;   // chosen assignments
            struct H { int src, dst, amt; }; std::vector<H> hits;
            auto now = [&](const M& x) { const bool fs = has(x, keyword::first_strike) || has(x, keyword::double_strike); return !any || (step == 0 ? fs : (!fs || has(x, keyword::double_strike))); };
            std::vector<combat_damage_assignment> submit;
            for (auto& a : m) if (a.atk && !a.dead && a.p > 0 && now(a)) {
                std::vector<M*> bs; for (auto& x : m) if (x.blk == a.id && !x.dead) bs.push_back(&x);
                if (!a.blocked) { hits.push_back({a.id, 0, a.p}); continue; }
                int need = 0; std::vector<int> let; for (auto* x : bs) { int l = std::max(0, x->t - x->dmg); if (has(a, keyword::deathtouch)) l = std::min(l, 1); let.push_back(l); need += l; }
                if (bs.empty()) { if (has(a, keyword::trample)) hits.push_back({a.id, 0, a.p}); continue; }
                const bool tr = has(a, keyword::trample) && a.p > need; combat_damage_assignment c{a.id, {}};
                int left = a.p; if (tr && R(2)) { for (size_t i = 0; i < bs.size(); ++i) { c.blockers.push_back({bs[i]->id, let[i]}); left -= let[i]; } c.to_defender = left; }
                else { for (size_t i = 0; i < bs.size(); ++i) { const int q = i + 1 == bs.size() ? left : R(left + 1); c.blockers.push_back({bs[i]->id, q}); left -= q; } }
                for (auto& z : c.blockers) hits.push_back({a.id, z.blocker_id, z.damage}); hits.push_back({a.id, 0, c.to_defender});
                if (bs.size() > 1 || tr) submit.push_back(c); }
            for (auto& x : m) if (x.blk >= 0 && !x.dead && x.p > 0 && now(x)) for (auto& a : m) if (a.id == x.blk && !a.dead) hits.push_back({x.id, a.id, x.p});
            if (!submit.empty() && !assign_combat_damage(g.b, 0, submit)) { ++bad; std::cout << "assignment refused\n"; over = true; break; }
            for (auto& h : hits) if (h.amt > 0) { M* s = nullptr; for (auto& x : m) if (x.id == h.src) s = &x; if (has(*s, keyword::lifelink)) life[s->side] += h.amt; if (h.dst == 0) { (has(*s, keyword::infect) ? poison[1] : life[1]) += has(*s, keyword::infect) ? h.amt : -h.amt; } else for (auto& x : m) if (x.id == h.dst) { if (has(*s, keyword::infect)) { x.p -= h.amt; x.t -= h.amt; } else x.dmg += h.amt; if (has(*s, keyword::deathtouch)) x.dt = true; } }
            if (life[0] <= 0 || life[1] <= 0 || poison[1] >= 10) { over = true; }
            if (!over) for (auto& x : m) if (!x.dead && (x.t <= 0 || ((x.dmg >= x.t || x.dt) && !has(x, keyword::indestructible)))) x.dead = true;
            for (auto& x : m) x.dt = false;
            if (over) { const bool l0 = life[0] <= 0, l1 = life[1] <= 0 || poison[1] >= 10; const int w = l0 && l1 ? draw_result : l0 ? 1 : 0; if (g.b.winner != w) { ++bad; std::cout << "winner differs\n"; } break; }
            bool ok = g.life(0) == life[0] && g.life(1) == life[1] && g.b.players[1].poison == poison[1]; for (auto& x : m) ok &= (g.o(x.id) == nullptr) == x.dead && (x.dead || (g.o(x.id)->damage_marked == x.dmg && g.power(x.id) == x.p && g.tough(x.id) == x.t));
            if (!ok) { ++bad; std::cout << "game " << n << " step " << step << " differs\n"; if (bad > 5) return 1; break; }
            if (!pass_pair(g.b)) { ++bad; break; } }
        if (!over && g.b.step != turn_step::end_combat) { ++bad; std::cout << "not at end of combat\n"; }
    }
    show("combats that differ from the model", 0, bad); show("block legality differences", 0, blockbad);
    std::cout << games << " combats modelled, " << bad << " differ, " << blockbad << " block legality differences\n";
    return 0;
}
