MAIN(
 for(int pick=0;pick<2;pick++){F f(deck,all); f.field(0,"Abhorrent Oculus"); put_on_library_top(f.b,0,f.get("Brazen Borrower"));put_on_library_top(f.b,0,f.get("Lightning Bolt")); f.next_upkeep_of(1); f.show(); f.nth(pick); f.show("after"); f.settle(); for(auto&x:f.p(0).battlefield)std::cout<<" bf "<<x.source->card_name<<" fd "<<x.face_down<<" "<<f.pw(x.id)<<"/"<<f.to(x.id)<<"\n"; std::cout<<zones_of(f,"Brazen Borrower")<<"|"<<zones_of(f,"Lightning Bolt")<<"\n";}
)
