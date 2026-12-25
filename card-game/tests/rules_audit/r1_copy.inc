static void loy(Battle&b,int id,int n){ find_permanent(b,id)->counters["loyalty"]=n; }
static void fi(const char*victim){ Battle b=fresh(); int v=bf(b,1,victim); find_permanent(b,v)->chosen_name="Lightning Bolt"; std::cout<<" Fractured Identity on "<<victim<<"\n"; EX(cast(b,0,"Fractured Identity",pool_of(1,1,0,0,0,3),{TI(b,v)}),true); while(!b.priority.stack.empty()&&current_decision(b).kind==decision_kind::priority) pass_pair(b); show(b,4); settle(b); for(auto&o:b.players[0].battlefield) std::cout<<"   token "<<o.source->card_name<<" "<<o.source->power.value_or(-9)<<"/"<<o.source->toughness.value_or(-9)<<" loyalty "<<o.counter_count("loyalty")<<" name '"<<o.chosen_name<<"' tapped "<<o.tapped<<" token "<<o.source->token<<"\n"; P(b.players[0].battlefield.size()); P(b.priority.pending.size()); }
void probe(){ setup();
 std::cout<<"707/306.5b token copies: loyalty, as-enters choices\n";
 fi("Jace, the Mind Sculptor"); fi("Phyrexian Revoker"); fi("Phyrexian Metamorph"); fi("True-Name Nemesis"); fi("Baloth Prime"); fi("Pentad Prism"); fi("Mox Diamond"); fi("Chrome Mox"); fi("Tishana's Tidebinder"); fi("The One Ring"); fi("Stormchaser's Talent");
 DONE }
