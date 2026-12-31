#pragma once

#include <string>

enum class zone_replacement_kind {
    enter_tapped,
    enter_tapped_unless_two_or_fewer_other_lands,
    enter_tapped_unless_one_or_fewer_other_lands,
    enter_tapped_unless_first_three_turns,
    enter_tapped_unless_control_basic,
    pay_life_or_enter_tapped,
    permanents_enter_tapped,
    opponents_creatures_enter_tapped,
    exile_uncast_creature,
    exile_opponents_graveyard_cards,
    exile_spell_on_exit,
    exile_if_dies,
    discard_land_or_graveyard,
    shuffle_into_library_instead,
    exile_instead_of_graveyard,
    enter_as_copy,
    enter_tapped_unless_control_subtype,
    entry_choice
};

enum class entry_choice_kind { player, card_name, basic_land_type, color };

struct zone_replacement_rule {
    zone_replacement_kind kind;
    int life = 0;
    std::string subtype{};
    std::string counter_kind{};
};
