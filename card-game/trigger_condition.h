#pragma once

#include <optional>

// What a triggered ability waits for (rule 603.2). The engine raises one game event each time one
// of these happens, and every triggered ability whose condition matches it triggers.
enum class trigger_event {
    enters,               // a permanent enters the battlefield
    leaves_battlefield,   // a permanent leaves the battlefield (to `to`, if set)
    put_into_graveyard,   // a card is put into a graveyard (from `from`, if set; "from anywhere" if not)
    cast,                 // a player casts a spell
    attacks,              // a creature is declared as an attacker
    step_begins,          // a step or phase begins
    draws,                // a player draws a card
    discards,             // a player discards a card
    plays_land,           // a player plays a land
    becomes_target,       // a permanent becomes the target of a spell or ability (`player` controls it)
    creates_tokens        // a player creates one or more tokens at once (`player` creates them)
};

// Which object the event must be about: the ability's own source ("when this creature enters"),
// any other object ("whenever another creature dies") or any object at all.
enum class trigger_subject { self, another, any };

// Relative to the ability's controller: who acted (cast, draws, discards, plays_land) or whose turn
// it is (step_begins).
enum class trigger_player { any, you, opponent };

enum class trigger_zone { library, hand, battlefield, graveyard, exile, stack };
enum class trigger_step { upkeep, draw, main1, begin_combat, main2, end };

struct trigger_condition {
    trigger_event event = trigger_event::enters;
    trigger_subject subject = trigger_subject::self;
    trigger_player player = trigger_player::any;
    std::optional<trigger_zone> from{};
    std::optional<trigger_zone> to{};
    std::optional<trigger_step> step{};
    int nth_this_turn = 0;   // cast and draws: only the player's Nth this turn (0: every one)
};
