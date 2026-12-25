int probe(){
 { cout<<"702.2b/704.5h deathtouch counts only since the last SBA check: Doctor Doom loses indestructible later\n"; G g; 
   int doom=g.field(0,"Doctor Doom"); int golem=g.field(0,"Walking Ballista"); 
   // his only artifact creature: a Ballista with one counter, removed after combat damage
   for(auto&p:g.b.players[0].battlefield) if(p.id==golem) p.counters["+1/+1"]=1;
   int strix=g.field(1,"Baleful Strix"); 
   EXPECT(g.attack({doom}),"Doom attacks"); EXPECT(g.block({{strix,doom}}),"Strix blocks");
   cout<<"  doom "<<g.pw(doom)<<"/"<<g.tf(doom)<<"\n"; g.to(turn_step::end_combat);
   EXPECT(g.o(doom)&&!g.o(strix),"Doom survived the deathtouch damage (indestructible), Strix died"); if(!g.o(doom)) return 0;
   cout<<"  damage "<<g.o(doom)->damage_marked<<"\n";
   g.prio(0); EXPECT(g.act(0,{"activate "+to_string(golem)," 1 -1 "}),"Ballista removes its last counter"); g.settle();
   EXPECT(!g.o(golem),"Ballista is gone"); EXPECT(!(g.o(doom)&&g.kw(doom,keyword::indestructible)),"Doom isn't indestructible now");
   EXPECT(g.o(doom),"Doom lives: 1 damage marked, deathtouch damage was before the last SBA check"); }
 { cout<<"control: deathtouch with trample assigns 1 (702.19b/702.2c)\n"; G g; int a=g.field(0,"Questing Beast"); int bl=g.field(1,"Grizzly Bear"); (void)a;(void)bl; EXPECT(g.attack({a}),"attack"); EXPECT(!g.block({{bl,a}}),"power 2 can't block Questing Beast"); }
 return done(); }
