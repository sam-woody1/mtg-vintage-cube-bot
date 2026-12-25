static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
static int lib(Battle&b,int p,const char*n){ return put_on_library_top(b,p,C(n)); }
static void run(Battle&b,int cap,bool last=false,bool talk=true){ for(int i=0;i<cap;++i){ auto d=current_decision(b); if(d.kind==decision_kind::finished) return; if(d.kind==decision_kind::priority){ if(b.priority.stack.empty()) return; pass_priority(b,d.player); continue;} if(talk) show(b,8); auto a=legal_game_actions(b); if(a.empty()) return; apply_game_action(b,last?a.back():a[0]); } }
void probe(){ setup();
 std::cout<<"306.5b Fractured Identity on a 4-loyalty Jace\n";
 { Battle b=fresh(); int v=bf(b,1,"Jace, the Mind Sculptor"); loy(b,v,4); cast(b,0,"Fractured Identity",pool_of(1,1,0,0,0,3),{TI(b,v)}); settle(b); EX(nbf(b,0,"Jace, the Mind Sculptor"),1); if(named(b,"Jace, the Mind Sculptor")) EX(named(b,"Jace, the Mind Sculptor")->counter_count("loyalty"),3); }
 std::cout<<"Ultron copying Mox Diamond: the token should ask for a land discard\n";
 { Battle b=fresh(); bf(b,0,"Ultron, Artificial Malevolence"); bf(b,0,"Sol Ring"); put_in_hand(b,0,C("Taiga")); cast(b,0,"Mox Diamond",pool_of(0,0,0,0,0,0)); for(int i=0;i<20;++i){ auto d=current_decision(b); if(d.kind==decision_kind::priority&&b.priority.stack.empty()) break; if(d.kind==decision_kind::priority){ b.players[0].mana=pool_of(0,0,0,0,0,2); pass_pair(b);} else { auto a=legal_game_actions(b); apply_game_action(b,d.kind==decision_kind::mana_payment?a[0]:a.back());} } EX(nbf(b,0,"Mox Diamond"),1); P(b.players[0].hand.size()); }
 std::cout<<"202.3d Life // Death has mana value 3 in the library: Spellseeker (<=2) must not find it\n";
 { Battle b=fresh(); b.players[0].library.clear(); lib(b,0,"Life"); lib(b,0,"Lightning Bolt"); cast(b,0,"Spellseeker",pool_of(0,1,0,0,0,2)); for(int i=0;i<10&&current_decision(b).kind!=decision_kind::library_search;++i){ if(current_decision(b).kind==decision_kind::priority) pass_pair(b); else apply_game_action(b,legal_game_actions(b)[0]); } show(b); int n=0; for(auto&x:legal_game_actions(b)) if(auto*s=std::get_if<search_action>(&x.payload)) if(s->object_id) ++n; EX(n,1); }
 { Battle b=fresh(); int g=add_to_graveyard(b,0,C("Life")); std::cout<<"   Life MV fields: "<<C("Life").cost.mana_value()<<" / "<<C("Life").mana_value()<<"\n"; (void)g;}
 std::cout<<"Dark Confidant flips Life: lose 3\n";
 { Battle b=fresh(); bf(b,0,"Dark Confidant"); lib(b,0,"Life"); lib(b,0,"Life"); lib(b,0,"Life"); b.players[1].library.clear(); for(int i=0;i<9;++i) lib(b,1,"Taiga"); for(int i=0;i<40&&!(b.active_player==1&&b.step==turn_step::end);++i) advance_one(b); while(!(b.active_player==0&&b.step==turn_step::upkeep)) advance_one(b); settle(b); EX(b.players[0].life,17); }
 std::cout<<"202.2c Life//Death exiled as a black card for Grief's evoke (both colours in hand)\n";
 { Battle b=fresh(); int i=put_in_hand(b,0,C("Life")); int id=b.players[0].hand[i].id; put_in_hand(b,1,C("Counterspell")); cost_choice o; o.option=1; o.pitch_ids={id}; EX(cast(b,0,"Grief",{}, {},o),true); }
 std::cout<<"709/715 cast faces from the graveyard with Yawgmoth's Will: Petty Theft, Death, Photon\n";
 { Battle b=fresh(); int s=bf(b,1,"Sol Ring"); int g=add_to_graveyard(b,0,C("Brazen Borrower")), l=add_to_graveyard(b,0,C("Life")), m=add_to_graveyard(b,0,C("Monica Rambeau")), r=add_to_graveyard(b,0,C("Ragavan, Nimble Pilferer")), sol=add_to_graveyard(b,0,C("Solitude")); (void)sol; add_to_graveyard(b,0,C("Griselbrand"));
   cast(b,0,"Yawgmoth's Will",pool_of(0,0,1,0,0,2)); settle(b); cost_choice adv; adv.adventure=true; b.players[0].mana=pool_of(0,2,0,0,0,0); EX(cast_from_graveyard(b,0,g,{TI(b,s)},std::nullopt,adv),true);
   settle(b);
   cost_choice bk; bk.back_face=true; target t; b.players[0].mana=pool_of(0,0,1,0,0,1); int gr=0; for(auto&o:b.players[0].graveyard) if(o.source->card_name=="Griselbrand") gr=o.id; EX(cast_from_graveyard(b,0,l,{TG(gr)},std::nullopt,bk),true); settle(b);
   b.players[0].mana=pool_of(2,0,0,1,0,2); EX(cast_from_graveyard(b,0,m,{},std::nullopt,bk),true); settle(b);
   cost_choice d; d.option=1; b.players[0].mana=pool_of(0,0,0,1,0,1); EX(cast_from_graveyard(b,0,r,{},std::nullopt,d),true); }
 std::cout<<"Casting Life from the graveyard under Yawgmoth's Will: spell is only Life (green, mv 1)\n";
 { Battle b=fresh(); int l=add_to_graveyard(b,0,C("Life")); cast(b,0,"Yawgmoth's Will",pool_of(0,0,1,0,0,2)); settle(b); b.players[0].mana=pool_of(0,0,0,0,1,0); EX(cast_from_graveyard(b,0,l),true); if(b.priority.stack.size()){ auto&e=b.priority.stack.back(); auto s=card_filter_subject(e.source,0,0); P((int)s.colors); P(e.source->mana_value()); } 
   Battle c=fresh(); cast(c,0,"Life",pool_of(0,0,0,0,1,0)); if(c.priority.stack.size()){ auto&e=c.priority.stack.back(); auto s=card_filter_subject(e.source,0,0); std::cout<<"   from hand: colors "<<(int)s.colors<<" mv "<<e.source->mana_value()<<"\n"; } }
 std::cout<<"Lurrus: dash Ragavan from the graveyard (alternative costs are allowed, 118.9); bestow Nantuko\n";
 { Battle b=fresh(); bf(b,0,"Lurrus of the Dream-Den"); int r=add_to_graveyard(b,0,C("Ragavan, Nimble Pilferer")); cost_choice d; d.option=1; b.players[0].mana=pool_of(0,0,0,1,0,1); EX(cast_from_graveyard(b,0,r,{},std::nullopt,d),true); EX(cast_from_graveyard(b,0,r),false); }
 std::cout<<"Impulse: opponent's Brazen Borrower exiled by Ragavan can be cast as Petty Theft\n";
 { Battle b=fresh(); int r=bf(b,0,"Ragavan, Nimble Pilferer"); int s=bf(b,1,"Sol Ring"); lib(b,1,"Brazen Borrower"); fight(b,{r}); settle(b); int e=0; for(auto&o:b.exile) e=o.id; P(e); while(b.step!=turn_step::main2) { settle(b); pass_pair(b);} b.players[0].mana=pool_of(0,2,0,0,0,0); cost_choice adv; adv.adventure=true; EX(cast_with_permission(b,0,e,{TI(b,s)},std::nullopt,0,adv),true); }
 DONE }
