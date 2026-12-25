void probe(){auto A=all_with_basics();auto D=load_deck("cards.db","Red Green Starter");
 env e(D,A); for(auto n:{"Lightning Bolt","Sol Ring","Forest"})e.grave(0,n); int g=e.grave(0,"Grizzly Bear"); int s=e.b.players[0].graveyard[1].id; int w=e.field(0,"Shifting Woodland");
 e.b.players[0].mana=pool_of(0,0,0,0,2,2); EX("copy Bear",true,e.act(0,activate_action{w,2,{ing(g)},{}})); e.settle(); 
 // Held second activation is impossible (the copy lacks it), so hold it under the first.
 env f(D,A); for(auto n:{"Lightning Bolt","Sol Ring","Forest"})f.grave(0,n); int g2=f.grave(0,"Grizzly Bear"); s=0; for(auto&c:f.b.players[0].graveyard)if(c.source->card_name=="Sol Ring")s=c.id; int v=f.field(0,"Shifting Woodland");
 advance_to(f.b,turn_step::begin_combat); f.b.players[0].mana=pool_of(0,0,0,0,4,4); bool a=f.act(0,activate_action{v,2,{ing(s)},{}}),b=f.act(0,activate_action{v,2,{ing(g2)},{}}); cout<<"both "<<a<<b<<"\n"; pass_pair(f.b); cout<<"step "<<(int)f.b.step<<" is "<<f.o(v)->source->card_name<<" stack "<<f.b.priority.stack.size()<<"\n";
 cout<<"attack while the other is on the stack: "<<f.act(0,attack_action{{v}})<<"\n";
 cout<<good<<" ok "<<bad<<" diff\n"; }
