static string face(G&g,int id){ return g.o(id)?g.o(id)->source->card_name:string("gone"); }
static int tokn(G&g){ int t=0; for(auto&p:g.b.players[0].battlefield) if(p.source->token) t=p.id; return t; }
int probe(){
 for(string n:{"Ulvenwald Oddity","Concealing Curtains"}){ cout<<"Springheart copy of "<<n<<" and its transform ability (707.8)\n"; G g; int s=g.field(0,n); int sp=g.hand(0,"Springheart Nantuko"); g.to(turn_step::main1); g.lots(0); play_action a{sp,{at(s)}}; a.choice.option=1; EXPECT(apply_game_action(g.b,{0,a}),"bestow"); g.run(); 
   int l=g.hand(0,"Mountain"); g.lots(0); apply_game_action(g.b,{0,play_action{l}}); g.until(0,{"payment"," 1"}); g.run(); int t=tokn(g); EXPECT(t&&face(g,t)==n,"token copy"); g.lots(0);
   EXPECT(g.act(0,{"activate "+to_string(t)+"<"}),"token's transform activated"); g.run(); cout<<"  token is "<<face(g,t)<<"\n"; EXPECT(g.o(t)&&face(g,t)!=n,"token transformed");
   g.lots(0); EXPECT(g.act(0,{"activate "+to_string(s)+"<"}),"control: original activated"); g.run(); EXPECT(face(g,s)!=n,"control: original transformed"); }
 return done(); }
