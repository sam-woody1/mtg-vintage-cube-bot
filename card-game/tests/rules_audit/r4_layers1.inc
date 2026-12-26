void probe() { SETUP
  { std::cout << "A. Oko'd creature, Equipment attached LATER keeps its grant (613.7e)\n"; R f(deck, all);
    int oko = f.walker(0,"Oko, Thief of Crowns"); int bear = f.field(0,"Llanowar Elves"); int boots = f.field(0,"Lavaspur Boots");
    f.act(0,oko,2,{P(bear)}); expect(f.pt(bear)=="3/3","elk 3/3",f.pt(bear));
    f.act(0,boots,1,{P(bear)});
    expect(find_permanent(f.b,boots)->attached_to==bear,"equipped");
    expect(f.pt(bear)=="4/3","+1/+0",f.pt(bear)); expect(f.kw(bear,keyword::haste),"has haste from Boots equipped after Oko"); }
  { std::cout << "A2. equipped first, then Oko: loses haste\n"; R f(deck, all);
    int oko = f.walker(0,"Oko, Thief of Crowns"); int bear = f.field(0,"Llanowar Elves"); int boots = f.field(0,"Lavaspur Boots");
    f.act(0,boots,1,{P(bear)}); expect(f.kw(bear,keyword::haste),"haste"); f.act(0,oko,2,{P(bear)});
    expect(!f.kw(bear,keyword::haste),"haste removed"); expect(f.pt(bear)=="4/3","4/3",f.pt(bear)); }
  { std::cout << "B. Oko'd artifact creature, then Krang cast\n"; R f(deck, all);
    int oko = f.walker(0,"Oko, Thief of Crowns"); 
    int mox = f.field(0,"Mox Ruby"); f.act(0,oko,2,{P(mox)}); expect(f.pt(mox)=="3/3","elk mox",f.pt(mox));
    f.cast_all(0,"Krang, Utrom Warlord"); expect(!f.kw(mox,keyword::flying)&&!f.kw(mox,keyword::indestructible),"Oko's Elk isn't an artifact any more, so Krang doesn't help it"); }
  { std::cout << "C. keyword counter put after Oko (Arwen lifelink counter)\n"; R f(deck, all);
    int oko = f.walker(0,"Oko, Thief of Crowns"); int bear = f.field(0,"Llanowar Elves");
    f.act(0,oko,2,{P(bear)}); f.cast_all(0,"Arwen, Mortal Queen"); int ar=f.first(0,"Arwen, Mortal Queen");
    f.act(0,ar,1,{P(bear)}); expect(f.counters(bear,"lifelink")==1,"has lifelink counter"); expect(f.pt(bear)=="4/4","4/4",f.pt(bear));
    expect(f.kw(bear,keyword::indestructible),"indestructible until eot (timed, later)"); expect(f.kw(bear,keyword::lifelink),"lifelink from the later counter"); }
  { std::cout << "D. Wasp leaves: creature gets its statics back at once\n"; R f(deck, all);
    int ad = f.field(1,"Thalia, Guardian of Thraben"); int ade=f.field(1,"Adeline, Resplendent Cathar");
    f.tq={{P(ade)}}; f.cast_all(0,"The Wondrous Wasp"); int w=f.first(0,"The Wondrous Wasp"); (void)ad;
    expect(f.pt(ade)=="0/4","Adeline w/o abilities 0/4",f.pt(ade)); expect(!f.kw(ade,keyword::vigilance),"no vigilance");
    f.cast_all(0,"Swords to Plowshares",{P(w)}); expect(!find_permanent(f.b,w),"wasp gone");
    expect(f.kw(ade,keyword::vigilance),"vigilance back"); expect(f.pt(ade)=="2/4","power 2 again (2 creatures)",f.pt(ade)); }
  { std::cout << "E. Kaito hit by Tidebinder-style loss: still 3/4 Ninja creature on his turn without hexproof (613.6)\n"; R f(deck, all);
    int k=f.walker(0,"Kaito, Bane of Nightmares",4); expect(f.pt(k)=="3/4","3/4",f.pt(k));
    f.activate(0,k,3); int ab=f.b.priority.stack.back().id; f.tq={{S(ab)}}; f.play(1,"Tishana's Tidebinder"); f.settle();
    expect(!f.kw(k,keyword::hexproof),"hexproof lost"); expect(f.now(k).has_type(card_type::creature)&&f.pt(k)=="3/4","still 3/4 creature",f.pt(k)); }
  { std::cout << "F. Urborg animated by Life, then Oko'd: lands are still Swamps (613.6)\n"; R f(deck, all);
    int u=f.field(0,"Urborg, Tomb of Yawgmoth"); int cr=f.field(0,"City of Traitors"); int oko=f.walker(0,"Oko, Thief of Crowns");
    int nis=f.walker(0,"Nissa, Who Shakes the World"); f.act(0,nis,1,{P(u)}); f.act(0,oko,2,{P(u)}); expect(f.pt(u)=="6/6","elk urborg",f.pt(u));
    expect(f.now(cr).has_subtype("Swamp"),"other land still a Swamp"); }
  { std::cout << "G. Doctor Doom + animated (crewed) Vehicle\n"; R f(deck, all);
    int d=f.field(0,"Doctor Doom"); int c=f.field(0,"Smuggler's Copter"); int e=f.field(0,"Llanowar Elves"); expect(!f.kw(d,keyword::indestructible),"not yet");
    cost_choice cc; cc.tap_ids={e}; f.act(0,c,3,{},cc); expect(f.now(c).has_type(card_type::creature),"crewed"); expect(f.kw(d,keyword::indestructible),"Doom indestructible while copter is an artifact creature"); }
  { std::cout << "H. Nadu before Oko: elk has no Nadu ability\n"; R f(deck, all);
    f.field(0,"Nadu, Winged Wisdom"); int bear=f.field(0,"Llanowar Elves"); int oko=f.walker(0,"Oko, Thief of Crowns"); f.act(0,oko,2,{P(bear)});
    auto n=f.b.players[0].library.size(); f.cast_all(0,"Swords to Plowshares",{P(bear)}); expect(f.b.players[0].library.size()==n,"no Nadu trigger for the Elk"); }
  DONE; }
