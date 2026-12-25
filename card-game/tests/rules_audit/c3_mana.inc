static bool crack(Battle& b,int p,int id){ for(auto&a:legal_game_actions(b)) if(auto*m=std::get_if<mana_action>(&a.payload)) if(m->object_id==id) return true; (void)p; return false; }
void probe(){ Env e;
 { F f(e.deck,e.all); int led=f.field(0,"Lion's Eye Diamond"); int lotus=f.field(0,"Black Lotus");
   CHECK(f.play(0,"Grizzly Bear",pool_of(0,0,0,0,1,1))); int spell=f.b.priority.stack.back().id;
   pass_priority(f.b,0); CHECK(f.play(1,"Mana Leak",pool_of(0,1,0,0,0,1),{S(spell)}));
   pass_pair(f.b); show("Mana Leak asks","yes",yn(mana_payment_player(f.b)==0));
   show("Black Lotus listed while paying for Mana Leak","yes",yn(crack(f.b,0,lotus)));
   show("LED (activate only as an instant) listed while paying for Mana Leak","no",yn(crack(f.b,0,led)));
   show("LED activates while paying","no",yn(activate_mana_ability(f.b,0,led,1,0)));
   show("mana pool after","0",N(f.b.players[0].mana.total()));
   auto v=mana_payment_for(f.b,0); show("Leak paid with LED mana","no",yn(v&&choose_mana_payment(f.b,0,v->request_id,true)&&(resolve_pending(f.b),true)&&f.count(0,"Grizzly Bear")==1));
 }
 { F f(e.deck,e.all); int led=f.field(0,"Lion's Eye Diamond"); int ch=f.field(0,"Chandra, Torch of Defiance");
   f.o(ch)->counters["loyalty"]=4; put_on_library_top(f.b,0,f.get("Grizzly Bear"));
   int n=0; for(int i=1;i<5&&!n;i++){ F g=f; if(g.act(0,ch,i)){ resolve_pending(g.b); auto v=optional_choice_for(g.b,0); if(v&&v->cast_object_id){ n=i;
      show("LED listed while Chandra's +1 lets you cast the card","no",yn(crack(g.b,0,led)));
      show("LED cracked mid-resolution","no",yn(activate_mana_ability(g.b,0,led,1,4)));
      show("Bear cast off LED mana","no",yn(cast_during_resolution(g.b,0,v->cast_object_id,{}))); } } }
   CHECK(n>0); }
 // Extra mana from a sacrificed creature artifact
 { F f(e.deck,e.all); f.field(0,"Badgermole Cub"); int t=f.field(0,"Black Lotus");
   show("Lotus not a creature: 3 mana","3",N((activate_mana_ability(f.b,0,t,1,0),f.b.players[0].mana.total())));
 }
 { F f(e.deck,e.all); f.field(0,"Nissa, Who Shakes the World"); int fo=f.field(0,"Forest"); 
   activate_mana_ability(f.b,0,fo,0,0); show("Nissa: Forest gives GG","2",N(f.b.players[0].mana.green)); 
   int tr=f.field(1,"Forest"); (void)tr; engine_detail::grant_priority(f.b,1); activate_mana_ability(f.b,1,tr,0,0); show("opponent's Forest gives G","1",N(f.b.players[1].mana.green)); }
 std::cout<<failed<<" setup failures\n"; }
