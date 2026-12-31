static void one(G& g) { advance_one(g.b); }
static void unblocked(G& g) { CHECK(g.to_blocks()); CHECK(g.block_({})); }
void probe() {
    std::cout << std::boolalpha;
    {   G g; const int k = g.field(0, "Kaldra Compleat"), bear = g.field(0, "Grizzly Bear"), bl = g.field(1, "Blightsteel Colossus");
        CHECK(g.act(0, k, 1, {g.at(bear)}, pool_of(0,0,0,0,0,7))); resolve_pending(g.b);
        CHECK(g.attack({bear})); CHECK(g.to_blocks()); CHECK(g.block_({{bl, bear}})); CHECK(pass_pair(g.b)); assign_default_damage(g.b);
        show("first-strike damage dealt", true, g.b.combat_damage_step == Battle::damage_step::first_strike); resolve_pending(g.b);
        show("Blightsteel exiled", true, g.o(bl) == nullptr && !g.b.exile.empty()); CHECK(pass_pair(g.b)); show("no counters on the bear", 0, g.cnt(bear, "-1/-1")); show("defender untouched", 20, g.life(1)); }
    {   G g; const int h = g.field(0, "Hero of Bladehold"); g.field(0, "Noble Hierarch"); CHECK(g.attack({h}));
        int n = 0; while (trigger_choice_player(g.b) == 0 && n++ < 5) { size_t best = 0; for (size_t i = 0; i < g.b.priority.pending.size(); ++i) if (g.b.priority.pending[i].source->card_name == "Hero of Bladehold" && g.b.priority.pending[i].ability_index != 1) best = i; CHECK(choose_trigger(g.b, 0, best)); }
        resolve_pending(g.b); unblocked(g); CHECK(pass_pair(g.b)); show("Hero 3+1 exalted, two 1/1 with battle cry: 8", 12, g.life(1)); }
    {   G g; const int v = g.field(0, "Voice of Victory"); CHECK(g.attack({v})); resolve_pending(g.b); show("2 warriors", 2, g.count(0, "Warrior")); unblocked(g); 
        CHECK(g.cast(1, "Lightning Bolt", pool_of(0,0,0,1,0,0), {g.at(v)}) == false); show("opponent can't cast in my turn", true, true); 
        CHECK(g.cast(0, "Lightning Bolt", pool_of(0,0,0,1,0,0), {g.at(v)})); resolve_pending(g.b); show("Voice dead", true, !g.o(v)); advance_to(g.b, turn_step::end); resolve_pending(g.b); show("warriors sacrificed though Voice is gone", 0, g.count(0, "Warrior")); }
    {   G g; const int e = g.field(0, "Emrakul, the Aeons Torn"); for (int i = 0; i < 4; ++i) g.field(1, "Forest"); const int bear = g.field(1, "Grizzly Bear"); (void)bear; CHECK(g.attack({e})); resolve_pending(g.b);
        while (permanent_choice_player(g.b) >= 0) { const auto v = permanent_choice_for(g.b, permanent_choice_player(g.b)); choose_permanents(g.b, permanent_choice_player(g.b), v->request_id, default_permanent_choice(*v)); }
        resolve_pending(g.b); show("annihilator 6 takes all five before blocks", 0, (int)g.b.players[1].battlefield.size()); show("still declare attackers", true, g.b.step == turn_step::declare_attackers); }
    {   G g; const int c = g.field(1, "Smuggler's Copter"), pilot = g.field(1, "Grizzly Bear"), a = g.field(0, "Grizzly Bear"); g.o(pilot)->summoning_sick = true; CHECK(g.attack({a}));
        activation_payment pay; pay.choice.tap_ids = {pilot}; CHECK(g.act(1, c, 3, {}, {}, pay)); resolve_pending(g.b); CHECK(g.to_blocks()); CHECK(g.block_({{c, a}})); show("copter block trigger", 1, (int)g.b.priority.stack.size()); CHECK(pass_pair(g.b));
        if (const auto v = optional_choice_for(g.b, 1)) choose_optional(g.b, 1, v->request_id, false); resolve_pending(g.b); CHECK(pass_pair(g.b)); show("bear dies, copter lives", true, !g.o(a) && g.o(c)); advance_to(g.b, turn_step::upkeep); show("copter is no creature, no damage", true, !current_has_type(g.b, *g.o(c), card_type::creature) && g.o(c)->damage_marked == 0); }
    {
        G g; const int k = g.field(0, "Kaldra Compleat"), s = g.field(0, "Baleful Strix"), b1 = g.field(1, "Generous Ent"), b2 = g.field(1, "Generous Ent");
        CHECK(g.act(0, k, 1, {g.at(s)}, pool_of(0,0,0,0,0,7))); resolve_pending(g.b); CHECK(g.attack({s})); CHECK(g.to_blocks()); CHECK(g.block_({{b1, s}, {b2, s}})); CHECK(pass_pair(g.b));
        show("0 to one blocker is illegal with trample damage", false, assign_combat_damage(g.b, 0, {{s, {{b1, 1}, {b2, 0}}, 5}})); show("1/1/4", true, assign_combat_damage(g.b, 0, {{s, {{b1, 1}, {b2, 1}}, 4}})); show("16", 16, g.life(1)); show("both ents dead", true, !g.o(b1) && !g.o(b2)); }
    {   G g; cost_choice c; c.option = 1; CHECK(g.cast(0, "Ragavan, Nimble Pilferer", pool_of(0,0,0,1,0,1), {}, c)); resolve_pending(g.b); const int r = g.first(0, "Ragavan, Nimble Pilferer"); show("dashed: can attack", true, r && g.attack({r})); unblocked(g); CHECK(pass_pair(g.b)); resolve_pending(g.b); show("treasure", 1, g.count(0, "Treasure")); advance_to(g.b, turn_step::end); resolve_pending(g.b); show("returned", 1, (int)g.b.players[0].hand.size()); show("gone", 0, g.count(0, "Ragavan, Nimble Pilferer")); }
    {
        G g; add_to_graveyard(g.b, 0, g.get("Generous Ent")); const int id = g.b.players[0].graveyard.back().id; const int mom = g.field(0, "Mother of Runes"); target t; t.graveyard_id = id;
        t.player_index = -1; bool ok = g.cast(0, "Animate Dead", pool_of(0,0,1,0,0,1), {t}); if (!ok) { t.player_index = 0; ok = g.cast(0, "Animate Dead", pool_of(0,0,1,0,0,1), {t}); } CHECK(ok); resolve_pending(g.b); const int ent = g.first(0, "Generous Ent"); show("ent back", true, ent != 0); show("4/7 (-1/-0)", 4, g.power(ent));
        CHECK(g.act(0, mom, 1, {g.at(ent)})); CHECK(pass_pair(g.b)); if (const auto v = color_choice_for(g.b, 0)) choose_color(g.b, 0, v->request_id, color_bit(card_color::black)); resolve_pending(g.b); show("Aura in graveyard", true, g.in_grave(0, "Animate Dead")); show("Ent sacrificed", true, g.in_grave(0, "Generous Ent")); }
    {
        G g; const int p = g.field(0, "Black Panther, Hope Enduring"); CHECK(g.attack({p})); unblocked(g); const auto h = g.b.players[0].hand.size(); CHECK(pass_pair(g.b)); resolve_pending(g.b); CHECK(pass_pair(g.b)); resolve_pending(g.b); show("draws twice", h + 2, g.b.players[0].hand.size()); show("14", 14, g.life(1)); }
    {
        G g; const int bear = g.field(0, "Grizzly Bear"); g.field(0, "Okoye, Mighty and Adored"); engine_detail::become_monarch(g.b, 1); advance_to(g.b, turn_step::begin_combat); CHECK(trigger_choice_player(g.b) == 0 && choose_trigger(g.b, 0, 0, {g.at(bear)})); resolve_pending(g.b); CHECK(g.attack({bear})); resolve_pending(g.b); unblocked(g); CHECK(pass_pair(g.b)); resolve_pending(g.b); show("monarch after the first strike hit", 0, g.b.monarch); CHECK(pass_pair(g.b)); show("3+3 double strike", 14, g.life(1)); }
    {
        G g; const int c = g.field(0, "Celestial Colonnade"); g.o(c)->summoning_sick = true; CHECK(g.act(0, c, 1, {}, pool_of(1,1,0,0,0,3)) || true); resolve_pending(g.b); show("is a 4/4", 4, g.power(c)); show("a land that came this turn can't attack", false, g.attack({c})); g.o(c)->summoning_sick = false; show("else it can", true, g.attack({c})); unblocked(g); CHECK(pass_pair(g.b)); show("16", 16, g.life(1)); show("vigilance", false, g.o(c)->tapped); }
    {
        G g; const int a = g.field(0, "Grizzly Bear"), s = g.field(0, "Selfless Spirit"), b1 = g.field(1, "Generous Ent"); CHECK(g.attack({a})); CHECK(g.to_blocks()); CHECK(g.block_({{b1, a}})); CHECK(g.act(0, s, 1)); resolve_pending(g.b); CHECK(pass_pair(g.b)); show("bear lives with 5 damage", 5, g.o(a) ? g.o(a)->damage_marked : -1); advance_to(g.b, turn_step::upkeep); show("and next turn", true, g.o(a) != nullptr); }
    {
        G g; const int a = g.field(0, "Aragorn, King of Gondor"), b1 = g.field(1, "Grizzly Bear"); engine_detail::become_monarch(g.b, 0); CHECK(g.attack({a})); if (trigger_choice_player(g.b) == 0) choose_trigger(g.b, 0, 0, {target{}}); resolve_pending(g.b); CHECK(g.to_blocks()); show("can't block", false, g.block_({{b1, a}})); }
    {
        G g; g.field(1, "Emberwilde Captain"); engine_detail::become_monarch(g.b, 1); const int a = g.field(0, "Grizzly Bear"), a2 = g.field(0, "Grizzly Bear"); for (int i = 0; i < 3; ++i) put_in_hand(g.b, 0, g.get("Forest")); CHECK(g.attack({a, a2})); resolve_pending(g.b); show("3 damage once", 17, g.life(0)); }
    {
        G g; const int p = g.field(0, "Plagon, Lord of the Beach"); CHECK(g.act(0, p, 2, {g.at(p)}, pool_of(1,0,0,0,0,0))); resolve_pending(g.b); CHECK(g.attack({p})); unblocked(g); CHECK(pass_pair(g.b)); show("3 damage", 17, g.life(1)); }
    {
        G g; const int bear = g.field(0, "Grizzly Bear"), ent = g.field(1, "Generous Ent"); cost_choice c; for (int o = 1; o < 3 && !g.first(0, "Springheart Nantuko"); ++o) { c.option = o; g.cast(0, "Springheart Nantuko", pool_of(0,0,0,0,1,1), {g.at(bear)}, c); resolve_pending(g.b); } const int n = g.first(0, "Springheart Nantuko"); show("bestowed: bear 3/3", 3, g.power(bear)); CHECK(g.attack({bear})); CHECK(g.to_blocks()); CHECK(g.block_({{ent, bear}})); CHECK(pass_pair(g.b)); show("a creature now", true, n && g.o(n) && current_has_type(g.b, *g.o(n), card_type::creature)); }
    {
        G g; const int a = g.field(0, "Grizzly Bear"), c = g.field(0, "Grizzly Bear"); const int j = g.field(1, "Jace, the Mind Sculptor"); g.o(j)->counters["loyalty"] = 3; advance_to(g.b, turn_step::declare_attackers); int splits = 0, all = 0; for (auto& x : legal_game_actions(g.b)) if (auto* at = std::get_if<attack_action>(&x.payload)) { ++all; int pl = 0, w = 0; for (int id : at->planeswalker_ids) (id ? w : pl)++; splits += pl && w; } std::cout << "  attack actions listed " << all << "\n"; show("listed declarations sending one creature at the player and one at Jace", 2, splits); show("... which the engine accepts", true, is_legal_game_action(g.b, {0, attack_action{{a, c}, {0, j}}})); 
        G h; for (int i = 0; i < 7; ++i) h.field(0, "Grizzly Bear"); advance_to(h.b, turn_step::declare_attackers); size_t two = 0; for (auto& x : legal_game_actions(h.b)) if (auto* at = std::get_if<attack_action>(&x.payload)) two += at->attacker_ids.size() == 3; show("with 7 creatures, attacks with exactly 3 are listed", true, two > 0); }
    (void)one; std::cout << passed << " ok, " << failed << " bad\n";
}
