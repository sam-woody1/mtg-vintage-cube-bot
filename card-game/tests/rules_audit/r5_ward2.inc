int probe(){
 { cout<<"Mana abilities while paying ward (605.3a, 702.21a)\n"; G g; int k=g.field(1,"Kappa Cannoneer"); int b=g.hand(0,"Swords to Plowshares"); for(int i=0;i<4;i++) g.field(0,"Mountain"); g.to(turn_step::main1); g.mana(0,pool_of(1,0,0,0,0,0)); apply_game_action(g.b,{0,play_action{b,{at(k)}}}); g.pass();g.pass(); g.dump(g.who()); int n=0; while(g.legal(0,{"mana"})&&n<4){ g.act(0,{"mana"}); n++; } EXPECT(g.act(0,{"payment"," 1 1"}),"paid with lands"); g.settle(); EXPECT(!g.o(k),"exiled"); }
 { cout<<"Stolen creature wearing its old controller's Boots (The Super Hero Civil War)\n"; G g; int be=g.field(1,"Grizzly Bear"); int bo=g.field(1,"Lavaspur Boots"); 
   // player 1 equips on its own turn
   g.pass_turn_to(1); g.lots(1); EXPECT(g.act(1,{"activate "+to_string(bo)+"<",to_string(be)+"<"}),"equip"); g.settle(); EQ(g.o(bo)->attached_to,be,"attached");
   g.pass_turn_to(0); int cw=g.hand(0,"The Super Hero Civil War"); g.lots(0); EXPECT(apply_game_action(g.b,{0,play_action{cw}}),"cast"); g.until(0,{"trigger",to_string(be)+"<"}); g.run();
   EXPECT(g.o(be)&&g.o(be)->controller==0,"bear stolen"); g.lots(0); EQ(g.o(bo)->attached_to,be,"boots still attached");
   int bl=g.hand(1,"Lightning Bolt"); g.prio(1); g.lots(1); EXPECT(apply_game_action(g.b,{1,play_action{bl,{at(be)}}}),"opponent bolts it"); EQ(g.b.priority.stack.size(),2,"ward {1} triggers (creature's controller is its controller)"); g.settle();
 }
 return done(); }
