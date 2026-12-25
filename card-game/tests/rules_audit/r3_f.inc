void probe(){ SETUP
 cost_choice adv; adv.adventure=true; cost_choice bk; bk.back_face=true;
 run("Yawgmoth's Will: other faces from the graveyard",[&]{ Q g(deck,all); g.clear_hands(); int e=g.field(1,"Black Lotus"); (void)e;
  int bb=add_to_graveyard(g.b,0,g.get("Brazen Borrower")), es=add_to_graveyard(g.b,0,g.get("Embereth Shieldbreaker")), ld=add_to_graveyard(g.b,0,g.get("Life")), mo=add_to_graveyard(g.b,0,g.get("Monica Rambeau")), cr=add_to_graveyard(g.b,0,g.get("True-Name Nemesis"));
  g.cast_all(0,"Yawgmoth's Will"); g.b.players[0].mana=lots(); g.b.players[0].life=20;
  auto T=[&](int id,std::vector<target> t,cost_choice c){ for(int gp=0;gp<2;gp++){c.graveyard_play=gp; if(g.L(0,graveyard_cast_action{id,t,std::nullopt,c})) return true;} return false; };
  expect(T(bb,{},{}),"Brazen Borrower (front) castable");
  expect(T(bb,{P(e)},adv),"Petty Theft castable from graveyard (716.3, Will)");
  expect(T(es,{P(e)},adv),"Battle Display castable from graveyard");
  expect(T(ld,{},{}),"Life half castable"); expect(T(ld,{G(cr)},bk),"Death half castable from graveyard (709.3)");
  expect(T(mo,{},{}),"Monica castable"); expect(T(mo,{},bk),"Photon (modal back face) castable (712.8b)"); 
  int k=0; for(auto&a:legal_game_actions(g.b)) if(auto*x=std::get_if<graveyard_cast_action>(&a.payload)) if(x->choice.adventure||x->choice.back_face) k++; std::cout<<"  listed other-face casts from graveyard: "<<k<<"\n"; });
 run("impulse exile (Laelia): Petty Theft / Death / Photon",[&]{ for(std::string n:{"Brazen Borrower","Life","Monica Rambeau"}) { Q g(deck,all); g.clear_hands(); int e=g.field(1,"Black Lotus"); int cr=add_to_graveyard(g.b,0,g.get("True-Name Nemesis")); int l=g.field(0,"Laelia, the Blade Reforged"); put_on_library_top(g.b,0,g.get(n));
   g.to(turn_step::declare_attackers); g.A(0,attack_action{{l}}); g.settle(); g.to(turn_step::main2); g.b.players[0].mana=lots(); int id=g.eid(n); bool f=false,o=false; for(auto&pm:g.b.cast_permissions){ f|=g.L(0,permitted_cast_action{id,pm.id,{},std::nullopt,{}}); 
     cost_choice c=n[0]=='B'?adv:bk; o|=g.L(0,permitted_cast_action{id,pm.id,n[0]=='B'?std::vector<target>{P(e)}:n[0]=='L'?std::vector<target>{G(cr)}:std::vector<target>{},std::nullopt,c}); }
   std::cout<<"  "<<n<<" exiled="<<id<<" front ok="<<f<<"\n"; expect(o,"other face of "+n+" castable from exile"); } });
 run("Split card: Dark Confidant life loss",[&]{ Q g(deck,all); g.field(0,"Dark Confidant"); g.next_upkeep_of(1); g.b.players[0].life=20; put_on_library_top(g.b,0,g.get("Life")); 
   g.b.players[0].hand.clear(); g.b.players[1].hand.clear(); g.to(turn_step::cleanup); g.to(turn_step::upkeep); g.settle(); g.show("up"); expect(g.b.players[0].life==17,"loses 3",S_(20-g.b.players[0].life)); });
 DONE; }
