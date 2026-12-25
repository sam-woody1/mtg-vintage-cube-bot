static int kiki(F& f){ int fab=f.field(0,"Fable of the Mirror-Breaker"); f.o(fab)->counters["lore"]=2; f.main_of(0); resolve_pending(f.b);
  int r=f.first(0,"Reflection of Kiki-Jiki"); CHECK(r>0); if(r) f.o(r)->summoning_sick=false; return r; }
void probe(){ Env e;
 { F f(e.deck,e.all); int k=kiki(f); int od=f.field(0,"Ulvenwald Oddity");
   CHECK(f.act(0,k,1,{at(od)},pool_of(0,0,0,0,0,1))); resolve_pending(f.b); int tok=f.newest(0,"Ulvenwald Oddity"); CHECK(tok!=od);
   CHECK(f.act(0,tok,1,{},pool_of(0,0,0,0,2,5))||f.act(0,tok,2,{},pool_of(0,0,0,0,2,5))||f.act(0,tok,3,{},pool_of(0,0,0,0,2,5))); resolve_pending(f.b);
   show("Kiki-Jiki token of Ulvenwald Oddity after {5}{G}{G}: name","Ulvenwald Behemoth",f.o(tok)?f.o(tok)->source->card_name:"gone");
   show("... power","8",N(f.pw(tok))); 
   int real=0; for(int i=1;i<4&&!real;i++) if(f.act(0,od,i,{},pool_of(0,0,0,0,2,5))) real=i; resolve_pending(f.b); show("the real Oddity transforms: name","Ulvenwald Behemoth",f.o(od)->source->card_name); }
 { F f(e.deck,e.all); int k=kiki(f); int em=f.field(0,"Emeritus of Abundance");
   CHECK(f.act(0,k,1,{at(em)},pool_of(0,0,0,0,0,1))); resolve_pending(f.b); int tok=f.newest(0,"Emeritus of Abundance"); CHECK(tok!=em);
   show("Kiki-Jiki token of Emeritus of Abundance enters prepared (723.3a, 723.2b)","yes",yn(f.o(tok)&&f.o(tok)->prepared));
   f.b.players[0].mana=pool_of(0,0,0,0,1,1); int bolt=add_to_graveyard(f.b,0,f.get("Lightning Bolt"));
   show("the token's Regrowth copy can be cast","yes",yn(cast_prepared(f.b,0,tok,{G(bolt)}))); }
 { F f(e.deck,e.all); int k=kiki(f); int lib=f.field(0,"Outland Liberator");
   CHECK(f.act(0,k,1,{at(lib)},pool_of(0,0,0,0,0,1))); resolve_pending(f.b); int tok=f.newest(0,"Outland Liberator"); CHECK(tok!=lib);
   show("token has daybound","yes",yn(f.kw(tok,keyword::daybound)));
   engine_detail::set_time_of_day(f.b,Battle::day_night::day);
   engine_detail::set_time_of_day(f.b,Battle::day_night::night);
   show("night: card","Frenzied Trapbreaker",f.o(lib)->source->card_name); show("night: token","Frenzied Trapbreaker",f.o(tok)->source->card_name);}
 std::cout<<failed<<" setup failures\n"; }
