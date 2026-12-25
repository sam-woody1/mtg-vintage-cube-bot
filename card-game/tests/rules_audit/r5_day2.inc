static string face(G&g,int id){ return g.o(id)?g.o(id)->source->card_name:string("gone"); }
int probe(){
 { cout<<"copy token of a daybound DFC transforms with the day (707.8, 702.145c/f)\n"; G g; int s=g.field(0,"Reckless Stormseeker"); int kj=0; g.field(0,"Fable of the Mirror-Breaker"); 
   for(int t=0;t<8&&!kj;t++){ g.pass_turn_to(0); kj=g.first(0,"Reflection of Kiki-Jiki"); } for(auto&p:g.b.players[0].battlefield) p.summoning_sick=false; g.lots(0); g.act(0,{"activate "+to_string(kj)+"<",to_string(s)+"<"}); g.run();
   int tok=0; for(auto&p:g.b.players[0].battlefield) if(p.source->token&&p.source->card_name=="Storm-Charged Slasher") tok=p.id; EXPECT(tok,"night: token Slasher"); 
   for(int i=0;i<2;i++){int b1=g.hand(0,"Grizzly Bear"); g.lots(0); EXPECT(apply_game_action(g.b,{0,play_action{b1}}),"cast"); g.run();} 
   // the token would be sacrificed at end step: give it no matter; look at an ordinary copy instead (Metamorph)
   int m=g.hand(0,"Phyrexian Metamorph"); g.lots(0); EXPECT(apply_game_action(g.b,{0,play_action{m}}),"cast Metamorph"); for(int i=0;i<10;i++){ if(g.who()==0&&!g.legal_pass()) break; g.step1(); } if(auto v=zone_choice_for(g.b,0)) for(size_t i=0;i<v->options.size();++i) if(v->options[i].source_id==s) { apply_game_action(g.b,{0,replacement_action{v->id,(int)i+1}}); break; } g.dump(0,"metamorph"); g.act(0,{to_string(s)}) ; g.run(); g.dump(0,"after");
   int mm=0; for(auto&p:g.b.players[0].battlefield) { if(p.id!=s&&p.source->card_name=="Storm-Charged Slasher"&&!p.source->token) mm=p.id; } EXPECT(mm,"Metamorph is a Slasher"); 
   g.pass_turn_to(1); EXPECT(face(g,s)=="Reckless Stormseeker","day: original flips"); cout<<"  metamorph now "<<face(g,mm)<<"\n"; EXPECT(face(g,mm)=="Storm-Charged Slasher","a single-faced card copying the Slasher can't transform"); }
 { cout<<"Phelia/Springheart copies: Springheart Nantuko token of a daybound creature by day, then night\n"; G g; int s=g.field(0,"Outland Liberator"); int sp=g.hand(0,"Springheart Nantuko"); g.to(turn_step::main1); g.lots(0); play_action a{sp,{at(s)}}; a.choice.option=1; EXPECT(apply_game_action(g.b,{0,a}),"bestow"); g.run(); 
   int l=g.hand(0,"Mountain"); g.lots(0); apply_game_action(g.b,{0,play_action{l}}); g.until(0,{"payment"," 1"}); g.run(); 
   int tok=0; for(auto&p:g.b.players[0].battlefield) if(p.source->token) {tok=p.id; cout<<"  token "<<p.source->card_name<<"\n";} EXPECT(tok&&face(g,tok)=="Outland Liberator","token copy of the Liberator"); cout<<"  tod "<<(int)g.b.time_of_day<<"\n";
   for(int i=0;i<3&&g.b.time_of_day!=Battle::day_night::night;i++) g.pass_turn_to(g.b.active_player==0?1:0); cout<<"  tod "<<(int)g.b.time_of_day<<" "<<face(g,s)<<" / token "<<face(g,tok)<<"\n"; EXPECT(face(g,s)=="Frenzied Trapbreaker","original is transformed"); EXPECT(face(g,tok)=="Frenzied Trapbreaker","707.8 the copy token is a transforming token: transformed too"); }
 return done(); }
