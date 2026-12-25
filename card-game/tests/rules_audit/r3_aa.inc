void probe(){ SETUP
 auto drive=[&](Q& g,int n=90){ for(int i=0;i<n;i++){ if(!g.step1())break; } };
 run("Hexdrinker (711)",[&]{ Q g(deck,all); g.clear_hands(); int h=g.field(0,"Hexdrinker"); std::cout<<g.pt(h)<<"\n"; for(int i=0;i<3;i++) g.act(0,h,1); expect(g.pt(h)=="4/4","level 3: 4/4",g.pt(h)); int b=g.put(1,"Lightning Bolt"); (void)b; for(int i=0;i<5;i++) g.act(0,h,1); expect(g.pt(h)=="6/6","level 8: 6/6",g.pt(h)); int k=g.field(0,"Hexdrinker"); g.cast_all(0,"Fractured Identity",{P(k)}); });
 run("names (709.4a, 712.16, 716.5)",[&]{ Q g(deck,all); g.clear_hands(); g.field(1,"Brazen Borrower"); g.put(1,"Life"); g.put(1,"Norman Osborn"); cost_choice bk; bk.back_face=true; g.b.players[0].mana=lots(); g.play(0,"Phyrexian Revoker"); pass_pair(g.b); g.show("name"); g.list(); });
 run("Peacekeeper names",[&]{ Q g(deck,all); g.clear_hands(); g.put(1,"Brazen Borrower"); g.put(1,"Life"); g.put(1,"Norman Osborn"); g.play(0,"Anointed Peacekeeper"); pass_pair(g.b); g.show("name"); g.list(); });
 run("Summoning sick {T} ability; haste",[&]{ Q g(deck,all); g.clear_hands(); g.cast_all(0,"Llanowar Elves"); int e=g.first(0,"Llanowar Elves"); expect(!g.L(0,mana_action{e,0,0}),"sick (602.5a)"); });
 run("face-down: turn up, leaves revealed",[&]{ Q g(deck,all); g.clear_hands(); g.cast_all(1,"Abhorrent Oculus"); int o=g.field(1,"Abhorrent Oculus"); (void)o; put_on_library_top(g.b,1,g.get("Llanowar Elves")); put_on_library_top(g.b,1,g.get("Griselbrand")); g.next_upkeep_of(1); g.to(turn_step::cleanup); g.next_upkeep_of(0); g.dump(1); });
 run("choice in dungeon",[&]{});
 DONE; }
