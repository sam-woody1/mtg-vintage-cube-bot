std::vector<int> acts(Q& g,int p,int id){ std::vector<int> r; if(g.kind()!="priority/"+S_(p)) return r; for(auto&a:legal_game_actions(g.b)) if(auto*x=std::get_if<activate_action>(&a.payload)) if(x->object_id==id&&(r.empty()||r.back()!=x->ability_index)) r.push_back(x->ability_index); return r;}
bool prepared(Q& g,int p,int id){ g.b.players[p].mana=lots(); for(auto&a:legal_game_actions(g.b)) if(auto*x=std::get_if<prepared_cast_action>(&a.payload)) if(x->object_id==id) return true; return false;}
void probe(){ SETUP
 run("Token copy of Concealing Curtains can transform (707.8a)",[&]{ Q g(deck,all); g.clear_hands();
  int own=g.field(0,"Concealing Curtains"); int opp=g.field(1,"Concealing Curtains");
  g.b.players[0].mana=lots(); auto o=acts(g,0,own); std::cout<<"  own card abilities "<<o.size()<<"\n";
  g.cast_all(0,"Fractured Identity",{P(opp)}); int tok=0; for(auto&x:g.b.players[0].battlefield) if(x.id!=own&&x.source->card_name=="Concealing Curtains") tok=x.id;
  g.b.players[0].mana=lots(); auto t=acts(g,0,tok); expect(tok&&!t.empty(),"token copy offers transform",S_(t.size()));
  if(!t.empty()){ g.act(0,tok,t[0]); auto*p=find_permanent(g.b,tok); expect(p&&p->source->card_name!="Concealing Curtains","token copy transformed",p?p->source->card_name:"gone"); }
  g.act(0,own,o[0]); auto*q=find_permanent(g.b,own); std::cout<<"  control: real card is now "<<q->source->card_name<<"\n"; });
 run("Token copy of daybound creature transforms at night (712.7,702.145)",[&]{ Q g(deck,all); g.clear_hands();
  int opp=g.field(1,"Reckless Stormseeker"); g.cast_all(0,"Fractured Identity",{P(opp)}); int t=g.first(0,"Reckless Stormseeker"); int own=g.field(0,"Reckless Stormseeker");
  for(int i=0;i<4;i++){ const int p=1-g.b.active_player; for(int k=0;k<60&&!(g.b.active_player==p&&g.b.step==turn_step::upkeep);k++){ advance_one(g.b); g.clear_hands(); } } 
  auto*a=find_permanent(g.b,t),*c=find_permanent(g.b,own); std::cout<<"  time "<<(int)g.b.time_of_day<<" real: "<<(c?c->source->card_name:"gone")<<"\n"; expect(a&&c&&a->source->card_name==c->source->card_name,"token follows day/night",a?a->source->card_name:"gone"); });
 run("Copies of prepared creature (723.2b)",[&]{ Q g(deck,all); g.clear_hands(); int opp=g.field(1,"Vastlands Scavenger");
  g.cast_all(0,"Vastlands Scavenger"); int own=g.first(0,"Vastlands Scavenger"); std::cout<<"  control real: "<<prepared(g,0,own)<<"\n";
  g.cast_all(0,"Fractured Identity",{P(opp)}); int t=g.b.players[0].battlefield.back().id; expect(prepared(g,0,t),"token copy enters prepared"); 
  g.verbose=true; g.cast_all(0,"Phyrexian Metamorph"); auto&m=g.b.players[0].battlefield.back(); std::cout<<"  metamorph is "<<m.source->card_name<<"\n"; expect(prepared(g,0,m.id),"Metamorph copy enters prepared"); });
 run("Token copy of Baloth Prime enters tapped with stun",[&]{ Q g(deck,all); g.clear_hands(); int o=g.field(1,"Baloth Prime"); g.cast_all(0,"Fractured Identity",{P(o)}); auto&p=g.b.players[0].battlefield.back();
  expect(p.tapped&&p.counter_count("stun")==6,"tapped with six stun counters",S_(p.tapped)+" "+S_(p.counter_count("stun"))); });
 run("Token copy of True-Name Nemesis: choose a player",[&]{ Q g(deck,all); g.clear_hands(); int o=g.field(1,"Phyrexian Revoker"); g.verbose=true; g.cast_all(0,"Fractured Identity",{P(o)}); g.show("after"); 
  int me=g.field(0,"Llanowar Elves"); (void)me; });
 run("Token copy of Phyrexian Metamorph copy keeps enter-as-copy? (uncopied)",[&]{ Q g(deck,all); g.clear_hands(); });
 run("Teferi: opponent's cascade",[&]{ Q g(deck,all); g.clear_hands(); g.walker(1,"Teferi, Time Raveler"); 
  put_on_library_top(g.b,0,g.get("Dark Confidant")); int id=g.put(0,"Bloodbraid Challenger"); g.b.players[0].mana=lots(); g.A(0,play_action{id}); 
  for(int i=0;i<30&&g.b.players[0].battlefield.size()<1&&!g.b.priority.stack.empty();i++) if(!g.step1())break; g.settle();
  int n=g.first(0,"Dark Confidant"); expect(!n,"cascade spell can't be cast under Teferi (not sorcery timing)",n?"was cast":"not cast"); });
 DONE; }
