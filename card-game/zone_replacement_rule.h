#pragma once

enum class zone_replacement_kind {
    enter_tapped,
    enter_tapped_unless_two_or_fewer_other_lands,   // fast lands
    enter_tapped_unless_first_three_turns,          // Starting Town: unless it's your 1st-3rd turn
    enter_tapped_unless_control_basic,              // unless you control a basic land
    pay_life_or_enter_tapped,
    permanents_enter_tapped,
    exile_uncast_creature,
    exile_opponents_graveyard_cards,
    exile_spell_on_exit,
    exile_if_dies       // a creature that would die this turn is exiled instead (Battle::exile_if_dies)
};

struct zone_replacement_rule {
    zone_replacement_kind kind;
    int life = 0;
};
