static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
void probe(){ setup();
 std::cout<<"119.9/120.3f lifelink with several recipients: one life-gain event per source (Professor emblem / Omnath etc.)\n";
 { // Fury + lifelink? Use Cloak... : Dellian emblem 'Whenever you gain life, target opponent loses that much' ; lifelink trample creature hits player+blocker
   Battle b=fresh(); int d=bf(b,0,"Professor Dellian Fel"); loy(b,d,6); EX(activate_ability(b,0,d,4),true); settle(b); P(b.emblems.size());
   int ph=bf(b,0,"Lurrus of the Dream-Den"); int jt=bf(b,0,"Kaldra Compleat"); find_permanent(b,jt)->attached_to=ph; int bl=bf(b,1,"Elvish Mystic");
   EX(fight(b,{ph},{{bl,ph}}),true); show(b,5); settle(b,1); show(b,5); int trig=0; while(trigger_choice_player(b)>=0||!b.priority.stack.empty()){ if(trigger_choice_player(b)>=0){ ++trig; choose_trigger(b,trigger_choice_player(b),0,{target{1}}); } else { P(b.priority.stack.size()); pass_pair(b);} if(trig>5) break; }
   P(b.players[0].life); P(b.players[1].life); }
 std::cout<<"120.3b/704.5c infect: Blightsteel gives poison not life\n";
 { Battle b=fresh(); int c=bf(b,0,"Blightsteel Colossus"); EX(fight(b,{c}),true); EX(b.players[1].life,20); EX(b.players[1].poison>=10||b.winner==0,true); EX(b.winner,0);}
 std::cout<<"120.3c planeswalker damage + 120.4 excess, bolt on walker\n";
 { Battle b=fresh(); int j=bf(b,1,"Jace, the Mind Sculptor"); loy(b,j,4); cast(b,0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{TI(b,j)}); settle(b); EX(find_permanent(b,j)->counter_count("loyalty"),1); cast(b,0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{TI(b,j)}); settle(b); EX(ngy(b,1,"Jace, the Mind Sculptor"),1);}
 std::cout<<"120.3c+d: creature planeswalker Kaito: damage both marked and loyalty removed (on own turn)\n";
 { Battle b=fresh(); int k=bf(b,0,"Kaito, Bane of Nightmares"); loy(b,k,4); EX(current_has_type(b,*find_permanent(b,k),card_type::creature),true); EX(current_power(b,*find_permanent(b,k)),3);
   pass_priority(b,0); b.players[1].mana=pool_of(0,0,0,3,0,1); int i=put_in_hand(b,1,C("Fiery Confluence")); (void)i; mark_damage(b,TI(b,k),2); P(current_has_type(b,*find_permanent(b,k),card_type::planeswalker)); EX(find_permanent(b,k)->damage_marked,2); }
 std::cout<<"119.7? 119.4 pay life with Bolas's Citadel more than have\n";
 { Battle b=fresh(); bf(b,0,"Bolas's Citadel"); int g=put_on_library_top(b,0,C("Griselbrand")); b.players[0].life=7; EX(cast_from_graveyard(b,0,g),false); b.players[0].life=8; EX(cast_from_graveyard(b,0,g),true); EX(b.players[0].life,0); EX(b.winner,1);}
 std::cout<<"120.8 0 damage: Fury/bolt with 0 from X=0 does not trigger lifelink etc: Traumatic Critique X=0\n";
 { Battle b=fresh(); int sh=bf(b,1,"The Sensational She-Hulk"); (void)sh; EX(cast(b,0,"Traumatic Critique",pool_of(0,1,0,1,0,0),{target{1}}),true); settle(b); EX(b.players[1].life,20);}
 std::cout<<"122.3 counters annihilate; 122.? -0/-0 toughness 0 dies\n";
 { Battle b=fresh(); int w=bf(b,0,"Walking Ballista"); find_permanent(b,w)->counters["+1/+1"]=2; EX(activate_ability(b,0,w,2,{target{1}}),true); EX(activate_ability(b,0,w,2,{target{1}}),true); EX(find_permanent(b,w)==nullptr,true); settle(b); EX(b.players[1].life,18);}
 std::cout<<"104.4a / simultaneous: both players to 0 with Eidolon-like? use Vicious... Fire: draw via Shelldock? skip\n";
 { Battle b=fresh(); b.players[0].life=3; b.players[1].life=3; int o=bf(b,0,"Walking Ballista"); (void)o; int i=put_in_hand(b,0,C("Together as One")); (void)i; }
 std::cout<<"103/104.3b life <=0 SBA during cleanup etc; 104.3c drawing 3 with 1 card then losing even w/ gain\n";
 { Battle b=fresh(); b.players[1].library.resize(1); cast(b,0,"Ancestral Recall",pool_of(0,1,0,0,0,0),{target{1}}); settle(b); EX(b.winner,0); EX(b.players[1].hand.size(),(size_t)1);}
 DONE }
