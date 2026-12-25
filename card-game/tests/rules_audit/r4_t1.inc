void probe() { SETUP
  { R f(deck, all); f.clear_hands(); int c=f.field(1,"Griselbrand"); f.verbose=true; f.tq={{P(c)}}; f.play(0,"Aang, Swift Savior"); for(int i=0;i<20;i++){ auto d=current_decision(f.b); std::cout<<"kind "<<int(d.kind)<<" p"<<d.player<<" stack "<<f.b.priority.stack.size()<<"\n"; if(!f.step1())break;} f.dump(0); f.dump(1); std::cout<<f.in_ex("Griselbrand")<<"\n"; 
   f.cast_all(0,"Remand"); }
  { R f(deck, all); int o=f.field(1,"Mox Ruby"); int a=f.field(0,"Alpha Deathclaw"); f.tq={{P(o)}}; f.act(0,a,3); int n=f.counters(a,"+1/+1"); f.act(0,a,3); expect(f.counters(a,"+1/+1")==4&&n==4,"monstrosity only once",std::to_string(n)); expect(!find_permanent(f.b,o),"became monstrous trigger once"); }
}
