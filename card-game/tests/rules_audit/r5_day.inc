static string face(G&g,int id){ return g.o(id)?g.o(id)->source->card_name:string("gone"); }
int probe(){
 { cout<<"becomes day on entering; no spells -> night\n"; G g; g.to(turn_step::main1); int s=g.hand(0,"Reckless Stormseeker"); g.lots(0); apply_game_action(g.b,{0,play_action{s}}); g.run(); int id=g.first(0,"Reckless Stormseeker"); cout<<"  tod "<<(int)g.b.time_of_day<<"\n"; 
   g.pass_turn_to(1); cout<<"  opp turn tod "<<(int)g.b.time_of_day<<" "<<face(g,id)<<"\n"; EXPECT(face(g,id)=="Reckless Stormseeker","player 0 cast a spell: still day");
   g.pass_turn_to(0); EXPECT(face(g,id)=="Storm-Charged Slasher","player 1 cast none: night"); 
   int l=g.hand(0,"Outland Liberator"); g.lots(0); apply_game_action(g.b,{0,play_action{l}}); g.run(); int fz=g.first(0,"Frenzied Trapbreaker"); EXPECT(fz,"702.145d: enters transformed at night"); 
   int b1=g.hand(0,"Grizzly Bear"); g.lots(0); apply_game_action(g.b,{0,play_action{b1}}); g.run(); g.pass_turn_to(1); EXPECT(face(g,id)=="Reckless Stormseeker","two spells: day again"); EXPECT(face(g,fz)=="Outland Liberator","Liberator too");
   // blink at night
   g.pass_turn_to(0); EXPECT(face(g,id)=="Storm-Charged Slasher","night again");
   int fl=g.hand(0,"Flickerwisp"); g.lots(0); apply_game_action(g.b,{0,play_action{fl}}); g.until(0,{"trigger",to_string(id)+"<"}); g.run(); EXPECT(!g.o(id),"flickered"); 
   g.go(turn_step::end); g.run(); EXPECT(g.first(0,"Storm-Charged Slasher"),"returns transformed at night (702.145d)"); }
 { cout<<"Copy token of a daybound DFC (Reflection of Kiki-Jiki on Stormseeker): 707.8 token has both faces\n"; G g; int s=g.field(0,"Reckless Stormseeker"); int fb=g.field(0,"Fable of the Mirror-Breaker"); (void)fb; 
   g.to(turn_step::main1);
   // reach chapter III by playing turns
   int kj=0; for(int t=0;t<8&&!kj;t++){ g.pass_turn_to(0); kj=g.first(0,"Reflection of Kiki-Jiki"); } EXPECT(kj,"Reflection is out"); if(kj){ 
   for(auto&p:g.b.players[0].battlefield) p.summoning_sick=false; g.lots(0); cout<<"  tod "<<(int)g.b.time_of_day<<" "<<face(g,s)<<"\n"; g.dump(0); EXPECT(g.act(0,{"activate "+to_string(kj)+"<",to_string(s)+"<"}),"copy"); g.run();
   int tok=0; for(auto&p:g.b.players[0].battlefield) if(p.source->token&&(p.source->card_name=="Reckless Stormseeker"||p.source->card_name=="Storm-Charged Slasher")) {tok=p.id; cout<<"  token face "<<p.source->card_name<<"\n";} EXPECT(tok,"token"); 
   EXPECT(face(g,tok)==face(g,s),"token shows the face of the current time (702.145b/c)"); } }
 return done(); }
