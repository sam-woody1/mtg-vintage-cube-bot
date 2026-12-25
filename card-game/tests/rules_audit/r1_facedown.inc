void probe(){ setup();
 std::cout<<"406.3 Headliner Scarlett: exile the top card face down\n";
 { Battle b=fresh(); bf(b,0,"Headliner Scarlett"); for(int i=0;i<60&&!(b.active_player==1&&b.step==turn_step::main1);++i) advance_one(b); for(int i=0;i<60&&!(b.active_player==0&&b.step==turn_step::upkeep);++i) advance_one(b); put_on_library_top(b,0,C("Lightning Bolt")); settle(b); EX(b.exile.size(),(size_t)1); if(b.exile.size()){ EX(b.exile[0].face_down,true); std::cout<<"   "<<b.exile[0].source->card_name<<"\n"; } }
 std::cout<<"402.3 Trinket Mage reveals the card; Eternal Witness / bounce put a public card into the hand\n";
 { Battle b=fresh(); put_on_library_top(b,0,C("Sol Ring")); cast(b,0,"Trinket Mage",pool_of(0,1,0,0,0,2)); settle(b); EX(nhand(b,0,"Sol Ring"),1); EX(known_hand_cards(b,1).size(),(size_t)1); }
 { Battle b=fresh(); int s=bf(b,1,"Sol Ring"); cast(b,0,"Petty Theft",pool_of(0,1,0,0,0,1),{TI(b,s)}); if(find_permanent(b,s)){ b.players[0].hand.clear(); cast(b,0,"Upheaval",pool_of(0,2,0,0,0,4)); settle(b);} EX(nhand(b,1,"Sol Ring"),1); EX(known_hand_cards(b,0).size(),(size_t)1); }
 DONE }
