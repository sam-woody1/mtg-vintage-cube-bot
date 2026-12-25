MAIN(
 {std::cout<<"Mana Drain vs X spell\n"; F f(deck,all);
  cost_choice c;c.x=3;
  bool k=f.cst(0,"Jacked Rabbit",pool_of(1,0,0,0,0,4),{},c); EXP("cast X=3 rabbit",k); int id=f.topid();
  f.pass(); bool d=f.cst(1,"Mana Drain",pool_of(0,2,0,0,0,0),{S(id)}); EXP("drain cast",d);
  f.one(); std::cout<<zones_of(f,"Jacked Rabbit")<<"\n";
  f.clearhands(); f.b.players[1].mana={};
  for(int i=0;i<60&&!(f.b.active_player==1&&f.b.step==turn_step::main1);++i){f.clearhands();advance_one(f.b);}
  f.settle(); EQ("colorless mana",f.p(1).mana.colorless,5+0);
 }
 {std::cout<<"Jace -3 + Remand\n"; F f(deck,all);
  for(const char* ctr:{"Remand","Memory Lapse"}){
  F g(deck,all); int j=put_on_battlefield(g.b,0,find_card(all,"Jace, the Mind Sculptor")); (void)j;
  // use real Jace flip
  int v=g.field(0,"Jace, Vryn's Prodigy"); for(int i=0;i<5;i++)add_to_graveyard(g.b,0,g.get("Forest"));
  int bolt=add_to_graveyard(g.b,0,g.get("Lightning Bolt")); put_in_hand(g.b,0,g.get("Forest"));
  g.prio(0); EXP("loot",g.ab(0,v,1)); g.one(); 
  for(int i=0;i<4&&current_decision(g.b).kind!=decision_kind::priority;i++){auto l=g.L(); std::cout<<format_game_action(l[0])<<"\n"; apply_game_action(g.b,l[0]);}
  g.settle(); int w=g.first(0,"Jace, Telepath Unbound"); std::cout<<"walker "<<w<<" loyalty "<<g.counters(w,"loyalty")<<"\n";
  EXP("-3",g.ab(0,w,2,{G(bolt)})||g.ab(0,w,3,{G(bolt)})); g.settle();
  g.p(0).mana=pool_of(0,0,0,1,0,0); bool ok=false; for(auto&a:g.L()){auto s=format_game_action(a); if(std::holds_alternative<permitted_cast_action>(a.payload)||std::holds_alternative<graveyard_cast_action>(a.payload)){ok=apply_game_action(g.b,a);break;}}
  EXP("cast bolt from gy",ok); int id=g.topid(); g.pass(); EXP("counter",g.cst(1,ctr,pool_of(0,1,0,0,0,1),{S(id)})); g.one();
  std::cout<<ctr<<": bolt now "<<zones_of(g,"Lightning Bolt")<<"\n";
  }}
 {std::cout<<"Priest + Jace flip\n"; F g(deck,all); g.field(1,"Containment Priest");
  int v=g.field(0,"Jace, Vryn's Prodigy"); for(int i=0;i<6;i++)add_to_graveyard(g.b,0,g.get("Forest"));put_in_hand(g.b,0,g.get("Forest"));
  g.prio(0); EXP("loot",g.ab(0,v,1)); g.one(); for(int i=0;i<4&&current_decision(g.b).kind!=decision_kind::priority;i++)g.nth(0); g.settle();
  std::cout<<"Jace: "<<zones_of(g,"Jace, Telepath Unbound")<<"/"<<zones_of(g,"Jace, Vryn's Prodigy")<<"  (expected planeswalker on battlefield)\n"; EXP("jace flipped",g.first(0,"Jace, Telepath Unbound")!=0);
 }
 {std::cout<<"Serra Paragon + X\n"; F f(deck,all); f.field(0,"Serra Paragon"); add_to_graveyard(f.b,0,f.get("Jacked Rabbit")); add_to_graveyard(f.b,0,f.get("Walking Ballista"));
  f.p(0).mana=pool_of(10,0,0,0,0,0); f.prio(0); for(auto&a:f.L())std::cout<<"  "<<format_game_action(a)<<"\n";}
 {std::cout<<"Stern Scolding vs Adeline\n"; F f(deck,all); for(int i=0;i<4;i++)f.field(0,"Grizzly Bear");
  f.cst(0,"Adeline, Resplendent Cathar",pool_of(3,0,0,0,0,0)); int id=f.topid(); f.pass(); EXP("Scolding can't target Adeline (power 4, toughness 4)",!f.cst(1,"Stern Scolding",pool_of(0,1,0,0,0,0),{S(id)}));}
 {std::cout<<"Spellbinder vs One Ring\n"; F f(deck,all); f.b.players[1].protection_from_everything=true; put_in_hand(f.b,1,f.get("Lightning Bolt")); 
  EXP("cast",f.cst(0,"Elite Spellbinder",pool_of(3,0,0,0,0,0))); f.one(); f.show(); f.settle(); f.show("after"); }
 {std::cout<<"Flitterwing vs planeswalker\n"; F f(deck,all); int n=f.field(0,"Flitterwing Nuisance"); int w=f.field(1,"Narset, Parter of Veils"); f.o(w)->counters["loyalty"]=5;f.o(n)->counters["-1/-1"]=1; int h=f.hs(0); f.prio(0);
  for(int i=1;i<3;i++) if(f.ab(0,n,i,{},pool_of(0,1,0,0,0,5))){std::cout<<"ab "<<i<<"\n";break;} f.settle(); 
  EXP("att",f.attack({n},{w})); h=f.hs(0); advance_to(f.b,turn_step::end_combat); f.settle(); std::cout<<"loyalty "<<f.counters(w,"loyalty")<<"\n"; EQ("cards drawn",f.hs(0)-h,1);}
)
