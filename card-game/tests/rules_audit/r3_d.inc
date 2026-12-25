bool prepared(Q& g,int id){ g.b.players[0].mana=lots(); for(auto&a:legal_game_actions(g.b)) if(auto*x=std::get_if<prepared_cast_action>(&a.payload)) if(x->object_id==id) return true; return false;}
void probe(){ SETUP
 run("Metamorph copying TNN",[&]{ Q g(deck,all); g.clear_hands(); g.field(1,"True-Name Nemesis"); g.verbose=true;g.repl=1; g.cast_all(0,"Phyrexian Metamorph"); g.dump(0); if(g.b.players[0].battlefield.size()) expect(g.b.players[0].battlefield.back().chosen_player>=0,"chosen"); });
 run("Metamorph copying prepared",[&]{ Q g(deck,all); g.clear_hands(); g.field(1,"Vastlands Scavenger"); g.repl=1; g.cast_all(0,"Phyrexian Metamorph"); g.dump(0); if(g.b.players[0].battlefield.size()) expect(prepared(g,g.b.players[0].battlefield.back().id),"prepared"); });
 run("Metamorph copying Curtains then transform",[&]{ Q g(deck,all); g.clear_hands(); g.field(1,"Concealing Curtains"); g.repl=1; g.cast_all(0,"Phyrexian Metamorph"); g.dump(0); int id=g.b.players[0].battlefield.back().id; g.act(0,id,1); g.dump(0); 
   expect(g.now(id).stats.power==0,"Metamorph (not double-faced) copying Curtains doesn't transform (712.10)"); });
 run("Token copy of Metamorph-as-Elves; Metamorph copying Metamorph copy",[&]{ Q g(deck,all); g.clear_hands(); g.field(1,"Llanowar Elves"); g.repl=1; g.cast_all(0,"Phyrexian Metamorph"); g.dump(0); g.b.players[0].mana=lots(); int id=g.b.players[0].battlefield.back().id;
   g.cast_all(1,"Fractured Identity",{P(id)}); g.dump(1);
   for(auto&x:g.b.players[1].battlefield) if(x.id!=0&&x.source->card_name=="Llanowar Elves") std::cout<<"  artifact "<<x.source->has_type(card_type::artifact)<<"\n"; });
 run("Token copy of tapped creature w/ counters doesn't copy status",[&]{ Q g(deck,all); g.clear_hands(); int o=g.field(1,"Walking Ballista"); find_permanent(g.b,o)->counters["+1/+1"]=3; find_permanent(g.b,o)->tapped=true; g.cast_all(0,"Fractured Identity",{P(o)}); g.dump(0); expect(g.b.players[0].battlefield.empty(),"Ballista copy X=0 dies"); });
 DONE; }
