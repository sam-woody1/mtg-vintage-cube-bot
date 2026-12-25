void probe(){ SETUP
 run("Mana Drain on X spell",[&]{ Q g(deck,all); g.clear_hands();
  cost_choice c; c.x=2; g.play(0,"Walking Ballista",{},c); int s=g.top(); g.prio(1);
  g.play(1,"Mana Drain",{S(s)}); g.settle(); g.b.players[1].mana={}; g.b.players[0].mana={};
  g.next_upkeep_of(1); g.to(turn_step::main1); g.settle(); auto m=g.b.players[1].mana;
  int t=0; t=m.colorless; expect(t==4,"Drain on Ballista X=2 gives 4 colourless",S_(t)); });
 run("Mana Drain on Life//Death half",[&]{ Q g(deck,all); g.clear_hands();
  g.play(0,"Life // Death"); g.show("x"); });
 run("Spellseeker filter on Life // Death (MV 3)",[&]{ Q g(deck,all); g.clear_hands(); 
  for(auto&n:{"Life"}) try{ std::cout<<g.get(n).mana_value()<<" cost "<<g.get(n).cost.mana_value()<<"\n";}catch(...){}
  put_on_library_top(g.b,0,g.get("Life")); g.play(0,"Spellseeker");
  for(int i=0;i<10&&g.kind().find("library")!=0;i++) g.step1(); g.show("search"); bool found=false;
  for(auto&a:legal_game_actions(g.b)) if(auto*s=std::get_if<search_action>(&a.payload)) if(s->object_id) for(auto&x:g.b.players[0].library) if(x.id==*s->object_id&&x.source->card_name=="Life") found=true;
  expect(!found,"Spellseeker can't find Life // Death",found?"offered":"not offered"); });
 DONE; }
