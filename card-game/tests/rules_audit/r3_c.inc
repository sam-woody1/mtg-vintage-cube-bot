bool cast_offered(Q& g){ for(auto&a:legal_game_actions(g.b)) if(auto*x=std::get_if<permitted_cast_action>(&a.payload)){ return g.b.exile.size()&&apply_game_action(g.b,a);} return false; }
void probe(){ SETUP
 for(int tef=0;tef<2;tef++) run(tef?"cascade under Teferi":"cascade control",[&]{ Q g(deck,all); g.clear_hands(); if(tef) g.walker(1,"Teferi, Time Raveler"); 
  put_on_library_top(g.b,0,g.get("Llanowar Elves")); int id=g.put(0,"Bloodbraid Challenger"); g.b.players[0].mana=lots(); g.A(0,play_action{id}); bool did=false;
  for(int i=0;i<30;i++){ if(g.kind().substr(0,8)!="priority"&&cast_offered(g)){did=true;} else if(!g.step1())break; }
  int n=g.first(0,"Llanowar Elves"); if(tef) expect(!n,"cascade spell can't be cast under opposing Teferi",n?"was cast":"not cast"); else expect(n,"control: cascade casts"); });
 for(int tef=0;tef<2;tef++) run(tef?"Etali under Teferi":"Etali control",[&]{ Q g(deck,all); g.clear_hands(); if(tef) g.walker(1,"Teferi, Time Raveler"); 
  put_on_library_top(g.b,0,g.get("Llanowar Elves")); put_on_library_top(g.b,1,g.get("Llanowar Elves")); int id=g.put(0,"Etali, Primal Conqueror"); g.b.players[0].mana=lots(); g.A(0,play_action{id}); 
  for(int i=0;i<30;i++){ if(g.kind().substr(0,8)!="priority"&&cast_offered(g)){} else if(!g.step1())break; }
  int n=g.count(0,"Llanowar Elves"); expect(n==(tef?0:2),"Etali casts",S_(n)); });
 run("daybound token at night",[&]{ Q g(deck,all); g.clear_hands(); int opp=g.field(1,"Outland Liberator"); g.cast_all(0,"Fractured Identity",{P(opp)}); int t=g.b.players[0].battlefield.back().id; int own=g.field(0,"Outland Liberator");
  g.next_upkeep_of(1); g.next_upkeep_of(0); g.next_upkeep_of(1);
  auto*a=find_permanent(g.b,t),*c=find_permanent(g.b,own); std::cout<<"  time "<<(int)g.b.time_of_day<<" real: "<<(c?c->source->card_name:"gone")<<"\n"; expect(a&&c&&a->source->card_name==c->source->card_name,"token follows day/night",a?a->source->card_name:"gone"); });
 for(int k=0;k<2;k++) run(k?"token TNN":"cast TNN",[&]{ Q g(deck,all); g.clear_hands(); int id=0; g.verbose=true;
  if(k){int o=g.field(1,"True-Name Nemesis"); g.cast_all(0,"Fractured Identity",{P(o)});} else g.cast_all(0,"True-Name Nemesis"); id=g.b.players[0].battlefield.back().id; auto*p=find_permanent(g.b,id); expect(p->chosen_player>=0,"a player was chosen",S_(p->chosen_player)); });
 run("Metamorph copying True-Name / Revoker asks choice",[&]{ Q g(deck,all); g.clear_hands(); g.field(1,"True-Name Nemesis"); g.verbose=true; g.cast_all(0,"Phyrexian Metamorph"); g.dump(0); g.dump(1); std::cout<<g.in_gy(0,"Phyrexian Metamorph")<<"\n"; if(g.b.players[0].battlefield.size()) expect(g.b.players[0].battlefield.back().chosen_player>=0,"chosen"); });
 run("shock land copies: token? via Mirror",[&]{});
 DONE; }
