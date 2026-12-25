void probe(){ Env e;
 { // Oliphaunt / Ent cycling with nonbasic
   F f(e.deck,e.all); int o=f.b.players[0].hand[put_in_hand(f.b,0,f.get("Oliphaunt"))].id; f.b.players[0].library.clear(); put_on_library_top(f.b,0,f.get("Forest")); put_on_library_top(f.b,0,f.get("Volcanic Island")); put_on_library_top(f.b,0,f.get("Mountain")); 
   F r=f; int rv=0; CHECK(r.play(0,"Phyrexian Revoker",rich())); settle(r.b,naming("Oliphaunt")); (void)rv;
   show("Revoker naming Oliphaunt stops its cycling","0",N(nact(r,0,o,pool_of(0,0,0,0,0,1))));
   CHECK(act_on(f,0,o,0,pool_of(0,0,0,0,0,1))); std::string opts; settle(f.b,[&](const Battle& b,const game_action& a){ if(auto*s=std::get_if<search_action>(&a.payload)) { if(s->object_id){ auto l=engine_detail::locate_card(b,*s->object_id); opts+=engine_detail::definition_at(b,*l).card_name+","; } } return false; });
   show("mountaincycling finds","Mountain,Volcanic Island,",opts); show("Oliphaunt discarded","1",N(gyc(f.b,0,"Oliphaunt"))); }
 { // Discharge pay 0 and planeswalker
   F f(e.deck,e.all); int ch=f.field(1,"Chandra, Torch of Defiance"); f.o(ch)->counters["loyalty"]=4;
   CHECK(f.play(0,"Galvanic Discharge",pool_of(0,0,0,1,0,0),{at(ch)})); int maxp=0; settle(f.b,[&](const Battle&,const game_action& a){ (void)a; ++maxp; return false; }); 
   std::cout<<"Discharge on Chandra(4): loyalty "<<f.counters(ch,"loyalty")<<" energy "<<f.b.players[0].energy<<"\n"; }
 { // Confluence: same artifact with two modes; fizzle if all targets illegal
   F f(e.deck,e.all); int ring=f.field(1,"Sol Ring"); int i=put_in_hand(f.b,0,f.get("Fiery Confluence")); f.b.players[0].mana=pool_of(0,0,0,4,0,0); cost_choice c; c.modes={2,3,3}; target t{1,f.index_of(1,ring)};
   show("Confluence: two destroy modes may name the same artifact","yes",yn(play_card(f.b,0,i,{t,t},c)));
   engine_detail::grant_priority(f.b,1); F g=f; settle(f.b); show("2 damage & Ring destroyed","18/0",N(f.b.players[1].life)+"/"+N(f.count(1,"Sol Ring")));
   engine_detail::move_card(g.b,ring,{zone::graveyard}); settle(g.b); show("only target gone: the whole spell does nothing (608.2b)","20",N(g.b.players[1].life)); }
 { // Pyrokinesis: one target gone
   F f(e.deck,e.all); int a=f.field(1,"Oliphaunt"),b2=f.field(1,"Sentinel of the Nameless City"); int i=put_in_hand(f.b,0,f.get("Pyrokinesis")); f.b.players[0].mana=pool_of(0,0,0,6,0,0); cost_choice c; c.division={1,3}; CHECK(play_card(f.b,0,i,{target{1,f.index_of(1,a)},target{1,f.index_of(1,b2)}},c)); engine_detail::move_card(f.b,b2,{zone::hand}); settle(f.b); show("Pyrokinesis: other target gone, share stays 1","1",N(f.o(a)->damage_marked)); 
   F g(e.deck,e.all); int j=put_in_hand(g.b,0,g.get("Pyrokinesis")); g.b.players[0].mana=pool_of(0,0,0,6,0,0); show("Pyrokinesis with no targets can be cast (any number)","yes",yn(play_card(g.b,0,j,{target{}},{}))); }
 { // Chain Lightning at a planeswalker; copy retargeted to anything, copy chain
   F f(e.deck,e.all); int ch=f.field(1,"Chandra, Torch of Defiance"); f.o(ch)->counters["loyalty"]=3; f.b.players[1].mana=pool_of(0,0,0,2,0,0);
   int i=put_in_hand(f.b,0,f.get("Chain Lightning")); f.b.players[0].mana=pool_of(0,0,0,1,0,0); CHECK(play_card(f.b,0,i,{target{1,f.index_of(1,ch)}})); pass_pair(f.b);
   show("Chain Lightning killed the planeswalker; its controller is asked","1",N(mana_payment_player(f.b))); f.b.players[1].mana=pool_of(0,0,0,2,0,0);
   settle(f.b,[](const Battle&,const game_action&a){ if(auto*c=std::get_if<copy_action>(&a.payload)) return c->targets.size()&&c->targets[0].permanent_id==0&&c->targets[0].permanent_index==-1&&c->targets[0].player_index==0; return false; }); show("copy hits you","17",N(f.b.players[0].life)); }
 { // Impractical Joke + protection
   F f(e.deck,e.all); int em=f.field(1,"Emrakul, the Aeons Torn"); int i=put_in_hand(f.b,0,f.get("Impractical Joke")); f.b.players[0].mana=pool_of(0,0,0,1,0,0); show("Joke can't target Emrakul","no",yn(play_card(f.b,0,i,{target{1,f.index_of(1,em)}}))); CHECK(play_card(f.b,0,i,{target{}})); settle(f.b); cost_choice c; c.modes={1,1,1}; i=put_in_hand(f.b,0,f.get("Fiery Confluence")); f.b.players[0].mana=pool_of(0,0,0,4,0,0); CHECK(play_card(f.b,0,i,{},c)); settle(f.b); show("Confluence after Joke damages Emrakul through protection","3",N(f.o(em)->damage_marked));
   F g(e.deck,e.all); em=g.field(1,"Emrakul, the Aeons Torn"); i=put_in_hand(g.b,0,g.get("Fiery Confluence")); g.b.players[0].mana=pool_of(0,0,0,4,0,0); CHECK(play_card(g.b,0,i,{},c)); settle(g.b); show("without Joke: prevented","0",N(g.o(em)->damage_marked)); }
 { // Breach in the end step: sacrificed at the NEXT end step
   F f(e.deck,e.all); f.b.players[0].hand.clear(); put_in_hand(f.b,0,f.get("Worldspine Wurm")); advance_to(f.b,turn_step::end); CHECK(f.play(0,"Through the Breach",pool_of(0,0,0,1,0,4))); settle(f.b); int w=f.first(0,"Worldspine Wurm"); show("Breach puts Wurm in with haste","yes",yn(f.kw(w,keyword::haste))); advance_to(f.b,turn_step::upkeep); show("cast in the end step: still there next turn","yes",yn(f.o(w))); advance_to(f.b,turn_step::end); resolve_pending(f.b); show("sacrificed next end step; 3 Wurm tokens","no/3",yn(f.o(w))+"/"+N(f.count(0,"Wurm"))); show("shuffled back","1",N(libc(f.b,0,"Worldspine Wurm"))); }
 { // Unholy Heat: 3 types + itself = not delirium; artifact creature counts two
   F f(e.deck,e.all); add_to_graveyard(f.b,0,f.get("Forest")); add_to_graveyard(f.b,0,f.get("Walking Ballista")); int t=f.field(1,"Oliphaunt"); int i=put_in_hand(f.b,0,f.get("Unholy Heat")); f.b.players[0].mana=pool_of(0,0,0,1,0,0); F g=f; CHECK(play_card(f.b,0,i,{target{1,f.index_of(1,t)}})); settle(f.b); show("land+artifact creature = 3 types, 2 damage","2",N(f.o(t)?f.o(t)->damage_marked:-1)); add_to_graveyard(g.b,0,g.get("Fable of the Mirror-Breaker")); CHECK(play_card(g.b,0,i,{target{1,g.index_of(1,t)}})); settle(g.b); show("4 types: 6 damage kills a 6/4","gone",g.o(t)?"alive":"gone"); }
 { // Suplex with Vaultborn/Primus persist: exile
   F f(e.deck,e.all); int t=f.field(1,"Haywire Mite"); int i=put_in_hand(f.b,0,f.get("Suplex")); f.b.players[0].mana=pool_of(0,0,0,2,0,0); cost_choice c; c.modes={1}; CHECK(play_card(f.b,0,i,{target{1,f.index_of(1,t)}},c)); settle(f.b); show("Suplex: exiled Mite, no life","1/20",N(exc(f.b,"Haywire Mite"))+"/"+N(f.b.players[1].life)); }
 { // Cori-Steel + tapped-out: attach
   F f(e.deck,e.all); int t=f.field(0,"Goblin Bombardment"); int m=f.field(0,"Elvish Mystic"); CHECK(act_on(f,0,t,-2,{})); settle(f.b); show("Bombardment ping","19",N(f.b.players[1].life)); (void)m; }
 { // Legend extruder can't sac itself; Pyroblast on a copy? Pyroblast vs blue permanent that's multicolour
   F f(e.deck,e.all); int x=f.field(0,"Legion Extruder"); show("Extruder alone: no activation","0",N(nact(f,0,x,rich()))); f.field(0,"Mox Ruby"); show("with a Mox: one","1",N(nact(f,0,x,rich()))); }
 { // Wheel
   F f(e.deck,e.all); f.b.players[1].library.resize(3); CHECK(f.cast("Wheel of Fortune",pool_of(0,0,0,1,0,2))); settle(f.b); show("Wheel decks the opponent","game over",f.b.step==turn_step::game_over?"game over":"no"); }
 std::cout<<failed<<" setup failures\n"; }
