void probe() {
    std::cout << std::boolalpha;
    {   // 510.1c: 4 damage among three 2/2 blockers: any two can be killed. Which pairs does legal_game_actions offer?
        G g; const int t = g.field(0, "Grizzly Bear"); g.o(t)->counters["+1/+1"] = 2; std::vector<int> bs; for (int i = 0; i < 3; ++i) bs.push_back(g.field(1, "Grizzly Bear"));
        CHECK(g.attack({t})); CHECK(g.to_blocks()); CHECK(g.block_({{bs[0], t}, {bs[1], t}, {bs[2], t}})); CHECK(pass_pair(g.b)); int pairs[3] = {0, 0, 0};
        for (auto& x : legal_game_actions(g.b)) if (auto* d = std::get_if<damage_action>(&x.payload)) { std::map<int, int> m; for (auto& z : d->assignments[0].blockers) m[z.blocker_id] = z.damage; for (int k = 0; k < 3; ++k) if (m[bs[k]] < 2 && m[bs[(k+1)%3]] >= 2 && m[bs[(k+2)%3]] >= 2) ++pairs[k]; }
        show("listed: kill blockers 1 and 2", true, pairs[2] > 0); show("listed: kill 1 and 3", true, pairs[1] > 0); show("listed: kill 2 and 3", true, pairs[0] > 0);
        show("engine accepts killing 2 and 3", true, assign_combat_damage(g.b, 0, {{t, {{bs[0], 0}, {bs[1], 2}, {bs[2], 2}}, 0}})); }
    {   // blocks: 4 attackers, 3 blockers
        G g; std::vector<int> as, bs; for (int i = 0; i < 4; ++i) as.push_back(g.field(0, "Grizzly Bear")); for (int i = 0; i < 3; ++i) bs.push_back(g.field(1, "Grizzly Bear")); CHECK(g.attack(as)); CHECK(g.to_blocks());
        int total = 0, two = 0; for (auto& x : legal_game_actions(g.b)) if (auto* d = std::get_if<block_action>(&x.payload)) { ++total; two += d->blocks.size() == 2 && d->blocks[0].attacker_id != d->blocks[1].attacker_id; }
        std::cout << "  listed " << total << " of 125 legal declarations\n"; show("listed declarations with exactly two one-on-one blocks (36 legal)", 36, two); }
    {   // Kaito, no longer a creature, attacking: deals damage? 
        G g; const int k = g.field(0, "Kaito, Bane of Nightmares"); g.o(k)->counters["loyalty"] = 4; CHECK(g.attack({k})); CHECK(g.cast(0, "The Wondrous Wasp", pool_of(0,1,0,0,0,1))); CHECK(pass_pair(g.b)); CHECK(choose_trigger(g.b, 0, 0, {g.at(k)})); resolve_pending(g.b); const int w = g.first(0, "The Wondrous Wasp");
        CHECK(g.to_blocks()); g.block_({}); CHECK(g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {g.at(w)})); resolve_pending(g.b); std::cout << "  Wasp gone " << (g.o(w) == nullptr) << ", Kaito creature " << current_has_type(g.b, *g.o(k), card_type::creature) << "\n"; CHECK(pass_pair(g.b)); show("Kaito never left combat (613.6): 3 damage", 17, g.life(1)); }
    {   // must attack the player: Ursine Monstrosity
        G g; const int u = g.field(0, "Ursine Monstrosity"), j = g.field(1, "Jace, the Mind Sculptor"); g.o(j)->counters["loyalty"] = 3; advance_to(g.b, turn_step::begin_combat); if (trigger_choice_player(g.b) == 0) choose_trigger(g.b, 0, 0); resolve_pending(g.b); advance_to(g.b, turn_step::declare_attackers); show("Ursine at Jace refused", false, declare_attackers(g.b, {g.idx(u)}, {j})); show("Ursine at the player", true, declare_attackers(g.b, {g.idx(u)})); }
    std::cout << passed << " ok, " << failed << " bad\n";
}
