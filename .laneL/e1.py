FILES = {
'stack.h': [
("""    std::shared_ptr<const stack_entry> cast_spell{};
};""","""    std::shared_ptr<const stack_entry> cast_spell{};
    // A cast trigger with targets_permanent: the permanents the spell targeted as it was cast
    // ("gain control of those permanents").
    std::vector<int> event_permanents{};
};"""),
("""    std::shared_ptr<const stack_entry> copy_of{};
    int copies_left = -1;
    bool copy_paid = false;
};""","""    std::shared_ptr<const stack_entry> copy_of{};
    int copies_left = -1;
    bool copy_paid = false;
    // The tokens this ability's last create_token instruction created ("attach this to it").
    std::vector<int> created_tokens;
    // The cards (their IDs in exile) this ability's last exile_library_top instruction exiled
    // ("You may cast that card").
    std::vector<int> exiled_cards;
    // separate_piles: 0 not started; 1 the controller is separating; 2 the player is choosing a
    // pile. `pile` is the first pile, `pile_player` whose permanents they are.
    int pile_stage = 0;
    int pile_player = -1;
    std::vector<int> pile;
};"""),
("""bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets = {}, const std::vector<int>& division = {});""",
"""// `modes`: a modal triggered ability's chosen modes ("choose one —", rule 603.3c).
bool choose_trigger(Battle& b, int player, std::size_t pending_index,
                    const std::vector<target>& targets = {}, const std::vector<int>& division = {},
                    const std::vector<int>& modes = {});"""),
],
'optional_choice.h': [
("""    std::string action;        // what saying yes does, in the card_effects action's words
};

struct optional_choice_view {
    int request_id;
    std::string source_name;
    std::string action;
};""","""    std::string action;        // what saying yes does, in the card_effects action's words
    // "You may cast that card" as the ability resolves: the card (its ID in exile). Yes is then
    // casting it (cast_during_resolution, a permitted_cast_action); only no is an answer here.
    int cast_object_id = 0;
};

struct optional_choice_view {
    int request_id;
    std::string source_name;
    std::string action;
    int cast_object_id = 0;   // not 0: say no, or cast this card (see optional_choice_request)
};"""),
],
'player.h': [
("""    bool no_max_hand_size = false;    // an emblem's "You have no maximum hand size"
""","""    bool no_max_hand_size = false;    // an emblem's "You have no maximum hand size"
    // An emblem's "Instant and sorcery cards in your graveyard have retrace" (rule 702.81).
    bool graveyard_retrace = false;
"""),
("""    int attached_to = 0;   // an Equipment: the object ID of the creature it is attached to (0: none)
""","""    int attached_to = 0;   // an Equipment: the object ID of the creature it is attached to (0: none)
    int class_level = 1;   // a Class: its level (rule 716); a permanent that changes zones starts at 1 again
"""),
],
'permanent_choice.h': [
("""    keep
};""","""    keep,
    // "Separate all permanents target player controls into two piles": the chooser picks any
    // number of `owner`'s permanents for the first pile; the rest are the second.
    pile
};"""),
("""    int excluded_id = 0;    // "another": the resolving ability's source, which can't be chosen
};""","""    int excluded_id = 0;    // "another": the resolving ability's source, which can't be chosen
    int owner = -1;         // pile: whose permanents are chosen from (-1: the chooser's)
};"""),
],
'triggers.h': [
("""    int amount = 0;                           // deals_combat_damage: how much damage was dealt
""","""    int amount = 0;                           // deals_combat_damage: how much damage was dealt; cast: the
                                              // spell's mana value; gains_life: how much; becomes_level: the level
"""),
("""trigger_zone trigger_zone_of(zone area);""","""trigger_zone trigger_zone_of(zone area);

// The player gains life (nothing for 0 or less) and a gains_life event is raised.
void player_gains_life(Battle& b, int player, int amount);"""),
],
'game_actions.h': [
("""    std::vector<int> division{};   // a divided instruction's amount for each of its targets
};""","""    std::vector<int> division{};   // a divided instruction's amount for each of its targets
    std::vector<int> modes{};      // a modal triggered ability's chosen modes
};"""),
],
}
