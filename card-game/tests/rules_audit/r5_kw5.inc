static play_action opt(int id,int op,vector<target> t={}){ play_action a{id,t}; a.choice.option=op; return a; }
static void cast(G&g,int p,play_action a){ g.lots(p); EXPECT(apply_game_action(g.b,{p,a}),"  cast "<<g.nm(a.object_id)<<g.b.priority.stack.size()); }
int probe(){
 { cout<<"Squad ×2 (702.157), each copy's ETB draws; copies on doubled tokens (Elspeth)\n"; G g; g.to(turn_step::main1); int s=g.hand(0,"Sicarian Infiltrator"); play_action a{s}; a.choice.replicate=2; int h=g.b.players[0].hand.size()-1; cast(g,0,a); g.run(); EQ(g.count(0,"Sicarian Infiltrator"),3,"three"); EQ((int)g.b.players[0].hand.size()-h,3,"each draws"); }
 { cout<<"Offspring (702.175)\n"; G g; g.to(turn_step::main1); int s=g.hand(0,"Thundertrap Trainer"); play_action a{s}; a.choice.kicked=true; cast(g,0,a); g.run(); EQ(g.count(0,"Thundertrap Trainer"),2,"token copy"); int t=0,o=0; for(auto&p:g.b.players[0].battlefield) if(p.source->card_name=="Thundertrap Trainer"){ if(p.source->token)t=p.id; else o=p.id;} EQ(g.pw(t),1,"1/1 power"); EQ(g.tf(t),1,"1/1 toughness"); EQ(g.tf(o),2,"original 1/2"); }
 { cout<<"Backup (702.165)\n"; G g; g.to(turn_step::main1); int b=g.field(0,"Grizzly Bear"); int d=g.hand(0,"Death-Greeter's Champion"); cast(g,0,play_action{d}); EXPECT(g.until(0,{"trigger",to_string(b)+"<"}),"back up bear"); g.run(); EQ(g.pw(b),3,"counter"); EXPECT(g.kw(b,keyword::double_strike),"double strike"); g.pass_turn_to(1); EXPECT(!g.kw(b,keyword::double_strike),"ends"); 
   G h; h.to(turn_step::main1); d=h.hand(0,"Death-Greeter's Champion"); cast(h,0,play_action{d}); h.run(); int id=h.first(0,"Death-Greeter's Champion"); EQ(h.pw(id),3,"itself: only counter"); }
 {
   cout << "Backup on a token copy of Death-Greeter's Champion (702.165b)\n";
   G g;
   const int bear = g.field(0, "Grizzly Bear");
   const int champion = g.field(0, "Death-Greeter's Champion");
   const auto reflection = g.get("Fable of the Mirror-Breaker").face_card;
   const int index = put_on_battlefield(g.b, 0, *reflection);
   const int source = g.b.players[0].battlefield[index].id;
   g.mana(0, pool_of(0, 0, 0, 0, 0, 1));
   EXPECT(apply_game_action(g.b, {0, activate_action{source, 1, {at(champion)}}}), "copy the Champion with Reflection");
   EXPECT(pass_pair(g.b), "resolve the copy ability");
   const auto& copy = g.b.players[0].battlefield.back();
   EXPECT(copy.source->token && copy.source->card_name == "Death-Greeter's Champion" &&
          g.kw(copy.id, keyword::haste) && g.kw(copy.id, keyword::double_strike), "the token has haste and double strike");
   EXPECT(g.b.priority.pending.size() == 1 && g.b.priority.pending.front().source_object_id == copy.id &&
          apply_game_action(g.b, {0, trigger_action{0, {at(bear)}}}), "the copy backs up the Bear");
   g.run();
   EQ(g.pw(bear), 3, "backup adds one counter");
   EXPECT(g.o(bear) && current_characteristics(g.b, *g.o(bear)).keywords == vector<keyword>{keyword::double_strike},
          "only the double strike printed after backup transfers");
 }
 { cout<<"Saddle + Bronco (702.171)\n"; G g; int c=g.field(0,"Caustic Bronco"); int b=g.field(0,"Grizzly Bear"); int b2=g.field(0,"Grizzly Bear"); g.to(turn_step::main1); EXPECT(g.act(0,{"activate "+to_string(c)+"<"}),"saddle"); EXPECT(g.o(b)->tapped&&g.o(b2)->tapped,"both tapped"); g.run(); g.top(0,"Ulvenwald Oddity"); EXPECT(g.attack({c}),"attack"); g.run(); EQ(g.b.players[1].life,16,"opponent loses 4"); EQ(g.b.players[0].life,20,"I don't"); g.go(turn_step::main2); EXPECT(!g.legal(0,{"activate "+to_string(c)}),"no creature"); }
 { cout<<"Boast: only after attacking, once (702.142)\n"; G g; int c=g.field(0,"Broadside Bombardiers"); for(int i=0;i<3;i++) g.field(0,"Mox Ruby"); g.to(turn_step::main1); EXPECT(!g.legal(0,{"activate "+to_string(c)}),"not before attack"); g.attack({c}); EXPECT(g.act(0,{"activate "+to_string(c)," 1 1 1 -1"}),"boast"); g.run(); EQ(g.b.players[1].life,18,"2+0"); EXPECT(!g.legal(0,{"activate "+to_string(c)}),"once"); }
 { cout<<"Exhaust (702.177)\n"; G g; int c=g.field(0,"Loot, the Pathfinder"); g.to(turn_step::main1); g.lots(0); EXPECT(g.act(0,{"activate "+to_string(c)+"<"," 1 1 "}),"R exhaust"); g.run(); for(auto&p:g.b.players[0].battlefield) p.tapped=false; g.lots(0); EXPECT(!g.legal(0,{"activate "+to_string(c)+"<"," 1 1 "}),"never again"); g.dump(0); }
 { cout<<"Mobilize 2 (702.181)\n"; G g; int c=g.field(0,"Voice of Victory"); g.attack({c}); g.run(); EQ(g.count(0,"Warrior"),2,"warriors"); g.block({}); g.go(turn_step::end_combat); EQ(g.b.players[1].life,17,"1+1+1"); g.go(turn_step::end); g.run(); EQ(g.count(0,"Warrior"),0,"sacrificed"); }
 { cout<<"Firebending 4 (702.189)\n"; G g; g.to(turn_step::main1); g.lots(0); int fb=g.field(0,"The Legend of Roku"); int ar=0; for(int t=0;t<6&&!ar;t++){ g.pass_turn_to(0); ar=g.first(0,"Avatar Roku"); } (void)fb; EXPECT(ar,"Avatar Roku"); if(ar){ g.pass_turn_to(1); g.pass_turn_to(0); g.mana(0,mana_pool{}); EXPECT(g.attack({ar}),"attacks"); EQ(g.b.players[0].mana.total(),0,"trigger uses the stack? pool before"); g.run(); EQ(g.b.players[0].mana.total(),4,"RRRR"); g.block({}); EQ(g.b.players[0].mana.total(),4,"lasts to blocks"); g.go(turn_step::end_combat); EQ(g.b.players[0].mana.total(),4,"in end of combat"); g.go(turn_step::main2); EQ(g.b.players[0].mana.total(),0,"gone in main 2"); } }
 { cout<<"Mayhem (702.187)\n"; G g; g.to(turn_step::main1); g.field(0,"Mox Ruby"); g.dump(0); }
 { cout<<"Reconfigure (702.151)\n"; G g; int l=g.field(0,"Lion Sash"); int b=g.field(0,"Grizzly Bear"); g.to(turn_step::main1); g.lots(0); g.act(0,{"activate "+to_string(l)+"<"," 1 -1 ",to_string(b)+"<"}); g.run(); g.dump(0); EXPECT(g.o(l)->attached_to==b,"attached"); EXPECT(!current_has_type(g.b,*g.o(l),card_type::creature),"not a creature"); g.prio(1); int s=g.hand(1,"Swords to Plowshares"); g.lots(1); EXPECT(!g.legal(1,{"play "+to_string(s),to_string(l)+"<"}),"not a creature target"); apply_game_action(g.b,{1,play_action{s,{at(b)}}}); g.run(); EXPECT(current_has_type(g.b,*g.o(l),card_type::creature),"creature again when unattached"); }
 return done(); }
