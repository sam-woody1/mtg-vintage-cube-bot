#pragma once

#include <optional>

enum class trigger_event {
    enters,
    leaves_battlefield,
    put_into_graveyard,
    cast,
    attacks,
    step_begins,
    draws,
    discards,
    plays_land,
    becomes_target,
    creates_tokens,
    deals_combat_damage,
    attacks_alone,
    sacrificed,
    blocks,
    transforms,
    you_become_target,
    player_attacks,
    attackers_unblocked,
    put_into_exile,
    gains_life,
    becomes_level,
    deals_any_combat_damage,
    lore_counters,
    deals_combat_damage_to_creature,
    becomes_monstrous,
    dealt_damage,
    spell_becomes_target,
    becomes_tapped,
    cards_into_library,
    plus_counters_put,
    deals_damage,
    searches_library,
    leaves_graveyard,
    no_counters
};

enum class trigger_subject { self, another, any, attached };

enum class trigger_player { any, you, opponent };

enum class trigger_zone { library, hand, battlefield, graveyard, exile, stack };
enum class trigger_step { upkeep, draw, main1, begin_combat, main2, end, cleanup };

struct trigger_condition {
    trigger_event event = trigger_event::enters;
    trigger_subject subject = trigger_subject::self;
    trigger_player player = trigger_player::any;
    std::optional<trigger_zone> from{};
    std::optional<trigger_zone> or_from{};
    std::optional<trigger_zone> to{};
    std::optional<trigger_step> step{};
    int nth_this_turn = 0;
    int min_nth_this_turn = 0;
    bool nth_noncreature = false;
    int min_source_x = 0;
    bool evoked = false;
    bool impending = false;
    bool or_copy = false;
    bool replicated = false;
    bool no_minus_counters = false;
    int min_attackers = 0;
    int chapter = 0;
    bool except_first_draw_step = false;
    bool kicked = false;
    bool cast = false;
    bool once_each_turn = false;
    int object_limit = 0;
    bool or_planeswalker = false;
    bool first_attack = false;
};
