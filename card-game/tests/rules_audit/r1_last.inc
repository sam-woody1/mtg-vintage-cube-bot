static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
static int use(Battle&b,int p,int id,int nth,std::vector<target> t={}){ return activate_ability(b,p,id,find_permanent(b,id)->source->activated_abilities[nth].index,t); }
void probe(){ setup();
 std::cout<<"202.3e Thor: X spell's mana value on the stack\n";
 { Battle b=fresh(); bf(b,0,"Thor, God of Thunder"); cost_choice x; x.x=3; cast(b,0,"Walking Ballista",pool_of(0,0,0,0,0,6),{},x); show(b,4); if(trigger_choice_player(b)==0) choose_trigger(b,0,0,{target{1}}); settle(b); std::cout<<"   creature spell: no trigger; "; P(b.players[1].life); }
 { Battle b=fresh(); bf(b,0,"Thor, God of Thunder"); cost_choice x; x.x=2; EX(cast(b,0,"Toxic Deluge",pool_of(0,0,1,0,0,2),{},x),true); if(trigger_choice_player(b)==0) choose_trigger(b,0,0,{target{1}}); pass_pair(b); EX(b.players[1].life,17); }
 std::cout<<"106.6 Mightstone mana: abilities yes, artifact spells yes, nonartifact no\n";
 { Battle b=fresh(); int m=bf(b,0,"The Mightstone and Weakstone"); auto ab=mana_abilities_of(b,*find_permanent(b,m)); P(ab.size()); EX(activate_mana_ability(b,0,m,ab[0].index,0),true); EX(cast(b,0,"Grizzly Bear",pool_of(0,0,0,0,1,0)),false); EX(cast(b,0,"Mind Stone",{}),true); }
 { Battle b=fresh(); int m=bf(b,0,"The Mightstone and Weakstone"); auto ab=mana_abilities_of(b,*find_permanent(b,m)); int top=bf(b,0,"Sensei's Divining Top"); b.players[0].mana={}; activate_mana_ability(b,0,m,ab[0].index,0); bool any=false; for(auto&a:find_permanent(b,top)->source->activated_abilities) if(!a.tap_source) any|=activate_ability(b,0,top,a.index); EX(any,true); }
 std::cout<<"702.16c/301.5: colourless Equipment falls off creature that gains protection from colorless (Giver)\n";
 { Battle b=fresh(); int g=bf(b,0,"Giver of Runes"); int c=bf(b,0,"Grizzly Bear"); int s=bf(b,0,"Skullclamp"); EX(use(b,0,s,0,{TI(b,c)})||[&]{b.players[0].mana=pool_of(0,0,0,0,0,1);return use(b,0,s,0,{TI(b,c)});}(),true); settle(b); EX(find_permanent(b,s)->attached_to,c); EX(use(b,0,g,0,{TI(b,c)}),true);
   for(int i=0;i<20&&b.priority.stack.size();++i){ auto d=current_decision(b); if(d.kind==decision_kind::priority){pass_priority(b,d.player);continue;} auto a=legal_game_actions(b); std::cout<<"   options "<<a.size()<<"\n"; apply_game_action(b,a.back()); } P(find_permanent(b,s)->attached_to); 
   // is it now an illegal target for a colourless source?
   b.players[0].mana=pool_of(0,0,0,0,0,2); int m=bf(b,1,"Walking Ballista"); find_permanent(b,m)->counters["+1/+1"]=2; bool colorless_prot=true; pass_priority(b,0); for(auto&a:find_permanent(b,m)->source->activated_abilities) colorless_prot&=!activate_ability(b,1,m,a.index,{TI(b,c)}); P(colorless_prot); }
 { Battle b=fresh(); bf(b,0,"Thor, God of Thunder"); cost_choice x; x.x=2; EX(cast(b,0,"Forth Eorlingas!",pool_of(1,0,0,1,0,2),{},x),true); if(trigger_choice_player(b)==0) choose_trigger(b,0,0,{target{1}}); pass_pair(b); EX(b.players[1].life,16); }
 std::cout<<"protection baseline: without Giver the colourless Ballista can target, with a colour choice Skullclamp stays, True-Name keeps own equipment\n";
 { Battle b=fresh(); int c=bf(b,0,"Grizzly Bear"); int m=bf(b,1,"Walking Ballista"); find_permanent(b,m)->counters["+1/+1"]=2; pass_priority(b,0); bool any=false; for(auto&a:find_permanent(b,m)->source->activated_abilities) any|=activate_ability(b,1,m,a.index,{TI(b,c)}); EX(any,true); }
 { Battle b=fresh(); int g=bf(b,0,"Giver of Runes"), c=bf(b,0,"Grizzly Bear"), s=bf(b,0,"Skullclamp"); find_permanent(b,s)->attached_to=0; b.players[0].mana=pool_of(0,0,0,0,0,1); use(b,0,s,0,{TI(b,c)}); settle(b); use(b,0,g,0,{TI(b,c)}); for(int i=0;i<20&&b.priority.stack.size();++i){ auto d=current_decision(b); if(d.kind==decision_kind::priority){pass_priority(b,d.player);continue;} auto a=legal_game_actions(b); for(auto&x:a) std::cout<<"   "<<format_game_action(x)<<"\n"; apply_game_action(b,a.back()); }
   int m=bf(b,1,"Walking Ballista"); find_permanent(b,m)->counters["+1/+1"]=2; pass_priority(b,0); bool any=false; for(auto&a:find_permanent(b,m)->source->activated_abilities) any|=activate_ability(b,1,m,a.index,{TI(b,c)}); EX(any,false); EX(find_permanent(b,s)->attached_to,0); EX(current_power(b,*find_permanent(b,c)),2);
   // re-equip must be impossible (illegal target)
 }
 DONE }
