static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
void probe(){ setup();
 std::cout<<"121.2/101.2 Narset: opponent's Ancestral draws 1; empty library with prohibited draws doesn't lose\n";
 { Battle b=fresh(); int n=bf(b,0,"Narset, Parter of Veils"); loy(b,n,5); cast(b,0,"Ancestral Recall",pool_of(0,1,0,0,0,0),{target{1}}); settle(b); EX(b.players[1].hand.size(),(size_t)1); b.players[1].library.clear(); cast(b,0,"Ancestral Recall",pool_of(0,1,0,0,0,0),{target{1}}); settle(b); EX(b.winner,-1); }
 { Battle b=fresh(); int n=bf(b,0,"Narset, Parter of Veils"); loy(b,n,5); b.players[1].library.resize(1); cast(b,0,"Ancestral Recall",pool_of(0,1,0,0,0,0),{target{1}}); settle(b); EX(b.winner,-1); EX(b.players[1].hand.size(),(size_t)1);}
 std::cout<<"Narset + Wheel: opp discards all, draws 1; you 7\n";
 { Battle b=fresh(); int n=bf(b,0,"Narset, Parter of Veils"); loy(b,n,5); for(int i=0;i<3;++i) put_in_hand(b,1,C("Taiga")); cast(b,0,"Wheel of Fortune",pool_of(0,0,0,3,0,0)); settle(b); EX(b.players[1].hand.size(),(size_t)1); EX(b.players[0].hand.size(),(size_t)7);}
 std::cout<<"121.2 Bowmasters trigger per card\n";
 { Battle b=fresh(); bf(b,1,"Orcish Bowmasters"); cast(b,0,"Ancestral Recall",pool_of(0,1,0,0,0,0),{target{0}}); pass_pair(b); EX(b.priority.pending.size(),(size_t)3); }
 std::cout<<"Bowmasters + first draw-step draw exempt, both upkeep/extra draws count\n";
 { Battle b=fresh(); bf(b,1,"Orcish Bowmasters"); int life=0; advance_to(b,turn_step::end); for(int i=0;i<60&&!(b.active_player==1&&b.step==turn_step::main1);++i) advance_one(b); for(int i=0;i<60&&!(b.active_player==0&&b.step==turn_step::upkeep);++i) advance_one(b); life=b.players[0].life; for(int i=0;i<60&&!(b.active_player==0&&b.step==turn_step::main1);++i) advance_one(b); EX(b.players[0].life,life);}
 std::cout<<"Hullbreacher: opponent's draws become treasures except first in draw step\n";
 { Battle b=fresh(); bool has=false; for(auto&c:all) has|=c.card_name=="Hullbreacher"&&!c.is_face; P(has); if(has){ bf(b,0,"Hullbreacher"); cast(b,0,"Ancestral Recall",pool_of(0,1,0,0,0,0),{target{1}}); settle(b); EX(b.players[1].hand.size(),(size_t)0); EX(nbf(b,0,"Treasure"),3); 
   b.players[1].library.clear(); cast(b,0,"Ancestral Recall",pool_of(0,1,0,0,0,0),{target{1}}); settle(b); EX(b.winner,-1); EX(nbf(b,0,"Treasure"),6);} }
 std::cout<<"Sylvan/Top: Sensei's Top draw then put on library; 401\n";
 { Battle b=fresh(); int t=bf(b,0,"Sensei's Divining Top"); size_t l=b.players[0].library.size(); int idx=0; for(auto&a:find_permanent(b,t)->source->activated_abilities) if(a.tap_source) idx=a.index; EX(activate_ability(b,0,t,idx),true); settle(b); EX(b.players[0].library.size(),l); EX(b.players[0].library.back().source->card_name,std::string("Sensei's Divining Top")); EX(b.players[0].hand.size(),(size_t)1); }
 std::cout<<"Top activated twice in response: 2nd draw picks up; ability with source gone\n";
 { Battle b=fresh(); int t=bf(b,0,"Sensei's Divining Top"); int k=bf(b,0,"Manifold Key"); (void)k; int idx=0; for(auto&a:find_permanent(b,t)->source->activated_abilities) if(a.tap_source) idx=a.index; activate_ability(b,0,t,idx); find_permanent(b,t)->tapped=false; EX(activate_ability(b,0,t,idx),true); pass_pair(b); EX(b.players[0].library.back().source->card_name,std::string("Sensei's Divining Top")); pass_pair(b); EX(nhand(b,0,"Sensei's Divining Top"),1); EX(b.players[0].hand.size(),(size_t)2); }
 std::cout<<"103.5/402.2 cleanup discard + Library of Alexandria exactly 7\n";
 { Battle b=fresh(); for(int i=0;i<9;++i) put_in_hand(b,0,C("Taiga")); int l=bf(b,0,"Library of Alexandria"); int idx=find_permanent(b,l)->source->activated_abilities[0].index; EX(activate_ability(b,0,l,idx),false); for(int i=0;i<20&&b.step!=turn_step::cleanup;++i) {settle(b); advance_one(b);} P((int)current_decision(b).kind); EX(discard_to_hand_size(b,{0}),false); EX(discard_to_hand_size(b,{0,1}),true); EX(b.players[0].hand.size(),(size_t)7); advance_one(b); EX(b.active_player,1); }
 std::cout<<"111.7 tokens bounced/dead cease to exist, dies trigger still\n";
 { Battle b=fresh(); cast(b,0,"Goblin Bombardment",pool_of(0,0,0,1,0,1)); settle(b); bf(b,1,"Mana Vault"); cast(b,0,"Forth Eorlingas!",pool_of(1,0,0,1,0,2),{},[]{cost_choice c;c.x=2;return c;}()); settle(b); EX(nbf(b,0,"Human Knight"),2); cast(b,0,"Upheaval",pool_of(0,2,0,0,0,4)); settle(b); EX(b.players[0].hand.size(),(size_t)1); EX(b.players[1].hand.size(),(size_t)1);}
 std::cout<<"122.1d stun counters: untap replaced by removal\n";
 { Battle b=fresh(); int bp=bf(b,0,"Baloth Prime"); auto*o=find_permanent(b,bp); o->counters["stun"]=2; o->tapped=true; for(int i=0;i<80&&!(b.active_player==1&&b.step==turn_step::main1);++i) advance_one(b); for(int i=0;i<80&&!(b.active_player==0&&b.step==turn_step::main1);++i) advance_one(b); EX(find_permanent(b,bp)->counter_count("stun"),1); EX(find_permanent(b,bp)->tapped,true); cast(b,0,"Vindicate",pool_of(1,0,1,0,0,1),{TI(b,bf(b,1,"Taiga"))}); }
 std::cout<<"114 emblem survives + 113.7a: Strip Mine ability resolves after sac; Wrenn emblem\n";
 DONE }
