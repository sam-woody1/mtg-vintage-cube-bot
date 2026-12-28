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
    creates_tokens,       // a player creates one or more tokens at once (`player` creates them)
    deals_combat_damage,  // a creature deals combat damage to a player (`player` is the one dealt damage)
    attacks_alone,        // a creature is the only one declared as an attacker (`player` attacks)
    sacrificed,           // a player sacrifices a permanent (`player` sacrifices it)
    blocks,               // a creature is declared as a blocker (`player` blocks)
    transforms,           // a permanent transforms (only its new face's abilities see it)
    you_become_target,    // the ability's controller becomes the target of a spell or ability (`player` controls it)
    player_attacks,       // a player attacks with one or more creatures, once per combat ("whenever you attack")
    attackers_unblocked,  // one or more creatures attacking a player aren't blocked, once per combat
                          // (`player` attacks)
    put_into_exile,       // a card is put into exile from a library or a graveyard (`player` owns it)
    gains_life,           // a player gains life (`player` gains it; the event's amount is how much)
    becomes_level,        // a Class becomes a level (the object; the event's amount is the level)
    deals_any_combat_damage,   // a creature deals combat damage to anything, once however many it damaged
    lore_counters,        // lore counters are put on a permanent (a Saga's chapter abilities, rule 714.2c)
    // Lane R: a creature deals combat damage to a creature (the object is the one dealing it; the
    // trigger's "that creature", target 'event_object', is the creature dealt damage). Once per creature.
    deals_combat_damage_to_creature,
    becomes_monstrous,    // lane T: the permanent becomes monstrous (rule 701.37b)
    // Lane T: a permanent is dealt damage (the event's amount is how much: all of it dealt at the
    // same time, once per permanent).
    dealt_damage,
    // Lane X: a spell becomes the target of a spell or ability (`player` controls that one; the object is
    // the targeted spell, with its card's characteristics): "or a creature spell you control" (Surrak).
    spell_becomes_target,
    // Lane Y: an untapped permanent on the battlefield becomes tapped, as a cost, by attacking or by an
    // effect (rule 603.2e: not one that enters tapped).
    becomes_tapped,
    // Lane Y (Wan Shi Tong): one or more cards were put into a library from anywhere: once each time state-based
    // actions are checked, however many and into whichever library.
    cards_into_library,
    // Lane Y (Emperor of Bones): one or more +1/+1 counters were put on a permanent, seen as state-based actions are
    // checked (once for all since the last check).
    plus_counters_put,
    // MTGO cube: a permanent deals damage, combat or not (the event's amount is how much: all it deals at the same time).
    deals_damage,
    // MTGO cube: a player searches their library.
    searches_library,
    // MTGO cube: a card leaves a graveyard (`player` owns it): once for each card.
    leaves_graveyard,
    // MTGO cube: a state trigger (rule 603.8): the permanent has no counters of triggered_ability::if_source_counter's
    // kind. It triggers as state-based actions are checked, and not again while it is waiting or on the stack.
    no_counters
};

// Which object the event must be about: the ability's own source ("when this creature enters"),
// any other object ("whenever another creature dies"), any object at all, or the permanent the
// source is attached to ("whenever equipped creature dies").
enum class trigger_subject { self, another, any, attached };

// Relative to the ability's controller: who acted (cast, draws, discards, plays_land) or whose turn
// it is (step_begins).
enum class trigger_player { any, you, opponent };

enum class trigger_zone { library, hand, battlefield, graveyard, exile, stack };
// cleanup: only for the delayed sacrifice of a flash_sacrifice permanent (rule 514.3a).
enum class trigger_step { upkeep, draw, main1, begin_combat, main2, end, cleanup };

struct trigger_condition {
    trigger_event event = trigger_event::enters;
    trigger_subject subject = trigger_subject::self;
    trigger_player player = trigger_player::any;
    std::optional<trigger_zone> from{};
    std::optional<trigger_zone> or_from{};   // "from your library and/or your graveyard": either zone
    std::optional<trigger_zone> to{};
    std::optional<trigger_step> step{};
    int nth_this_turn = 0;   // cast, draws, plays_land: only the player's Nth this turn (0: every one)
    int min_nth_this_turn = 0;   // ... or only their Nth and later ("if it wasn't the first")
    // Lane R: a cast trigger's nth_this_turn counts only noncreature spells ("your fourth
    // noncreature spell each turn").
    bool nth_noncreature = false;
    int min_source_x = 0;    // only if X for the source permanent was at least this (ravenous)
    bool evoked = false;     // only if the source's spell was cast for its evoke cost (rule 702.74a)
    bool impending = false;  // MTGO cube: only if the source's spell was cast for its impending cost (rule 702.176a)
    bool or_copy = false;    // cast: also when the player copies a matching spell ("cast or copy", magecraft)
    bool replicated = false; // only if the source spell's replicate cost was paid (rule 702.56a)
    // Only if the source permanent had no -1/-1 counters on it as the event happened (persist).
    bool no_minus_counters = false;
    // attacks: only if at least this many creatures attack in that declaration ("whenever equipped
    // creature and at least one other creature attack": 2). 0: any number.
    int min_attackers = 0;
    // lore_counters: a Saga's chapter ability (rule 714.2c). It triggers when the number of lore
    // counters on its source goes from less than `chapter` to at least `chapter`.
    int chapter = 0;
    // Lane Q, draws: not the first card the player draws in their own draw step ("except the first
    // one they draw in each of their draw steps").
    bool except_first_draw_step = false;
    // Lane T: "if it was kicked": a cast trigger about the spell itself, or an enters trigger about
    // the permanent itself, whose spell was cast with its kicker paid (offspring, Sowing Mycospawn).
    bool kicked = false;
    // Lane U: "if you cast it": an enters trigger about the permanent itself, which entered as a
    // spell that was cast (Lutri).
    bool cast = false;
    // Lane V: "Do this only once each turn" (The Sensational She-Hulk): a permanent's ability triggers
    // at most once each turn.
    bool once_each_turn = false;
    // Lane Y: at most this many times each turn for each object the events are about (0: no limit).
    int object_limit = 0;
    // deals_combat_damage: "to a player or planeswalker" (without it, only damage to a player counts).
    bool or_planeswalker = false;
    // Lane Y: "attacks for the first time each turn": an attacks trigger about the permanent itself.
    bool first_attack = false;
};
