static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
static void toTrig(Battle&b){ for(int i=0;i<40&&b.priority.pending.empty()&&trigger_choice_player(b)<0&&b.priority.stack.size();++i) pass_pair(b); }
void probe(){ setup();
 std::cout<<"400.7/610.3: Portable Hole destroyed with its trigger on the stack: nothing exiled\n";
 { Battle b=fresh(); int s=bf(b,1,"Sol Ring"); cast(b,0,"Portable Hole",pool_of(1,0,0,0,0,0)); toTrig(b); if(trigger_choice_player(b)==0) choose_trigger(b,0,0,{TI(b,s)}); EX(b.priority.stack.size(),(size_t)1); pass_priority(b,0); cost_choice m; m.modes={2}; int ph=named(b,"Portable Hole")->id; EX(cast(b,1,"Abrade",pool_of(0,0,0,1,0,1),{TI(b,ph)},m),true); settle(b); EX(find_permanent(b,s)!=nullptr,true); EX(nexile(b,"Sol Ring"),0); }
 std::cout<<"Tidehollow Sculler killed in response: card is exiled for good\n";
 { Battle b=fresh(); put_in_hand(b,1,C("Counterspell")); cast(b,0,"Tidehollow Sculler",pool_of(1,0,1,0,0,0)); pass_pair(b); choose_trigger(b,0,0,{target{1}}); EX(b.priority.stack.size(),(size_t)1); pass_priority(b,0); int ts=named(b,"Tidehollow Sculler")->id; cast(b,1,"Lightning Bolt",pool_of(0,0,0,1,0,0),{TI(b,ts)}); EX(b.priority.stack.size(),(size_t)2); settle(b); EX(nexile(b,"Counterspell"),1); EX(nhand(b,1,"Counterspell"),0); }
 std::cout<<"  and normally: dies later -> card returns to hand\n";
 { Battle b=fresh(); put_in_hand(b,1,C("Counterspell")); cast(b,0,"Tidehollow Sculler",pool_of(1,0,1,0,0,0)); settle(b); EX(nexile(b,"Counterspell"),1); int ts=named(b,"Tidehollow Sculler")->id; cast(b,0,"Lightning Bolt",pool_of(0,0,0,1,0,0),{TI(b,ts)}); settle(b); EX(nhand(b,1,"Counterspell"),1); }
 std::cout<<"Leovold target trigger from a triggered ability of the opponent (117.5 / 603.3)\n";
 { Battle b=fresh(); int l=bf(b,1,"Leovold, Emissary of Trest"); bf(b,0,"Bristly Bill, Spine Sower"); put_in_hand(b,0,C("Taiga")); play_card(b,0,0); show(b,4); EX(choose_trigger(b,0,0,{TI(b,l)}),true); show(b,4); settle(b); EX(find_permanent(b,l)->counter_count("+1/+1"),1); EX(b.players[1].hand.size(),(size_t)1); }
 std::cout<<"302.6 / 110.2: stolen creature is summoning sick; returns; Dack's artifact creature\n";
 { Battle b=fresh(); int e=bf(b,1,"Llanowar Elves"); int o=bf(b,0,"Oko, Thief of Crowns"); loy(b,o,7); int m=bf(b,0,"Sol Ring"); EX(activate_ability(b,0,o,3,{TI(b,m),TI(b,e)}),true); settle(b); EX(find_permanent(b,e)->controller,0); EX(find_permanent(b,m)->controller,1); EX(activate_mana_ability(b,0,e,mana_abilities_of(b,*find_permanent(b,e))[0].index),false); }
 std::cout<<"115.7 / Oko -5 illegal power>3\n";
 { Battle b=fresh(); int e=bf(b,1,"Griselbrand"); int o=bf(b,0,"Oko, Thief of Crowns"); loy(b,o,7); int m=bf(b,0,"Sol Ring"); EX(activate_ability(b,0,o,3,{TI(b,m),TI(b,e)}),false); }
 std::cout<<"608.2b/701.12 Oko exchange with one illegal target: nothing\n";
 std::cout<<"700/205.1a Oko elk: Baleful Strix keeps artifact, loses flying; counters stay; green\n";
 { Battle b=fresh(); int e=bf(b,1,"Baleful Strix"); find_permanent(b,e)->counters["+1/+1"]=1; int o=bf(b,0,"Oko, Thief of Crowns"); loy(b,o,4); activate_ability(b,0,o,2,{TI(b,e)}); settle(b); auto&q=*find_permanent(b,e); EX(current_power(b,q),4); EX(current_has_type(b,q,card_type::artifact),false); EX(current_has_keyword(b,q,keyword::flying),false); EX(current_has_subtype(b,q,"Bird"),false); EX(current_has_subtype(b,q,"Elk"),true); EX((int)permanent_filter_subject(b,q).colors,16); }
 std::cout<<"205.1a Oko on Equipment (attached) becomes creature -> unattached; Vehicle\n";
 { Battle b=fresh(); int j=bf(b,1,"Umezawa's Jitte"); int c=bf(b,1,"Llanowar Elves"); find_permanent(b,j)->attached_to=c; int o=bf(b,0,"Oko, Thief of Crowns"); loy(b,o,4); activate_ability(b,0,o,2,{TI(b,j)}); settle(b); EX(find_permanent(b,j)->attached_to,0); EX(current_has_subtype(b,*find_permanent(b,j),"Equipment"),false); /* just an Elk (Oko ruling 2019-10-04) */ }
 std::cout<<"205.4d/704.5j legend rule by name: Doombot etc; two different-name OK; copies\n";
 std::cout<<"201.? Metamorph copies Thalia legend\n";
 std::cout<<"301.7b Oko'd Vehicle; crew; 208.3\n";
 { Battle b=fresh(); int v=bf(b,0,"Smuggler's Copter"); int c=bf(b,0,"Baleful Strix"); find_permanent(b,c)->summoning_sick=true; activation_payment p; p.choice.tap_ids={c}; int idx=0; for(auto&a:find_permanent(b,v)->source->activated_abilities) if(a.crew>0) idx=a.index; EX(current_has_type(b,*find_permanent(b,v),card_type::creature),false); EX(activate_ability(b,0,v,idx,{},p),true); settle(b); EX(current_power(b,*find_permanent(b,v)),3); EX(current_has_type(b,*find_permanent(b,v),card_type::creature),true); }
 std::cout<<"704 legend rule with walkers: two Jaces different names ok; same name one goes\n";
 { Battle b=fresh(); int a=bf(b,0,"Jace, the Mind Sculptor"), c=bf(b,0,"Jace, Wielder of Mysteries"); loy(b,a,3); loy(b,c,4); cast(b,0,"Black Lotus",{}); settle(b); EX(b.players[0].battlefield.size(),(size_t)3); }
 std::cout<<"118.12 / Daze-Mana Leak: pay with mana abilities mid resolution\n";
 { Battle b=fresh(); int t[3]; for(int&i:t) i=bf(b,0,"Taiga"); cast(b,0,"Black Lotus",{}); pass_priority(b,0); cast(b,1,"Mana Leak",pool_of(0,1,0,0,0,1),{TS(b.priority.stack.back().id)}); pass_pair(b); show(b,4); for(int i:t) activate_mana_ability(b,0,i,0); auto v=mana_payment_for(b,0); EX(v.has_value(),true); if(v) EX(choose_mana_payment(b,0,v->request_id,true),true); settle(b); EX(nbf(b,0,"Black Lotus"),1); }
 DONE }
