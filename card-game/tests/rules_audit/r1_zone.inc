void probe(){ setup();
 std::cout<<"400.7 spell loses target when it blinks (Ephemerate-like via Flickerwisp?)\n";
 { // Bolt targets creature; creature bounced and recast is new object: use Karakas on own legend in response
   Battle b=fresh(); int k=bf(b,1,"Karakas"); int th=bf(b,1,"Thalia, Guardian of Thraben"); cast(b,0,"Lightning Bolt",pool_of(0,0,0,1,0,1),{TI(b,th)}); P(b.priority.stack.size());
   pass_priority(b,0); EX(activate_ability(b,1,k,1,{TI(b,th)}),true); settle(b); EX(nhand(b,1,"Thalia, Guardian of Thraben"),1); EX(ngy(b,0,"Lightning Bolt"),1); EX(b.players[1].life,20); }
 std::cout<<"400.7a control-change/keyword effects on a spell stay on the permanent: Arena of Glory haste\n";
 { Battle b=fresh(); int a=bf(b,0,"Arena of Glory"); auto abs=mana_abilities_of(b,*find_permanent(b,a)); for(auto&m:abs) std::cout<<"   idx "<<m.index<<" opts "<<m.options.size()<<"\n"; b.players[0].mana=pool_of(0,0,0,1,0,0); bool ok=false; for(auto&m:abs) if(m.exert) ok=activate_mana_ability(b,0,a,m.index); EX(ok,true);
   EX(cast(b,0,"Phyrexian Revoker",b.players[0].mana),true); settle(b); show(b,5); settle(b); const auto*p=named(b,"Phyrexian Revoker"); EX(p&&current_has_keyword(b,*p,keyword::haste),true);}
 std::cout<<"400.3 stolen card goes to owner's graveyard/hand\n";
 { Battle b=fresh(); int s=bf(b,1,"Sol Ring"); int d=bf(b,0,"Dack Fayden"); find_permanent(b,d)->counters["loyalty"]=5; EX(activate_ability(b,0,d,2,{TI(b,s)}),true); settle(b); EX(find_permanent(b,s)->controller,0);
   int i=put_in_hand(b,0,C("Vindicate")); b.players[0].mana=pool_of(1,0,1,0,0,1); play_card(b,0,i,{TI(b,s)}); settle(b); EX(ngy(b,1,"Sol Ring"),1); EX(ngy(b,0,"Sol Ring"),0); }
 std::cout<<"Blink (Flickerwisp/Ephemerate) removes counters, stolen returns to owner\n";
 { Battle b=fresh(); int s=bf(b,1,"Sol Ring"); int d=bf(b,0,"Dack Fayden"); find_permanent(b,d)->counters["loyalty"]=5; activate_ability(b,0,d,2,{TI(b,s)}); settle(b);
   cast(b,0,"Flickerwisp",pool_of(2,0,0,0,0,1)); while(b.priority.stack.size()&&b.priority.pending.empty()) pass_pair(b); show(b); choose_trigger(b,0,0,{TI(b,s)}); settle(b); EX(nexile(b,"Sol Ring"),1); advance_to(b,turn_step::end); settle(b); EX(nbf(b,1,"Sol Ring"),1); EX(nbf(b,0,"Sol Ring"),0); }
 std::cout<<"401.7 Nth from the top with short library: Teferi -3\n";
 { Battle b=fresh(); int s=bf(b,1,"Sol Ring"); int t=bf(b,0,"Teferi, Hero of Dominaria"); find_permanent(b,t)->counters["loyalty"]=4; b.players[1].library.resize(2); activate_ability(b,0,t,2,{TI(b,s)}); settle(b); EX(b.players[1].library.size(),(size_t)3); EX(b.players[1].library.front().source->card_name,std::string("Sol Ring")); }
 { Battle b=fresh(); int s=bf(b,1,"Sol Ring"); int t=bf(b,0,"Teferi, Hero of Dominaria"); find_permanent(b,t)->counters["loyalty"]=4; b.players[1].library.resize(5); activate_ability(b,0,t,2,{TI(b,s)}); settle(b); EX(b.players[1].library[3].source->card_name,std::string("Sol Ring")); }
 std::cout<<"400.4a/304.4 instants cannot enter: Oath? Show and Tell offers only permanents\n";
 { Battle b=fresh(); put_in_hand(b,0,C("Lightning Bolt")); put_in_hand(b,1,C("Counterspell")); cast(b,0,"Show and Tell",pool_of(0,1,0,0,0,2)); settle(b); EX(b.players[0].battlefield.size(),(size_t)0); EX(b.players[0].hand.size(),(size_t)1); EX(b.players[1].hand.size(),(size_t)1);}
 std::cout<<"400.7e leaves triggers find card in graveyard: Skullclamp/Chromatic Star etc; Persist loses -1 counters\n";
 { Battle b=fresh(); int w=bf(b,0,"Woodfall Primus"); cast(b,0,"Vindicate",pool_of(1,0,1,0,0,1),{TI(b,w)}); pass_pair(b); show(b,6); settle(b); const auto*p=named(b,"Woodfall Primus"); EX(p!=nullptr,true); if(p) {EX(current_power(b,*p),5); int id=p->id; EX(id!=w,true);} }
 std::cout<<"400.7/606: planeswalker blinked/bounced replays with fresh loyalty and can activate again\n";
 { Battle b=fresh(); int d=bf(b,0,"Dack Fayden"); find_permanent(b,d)->counters["loyalty"]=3; EX(activate_ability(b,0,d,1,{target{0}}),true); settle(b); EX(activate_ability(b,0,d,1,{target{0}}),false); EX(find_permanent(b,d)->counter_count("loyalty"),4);
   cast(b,0,"Flickerwisp",pool_of(2,0,0,0,0,1)); while(b.priority.stack.size()&&b.priority.pending.empty()) pass_pair(b); choose_trigger(b,0,0,{TI(b,d)}); settle(b); advance_to(b,turn_step::end); settle(b); const auto*p=named(b,"Dack Fayden"); EX(p!=nullptr,true); if(p) EX(p->counter_count("loyalty"),3); }
 DONE }
