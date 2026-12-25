void probe() { SETUP
  for (int i=0;i<2;i++) { R f(deck, all); f.clear_hands(); int v=f.field(0,"Ghost Vacuum"); int g=add_to_graveyard(f.b,1,f.get("Griselbrand")); f.act(0,v,1,{G(g)}); find_permanent(f.b,v)->tapped=false; f.field(0,i?"Vaultborn Tyrant":"Enduring Innocence"); f.act(0,v,2); std::size_t n=f.b.players[0].hand.size();
    if(i) expect(n==0,"Vaultborn Tyrant (power 4+ enters) must not trigger for the 1/1",std::to_string(n)+" cards drawn"); else expect(n==1,"Enduring Innocence (power 2 or less enters) must trigger for the 1/1",std::to_string(n)+" cards drawn"); }
  DONE; }
