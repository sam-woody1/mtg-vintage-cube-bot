int probe(){
 { cout<<"Crew: another untapped creatures (702.122a)\n"; G g; int c=g.field(0,"Smuggler's Copter"); int bear=g.field(0,"Grizzly Bear"); g.to(turn_step::main1);
   EXPECT(g.act(0,{"Smuggler's Copter"}),"crewed with bear"); g.settle(); EXPECT(current_has_type(g.b,*g.o(c),card_type::creature),"copter is a creature"); EXPECT(g.o(bear)->tapped,"bear tapped");
   activate_action a{c,0,{},{}}; for(int i=1;i<5;i++){ a.ability_index=i; a.payment.choice.tap_ids={c}; if(is_legal_game_action(g.b,{0,a})){ apply_game_action(g.b,{0,a}); break;} }
   EXPECT(!g.o(c)->tapped,"702.122a: engine must refuse Copter tapping ITSELF for its crew cost");
 }
 { cout<<"summoning-sick creature can crew (702.122c)\n"; G g; int c=g.field(0,"Smuggler's Copter"); int bear=g.field(0,"Grizzly Bear"); g.b.players[0].battlefield[1].summoning_sick=true; g.to(turn_step::main1); (void)c;(void)bear;
   EXPECT(g.act(0,{"Smuggler's Copter"}),"crewed with sick bear"); }
 return done(); }
