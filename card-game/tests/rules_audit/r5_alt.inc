int probe(){
 { cout<<"Six: retrace + evoke Grief (702.81a + 118.9)\n"; G g; g.field(0,"Six"); int gr=g.gy(0,"Grief"); int l=g.hand(0,"Mountain"); int bl=g.hand(0,"Dark Ritual"); g.hand(1,"Lightning Bolt"); g.to(turn_step::main1); g.lots(0);
   g.dump(0);
   bool any=false; for(int op=0;op<4;op++){ graveyard_cast_action a{gr,{},{}, {}}; a.choice.option=op; a.choice.discard_ids={l}; a.choice.pitch_ids={bl}; if(is_legal_game_action(g.b,{0,a})){ any=true; cout<<"  option "<<op<<" legal\n"; } }
   EXPECT(any,"retrace with the evoke cost (discard a land, exile a black card)"); }
 { cout<<"Six: retrace + dash Ragavan\n"; G g; g.field(0,"Six"); int r=g.gy(0,"Ragavan, Nimble Pilferer"); int l=g.hand(0,"Mountain"); g.to(turn_step::main1); g.lots(0); g.dump(0);
   bool any=false; for(int op=1;op<4;op++){ graveyard_cast_action a{r,{},{}, {}}; a.choice.option=op; a.choice.discard_ids={l}; any|=is_legal_game_action(g.b,{0,a}); } EXPECT(any,"retrace with the dash cost"); }
 { cout<<"Lurrus: dash Ragavan from the graveyard\n"; G g; g.field(0,"Lurrus of the Dream-Den"); int r=g.gy(0,"Ragavan, Nimble Pilferer"); g.to(turn_step::main1); g.lots(0); g.dump(0);
   bool any=false; for(int op=1;op<4;op++){ graveyard_cast_action a{r,{},{}, {}}; a.choice.option=op; any|=is_legal_game_action(g.b,{0,a}); } EXPECT(any,"dash with Lurrus"); }
 { cout<<"Wrenn and Six emblem: Winds of Abandon overload\n"; G g; g.b.players[0].graveyard_retrace=true; int w=g.gy(0,"Winds of Abandon"); int l=g.hand(0,"Mountain"); g.field(1,"Grizzly Bear"); g.to(turn_step::main1); g.lots(0); g.dump(0);
   bool any=false; for(int op=1;op<4;op++){ graveyard_cast_action a{w,{},{}, {}}; a.choice.option=op; a.choice.discard_ids={l}; any|=is_legal_game_action(g.b,{0,a}); } EXPECT(any,"overload with retrace"); 
   int fb=g.gy(0,"Burst Lightning"); bool k=false; graveyard_cast_action a{fb,{ply(1)},{}, {}}; a.choice.discard_ids={l}; a.choice.kicked=true; k=is_legal_game_action(g.b,{0,a}); for(int op=1;op<4;op++){a.choice.option=op; k|=is_legal_game_action(g.b,{0,a});} EXPECT(k,"kicker with retrace"); g.dump(0); }
 { cout<<"Snapcaster flashback: Burst Lightning kicked; Corpse Dance buyback\n"; G g; int fb=g.gy(0,"Burst Lightning"); g.to(turn_step::main1); g.lots(0); int s=g.hand(0,"Snapcaster Mage"); EXPECT(apply_game_action(g.b,{0,play_action{s}}),"cast snapcaster"); g.pass();g.pass(); g.dump(g.who()); EXPECT(g.act(0,{"trigger","<Burst Lightning>"}),"target"); g.settle(); g.lots(0); g.dump(0); (void)fb; }
 return done(); }
