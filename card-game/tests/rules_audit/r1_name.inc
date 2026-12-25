void probe(){ setup();
 std::cout<<"201.4d/113.6: Revoker naming the back face of a double-faced card on the battlefield\n";
 for(const char*back:{"Tamiyo, Seasoned Scholar","Tamiyo, Inquisitive Student"}){ Battle b=fresh(); bf(b,1,"Tamiyo, Inquisitive Student"); bf(b,1,"Sol Ring"); cast(b,0,"Phyrexian Revoker",pool_of(0,0,0,0,0,2)); pass_pair(b); auto a=legal_game_actions(b); std::cout<<"  options "<<a.size()<<"\n"; if(back==std::string("Tamiyo, Seasoned Scholar")) show(b,12); auto z=zone_choice_for(b,0); if(z) for(auto&o:z->options) std::cout<<"   ["<<o.source_name<<"]"; std::cout<<"\n"; if(0) for(auto&x:a) std::cout<<"   "<<format_game_action(x)<<" "<<"\n"; }
 std::cout<<"named card stops non-mana and mana abilities; not other cards; nor cards in hand cycling\n";
 { Battle b=fresh(); int s=bf(b,1,"Sol Ring"); int s2=bf(b,1,"Mana Vault"); int r=bf(b,0,"Phyrexian Revoker"); find_permanent(b,r)->chosen_name="Sol Ring"; pass_priority(b,0); EX(activate_mana_ability(b,1,s,0),false); EX(activate_mana_ability(b,1,s2,0),true); }
 std::cout<<"400.2/402.3 hidden information: same public state, a different unseen card in the opponent's library\n";
 { auto opts=[&](const char*hidden){ Battle b=fresh(); put_on_library_top(b,1,C(hidden)); cast(b,0,"Phyrexian Revoker",pool_of(0,0,0,0,0,2)); pass_pair(b); auto z=zone_choice_for(b,0); std::string t; if(z) for(auto&o:z->options) t+="["+o.source_name+"]"; return t; }; auto x=opts("Black Lotus"), y=opts("Umezawa's Jitte"); std::cout<<"   "<<x<<"\n   "<<y<<"\n"; EX(x==y,true); }
 DONE }
// leak check: identical public state, different hidden opponent decks -> the option list differs
