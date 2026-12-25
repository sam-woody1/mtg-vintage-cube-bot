static std::string gy(Battle& b,int id){ std::map<std::string,int> m; for(auto&a:legal_game_actions(b)) if(auto*c=std::get_if<graveyard_cast_action>(&a.payload)) if(c->object_id==id){ std::string s="[x"+N(c->choice.exile_ids.size())+" d"+N(c->choice.discard_ids.size())+(c->choice.kicked?" kicked":"")+(c->choice.adventure?" adv":"")+(c->choice.back_face?" back":"")+(c->choice.option?" opt"+N(c->choice.option):"")+(c->choice.graveyard_play?" play":"")+" pitch"+N(c->choice.pitch_ids.size())+"]"; m[s]++; } std::string r; for(auto&p:m) r+=p.first+"*"+N(p.second)+" "; return r.empty()?"none":r; }
void probe(){ Env e;
 { F f(e.deck,e.all); f.field(0,"Six"); int s=add_to_graveyard(f.b,0,f.get("Endurance")); 
   set_hand(f.b,0,{f.get("Forest"),f.get("Grizzly Bear"),f.get("Lightning Bolt")}); f.b.players[0].mana=pool_of(0,0,0,0,9,9);
   engine_detail::grant_priority(f.b,0);
   std::cout<<"Six, my turn, Endurance retrace: "<<gy(f.b,s)<<"\n";
   cost_choice c; c.option=1; c.discard_ids={f.b.players[0].hand[0].id}; c.pitch_ids={f.b.players[0].hand[1].id}; f.b.players[0].mana={}; 
   show("retrace + evoke (exile a green card) Endurance","yes",yn(cast_from_graveyard(f.b,0,s,{},std::nullopt,c))); }
 { F f(e.deck,e.all); f.field(0,"Six"); int s=add_to_graveyard(f.b,0,f.get("Brazen Borrower")); int sh=add_to_graveyard(f.b,0,f.get("Embereth Shieldbreaker")); int lb=add_to_graveyard(f.b,0,f.get("Lightning Bolt")); int land=add_to_graveyard(f.b,0,f.get("Forest"));
   int k=add_to_graveyard(f.b,0,f.get("Tear Asunder")); int tc=add_to_graveyard(f.b,0,f.get("King T'Challa")); f.field(1,"Sol Ring");
   set_hand(f.b,0,{f.get("Forest")}); f.b.players[0].mana=pool_of(9,9,9,9,9,9); engine_detail::grant_priority(f.b,0);
   std::cout<<"Six: Borrower "<<gy(f.b,s)<<" | Shieldbreaker "<<gy(f.b,sh)<<" | Bolt "<<gy(f.b,lb)<<" | Forest "<<gy(f.b,land)<<" | Tear "<<gy(f.b,k)<<" | T'Challa "<<gy(f.b,tc)<<"\n";
   f.next_upkeep_of(1); set_hand(f.b,0,{f.get("Forest")}); f.b.players[0].mana=pool_of(9,9,9,9,9,9); engine_detail::grant_priority(f.b,0); std::cout<<"  opponent's turn: Borrower "<<gy(f.b,s)<<"\n"; }
 { F f(e.deck,e.all); f.field(0,"Underworld Breach"); f.field(1,"Sol Ring"); f.field(1,"Grizzly Bear");
   std::map<std::string,int> ids; for(std::string n:{"Brazen Borrower","Embereth Shieldbreaker","King T'Challa","Life","Tear Asunder","Faithless Looting","Firebolt","Lotus Bloom","Endurance","Lightning Bolt","Forest","Black Lotus","Burst Lightning","Fury"}) try{ ids[n]=add_to_graveyard(f.b,0,f.get(n)); }catch(...){ std::cout<<"(no "<<n<<")\n"; }
   set_hand(f.b,0,{f.get("Lightning Bolt")}); f.b.players[0].mana=pool_of(9,9,9,9,9,9); engine_detail::grant_priority(f.b,0);
   for(auto&p:ids) std::cout<<"Breach "<<p.first<<": "<<gy(f.b,p.second)<<"\n";
   std::vector<int> ex{ids["Black Lotus"],ids["Forest"],ids["Endurance"]};
   { F g=f; cost_choice c; c.exile_ids=ex; g.b.players[0].mana=pool_of(0,0,0,1,0,0);
     show("Breach: escape Faithless Looting for {R} (its flashback is {2}{R})","yes",yn(cast_from_graveyard(g.b,0,ids["Faithless Looting"],{},std::nullopt,c))); resolve_pending(g.b);
     }
   { F g=f; cost_choice c; c.exile_ids=ex; c.adventure=true; show("Breach: escape Embereth Shieldbreaker's Battle Display","yes",yn(cast_from_graveyard(g.b,0,ids["Embereth Shieldbreaker"],{target{1,0}},std::nullopt,c))); }
   { F g=f; cost_choice c; c.exile_ids=ex; g.b.players[0].mana=pool_of(0,0,0,1,0,0); CHECK(cast_from_graveyard(g.b,0,ids["Lightning Bolt"],{P(1)},std::nullopt,c)); resolve_pending(g.b); bool in=false; for(auto&x:g.b.players[0].graveyard) in|=x.source->card_name=="Lightning Bolt"; show("escaped Bolt goes back to the graveyard","yes",yn(in)); }
   { F g=f; int br=g.first(0,"Underworld Breach"); advance_to(g.b,turn_step::end); resolve_pending(g.b); show("Breach sacrificed at the end step","yes",yn(!g.o(br))); }
 }
 std::cout<<failed<<" setup failures\n"; }
