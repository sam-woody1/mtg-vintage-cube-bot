#pragma once

#include <string>

enum class zone_replacement_kind {
    enter_tapped,
    enter_tapped_unless_two_or_fewer_other_lands,   // fast lands
    enter_tapped_unless_one_or_fewer_other_lands,   // MTGO cube (Den of the Bugbear)
    enter_tapped_unless_first_three_turns,          // Starting Town: unless it's your 1st-3rd turn
    enter_tapped_unless_control_basic,              // unless you control a basic land
    pay_life_or_enter_tapped,
    permanents_enter_tapped,
    opponents_creatures_enter_tapped,   // MTGO cube: "Artifacts and creatures your opponents control enter tapped"
    exile_uncast_creature,
    exile_opponents_graveyard_cards,
    exile_spell_on_exit,
    exile_if_dies,      // a creature that would die this turn is exiled instead (Battle::exile_if_dies)
    // "If this would enter, you may discard a land card instead. If you do, put it onto the
    // battlefield. If you don't, put it into its owner's graveyard."
    discard_land_or_graveyard,
    // "If this would be put into a graveyard from anywhere, reveal it and shuffle it into its owner's
    // library instead" (the card's own, in every zone).
    shuffle_into_library_instead,
    // "If a card would be put into your graveyard from anywhere this turn, exile that card instead"
    // (Player::graveyard_exile_turn).
    exile_instead_of_graveyard,
    // Lane S: "You may have this enter as a copy of ..." (rule 707.2, 614.1c): the card's
    // card::enters_as_copy says what may be copied; its controller chooses as it would enter.
    enter_as_copy,
    // Lane S: "This land enters tapped unless you control a Forest": `subtype` (alternatives
    // separated by '|').
    enter_tapped_unless_control_subtype,
    // Lane V: "As this enters, choose a player / a card name / a basic land type" (rule 614.12): the
    // card's card::entry_choice says what; its controller chooses as it would enter, and the
    // permanent keeps the choice (permanent::chosen_player, permanent::chosen_name).
    entry_choice
};

// Lane V (card_entry_choices): what "as this enters, choose ..." chooses.
enum class entry_choice_kind { player, card_name, basic_land_type, color };

struct zone_replacement_rule {
    zone_replacement_kind kind;
    int life = 0;
    std::string subtype{};   // enter_tapped_unless_control_subtype
    // Lane W, exile_opponents_graveyard_cards: "exile it with a void counter on it": the kind of counter
    // the exiled card gets (Battle::exile_counters); empty: none.
    std::string counter_kind{};
};
