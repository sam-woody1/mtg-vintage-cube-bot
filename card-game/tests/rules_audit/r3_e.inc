bool canplay(Q& g,int p,const std::string& n,std::vector<target> t={},cost_choice c={}){ int id=g.hid(p,n); if(!id) id=g.put(p,n); return g.L(p,play_action{id,t,c}); }
void probe(){ SETUP
 run("Chromatic Star for mana then sorcery (605.3a,601.2g,603.3)",[&]{ Q g(deck,all); g.clear_hands(); int st=g.field(0,"Chromatic Star"); g.field(0,"Mountain"); g.put(0,"Fractured Identity");
  int e=g.field(1,"Llanowar Elves"); g.b.players[0].mana=pool_of(0,1,0,0,0,4);
  for(auto&a:legal_game_actions(g.b)) if(std::get_if<mana_action>(&a.payload)) std::cout<<"   "<<format_game_action(a)<<"\n";
  bool ok=g.A(0,mana_action{st,1,0}); g.show("after star"); if(!ok) return; auto m=g.b.players[0].mana; std::cout<<"  W="<<m.white<<"\n";
  expect(canplay(g,0,"Fractured Identity",{P(e)}),"sorcery can be paid with Star's mana (its draw trigger waits until the spell is cast)"); });
 run("Black Lotus + Super Shredder then creature spell",[&]{ Q g(deck,all); g.clear_hands(); g.field(0,"Super Shredder"); int l=g.field(0,"Black Lotus"); g.put(0,"True-Name Nemesis");
  for(auto&a:legal_game_actions(g.b)) if(std::get_if<mana_action>(&a.payload)) std::cout<<"   "<<format_game_action(a)<<"\n";
  bool ok=g.A(0,mana_action{l,1,1}); g.show("after lotus"); std::cout<<ok<<" blue "<<g.b.players[0].mana.blue<<"\n"; expect(canplay(g,0,"True-Name Nemesis"),"can cast a creature with Lotus's mana while Shredder is out"); 
  g.prio(0); g.settle(); g.show("trigger resolved"); std::cout<<" mana left "<<g.b.players[0].mana.total()<<"\n"; expect(canplay(g,0,"True-Name Nemesis"),"...after the trigger resolves"); });
 DONE; }
