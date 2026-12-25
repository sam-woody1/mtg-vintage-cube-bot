static std::string offers(Battle& b){ std::string s; for(auto&a:legal_game_actions(b)){ if(auto*c=std::get_if<permitted_cast_action>(&a.payload)) s+=std::string("[cast")+(c->choice.kicked?" kicked":"")+(c->choice.adventure?" adventure":"")+(c->choice.back_face?" back":"")+(c->choice.option?" option"+N(c->choice.option):"")+" t"+N(c->targets.size())+"]"; else if(std::holds_alternative<optional_action>(a.payload)) s+="[no]"; } return s; }
void probe(){ Env e;
 for(std::string n:{"Brazen Borrower","Embereth Shieldbreaker","King T'Challa","Life","Burst Lightning","Tear Asunder","Force of Will","Solitude","Walking Ballista"}){
   try{ find_card(e.all,n);}catch(...){ std::cout<<"no "<<n<<"\n"; continue; }
   F f(e.deck,e.all); f.field(1,"Sol Ring"); f.field(1,"Grizzly Bear"); add_to_graveyard(f.b,0,f.get("Grizzly Bear"));
   put_on_library_top(f.b,1,f.get("Forest")); put_on_library_top(f.b,0,f.get(n)); 
   int i=put_in_hand(f.b,0,f.get("Etali, Primal Conqueror")); (void)i;
   f.b.players[1].library.clear();
   f.b.players[0].hand.pop_back();
   CHECK(f.cast("Etali, Primal Conqueror",pool_of(0,0,0,2,0,5))); f.b.players[0].mana=pool_of(9,9,9,9,9,9);
   auto v=optional_choice_for(f.b,0); std::cout<<n<<": asked "<<yn(v&&v->cast_object_id)<<" "<<offers(f.b)<<"\n";
   if(v&&v->cast_object_id){ cost_choice a; a.adventure=true; cost_choice bf; bf.back_face=true; cost_choice k; k.kicked=true; 
     std::vector<target> art{at(f.first(1,"Sol Ring"))}, artp{target{1,f.index_of(1,f.first(1,"Sol Ring"))}};
     {F g=f; std::cout<<"   adventure with target: "<<yn(cast_during_resolution(g.b,0,v->cast_object_id,artp,std::nullopt,0,a))<<"\n";}
     {F g=f; std::cout<<"   back face: "<<yn(cast_during_resolution(g.b,0,v->cast_object_id,{},std::nullopt,0,bf))<<"\n";}
     {F g=f; std::cout<<"   kicked at player: "<<yn(cast_during_resolution(g.b,0,v->cast_object_id,{P(1)},std::nullopt,0,k))<<"\n";}
     {F g=f; std::cout<<"   kicked at artifact: "<<yn(cast_during_resolution(g.b,0,v->cast_object_id,artp,std::nullopt,0,k))<<"\n";}
   } }
 // opponent cards: order
 { F f(e.deck,e.all); put_on_library_top(f.b,0,f.get("Sol Ring")); put_on_library_top(f.b,1,f.get("Grizzly Bear")); CHECK(f.cast("Etali, Primal Conqueror",pool_of(0,0,0,2,0,5)));
   auto v=event_choice_for(f.b,0); show("Etali asks which card to cast first: no more, or either card","3",N(v?(long long)v->options.size():0)); }
 std::cout<<failed<<" setup failures\n"; }
