void probe(){ std::cout<<std::unitbuf; Env e;
 for(std::string n:{"Brazen Borrower","Embereth Shieldbreaker","King T'Challa","Tony Stark","Life"}){
   F f(e.deck,e.all); f.field(1,"Sol Ring"); f.field(1,"Mox Jet"); add_to_graveyard(f.b,0,f.get("Grizzly Bear")); put_on_library_top(f.b,0,f.get(n)); 
   CHECK(f.play(0,"The Legend of Roku",pool_of(0,0,0,2,0,2))); settle(f.b); int id=0; for(auto&x:f.b.exile) if(x.source->card_name==n) id=x.id; CHECK(id>0);
   int normal=0,other=0; f.b.players[0].mana=rich(); for(auto&a:legal_game_actions(f.b)) if(auto*x=std::get_if<permitted_cast_action>(&a.payload)) if(x->object_id==id){ if(x->choice.adventure||x->choice.back_face) ++other; else ++normal; }
   cost_choice c; if(n[0]=='B'||n[0]=='E') c.adventure=true; else c.back_face=true; std::vector<target> t; if(n[0]=='B'||n[0]=='E') t={target{1,0}}; if(n=="Life") t={G(f.b.players[0].graveyard.back().id)};
   F h=f; int k=put_in_hand(h.b,0,h.get(n)); h.b.players[0].mana=rich(); bool fromhand=play_card(h.b,0,k,t,c);
   show("Roku I exiled "+n+": other face castable (listed main "+N(normal)+", other "+N(other)+"; from hand "+yn(fromhand)+")","yes",yn(cast_with_permission(f.b,0,id,t,std::nullopt,0,c))); }
 for(std::string n:{"Sink into Stupor","Bridgeworks Battle"}){ (void)n; }
 for(auto&c:e.all) if(!c.is_face&&c.face_card&&c.face_card->has_type(card_type::land)&&c.face_card_id>4000&&!c.has_type(card_type::land)){ F f(e.deck,e.all); put_on_library_top(f.b,0,c); CHECK(f.play(0,"The Legend of Roku",pool_of(0,0,0,2,0,2))); settle(f.b); int id=0; for(auto&x:f.b.exile) if(x.source->card_name==c.card_name) id=x.id; cost_choice ch; ch.back_face=true; show("Roku I exiled "+c.card_name+": play its land face","yes",yn(cast_with_permission(f.b,0,id,{},std::nullopt,0,ch))); }
 std::cout<<failed<<" setup failures\n"; }
