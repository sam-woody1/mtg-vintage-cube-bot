static void giver(G& g,int gv,int cr,int color){ EXPECT(g.act(0,{"activate "+to_string(gv)+"<",to_string(cr)+"<"}),"protection activated"); g.pass(); g.pass(); EXPECT(g.act(0,{"color "," "+to_string(color)}),"colour "<<color); }
int probe(){
 { cout<<"Equipment and gained protection (702.16d)\n"; G g; int gv=g.field(0,"Giver of Runes"); int bear=g.field(0,"Grizzly Bear"); int sk=g.field(0,"Skullclamp");
   g.to(turn_step::main1); g.mana(0,pool_of(0,0,0,0,0,1));
   EXPECT(g.act(0,{"Skullclamp","Grizzly Bear"}),"equip activated"); g.settle(); EQ(g.o(sk)->attached_to,bear,"clamp attached");
   EXPECT(g.act(0,{"Giver of Runes","Grizzly Bear"}),"giver activated"); g.pass(); g.pass(); 
   EXPECT(apply_game_action(g.b,{0,color_action{1,0}}),"chose colorless");
   EXPECT(has_protection_from(g.b,*g.o(bear),permanent_qualities(g.b,*g.o(sk))),"bear has protection from the clamp");
   EQ(g.o(sk)->attached_to,0,"702.16d Equipment unattached (attached_to)"); EQ(g.pw(bear),2,"bear power without clamp");
   g.mana(0,pool_of(0,0,0,0,0,1)); EXPECT(!g.legal(0,{"Skullclamp","Grizzly Bear"}),"702.16c equip can't target the protected creature");
 }
 { cout<<"Living weapon Germ, Kaldra; Kaldra's equip onto True-Name etc.\n"; G g; int gv=g.field(0,"Giver of Runes"); int bear=g.field(0,"Grizzly Bear"); int cut=g.field(0,"Cori-Steel Cutter");
   g.to(turn_step::main1); g.mana(0,pool_of(0,0,0,1,0,1)); EXPECT(g.act(0,{"Cori-Steel Cutter","Grizzly Bear"}),"equip"); g.settle();
   EXPECT(g.act(0,{"Giver of Runes","Grizzly Bear"}),"giver"); g.pass(); g.pass(); EXPECT(apply_game_action(g.b,{0,color_action{1,8}}),"chose red");
   EQ(g.o(cut)->attached_to,0,"red Equipment unattached"); }
 { cout<<"DEBT: damage, mass, blocking, targeting\n"; G g; int m=g.field(0,"Mother of Runes"); int bear=g.field(0,"Grizzly Bear"); int bear1=g.field(1,"Grizzly Bear"); int gob=g.field(1,"Goblin Rabblemaster");
   g.to(turn_step::main1); EXPECT(g.act(0,{"Mother of Runes","Grizzly Bear"}),"mother"); g.pass(); g.pass(); EXPECT(apply_game_action(g.b,{0,color_action{1,8}}),"red");
   int bolt=g.hand(1,"Lightning Bolt"); g.lots(1); g.prio(1); EXPECT(!g.legal(1,{"play "+to_string(bolt),"<Grizzly Bear>"}) || !apply_game_action(g.b,{1,play_action{bolt,{at(bear)}}}),"red spell can't target");
   int py=g.hand(0,"Pyrokinesis"); (void)py; g.prio(0);
   EXPECT(g.attack({bear}),"attack"); EXPECT(!g.block({{gob,bear}}),"red creature can't block"); EXPECT(g.block({{bear1,bear}}),"green can block"); }
 { cout<<"True-Name Nemesis chosen player\n"; G g; g.to(turn_step::main1); int t=g.hand(0,"True-Name Nemesis"); g.lots(0); EXPECT(apply_game_action(g.b,{0,play_action{t}}),"cast"); g.settle(); g.dump(g.who()); }
 return done(); }
