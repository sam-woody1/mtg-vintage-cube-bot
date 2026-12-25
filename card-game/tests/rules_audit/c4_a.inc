MAIN(
{ std::cout<<"Frog attacks planeswalker\n"; F f(deck,all); int frog=f.field(0,"Psychic Frog"); int pw=f.field(1,"Karn, Scion of Urza"); f.o(pw)->counters["loyalty"]=5;
  f.clearhands(); EXP("attack pw",f.attack({frog},{pw})); f.settle(); int h=f.hs(0); advance_to(f.b,turn_step::end_combat); f.settle();
  EXP("loyalty 4",f.counters(pw,"loyalty")==4); EXP("drew 1 for combat damage to a planeswalker; hand "+std::to_string(f.hs(0)-h),f.hs(0)==h+1);
}
{ std::cout<<"Frog attacks player\n"; F f(deck,all); int frog=f.field(0,"Psychic Frog"); EXP("attack",f.attack({frog})); int h=f.hs(0); advance_to(f.b,turn_step::end_combat); f.settle(); EXP("drew 1",f.hs(0)==h+1);}
{ std::cout<<"Sculler vs One Ring protection\n"; F f(deck,all); f.p(1).protection_from_everything=true; put_in_hand(f.b,1,f.get("Lightning Bolt"));
  EXP("cast",f.cst(0,"Tidehollow Sculler",pool_of(1,0,1,0,0,0))); f.one(); f.show("sculler etb"); f.settle(); f.show("after"); f.settle(); EXP("no target: nothing exiled, exile="+std::to_string(f.b.exile.size()), f.b.exile.empty()&&current_decision(f.b).kind==decision_kind::priority); }
{ std::cout<<"Real One Ring: opp casts ring, then I sculler\n"; F f(deck,all); advance_to(f.b,turn_step::end); f.clearhands(); advance_to(f.b,turn_step::upkeep); advance_to(f.b,turn_step::main1); EXP("active 1",f.b.active_player==1);
  EXP("ring",f.cst(1,"The One Ring",pool_of(0,0,0,0,0,4))); f.settle(); EXP("prot",f.p(1).protection_from_everything);
  f.p(1).hand.clear(); put_in_hand(f.b,1,f.get("Lightning Bolt")); advance_to(f.b,turn_step::cleanup); advance_to(f.b,turn_step::main1); EXP("active 0",f.b.active_player==0); f.p(0).hand.clear(); int h=f.hs(1);
  EXP("cast",f.cst(0,"Tidehollow Sculler",pool_of(1,0,1,0,0,0))); f.one(); f.settle(); f.show("sculler"); for(int i=0;i<3&&current_decision(f.b).kind==decision_kind::hand_choice;i++){auto l=f.L(); apply_game_action(f.b,l.back());} f.settle(); EXP("hand untouched "+std::to_string(f.hs(1)),f.hs(1)==h); }
{ std::cout<<"Cloak and Dagger vs protection\n"; F f(deck,all); f.p(1).protection_from_everything=true; put_in_hand(f.b,1,f.get("Lightning Bolt"));
  EXP("cast",f.cst(0,"Cloak and Dagger, Entwined",pool_of(1,0,1,0,0,1))); f.one(); f.show("etb"); f.nth(0); f.settle(); f.show("x"); EXP("ability had no legal opponent target",current_decision(f.b).kind==decision_kind::priority); }
{ std::cout<<"Cloak: creature target leaves, opponent still legal\n"; F f(deck,all); int bear=f.field(1,"Grizzly Bear"); int bl=put_in_hand(f.b,1,f.get("Lightning Bolt")); (void)bl;
  EXP("cast",f.cst(0,"Cloak and Dagger, Entwined",pool_of(1,0,1,0,0,1))); f.one(); EXP("t",choose_trigger(f.b,0,0,{target{1,f.index_of(1,bear)}})); 
  EXP("bolt own bear in response",(f.pass(),f.cst(1,"Lightning Bolt",pool_of(0,0,0,1,0,0),{O(bear)}))); f.one(); EXP("bear gone",!f.o(bear)); f.one(); f.show("cloak resolving"); EXP("still resolves (opponent is a legal target)",(int)current_decision(f.b).kind==(int)decision_kind::game_event||current_decision(f.b).kind!=decision_kind::priority);}
{ std::cout<<"She-Hulk decline then later damage\n"; F f(deck,all); int sh=f.field(0,"Jennifer Walters"); f.p(0).mana=pool_of(2,0,0,0,1,3); EXP("tr",f.act(0,activate_action{sh,1,{},{}})); f.settle(); EXP("6/6",f.pw(sh)==6);
  int b1=f.field(0,"Grizzly Bear"); EXP("bolt",f.cst(0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{O(b1)})); f.one(); f.show("trigger1"); EXP("tgt",choose_trigger(f.b,0,0,{P(1)})); f.one(); f.show("may"); EXP("decline",f.pick("no")||f.nth(1)); 
  f.settle(); int b2=f.field(0,"Grizzly Bear"); EXP("bolt2",f.cst(0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{O(b2)})); f.one(); EXP("triggers again after declining (603.2h)",trigger_choice_player(f.b)==0); f.show(); }
{ std::cout<<"Bankbuster dies in response to last activation\n"; F f(deck,all); int bb=f.field(0,"Reckoner Bankbuster"); f.o(bb)->counters["charge"]=1; int h=f.hs(0); EXP("act",f.ab(0,bb,1,{},pool_of(0,0,0,0,0,2))); f.pass(); EXP("destroy",f.ab(1,f.field(1,"Cathar Commando"),1,{O(bb)},pool_of(0,0,0,0,0,1))); f.settle(); EXP("gone",!f.o(bb)); EXP("drew",f.hs(0)>=h+1); EXP("treasure+pilot from last known info: "+std::to_string(f.count(0,"Treasure"))+"/"+std::to_string(f.count(0,"Pilot")),f.count(0,"Treasure")==1&&f.count(0,"Pilot")==1);}
)
