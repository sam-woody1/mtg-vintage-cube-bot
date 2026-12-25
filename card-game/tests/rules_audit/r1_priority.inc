static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
void probe(){ setup();
 std::cout<<"117.1/305.1/116: land with stack nonempty, opponent's turn, second land\n";
 { Battle b=fresh(); int i=put_in_hand(b,0,C("Tundra")); put_in_hand(b,0,C("Taiga")); put_in_hand(b,1,C("Tundra")); cast(b,0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{target{1}}); EX(play_card(b,0,i),false); settle(b); EX(play_card(b,0,i),true); EX(priority_player(b),0); EX(b.priority.stack.size(),(size_t)0); EX(play_card(b,0,0),false); pass_priority(b,0); EX(play_card(b,1,0),false);}
 std::cout<<"117.3c/d, 117.4: pass, respond, pass resolves top only, AP gets priority\n";
 { Battle b=fresh(); cast(b,0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{target{1}}); EX(priority_player(b),0); pass_priority(b,0); cast(b,1,"Lightning Bolt",pool_of(0,0,0,1,0,0),{target{0}}); EX(priority_player(b),1); pass_priority(b,1); EX(priority_player(b),0); pass_priority(b,0); EX(b.players[0].life,17); EX(b.players[1].life,20); EX(priority_player(b),0); EX(b.priority.stack.size(),(size_t)1); 
   // mana ability in between resets pass?
   pass_priority(b,0); int t=bf(b,1,"Tundra"); EX(activate_mana_ability(b,1,t,0),true); pass_priority(b,1); P(b.priority.stack.size()); P(priority_player(b)); }
 std::cout<<"116.2a special action keeps priority; plot; 117.1c sorcery timing\n";
 { Battle b=fresh(); int i=put_in_hand(b,0,C("Pillage the Bog")); b.players[0].mana=pool_of(0,0,1,0,1,1); int id=b.players[0].hand[i].id; EX(plot_card(b,0,id),true); EX(priority_player(b),0); EX(b.exile.size(),(size_t)1); EX(cast_with_permission(b,0,b.exile[0].id),false); }
 std::cout<<"101.4/603.3b APNAP with both players' triggers\n";
 { Battle b=fresh(); bf(b,0,"Blood Artist"==std::string("")?"":"Titania, Protector of Argoth"); bf(b,1,"Titania, Protector of Argoth"); int a=bf(b,0,"Taiga"), c=bf(b,1,"Taiga"); (void)a;(void)c;
   cast(b,0,"Balance",pool_of(1,0,0,0,0,1)); P(b.priority.stack.size()); show(b,3); settle(b); P(nbf(b,0,"Elemental")); }
 std::cout<<"117.5 SBA before triggers: creature with 0 toughness dies then triggers go; legend rule\n";
 { Battle b=fresh(); int t=bf(b,0,"Thalia, Guardian of Thraben"); (void)t; cast(b,0,"Thalia, Guardian of Thraben",pool_of(1,0,0,0,0,1)); while(b.priority.stack.size()) pass_pair(b); show(b); settle(b); EX(nbf(b,0,"Thalia, Guardian of Thraben"),1); EX(ngy(b,0,"Thalia, Guardian of Thraben"),1); }
 std::cout<<"115.7/target: Ertai counter ability, Tidebinder; spell can't target itself; Redirect n/a\n";
 { Battle b=fresh(); int i=put_in_hand(b,0,C("Counterspell")); b.players[0].mana=pool_of(0,2,0,0,0,0); EX(play_card(b,0,i,{TS(b.next_object_id)}),false); EX(play_card(b,0,i,{TS(0)}),false);}
 std::cout<<"115.3 same target twice within a single 'target' (Super Hero, Batroc, Candelabra)\n";
 { Battle b=fresh(); int c=bf(b,0,"Candelabra of Tawnos"); int t=bf(b,0,"Tundra"), u=bf(b,1,"Taiga"); find_permanent(b,t)->tapped=find_permanent(b,u)->tapped=true; b.players[0].mana=pool_of(0,0,0,0,0,2); activation_payment pay; pay.choice.x=2; EX(activate_ability(b,0,c,1,{TI(b,t),TI(b,t)},pay),false); EX(activate_ability(b,0,c,1,{TI(b,t)},pay),false); EX(activate_ability(b,0,c,1,{TI(b,t),TI(b,u)},pay),true); settle(b); EX(find_permanent(b,u)->tapped||find_permanent(b,t)->tapped,false); }
 std::cout<<"115.3 different 'target' words may share (Kolaghan's Command modes 2 and 4 same player; Together as One)\n";
 { Battle b=fresh(); put_in_hand(b,1,C("Tundra")); cost_choice ch; ch.modes={2,4}; EX(cast(b,0,"Kolaghan's Command",pool_of(0,0,1,1,0,1),{target{1},target{1}},ch),true); settle(b); EX(b.players[1].life,18); EX(b.players[1].hand.size(),(size_t)0); }
 std::cout<<"608.2b partial: Kolaghan with one illegal\n";
 { Battle b=fresh(); int s=bf(b,1,"Lotus Petal"); cost_choice ch; ch.modes={3,4}; EX(cast(b,0,"Kolaghan's Command",pool_of(0,0,1,1,0,1),{TI(b,s),target{1}},ch),true); pass_priority(b,0); auto m=mana_abilities_of(b,*find_permanent(b,s)); EX(activate_mana_ability(b,1,s,m[0].index),true); settle(b); EX(b.players[1].life,18); EX(ngy(b,1,"Lotus Petal"),1); }
 { Battle b=fresh(); int s=bf(b,1,"Lotus Petal"); {cost_choice c1; c1.modes={1}; EX(cast(b,0,"Tear Asunder",pool_of(0,0,0,0,1,1),{TI(b,s)},c1),true);} pass_priority(b,0); auto m=mana_abilities_of(b,*find_permanent(b,s)); activate_mana_ability(b,1,s,m[0].index); settle(b); EX(ngy(b,0,"Tear Asunder"),1); EX(ngy(b,1,"Lotus Petal"),1); }
 std::cout<<"Loyalty ability timing and once/turn, and Teferi opponents sorcery speed\n";
 { Battle b=fresh(); int t=bf(b,0,"Teferi, Time Raveler"); loy(b,t,4); pass_priority(b,0); EX(cast(b,1,"Lightning Bolt",pool_of(0,0,0,1,0,0),{target{0}}),false); }
 { Battle b=fresh(); int t=bf(b,1,"Teferi, Time Raveler"); loy(b,t,4); EX(cast(b,0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{target{1}}),true); EX(cast(b,0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{target{1}}),false); }
 DONE }
