static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
void probe(){ setup();
 std::cout<<"402.3/400.2 known hand cards: reveal, then card leaves and returns\n";
 { Battle b=fresh(); put_in_hand(b,1,C("Counterspell")); put_in_hand(b,1,C("Lightning Bolt")); EX(known_hand_cards(b,0).size(),(size_t)0); cast(b,0,"Gitaxian Probe",pool_of(0,1,0,0,0,0),{target{1}}); settle(b); EX(known_hand_cards(b,0).size(),(size_t)2); 
   // opponent draws: not known
   cast(b,0,"Ancestral Recall",pool_of(0,1,0,0,0,0),{target{1}}); settle(b); EX(known_hand_cards(b,0).size(),(size_t)2); 
   cast(b,0,"Timetwister",pool_of(0,1,0,0,0,2)); settle(b); EX(known_hand_cards(b,0).size(),(size_t)0); EX(known_hand_cards(b,1).size(),(size_t)0); }
 std::cout<<"401.2 library knowledge: Brainstorm/Ponder knows top; shuffle forgets\n";
 { Battle b=fresh(); cast(b,0,"Brainstorm",pool_of(0,1,0,0,0,0)); settle(b); P(known_library_cards(b,0,0).size()); EX(known_library_cards(b,1,0).size(),(size_t)0); int f=bf(b,0,"Flooded Strand"); int idx=find_permanent(b,f)->source->activated_abilities[0].index; activate_ability(b,0,f,idx); settle(b); EX(known_library_cards(b,0,0).size(),(size_t)0); EX(b.players[0].life,19); }
 std::cout<<"library_look view only for the chooser; search view only for searcher\n";
 { Battle b=fresh(); cast(b,0,"Ponder",pool_of(0,1,0,0,0,0)); pass_pair(b); EX(library_look_for(b,0).has_value(),true); EX(library_look_for(b,1).has_value(),false); EX(legal_game_actions(b,1).size(),(size_t)0); }
 { Battle b=fresh(); cast(b,0,"Demonic Tutor",pool_of(0,0,1,0,0,1)); pass_pair(b); EX(library_search_for(b,0).has_value(),true); EX(library_search_for(b,1).has_value(),false); settle(b); EX(b.players[0].hand.size(),(size_t)1); EX(known_hand_cards(b,1).size(),(size_t)0); }
 std::cout<<"Revealed tutor is known (Trinket Mage)\n";
 { Battle b=fresh(); put_on_library_top(b,0,C("Sol Ring")); cast(b,0,"Trinket Mage",pool_of(0,1,0,0,0,2)); settle(b); P(nhand(b,0,"Sol Ring")); EX(known_hand_cards(b,1).size(),(size_t)nhand(b,0,"Sol Ring")); }
 std::cout<<"Public cards going to hand (Regrowth, bounce) — opponent has seen them\n";
 { Battle b=fresh(); int g=add_to_graveyard(b,0,C("Black Lotus")); cast(b,0,"Noxious Revival"==std::string("")?"":"Eternal Witness",pool_of(0,0,0,0,2,1)); settle(b); if(trigger_choice_player(b)>=0) {choose_trigger(b,0,0,{TG(g)});} settle(b); P(nhand(b,0,"Black Lotus")); P(known_hand_cards(b,1).size()); }
 std::cout<<"406.3 face-down exile: Memory Jar cards\n";
 { Battle b=fresh(); int j=bf(b,0,"Memory Jar"); put_in_hand(b,1,C("Counterspell")); put_in_hand(b,0,C("Taiga")); int idx=find_permanent(b,j)->source->activated_abilities[0].index; EX(activate_ability(b,0,j,idx),true); settle(b); EX(b.exile.size(),(size_t)2); bool fd=true; for(auto&o:b.exile) fd&=o.face_down; EX(fd,true); EX(b.players[1].hand.size(),(size_t)7); for(int i=0;i<30&&b.step!=turn_step::end;++i){settle(b);advance_one(b);} settle(b); EX(nhand(b,1,"Counterspell"),1); EX(b.players[1].hand.size(),(size_t)1); EX(b.players[0].hand.size(),(size_t)1); }
 std::cout<<"401.5 Citadel: top card visible to owner only; land from top uses land drop\n";
 { Battle b=fresh(); bf(b,0,"Bolas's Citadel"); EX(known_library_cards(b,0,0).size(),(size_t)1); EX(known_library_cards(b,1,0).size(),(size_t)0); int t=put_on_library_top(b,0,C("Taiga")); int u=put_on_library_top(b,0,C("Tundra")); EX(cast_from_graveyard(b,0,t),false); EX(cast_from_graveyard(b,0,u),true); EX(cast_from_graveyard(b,0,t),false); }
 std::cout<<"Shelldock Isle hidden land / spell\n";
 for(const char*top:{"Griselbrand","Taiga"}){ Battle b=fresh(); b.players[0].library.resize(10); int first=put_on_library_top(b,0,C(top)); (void)first; int i=put_in_hand(b,0,C("Shelldock Isle")); play_card(b,0,i); for(int k=0;k<10;++k){ auto d=current_decision(b); if(d.kind==decision_kind::library_look){ auto a=legal_game_actions(b); show(b,3); apply_game_action(b,a[0]); break;} if(d.kind==decision_kind::priority&&b.priority.stack.empty()) break; if(d.kind==decision_kind::priority) pass_pair(b); else apply_game_action(b,legal_game_actions(b)[0]); } for(auto&o:b.exile) std::cout<<"   hidden: "<<o.source->card_name<<" fd "<<o.face_down<<"\n"; int s=named(b,"Shelldock Isle")->id; find_permanent(b,s)->tapped=false; b.players[0].mana=pool_of(0,1,0,0,0,0); b.players[0].lands_played_this_turn=0; int idx=0; for(auto&a:find_permanent(b,s)->source->activated_abilities) idx=a.index; EX(activate_ability(b,0,s,idx),true); pass_pair(b); show(b,4); }
 DONE }
