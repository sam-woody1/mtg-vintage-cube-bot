static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
void probe(){ setup();
 std::cout<<"107.3b/118.9 free/alternative cast with X: Citadel + Ballista: X only 0, life 0\n";
 { Battle b=fresh(); bf(b,0,"Bolas's Citadel"); int g=put_on_library_top(b,0,C("Walking Ballista")); cost_choice x; x.x=3; b.players[0].mana=pool_of(0,0,0,0,0,6); EX(cast_from_graveyard(b,0,g,{},std::nullopt,x),false); EX(cast_from_graveyard(b,0,g),true); EX(b.players[0].life,20); settle(b); EX(ngy(b,0,"Walking Ballista"),1);}
 std::cout<<"107.3a X spells: Ballista X=2 costs 4; MV on stack 4 (Spell Pierce etc.), 0 elsewhere\n";
 { Battle b=fresh(); cost_choice x; x.x=2; EX(cast(b,0,"Walking Ballista",pool_of(0,0,0,0,0,3),{},x),false); EX(cast(b,0,"Walking Ballista",pool_of(0,0,0,0,0,4),{},x),true); { int id=b.priority.stack.back().id; cast(b,0,"Mana Drain",pool_of(0,2,0,0,0,0),{TS(id)}); } settle(b); for(int i=0;i<30&&b.step!=turn_step::main2;++i){settle(b);advance_one(b);} settle(b); EX(b.players[0].mana.colorless,4); }
 std::cout<<"107.3m enters with X; copy 0; bounce -> 0\n";
 { Battle b=fresh(); cost_choice x; x.x=2; cast(b,0,"Walking Ballista",pool_of(0,0,0,0,0,4),{},x); settle(b); EX(named(b,"Walking Ballista")->counter_count("+1/+1"),2); EX(permanent_filter_subject(b,*named(b,"Walking Ballista")).mana_value,0); }
 std::cout<<"107.1b negative: Vivi with power reduced below 0 gives no mana, no crash\n";
 { Battle b=fresh(); int v=bf(b,0,"Vivi Ornitier"); find_permanent(b,v)->counters["-1/-1"]=2; auto m=mana_abilities_of(b,*find_permanent(b,v)); P(m.size()); if(m.size()) P(m[0].options.size()); }
 std::cout<<"107.1a rounding up: Tamiyo -7 half of 33 = 17\n";
 { Battle b=fresh(); int v=bf(b,0,"Tamiyo, Seasoned Scholar"); loy(b,v,7); size_t n=b.players[0].library.size(); EX(activate_ability(b,0,v,3),true); settle(b); EX(b.players[0].hand.size(),(n+1)/2); }
 std::cout<<"107.4e hybrid MV and colour: Figure of Fable {G/W} mv1 both colours; Lutri\n";
 { auto s=card_filter_subject(C("Figure of Fable"),0,0); EX(s.mana_value,1); EX((int)s.colors,17); auto z=card_filter_subject(C("Gitaxian Probe"),0,0); EX(z.mana_value,1); EX((int)z.colors,2); }
 std::cout<<"105/202.2 devoid colourless; land colourless; artifacts\n";
 { EX((int)card_filter_subject(C("Sowing Mycospawn"),0,0).colors,0); EX((int)card_filter_subject(C("Bayou"),0,0).colors,0);}
 std::cout<<"106.6 Delighted Halfling mana makes legendary uncounterable; can't be spent otherwise\n";
 { Battle b=fresh(); int h=bf(b,0,"Delighted Halfling"); auto m=mana_abilities_of(b,*find_permanent(b,h)); int idx=-1,opt=0; for(auto&a:m) if(a.restriction!=mana_restriction::none) idx=a.index; EX(activate_mana_ability(b,0,h,idx,opt),true); EX(cast(b,0,"Swords to Plowshares",{},{TI(b,h)}),false); EX(cast(b,0,"Thalia, Guardian of Thraben",pool_of(0,0,0,0,0,1)),true); int id=b.priority.stack.back().id; EX(cast(b,0,"Counterspell",pool_of(0,2,0,0,0,0),{TS(id)}),true); settle(b); EX(nbf(b,0,"Thalia, Guardian of Thraben"),1);}
 std::cout<<"119.4b pay 0 life at 0? 118.3 can't pay part: Toxic Deluge X more than life\n";
 { Battle b=fresh(); cost_choice x; x.x=21; EX(cast(b,0,"Toxic Deluge",pool_of(0,0,1,0,0,2),{},x),false); x.x=0; EX(cast(b,0,"Toxic Deluge",pool_of(0,0,1,0,0,2),{},x),true);}
 std::cout<<"118.9d additional costs with alternative: kicker needs mana; Fury/Force w/ Thalia done\n";
 std::cout<<"120.? Fire Covenant X life\n";
 { Battle b=fresh(); int a=bf(b,1,"Llanowar Elves"), c=bf(b,1,"Baleful Strix"); cost_choice x; x.x=3; x.division={1,2}; EX(cast(b,0,"Fire Covenant",pool_of(0,0,1,1,0,1),{TI(b,a),TI(b,c)},x),true); EX(b.players[0].life,17); settle(b); EX(b.players[1].battlefield.size(),(size_t)0);}
 std::cout<<"104.2b Thassa / 104.3f\n";
 DONE }
