// Same root cause: what else is lost when an entry pauses for a choice?
static vector<card> A,D;
void probe(){A=all_with_basics();D=load_deck("cards.db","Red Green Starter");
 // is explicit allocation / other mana floating: does the haste mana get offered?
 { env e(D,A); int a=e.field(0,"Arena of Glory"); e.b.players[0].mana=pool_of(0,0,0,1,0,0); e.act(0,mana_action{a,2,0}); int m=e.hand(0,"Grizzly Bear"); e.b.players[0].mana=pool_of(1,0,0,0,1,0); int k=0; for(auto&x:legal_game_actions(e.b))if(auto*p=get_if<play_action>(&x.payload))if(p->object_id==m){++k;} cout<<"play actions for Bear: "<<k<<"\n"; e.act(0,play_action{m}); e.settle(); int c=e.first(0,"Grizzly Bear"); EX("Bear with W+G+RR(haste) floating: haste offered as listed action or used",true,k>1||current_has_keyword(e.b,*e.o(c),keyword::haste)); }
 cout<<good<<" ok "<<bad<<" diff\n"; }
