

BEGIN TRANSACTION;

DROP TABLE IF EXISTS decks_cards;
DROP TABLE IF EXISTS decks;
DROP TABLE IF EXISTS card_keywords;
DROP TABLE IF EXISTS card_entering_counters;
DROP TABLE IF EXISTS token_cards;
DROP TABLE IF EXISTS card_faces;
DROP TABLE IF EXISTS card_triggers;
DROP TABLE IF EXISTS card_effects;
DROP TABLE IF EXISTS card_activated_abilities;
DROP TABLE IF EXISTS card_mana_abilities;
DROP TABLE IF EXISTS card_static_abilities;
DROP TABLE IF EXISTS card_graveyard_casting;
DROP TABLE IF EXISTS card_cost_options;
DROP TABLE IF EXISTS card_modes;
DROP TABLE IF EXISTS card_ability_modes;
DROP TABLE IF EXISTS card_additional_costs;
DROP TABLE IF EXISTS card_zone_replacements;
DROP TABLE IF EXISTS card_copy_entries;
DROP TABLE IF EXISTS card_entry_choices;
DROP TABLE IF EXISTS card_companions;
DROP TABLE IF EXISTS card_draw_replacements;
DROP TABLE IF EXISTS card_subtypes;
DROP TABLE IF EXISTS card_supertypes;
DROP TABLE IF EXISTS card_types;
DROP TABLE IF EXISTS cards;

CREATE TABLE cards (
    id         INTEGER PRIMARY KEY,
    name       TEXT NOT NULL,
    mana_cost  TEXT NOT NULL DEFAULT '',
    rules_text TEXT NOT NULL DEFAULT '',
    power      INTEGER,
    toughness  INTEGER,
    produces   TEXT,
    loyalty    INTEGER,
    is_face    INTEGER NOT NULL DEFAULT 0 CHECK (is_face IN (0, 1))
);
CREATE UNIQUE INDEX cards_unique_name ON cards (name) WHERE is_face = 0;

CREATE TABLE card_types (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    type    TEXT    NOT NULL,
    PRIMARY KEY (card_id, type)
);

CREATE TABLE card_supertypes (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    supertype TEXT NOT NULL,
    PRIMARY KEY (card_id, supertype)
);

CREATE TABLE card_subtypes (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    subtype TEXT NOT NULL,
    PRIMARY KEY (card_id, subtype)
);

CREATE TABLE card_activated_abilities (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    ability_index INTEGER NOT NULL CHECK (ability_index > 0),
    mana_cost TEXT NOT NULL DEFAULT '',
    tap_source INTEGER NOT NULL DEFAULT 0 CHECK (tap_source IN (0, 1)),
    sacrifice TEXT NOT NULL DEFAULT 'none' CHECK (sacrifice IN ('none', 'source', 'permanent', 'another')),
    sacrifice_filter TEXT,
    return_to_hand INTEGER NOT NULL DEFAULT 0 CHECK (return_to_hand IN (0, 1)),
    sorcery_speed INTEGER NOT NULL DEFAULT 0 CHECK (sorcery_speed IN (0, 1)),
    life INTEGER NOT NULL DEFAULT 0 CHECK (life >= 0),
    condition TEXT CHECK (condition IN ('control_subtype', 'entered_this_turn_or_control_basic',
                                        'exactly_seven_cards_in_hand', 'control_artifacts_at_least',
                                        'your_turn', 'attached', 'delirium', 'attacked_this_turn',
                                        'control_matching', 'no_charge_counters')),
    condition_argument TEXT,
    from_hand INTEGER NOT NULL DEFAULT 0 CHECK (from_hand IN (0, 1)),
    remove_counter_kind TEXT,
    remove_counter_count INTEGER NOT NULL DEFAULT 0,
    discard_cost INTEGER NOT NULL DEFAULT 0,
    exile_graveyard_cost INTEGER NOT NULL DEFAULT 0,
    loyalty INTEGER,
    loyalty_x INTEGER NOT NULL DEFAULT 0 CHECK (loyalty_x IN (0, 1)),
    crew INTEGER NOT NULL DEFAULT 0 CHECK (crew >= 0),
    level_up INTEGER NOT NULL DEFAULT 0 CHECK (level_up = 0 OR level_up >= 2),
    exhaust INTEGER NOT NULL DEFAULT 0 CHECK (exhaust IN (0, 1)),
    from_graveyard INTEGER NOT NULL DEFAULT 0 CHECK (from_graveyard IN (0, 1)),
    cost_reduction_filter TEXT,
    gained INTEGER NOT NULL DEFAULT 0 CHECK (gained >= 0),
    once_each_turn INTEGER NOT NULL DEFAULT 0 CHECK (once_each_turn IN (0, 1)),
    saddle INTEGER NOT NULL DEFAULT 0 CHECK (saddle IN (0, 1)),
    sacrifice_count INTEGER NOT NULL DEFAULT 1 CHECK (sacrifice_count >= 1),
    ninjutsu INTEGER NOT NULL DEFAULT 0 CHECK (ninjutsu IN (0, 1)),
    tap_filter TEXT,
    waterbend INTEGER NOT NULL DEFAULT 0 CHECK (waterbend IN (0, 1)),
    from_exile INTEGER NOT NULL DEFAULT 0 CHECK (from_exile IN (0, 1)),
    exile_hand_cost INTEGER NOT NULL DEFAULT 0 CHECK (exile_hand_cost >= 0),
    exile_source INTEGER NOT NULL DEFAULT 0 CHECK (exile_source IN (0, 1)),
    return_filter TEXT,
    x_from_counters TEXT,
    stays_in_graveyard INTEGER NOT NULL DEFAULT 0 CHECK (stays_in_graveyard IN (0, 1)),
    PRIMARY KEY (card_id, ability_index)
);

CREATE TABLE card_additional_costs (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL,
    kind TEXT NOT NULL CHECK (kind IN ('sacrifice', 'x_life', 'discard', 'exile_graveyard', 'life')),
    filter TEXT,
    amount INTEGER NOT NULL DEFAULT 1,
    choice INTEGER NOT NULL DEFAULT 0 CHECK (choice IN (0, 1)),
    PRIMARY KEY (card_id, position)
);

CREATE TABLE card_mana_abilities (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    ability_index INTEGER NOT NULL CHECK (ability_index > 0),
    mana_cost TEXT NOT NULL DEFAULT '',
    tap_source INTEGER NOT NULL DEFAULT 1 CHECK (tap_source IN (0, 1)),
    life INTEGER NOT NULL DEFAULT 0 CHECK (life >= 0),
    sacrifice_source INTEGER NOT NULL DEFAULT 0 CHECK (sacrifice_source IN (0, 1)),
    sacrifice_filter TEXT,
    exile_from_hand INTEGER NOT NULL DEFAULT 0 CHECK (exile_from_hand IN (0, 1)),
    self_damage INTEGER NOT NULL DEFAULT 0 CHECK (self_damage >= 0),
    produces TEXT NOT NULL,
    condition TEXT CHECK (condition IN ('control_subtype', 'entered_this_turn_or_control_basic',
                                        'exactly_seven_cards_in_hand', 'control_artifacts_at_least',
                                        'your_turn', 'control_matching')),
    condition_argument TEXT,
    discard_hand INTEGER NOT NULL DEFAULT 0 CHECK (discard_hand IN (0, 1)),
    multiplier TEXT NOT NULL DEFAULT 'one'
        CHECK (multiplier IN ('one', 'creatures_you_control', 'artifacts_you_control',
                              'charge_counters')),
    spend_restriction TEXT NOT NULL DEFAULT 'none'
        CHECK (spend_restriction IN ('none', 'artifact_spells', 'legendary_spells_uncounterable',
                                     'not_nonartifact_spells',
                                     'creature_spells_haste')),
    exert INTEGER NOT NULL DEFAULT 0 CHECK (exert IN (0, 1)),
    remove_counter_kind TEXT,
    remove_counter_count INTEGER NOT NULL DEFAULT 0,
    sacrifice_if_no_counters INTEGER NOT NULL DEFAULT 0 CHECK (sacrifice_if_no_counters IN (0, 1)),
    variable TEXT CHECK (variable IN ('imprinted_colors', 'source_power', 'luck_counter',
                                      'noted_mana')),
    exhaust INTEGER NOT NULL DEFAULT 0 CHECK (exhaust IN (0, 1)),
    once_per_turn INTEGER NOT NULL DEFAULT 0 CHECK (once_per_turn IN (0, 1)),
    gained INTEGER NOT NULL DEFAULT 0 CHECK (gained >= 0),
    tap_filter TEXT,
    PRIMARY KEY (card_id, ability_index)
);

CREATE TABLE card_graveyard_casting (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    mana_cost TEXT NOT NULL DEFAULT '',
    exile_on_leave_stack INTEGER NOT NULL DEFAULT 0 CHECK (exile_on_leave_stack IN (0, 1)),
    escape_exiles INTEGER NOT NULL DEFAULT 0 CHECK (escape_exiles >= 0),
    sacrifice_filter TEXT,
    escape_types INTEGER NOT NULL DEFAULT 0 CHECK (escape_types >= 0),
    by_bestow INTEGER NOT NULL DEFAULT 0 CHECK (by_bestow IN (0, 1))
);

CREATE TABLE card_cost_options (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL CHECK (position > 0),
    kind TEXT NOT NULL CHECK (kind IN ('alternative', 'evoke', 'kicker', 'delve', 'buyback', 'dash', 'replicate',
                                       'multikicker', 'squad', 'warp', 'plot', 'miracle',
                                       'splice',
                                       'overload',
                                       'foretell', 'impending',
                                       'bestow')),
    mana_cost TEXT NOT NULL DEFAULT '',
    life INTEGER NOT NULL DEFAULT 0 CHECK (life >= 0),
    exile_from_hand INTEGER NOT NULL DEFAULT 0 CHECK (exile_from_hand >= 0),
    exile_filter TEXT,
    return_to_hand INTEGER NOT NULL DEFAULT 0 CHECK (return_to_hand >= 0),
    return_filter TEXT,
    condition TEXT CHECK (condition IN ('not_your_turn', 'your_turn', 'control', 'first_spell_this_game')),
    condition_filter TEXT,
    sacrifice INTEGER NOT NULL DEFAULT 0 CHECK (sacrifice >= 0),
    sacrifice_filter TEXT,
    time_counters INTEGER NOT NULL DEFAULT 0 CHECK (time_counters >= 0),
    emerge INTEGER NOT NULL DEFAULT 0 CHECK (emerge IN (0, 1)),
    collect_evidence INTEGER NOT NULL DEFAULT 0 CHECK (collect_evidence >= 0),
    PRIMARY KEY (card_id, position)
);

CREATE TABLE card_modes (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    choose_min INTEGER NOT NULL DEFAULT 1 CHECK (choose_min >= 1),
    choose_max INTEGER NOT NULL DEFAULT 1,
    repeatable INTEGER NOT NULL DEFAULT 0 CHECK (repeatable IN (0, 1)),
    escalate_discard INTEGER NOT NULL DEFAULT 0 CHECK (escalate_discard >= 0),
    kicker_picks INTEGER NOT NULL DEFAULT 0 CHECK (kicker_picks IN (0, 1)),
    more_if_controls TEXT
);

CREATE TABLE card_ability_modes (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    event TEXT NOT NULL,
    ability_index INTEGER NOT NULL DEFAULT 1 CHECK (ability_index > 0),
    choose_min INTEGER NOT NULL DEFAULT 1 CHECK (choose_min >= 0),
    choose_max INTEGER NOT NULL DEFAULT 1,
    max_x INTEGER CHECK (max_x IN (0, 1)),
    PRIMARY KEY (card_id, event, ability_index)
);

CREATE TABLE card_zone_replacements (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL CHECK (position > 0),
    kind TEXT NOT NULL CHECK (kind IN ('enter_tapped', 'pay_life_or_enter_tapped',
        'enter_tapped_unless_two_or_fewer_other_lands', 'enter_tapped_unless_first_three_turns',
        'enter_tapped_unless_control_basic',
        'enter_tapped_unless_one_or_fewer_other_lands',
        'permanents_enter_tapped', 'exile_uncast_creature', 'exile_opponents_graveyard_cards',
        'opponents_creatures_enter_tapped',
        'discard_land_or_graveyard', 'shuffle_into_library_instead',
        'enter_tapped_unless_control_subtype')),
    life INTEGER NOT NULL DEFAULT 0 CHECK (
        (kind = 'pay_life_or_enter_tapped' AND life > 0) OR
        (kind <> 'pay_life_or_enter_tapped' AND life = 0)),
    subtype TEXT CHECK ((kind = 'enter_tapped_unless_control_subtype') = (subtype IS NOT NULL)),
    exile_counter TEXT,
    PRIMARY KEY (card_id, position)
);

CREATE TABLE card_copy_entries (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    copy_from TEXT NOT NULL CHECK (copy_from IN ('battlefield', 'graveyard')),
    filter TEXT NOT NULL,
    add_type TEXT,
    keep_name INTEGER NOT NULL DEFAULT 0 CHECK (keep_name IN (0, 1)),
    keep_stats INTEGER NOT NULL DEFAULT 0 CHECK (keep_stats IN (0, 1)),
    add_own_subtypes INTEGER NOT NULL DEFAULT 0 CHECK (add_own_subtypes IN (0, 1)),
    exile_copied INTEGER NOT NULL DEFAULT 0 CHECK (exile_copied IN (0, 1)),
    add_own_keywords INTEGER NOT NULL DEFAULT 0 CHECK (add_own_keywords IN (0, 1))
);

CREATE TABLE card_entry_choices (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    kind TEXT NOT NULL CHECK (kind IN ('player', 'card_name', 'basic_land_type',
                                       'color')),
    name_filter TEXT,
    look_opponent_hand INTEGER NOT NULL DEFAULT 0 CHECK (look_opponent_hand IN (0, 1))
);

CREATE TABLE card_companions (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    condition TEXT NOT NULL CHECK (condition IN ('permanents_mv_at_most', 'nonland_names_differ',
                                                 'permanents_have_activated_abilities')),
    amount INTEGER NOT NULL DEFAULT 0 CHECK ((condition = 'permanents_mv_at_most') = (amount > 0))
);

CREATE TABLE card_draw_replacements (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL CHECK (position > 0),
    kind TEXT NOT NULL CHECK (kind IN ('skip', 'gain_life', 'draw_two', 'mill_and_return', 'win_with_empty_library',
                                       'create_token')),
    amount INTEGER NOT NULL DEFAULT 0 CHECK (
        (kind IN ('gain_life', 'mill_and_return', 'create_token') AND amount > 0) OR
        (kind IN ('skip', 'draw_two', 'win_with_empty_library') AND amount = 0)),
    opponent INTEGER NOT NULL DEFAULT 0 CHECK (opponent IN (0, 1)),
    only_empty_hand INTEGER NOT NULL DEFAULT 0 CHECK (only_empty_hand IN (0, 1)),
    except_first_draw_step INTEGER NOT NULL DEFAULT 0 CHECK (except_first_draw_step IN (0, 1)),
    token_card_id INTEGER REFERENCES cards(id),
    CHECK (kind <> 'mill_and_return' OR (opponent = 0 AND only_empty_hand = 0)),
    PRIMARY KEY (card_id, position)
);

CREATE TABLE card_static_abilities (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL CHECK (position > 0),
    effect TEXT NOT NULL CHECK (effect IN ('adjust_stats', 'grant_keyword', 'extra_land_plays', 'cost_increase',
        'attacks_each_combat', 'doesnt_untap', 'instant_speed_loyalty', 'crew_bonus', 'blocks_only_flying',
        'prevent_damage_to_self', 'play_lands_from_graveyard', 'draw_limit', 'sorcery_speed_casting',
        'add_subtype', 'min_blockers', 'cant_be_blocked_by', 'combat_damage_unpreventable',
        'power_equals_count', 'double_tokens', 'domain_cost_reduction', 'stats_equal_domain',
        'stats_equal_graveyard_types',
        'extra_produced_mana_when_tapped', 'extra_mana_when_tapped', 'grant_retrace', 'grant_escape',
        'cant_cast_spells', 'ability_cost_reduction', 'grant_graveyard_cast', 'cant_activate_named',
        'ability_cost_increase', 'extra_draws', 'connive_extra_draw', 'damage_heals',
        'spells_cant_be_countered',
        'no_forced_discard',
        'blocks_with_spirits',
        'graveyard_spell_reduction',
        'grant_mayhem',
        'begins_on_battlefield',
        'play_from_library_top',
        'cost_reduction', 'cost_reduction_not_from_hand', 'affinity', 'no_legend_rule', 'no_max_hand_size',
        'cast_from_library_top',
        'noncombat_damage_as_counters',
        'insect_off_battlefield',
        'lend_exiled_abilities',
        'paint_everything',
        'become_creature')),
    affects TEXT CHECK (affects IN ('self', 'attached')),
    filter TEXT,
    continuous_operation TEXT,
    continuous_argument TEXT,
    continuous_power INTEGER,
    continuous_toughness INTEGER,
    amount INTEGER NOT NULL DEFAULT 0,
    spell_filter TEXT,
    player TEXT CHECK (player IN ('you', 'opponent', 'each')),
    condition TEXT CHECK (condition IN ('delirium', 'entered_this_turn', 'control', 'hand_at_most', 'your_turn',
                                        'your_turn_with_loyalty',
                                        'level', 'linked_card_types',
                                        'graveyard_matching',
                                        'gained')),
    condition_filter TEXT,
    condition_count INTEGER,
    condition_max INTEGER,
    object_filter TEXT,
    mana TEXT,
    counter_kind TEXT,
    chosen_name INTEGER NOT NULL DEFAULT 0 CHECK (chosen_name IN (0, 1)),
    no_minimum INTEGER NOT NULL DEFAULT 0 CHECK (no_minimum IN (0, 1)),
    PRIMARY KEY (card_id, position)
);

CREATE TABLE card_triggers (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    ability_index INTEGER NOT NULL CHECK (ability_index > 0),
    event TEXT NOT NULL CHECK (event IN ('enters', 'leaves_battlefield', 'put_into_graveyard', 'cast',
        'attacks', 'step_begins', 'draws', 'discards', 'plays_land', 'becomes_target', 'creates_tokens',
        'deals_combat_damage', 'attacks_alone', 'sacrificed', 'blocks', 'transforms', 'you_become_target',
        'player_attacks', 'attackers_unblocked', 'put_into_exile', 'gains_life', 'becomes_level',
        'deals_any_combat_damage', 'chapter', 'deals_combat_damage_to_creature', 'becomes_monstrous',
        'dealt_damage', 'spell_becomes_target', 'becomes_tapped', 'cards_into_library',
        'plus_counters_put', 'deals_damage', 'searches_library', 'leaves_graveyard',
        'no_counters')),
    subject TEXT NOT NULL DEFAULT 'self' CHECK (subject IN ('self', 'another', 'any', 'attached')),
    filter TEXT,
    player TEXT NOT NULL DEFAULT 'any' CHECK (player IN ('any', 'you', 'opponent')),
    from_zone TEXT CHECK (from_zone IN ('library', 'hand', 'battlefield', 'graveyard', 'exile', 'stack',
                                        'library|graveyard')),
    to_zone TEXT CHECK (to_zone IN ('library', 'hand', 'battlefield', 'graveyard', 'exile', 'stack')),
    step TEXT CHECK (step IN ('upkeep', 'draw', 'main1', 'begin_combat', 'main2', 'end')),
    nth_this_turn INTEGER NOT NULL DEFAULT 0 CHECK (nth_this_turn >= 0),
    min_nth_this_turn INTEGER NOT NULL DEFAULT 0 CHECK (min_nth_this_turn >= 0),
    nth_noncreature INTEGER NOT NULL DEFAULT 0 CHECK (nth_noncreature IN (0, 1)),
    granted INTEGER NOT NULL DEFAULT 0 CHECK (granted IN (0, 1)),
    if_controls_filter TEXT,
    if_controls_count INTEGER NOT NULL DEFAULT 0 CHECK (if_controls_count >= 0),
    once_per_batch INTEGER NOT NULL DEFAULT 0 CHECK (once_per_batch IN (0, 1)),
    if_graveyard_count INTEGER NOT NULL DEFAULT 0 CHECK (if_graveyard_count >= 0),
    or_copy INTEGER NOT NULL DEFAULT 0 CHECK (or_copy IN (0, 1)),
    targets_permanent INTEGER NOT NULL DEFAULT 0 CHECK (targets_permanent IN (0, 1)),
    class_level INTEGER NOT NULL DEFAULT 0 CHECK (class_level = 0 OR class_level >= 2),
    if_source_matches TEXT,
    if_source_counter TEXT,
    monarch TEXT CHECK (monarch IN ('you_attacked', 'attacked')),
    min_attackers INTEGER NOT NULL DEFAULT 0 CHECK (min_attackers >= 0),
    chapter INTEGER NOT NULL DEFAULT 0 CHECK (chapter >= 0),
    except_first_draw_step INTEGER NOT NULL DEFAULT 0 CHECK (except_first_draw_step IN (0, 1)),
    from_graveyard INTEGER NOT NULL DEFAULT 0 CHECK (from_graveyard IN (0, 1)),
    min_source_x INTEGER NOT NULL DEFAULT 0 CHECK (min_source_x >= 0),
    if_kicked INTEGER NOT NULL DEFAULT 0 CHECK (if_kicked IN (0, 1)),
    if_cast INTEGER NOT NULL DEFAULT 0 CHECK (if_cast IN (0, 1)),
    once_each_turn INTEGER NOT NULL DEFAULT 0 CHECK (once_each_turn IN (0, 1)),
    gained INTEGER NOT NULL DEFAULT 0 CHECK (gained >= 0),
    if_fewer_creatures INTEGER NOT NULL DEFAULT 0 CHECK (if_fewer_creatures IN (0, 1)),
    if_delirium INTEGER NOT NULL DEFAULT 0 CHECK (if_delirium IN (0, 1)),
    object_times_each_turn INTEGER NOT NULL DEFAULT 0 CHECK (object_times_each_turn >= 0),
    sticker_goblin INTEGER NOT NULL DEFAULT 0 CHECK (sticker_goblin IN (0, 1)),
    if_cast_noncreature INTEGER NOT NULL DEFAULT 0 CHECK (if_cast_noncreature IN (0, 1)),
    if_gained_life INTEGER NOT NULL DEFAULT 0 CHECK (if_gained_life IN (0, 1)),
    equipped_has INTEGER NOT NULL DEFAULT 0 CHECK (equipped_has IN (0, 1)),
    if_card_left_graveyard INTEGER NOT NULL DEFAULT 0 CHECK (if_card_left_graveyard IN (0, 1)),
    by_spell INTEGER NOT NULL DEFAULT 0 CHECK (by_spell IN (0, 1)),
    if_cards_drawn INTEGER NOT NULL DEFAULT 0 CHECK (if_cards_drawn >= 0),
    first_attack_each_turn INTEGER NOT NULL DEFAULT 0 CHECK (first_attack_each_turn IN (0, 1)),
    or_planeswalker INTEGER NOT NULL DEFAULT 0 CHECK (or_planeswalker IN (0, 1)),
    PRIMARY KEY (card_id, ability_index)
);

CREATE TABLE card_effects (
    card_id  INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL,
    event    TEXT    NOT NULL,
    action   TEXT    NOT NULL,
    amount   INTEGER NOT NULL DEFAULT 0,
    target   TEXT    NOT NULL DEFAULT 'none',
    ability_index INTEGER NOT NULL DEFAULT 1 CHECK (ability_index > 0),
    search_type TEXT,
    search_supertype TEXT,
    search_subtype TEXT,
    search_destination TEXT CHECK (search_destination IN ('hand', 'battlefield', 'graveyard', 'library_top', 'exile',
                                                                       'exile_face_down')),
    search_enters_tapped INTEGER CHECK (search_enters_tapped IN (0, 1)),
    cast_permission_cost TEXT,
    cast_permission_exile INTEGER CHECK (cast_permission_exile IN (0, 1, 2, 3)),
    continuous_operation TEXT,
    continuous_argument TEXT,
    continuous_power INTEGER,
    continuous_toughness INTEGER,
    mana TEXT,
    amount_x INTEGER CHECK (amount_x IN (0, 1)),
    condition TEXT CHECK (condition IN ('threshold', 'no_threshold', 'if_you_did', 'kicked', 'not_kicked',
                                        'target_matches', 'delirium', 'no_delirium', 'alternative_paid',
                                        'no_source_counters', 'controls_at_least', 'graveyard_at_least',
                                        'target_card_matches', 'revolt', 'library_empty', 'nth_resolution',
                                        'not_nth_resolution', 'target_mv_at_most_colors_spent', 'source_matches',
                                        'if_you_didnt',
                                        'lost_flip', 'won_flip', 'no_target_chosen',
                                        'monarch', 'it_returned_to_you', 'not_escaped', 'sacrificed_matches',
                                        'looked_at_library', 'another_target', 'source_saddled',
                                        'source_not_saddled', 'source_counters_at_least',
                                        'city_blessing',
                                        'opponent_lost_life',
                                        'target_was_yours',
                                        'cards_drawn_at_least',
                                        'life_at_most',
                                        'exiled_creature',
                                        'discarded_nonland',
                                        'cast_from_exile', 'not_cast_from_exile',
                                        'library_at_most')),
    condition_filter TEXT,
    condition_count INTEGER NOT NULL DEFAULT 0,
    mode INTEGER CHECK (mode > 0),
    target_filter TEXT,
    search_filter TEXT,
    optional INTEGER CHECK (optional IN (0, 1)),
    look_take INTEGER,
    look_filter TEXT,
    look_optional INTEGER CHECK (look_optional IN (0, 1)),
    look_shuffle INTEGER CHECK (look_shuffle IN (0, 1)),
    look_rest TEXT CHECK (look_rest IN ('bottom', 'bottom_random', 'graveyard', 'mill', 'keep_top', 'mill_battlefield',
                                        'hideaway',
                                        'graveyard_battlefield_tapped', 'random_battlefield')),
    look_one_per_type INTEGER CHECK (look_one_per_type IN (0, 1)),
    unless_pays TEXT,
    unless_pays_life INTEGER CHECK (unless_pays_life > 0),
    unless_discards INTEGER CHECK (unless_discards = 1),
    spell_destination TEXT CHECK (spell_destination IN ('library_top', 'hand', 'exile')),
    choice_filter TEXT,
    amount_from TEXT CHECK (amount_from IN ('target_mana_value', 'recipient_artifacts', 'target_power',
                                            'moved_mana_value', 'source_power', 'count', 'half_library',
                                            'colors_spent', 'event_amount', 'discarded', 'storm', 'replicate',
                                            'source_counters',
                                            'recipient_hand', 'discarded_nonland', 'over_fewest', 'devotion',
                                            'energy_paid', 'plus_sacrificed', 'discarded_card_types',
                                            'event_counters', 'graveyard_card_types',
                                            'half_life', 'one_plus_sacrificed', 'experience',
                                            'draws_minus_one',
                                            'hand_size', 'half_x', 'mana_spent', 'returned_to_hand',
                                            'exiled_creatures',
                                            'graveyard_creatures',
                                            'exiled_this_way')),
    then_gains TEXT,
    then_until_end_of_turn INTEGER CHECK (then_until_end_of_turn IN (0, 1)),
    until_your_next_turn INTEGER CHECK (until_your_next_turn IN (0, 1)),
    then_delayed INTEGER CHECK (then_delayed IN (0, 1)),
    then_play TEXT CHECK (then_play IN ('cast', 'play')),
    then_play_until TEXT CHECK (then_play_until IN ('end_of_turn', 'end_of_your_next_turn', 'while_exiled',
                                                    'your_next_end_step')),
    then_play_free INTEGER CHECK (then_play_free IN (0, 1)),
    then_play_cost_increase INTEGER CHECK (then_play_cost_increase > 0),
    then_play_by_owner INTEGER CHECK (then_play_by_owner IN (0, 1)),
    exiled_face_down INTEGER CHECK (exiled_face_down IN (0, 1)),
    counter_kind TEXT,
    token_card_id INTEGER REFERENCES cards(id),
    token_tapped INTEGER CHECK (token_tapped IN (0, 1)),
    token_attacking INTEGER CHECK (token_attacking IN (0, 1)),
    target_optional INTEGER CHECK (target_optional IN (0, 1)),
    target_group INTEGER,
    linked_one INTEGER CHECK (linked_one IN (0, 1)),
    group_mana_value INTEGER CHECK (group_mana_value >= 0),
    link TEXT,
    delay_step TEXT,
    count_filter TEXT,
    amount_multiplier INTEGER,
    amount_kicked INTEGER CHECK (amount_kicked > 0),
    exile_if_dies INTEGER CHECK (exile_if_dies IN (0, 1)),
    duration TEXT CHECK (duration IN ('indefinite', 'while_source')),
    then_subtype TEXT,
    divided INTEGER CHECK (divided IN (0, 1)),
    targets_x INTEGER CHECK (targets_x IN (0, 1)),
    any_targets INTEGER CHECK (any_targets IN (0, 1)),
    graveyard_this_turn INTEGER CHECK (graveyard_this_turn IN (0, 1)),
    mana_until_end_of_combat INTEGER CHECK (mana_until_end_of_combat IN (0, 1)),
    copy_add_type TEXT,
    copy_keeps_ability INTEGER CHECK (copy_keeps_ability IN (0, 1)),
    copy_for_others INTEGER CHECK (copy_for_others IN (0, 1)),
    copy_power INTEGER,
    copy_toughness INTEGER,
    copy_no_mana_cost INTEGER CHECK (copy_no_mana_cost IN (0, 1)),
    copy_colors TEXT,
    copy_subtype TEXT,
    connive INTEGER CHECK (connive IN (0, 1)),
    then_power INTEGER,
    then_toughness INTEGER,
    then_not_creature INTEGER CHECK (then_not_creature IN (0, 1)),
    PRIMARY KEY (card_id, event, ability_index, position)
);

CREATE TABLE card_faces (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    face_card_id INTEGER NOT NULL UNIQUE REFERENCES cards(id),
    kind TEXT NOT NULL CHECK (kind IN ('adventure', 'prepare', 'transform', 'modal', 'split')),
    enters_prepared INTEGER NOT NULL DEFAULT 0 CHECK (enters_prepared IN (0, 1)),
    face_colors TEXT
);

CREATE TABLE token_cards (
    card_id INTEGER PRIMARY KEY REFERENCES cards(id),
    colors TEXT NOT NULL DEFAULT ''
);

CREATE TABLE card_entering_counters (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    counter_kind TEXT NOT NULL,
    amount INTEGER CHECK (amount > 0),
    per_x INTEGER NOT NULL DEFAULT 0 CHECK (per_x IN (0, 1)),
    per_color_spent INTEGER NOT NULL DEFAULT 0 CHECK (per_color_spent IN (0, 1)),
    per_delved_spell INTEGER NOT NULL DEFAULT 0 CHECK (per_delved_spell IN (0, 1)),
    PRIMARY KEY (card_id, counter_kind)
);

CREATE TABLE card_keywords (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    keyword TEXT    NOT NULL,
    PRIMARY KEY (card_id, keyword)
);

CREATE TABLE decks (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL UNIQUE
);

CREATE TABLE decks_cards (
    deck_id INTEGER NOT NULL REFERENCES decks(id),
    card_id INTEGER NOT NULL REFERENCES cards(id),
    count INTEGER NOT NULL CHECK (count > 0),
    PRIMARY KEY (deck_id, card_id)
);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (1, 'Grizzly Bear', '{1}{G}', '', 2, 2, NULL);
INSERT INTO card_types VALUES (1, 'Creature');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (3, 'Forest', '', '', NULL, NULL, '{G}');
INSERT INTO card_types VALUES (3, 'Land');
INSERT INTO card_supertypes VALUES (3, 'Basic');
INSERT INTO card_subtypes VALUES (3, 'Forest');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (4, 'Mountain', '', '', NULL, NULL, '{R}');
INSERT INTO card_types VALUES (4, 'Land');
INSERT INTO card_supertypes VALUES (4, 'Basic');
INSERT INTO card_subtypes VALUES (4, 'Mountain');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces) VALUES
    (680, 'Plains', '', '', NULL, NULL, '{W}'), (681, 'Island', '', '', NULL, NULL, '{U}'),
    (682, 'Swamp', '', '', NULL, NULL, '{B}');
INSERT INTO card_types VALUES (680, 'Land'), (681, 'Land'), (682, 'Land');
INSERT INTO card_supertypes VALUES (680, 'Basic'), (681, 'Basic'), (682, 'Basic');
INSERT INTO card_subtypes VALUES (680, 'Plains'), (681, 'Island'), (682, 'Swamp');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (5, 'Healing Salve', '{W}', 'You gain 3 life.');
INSERT INTO card_types VALUES (5, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (5, 1, 'cast', 'gain_life', 3, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (6, 'Divination', '{2}{U}', 'Draw two cards.');
INSERT INTO card_types VALUES (6, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (6, 1, 'cast', 'draw', 2, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (8, 'Tusked Charger', '{3}{G}{G}', 'Trample', 5, 4);
INSERT INTO card_types VALUES (8, 'Creature');
INSERT INTO card_keywords VALUES (8, 'trample');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (9, 'Mire Adder', '{1}{G}', 'Deathtouch', 1, 1);
INSERT INTO card_types VALUES (9, 'Creature');
INSERT INTO card_keywords VALUES (9, 'deathtouch');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (10, 'Venomhide Brute', '{2}{G}{G}', 'Trample, deathtouch', 3, 3);
INSERT INTO card_types VALUES (10, 'Creature');
INSERT INTO card_keywords VALUES (10, 'trample');
INSERT INTO card_keywords VALUES (10, 'deathtouch');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (11, 'Ember Whelp', '{2}{R}', 'When this enters, it deals 2 damage to any target.', 2, 1);
INSERT INTO card_types VALUES (11, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (11, 1, 'enters', 'damage', 2, 'any');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (12, 'Curious Sprite', '{1}{U}', 'When this enters, draw a card.', 1, 1);
INSERT INTO card_types VALUES (12, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (12, 1, 'enters', 'draw', 1, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (13, 'Hearth Warden', '{2}{W}', 'When this enters, you gain 3 life.', 2, 3);
INSERT INTO card_types VALUES (13, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (13, 1, 'enters', 'gain_life', 3, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (14, 'Scholar Owl', '{1}{U}', 'At the beginning of your upkeep, draw a card.', 1, 1);
INSERT INTO card_types VALUES (14, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (14, 1, 'upkeep', 'draw', 1, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (15, 'Ashen Hound', '{1}{R}', 'When this dies, it deals 1 damage to each opponent.', 2, 1);
INSERT INTO card_types VALUES (15, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (15, 1, 'dies', 'damage', 1, 'opponent');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (16, 'Raging Boar', '{2}{R}', 'Whenever this attacks, it deals 1 damage to each opponent.', 3, 2);
INSERT INTO card_types VALUES (16, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (16, 1, 'attacks', 'damage', 1, 'opponent');

INSERT INTO cards (id, name, rules_text)
    VALUES (17, 'Trailmark Crossing',
            '{1}, {T}, Sacrifice Trailmark Crossing: Gain 1 life. Search your library for up to one creature card and put it into your hand. Shuffle your library. Gain 2 life.');
INSERT INTO card_types VALUES (17, 'Land');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (17, 1, '{1}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (17, 1, 'activated', 'gain_life', 1, 'you', 1),
           (17, 3, 'activated', 'gain_life', 2, 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, target, ability_index, search_type)
    VALUES (17, 2, 'activated', 'search_library', 'you', 1, 'Creature');

INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (18, 'Mossline Survey', '{1}{G}',
            'Search your library for up to one basic Forest card and put it onto the battlefield tapped. Shuffle your library. Gain 2 life.');
INSERT INTO card_types VALUES (18, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, target, search_type,
                          search_supertype, search_subtype, search_destination, search_enters_tapped)
    VALUES (18, 1, 'cast', 'search_library', 'you', 'Land', 'Basic', 'Forest', 'battlefield', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (18, 2, 'cast', 'gain_life', 2, 'you');

INSERT INTO cards (id, name, rules_text, produces)
    VALUES (19, 'Bellgrove Underpass', 'When this land enters tapped, gain 3 life.', '{G}');
INSERT INTO card_types VALUES (19, 'Land');
INSERT INTO card_supertypes VALUES (19, 'Basic');
INSERT INTO card_subtypes VALUES (19, 'Forest');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (19, 1, 'enters_tapped', 'gain_life', 3, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (20, 'Cairnkeeper''s Call', '{1}{B}',
            'Return a target creature card from a graveyard to the battlefield under your control.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (21, 'Ashvault Seal', '{R}', 'Exile a target card from a graveyard.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (22, 'Emberline Echo', '{2}{R}',
            'Deal 2 damage to any target. You may cast this from your graveyard for {1}{R}. If you do, exile it when it leaves the stack.');
INSERT INTO cards (id, name, produces) VALUES (23, 'Sablemere Hollow', '{B}');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (24, 'Ruin Ledger', '{1}', '{1}, {T}: Put the top two cards of your library into your graveyard.');
INSERT INTO card_types VALUES (20, 'Sorcery'), (21, 'Instant'), (22, 'Instant'), (23, 'Land'), (24, 'Artifact');
INSERT INTO card_supertypes VALUES (23, 'Basic');
INSERT INTO card_subtypes VALUES (23, 'Swamp');
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (22, '{1}{R}', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (24, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (20, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'graveyard_creature'),
           (21, 1, 'cast', 'exile_graveyard_card', 0, 'graveyard_card'),
           (22, 1, 'cast', 'damage', 2, 'any'),
           (24, 1, 'activated', 'mill', 2, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (25, 'Cinder Archive Note', '{R}',
            'Until end of turn, you may cast a target card in a graveyard for its normal mana cost.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (26, 'Vault Dispatch', '{G}',
            'Until end of turn, you may cast a target card in exile for {1}. If you do, exile it when it leaves the stack.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (27, 'Tinbody Weave', '{1}{G}',
            'Until end of turn, a target permanent also becomes a creature, a target permanent becomes green, and a target permanent has base power and toughness 3/2.');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (28, 'Quiet Mandate', '{1}', 'A target permanent loses its abilities until end of turn.');
INSERT INTO card_types VALUES (25, 'Instant'), (26, 'Instant'), (27, 'Instant'), (28, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, target, cast_permission_cost, cast_permission_exile)
    VALUES (25, 1, 'cast', 'grant_temporary_cast', 'graveyard_card', NULL, 0),
           (26, 1, 'cast', 'grant_temporary_cast', 'exile_card', '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, target, continuous_operation, continuous_argument)
    VALUES (27, 1, 'cast', 'apply_continuous', 'permanent', 'add_type', 'Creature'),
           (27, 2, 'cast', 'apply_continuous', 'permanent', 'set_colors', 'G'),
           (28, 1, 'cast', 'apply_continuous', 'permanent', 'remove_abilities', NULL);
INSERT INTO card_effects (card_id, position, event, action, target, continuous_operation, continuous_power, continuous_toughness)
    VALUES (27, 3, 'cast', 'apply_continuous', 'permanent', 'set_stats', 3, 2);

INSERT INTO cards (id, name, rules_text, produces)
    VALUES (29, 'Thornwater Ford', 'Pay 2 life as this land enters, or it enters tapped.', '{G}');
INSERT INTO cards (id, name, rules_text, produces)
    VALUES (30, 'Cinderbank Road', 'This land enters tapped.', '{R}');
INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (31, 'Drowsing Bell', '{1}', 'Permanents enter tapped.');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (32, 'Rift Gatekeeper', '{1}{G}', 'A creature put onto the battlefield without being cast is exiled instead.', 2, 2);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (33, 'Soot Vault Keeper', '{2}{R}', 'Cards headed to an opponent''s graveyard go to exile instead.', 2, 2);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (34, 'Meadow Cartographer', '{1}{G}', 'When a land enters under your control, gain 1 life. When another creature enters under your control, gain 1 life.', 2, 2);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (35, 'Funeral Ember', '{1}{R}', 'When another creature dies, deal 1 damage to your opponent.', 2, 1);
INSERT INTO card_types VALUES (29, 'Land'), (30, 'Land'), (31, 'Artifact'), (32, 'Creature'),
                             (33, 'Creature'), (34, 'Creature'), (35, 'Creature');
INSERT INTO card_zone_replacements (card_id, position, kind, life)
    VALUES (29, 1, 'pay_life_or_enter_tapped', 2), (30, 1, 'enter_tapped', 0),
           (31, 1, 'permanents_enter_tapped', 0), (32, 1, 'exile_uncast_creature', 0),
           (33, 1, 'exile_opponents_graveyard_cards', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (34, 1, 'land_you_control_enters', 'gain_life', 1, 'you'),
           (34, 1, 'other_creature_you_control_enters', 'gain_life', 1, 'you'),
           (35, 1, 'other_creature_dies', 'damage', 1, 'opponent');

INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (36, 'Watchlight Screen', '{G}', 'A target gets a three-point damage shield until cleanup.'),
           (37, 'Cease the March', '{1}{G}', 'Prevent combat damage for the rest of this turn.'),
           (38, 'Hardlight Lance', '{1}{R}', 'A target takes 2 unpreventable damage.'),
           (39, 'Stillwater Edict', '{R}', 'A target player skips the next card they would draw this turn.'),
           (40, 'Tonic Ration', '{G}', 'Gain 3 life in place of your next draw this turn.'),
           (41, 'Echo Reservoir', '{3}', 'Whenever you would draw a card, draw two in its place.'),
           (43, 'Branched Memorandum', '{1}{G}', 'Draw two cards and then gain 1 life.'),
           (44, 'Final Index', '{4}', 'An attempted draw from your empty library wins the game instead.');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (42, 'Silt Compass', '{1}{G}',
            'While this is in your graveyard, you may mill two cards and return it to hand in place of a draw.', 1, 3);
INSERT INTO card_types VALUES (36, 'Instant'), (37, 'Instant'), (38, 'Instant'), (39, 'Instant'),
                             (40, 'Instant'), (41, 'Artifact'), (42, 'Creature'), (43, 'Sorcery'),
                             (44, 'Artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (36, 1, 'cast', 'prevent_damage', 3, 'any'),
           (37, 1, 'cast', 'prevent_combat_damage', 0, 'none'),
           (38, 1, 'cast', 'damage_unpreventable', 2, 'any'),
           (39, 1, 'cast', 'skip_next_draw', 0, 'player'),
           (40, 1, 'cast', 'replace_next_draw_with_life', 3, 'you'),
           (43, 1, 'cast', 'draw', 2, 'you'),
           (43, 2, 'cast', 'gain_life', 1, 'you');
INSERT INTO card_draw_replacements (card_id, position, kind, amount)
    VALUES (41, 1, 'draw_two', 0), (42, 1, 'mill_and_return', 2), (44, 1, 'win_with_empty_library', 0);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (45, 'Quarry Breaker', '{1}{R}', 'Destroy target nonbasic land.', NULL, NULL),
    (46, 'Measured Rebuke', '{U}', 'Counter target creature spell with power or toughness 2 or less.', NULL, NULL),
    (47, 'Hollow Verdict', '{1}{B}',
         'Destroy target nonblack creature an opponent controls with total power and toughness 5 or less.', NULL, NULL),
    (48, 'Relic Sifter', '{W}',
         'Return target artifact card with mana value 1 or less from your graveyard to your hand.', NULL, NULL),
    (49, 'Tether Snare', '{W}', 'Exile target tapped creature.', NULL, NULL),
    (50, 'Cinderhex Imp', '{1}{B/R}', '', 2, 2);
INSERT INTO card_types VALUES (45, 'Sorcery'), (46, 'Instant'), (47, 'Instant'), (48, 'Sorcery'),
                             (49, 'Instant'), (50, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (45, 1, 'cast', 'destroy', 0, 'permanent', 'nonbasic land'),
    (46, 1, 'cast', 'counter', 0, 'spell', 'creature power<=2|creature toughness<=2'),
    (47, 1, 'cast', 'destroy', 0, 'creature', 'nonblack opponent_controls power+toughness<=5'),
    (48, 1, 'cast', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 'artifact mv<=1'),
    (49, 1, 'cast', 'exile', 0, 'creature', 'tapped');


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (51, 'Archive Delve', '{1}{B}', 'Search your library for a card, put it into your hand, then shuffle.', NULL, NULL),
    (52, 'Ossuary Pull', '{B}', 'Search your library for a card, put it into your graveyard, then shuffle.', NULL, NULL),
    (53, 'Stacked Omen', '{U}',
         'Search your library for an instant or sorcery card, then shuffle and put that card on top.', NULL, NULL),
    (54, 'Tinkerer''s Scout', '{2}{U}',
         'When this creature enters, you may search your library for an artifact card with mana value 1 or less, put it into your hand, then shuffle.',
         2, 1),
    (55, 'Quiet Lantern Ward', '{1}{W}', '', NULL, NULL);
INSERT INTO card_types VALUES (51, 'Sorcery'), (52, 'Instant'), (53, 'Instant'), (54, 'Creature'),
                             (55, 'Enchantment');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination, search_filter,
                          optional) VALUES
    (51, 1, 'cast', 'search_library', 0, 'you', NULL, NULL, NULL),
    (52, 1, 'cast', 'search_library', 0, 'you', 'graveyard', NULL, NULL),
    (53, 1, 'cast', 'search_library', 0, 'you', 'library_top', 'instant|sorcery', NULL),
    (54, 1, 'enters', 'search_library', 0, 'you', NULL, 'artifact mv<=1', 1);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (56, 'Tidewatch Glance', '{U}', 'Scry 2, then draw a card.', NULL, NULL),
    (57, 'Silt Reading', '{U}', 'Surveil 2.', NULL, NULL),
    (58, 'Shuffled Augury', '{U}',
         'Look at the top three cards of your library, then put them back in any order. You may shuffle.', NULL, NULL),
    (59, 'Rootdig Survey', '{1}{G}',
         'Look at the top four cards of your library. You may put a creature or land card from among them into your hand. Put the rest on the bottom of your library in a random order.',
         NULL, NULL),
    (60, 'Archivist''s Cut', '{X}{U}',
         'Look at the top X cards of your library. Put two of them into your hand and the rest on the bottom of your library in any order.',
         NULL, NULL),
    (61, 'Spinning Lens', '{1}', '{T}: Draw a card, then put this artifact on top of its owner''s library.', NULL, NULL);
INSERT INTO card_types VALUES (56, 'Sorcery'), (57, 'Instant'), (58, 'Sorcery'), (59, 'Sorcery'), (60, 'Sorcery'),
                             (61, 'Artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, look_take, look_filter,
                          look_optional, look_shuffle, look_rest) VALUES
    (56, 1, 'cast', 'scry', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL),
    (56, 2, 'cast', 'draw', 1, 'you', NULL, NULL, NULL, NULL, NULL, NULL),
    (57, 1, 'cast', 'surveil', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL),
    (58, 1, 'cast', 'look_arrange', 3, 'you', NULL, NULL, NULL, NULL, 1, NULL),
    (59, 1, 'cast', 'look_take', 4, 'you', NULL, 1, 'creature|land', 1, NULL, 'bottom_random'),
    (60, 1, 'cast', 'look_take', 0, 'you', 1, 2, NULL, NULL, NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (61, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (61, 1, 'activated', 'draw', 1, 'you', 1),
    (61, 2, 'activated', 'source_to_library_top', 0, 'none', 1);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (62, 'Mindpry Hex', '{B}',
         'Target player reveals their hand. You choose a nonland card from it. That player discards that card.',
         NULL, NULL),
    (63, 'Grim Rummage', '{R}', 'Draw two cards, then discard two cards.', NULL, NULL),
    (64, 'Peering Glimpse', '{U}', 'Look at target player''s hand. Draw a card.', NULL, NULL),
    (65, 'Emptied Mind', '{X}{B}', 'Target player discards X cards.', NULL, NULL),
    (66, 'Ashen Reset', '{2}{R}', 'Each player discards their hand, then draws three cards.', NULL, NULL),
    (67, 'Petty Extortion', '{1}{B}',
         'Target opponent reveals their hand. You choose two instant or sorcery cards from it. That player discards those cards.',
         NULL, NULL);
INSERT INTO card_types VALUES (62, 'Sorcery'), (63, 'Sorcery'), (64, 'Sorcery'), (65, 'Sorcery'), (66, 'Sorcery'),
                             (67, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, look_filter) VALUES
    (62, 1, 'cast', 'discard_chosen', 1, 'player', NULL, 'nonland'),
    (63, 1, 'cast', 'draw', 2, 'you', NULL, NULL),
    (63, 2, 'cast', 'discard', 2, 'you', NULL, NULL),
    (64, 1, 'cast', 'look_hand', 0, 'player', NULL, NULL),
    (64, 2, 'cast', 'draw', 1, 'you', NULL, NULL),
    (65, 1, 'cast', 'discard', 0, 'player', 1, NULL),
    (66, 1, 'cast', 'discard_hand', 0, 'each_player', NULL, NULL),
    (66, 2, 'cast', 'draw', 3, 'each_player', NULL, NULL),
    (67, 1, 'cast', 'discard_chosen', 2, 'target_opponent', NULL, 'instant|sorcery');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (68, 'Hesitant Spark', '{R}',
         'You may have this spell deal 2 damage to target creature. You may have this spell deal 1 damage to target player.',
         NULL, NULL),
    (69, 'Tidewatch Familiar', '{1}{U}', 'When this creature enters, you may draw a card.', 1, 1);
INSERT INTO card_types VALUES (68, 'Sorcery'), (69, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, optional) VALUES
    (68, 1, 'cast', 'damage', 2, 'creature', 1),
    (68, 2, 'cast', 'damage', 1, 'player', 1),
    (69, 1, 'enters', 'draw', 1, 'you', 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (70, 'Mutual Purge', '{1}{B}', 'Each player discards a card.', NULL, NULL),
    (71, 'Shared Insight', '{U}', 'Each player draws a card.', NULL, NULL),
    (72, 'Grim Tithe', '{1}{B}',
         'Each player loses 2 life, mills two cards, then discards a card at random.', NULL, NULL),
    (73, 'Ember Tide', '{R}', 'Ember Tide deals 1 damage to each player. Each player gains 3 life.', NULL, NULL),
    (74, 'Taxing Whisper', '{B}', 'Each opponent discards a card and loses 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (70, 'Instant'), (71, 'Instant'), (72, 'Sorcery'), (73, 'Instant'), (74, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (70, 1, 'cast', 'discard', 1, 'each_player'),
    (71, 1, 'cast', 'draw', 1, 'each_player'),
    (72, 1, 'cast', 'lose_life', 2, 'each_player'),
    (72, 2, 'cast', 'mill', 2, 'each_player'),
    (72, 3, 'cast', 'discard_random', 1, 'each_player'),
    (73, 1, 'cast', 'damage', 1, 'each_player'),
    (73, 2, 'cast', 'gain_life', 3, 'each_player'),
    (74, 1, 'cast', 'discard', 1, 'each_opponent'),
    (74, 2, 'cast', 'lose_life', 1, 'each_opponent');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (75, 'Ember Familiar', '{1}{R}',
         'Whenever you cast a noncreature spell, this creature deals 1 damage to each opponent.', 2, 2),
    (76, 'Second Wind Sprite', '{1}{U}', 'Whenever you draw your second card each turn, you gain 2 life.', 1, 1),
    (77, 'Vigil Banner', '{2}',
         'At the beginning of combat on your turn, you gain 1 life. At the beginning of each opponent''s end step, you gain 2 life.',
         NULL, NULL),
    (78, 'Restless Ghoul', '{1}{B}',
         'When this card is put into a graveyard from anywhere, each opponent loses 2 life.', 2, 1),
    (79, 'Gravemind Scribe', '{2}{B}',
         'Whenever you discard a card, each opponent loses 1 life. Whenever an opponent plays a land, you gain 1 life.',
         1, 3),
    (80, 'Hollow Echo', '{2}{U}', 'When you cast this spell, draw a card. You gain 3 life.', NULL, NULL),
    (81, 'Tidal Sentry', '{2}{W}',
         'Whenever another creature leaves the battlefield, you gain 1 life. Whenever a creature an opponent controls enters, that player loses 1 life.',
         2, 2);
INSERT INTO card_types VALUES (75, 'Creature'), (76, 'Creature'), (77, 'Artifact'), (78, 'Creature'), (79, 'Creature'),
                             (80, 'Sorcery'), (81, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, from_zone, to_zone, step,
                           nth_this_turn) VALUES
    (75, 1, 'cast', 'any', 'noncreature', 'you', NULL, NULL, NULL, 0),
    (76, 1, 'draws', 'any', NULL, 'you', NULL, NULL, NULL, 2),
    (77, 1, 'step_begins', 'any', NULL, 'you', NULL, NULL, 'begin_combat', 0),
    (77, 2, 'step_begins', 'any', NULL, 'opponent', NULL, NULL, 'end', 0),
    (78, 1, 'put_into_graveyard', 'self', NULL, 'any', NULL, NULL, NULL, 0),
    (79, 1, 'discards', 'any', NULL, 'you', NULL, NULL, NULL, 0),
    (79, 2, 'plays_land', 'any', NULL, 'opponent', NULL, NULL, NULL, 0),
    (80, 1, 'cast', 'self', NULL, 'any', NULL, NULL, NULL, 0),
    (81, 1, 'leaves_battlefield', 'another', 'creature', 'any', NULL, NULL, NULL, 0),
    (81, 2, 'enters', 'any', 'creature opponent_controls', 'any', NULL, NULL, NULL, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (75, 1, 'triggered', 'damage', 1, 'each_opponent', 1),
    (76, 1, 'triggered', 'gain_life', 2, 'you', 1),
    (77, 1, 'triggered', 'gain_life', 1, 'you', 1),
    (77, 2, 'triggered', 'gain_life', 2, 'you', 2),
    (78, 1, 'triggered', 'lose_life', 2, 'each_opponent', 1),
    (79, 1, 'triggered', 'lose_life', 1, 'each_opponent', 1),
    (79, 2, 'triggered', 'gain_life', 1, 'you', 2),
    (80, 1, 'triggered', 'draw', 1, 'you', 1),
    (80, 2, 'cast', 'gain_life', 3, 'you', 1),
    (81, 1, 'triggered', 'gain_life', 1, 'you', 1),
    (81, 2, 'triggered', 'lose_life', 1, 'opponent', 2);

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (82, 'Toll Ward', '{1}{U}', 'Counter target spell unless its controller pays {2}.'),
    (83, 'Recall Rebuke', '{1}{U}',
         'Counter target spell. If that spell is countered this way, put it on top of its owner''s library instead of into that player''s graveyard.'),
    (84, 'Tidal Refusal', '{U}{U}',
         'Counter target spell. If that spell is countered this way, put it into its owner''s hand instead of into that player''s graveyard.'),
    (85, 'Banishing Toll', '{U}',
         'Counter target noncreature spell unless its controller pays {1}. If that spell is countered this way, exile it instead of putting it into its owner''s graveyard.'),
    (86, 'Wayward Gust', '{U}', 'Return target spell to its owner''s hand.'),
    (87, 'Driftback', '{1}{U}', 'Return target creature to its owner''s hand.');
INSERT INTO card_types VALUES (82, 'Instant'), (83, 'Instant'), (84, 'Instant'), (85, 'Instant'), (86, 'Instant'),
                             (87, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, unless_pays,
                          spell_destination) VALUES
    (82, 1, 'cast', 'counter', 0, 'spell', NULL, '{2}', NULL),
    (83, 1, 'cast', 'counter', 0, 'spell', NULL, NULL, 'library_top'),
    (84, 1, 'cast', 'counter', 0, 'spell', NULL, NULL, 'hand'),
    (85, 1, 'cast', 'counter', 0, 'spell', 'noncreature', '{1}', 'exile'),
    (86, 1, 'cast', 'return_to_hand', 0, 'spell', NULL, NULL, NULL),
    (87, 1, 'cast', 'return_to_hand', 0, 'creature', NULL, NULL, NULL);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (88, 'Ritual Pyre', '{1}{R}',
         'As an additional cost to cast this spell, sacrifice a creature. Ritual Pyre deals 3 damage to any target.',
         NULL, NULL),
    (89, 'Offering Altar', '{1}', 'Sacrifice another artifact: You gain 2 life.', NULL, NULL),
    (90, 'Grove Tapper', '{G}', '{T}, Sacrifice a Forest: Add {G}{G}{G}.', 1, 1),
    (91, 'Echoing Crypt', '{1}{B}',
         'Sacrifice a creature, Return this enchantment to its owner''s hand: You gain 3 life. Activate only as a sorcery.',
         NULL, NULL),
    (92, 'Twin Offering', '{U}',
         'As an additional cost to cast this spell, sacrifice a land and sacrifice an artifact. Draw two cards.',
         NULL, NULL);
INSERT INTO card_types VALUES (88, 'Sorcery'), (89, 'Artifact'), (90, 'Creature'), (91, 'Enchantment'), (92, 'Sorcery');
INSERT INTO card_additional_costs (card_id, position, kind, filter) VALUES
    (88, 1, 'sacrifice', 'creature'),
    (92, 1, 'sacrifice', 'land'),
    (92, 2, 'sacrifice', 'artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter, return_to_hand,
                                      sorcery_speed) VALUES
    (89, 1, 'another', 'artifact', 0, 0),
    (91, 1, 'permanent', 'creature', 1, 1);
INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_filter, produces) VALUES (90, 1, 'Forest', '{G}{G}{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (88, 1, 'cast', 'damage', 3, 'any', 1),
    (89, 1, 'activated', 'gain_life', 2, 'you', 1),
    (91, 1, 'activated', 'gain_life', 3, 'you', 1),
    (92, 1, 'cast', 'draw', 2, 'you', 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (93, 'Mutual Display', '{2}{U}',
         'Each player may put an artifact, creature, enchantment, or land card from their hand onto the battlefield.',
         NULL, NULL),
    (94, 'Grim Decree', '{1}{B}', 'Each opponent sacrifices a creature of their choice.', NULL, NULL),
    (95, 'Double Decree', '{3}{B}', 'Each player sacrifices two creatures of their choice.', NULL, NULL),
    (96, 'Lode Refresh', '{U}', 'Untap up to two lands.', NULL, NULL),
    (97, 'Grave Bargain', '{1}{B}',
         'Put target creature card from a graveyard onto the battlefield under your control. You lose life equal to that card''s mana value.',
         NULL, NULL);
INSERT INTO card_types VALUES (93, 'Sorcery'), (94, 'Sorcery'), (95, 'Instant'), (96, 'Instant'), (97, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter, amount_from) VALUES
    (93, 1, 'cast', 'put_from_hand', 1, 'each_player', 'artifact|creature|enchantment|land', NULL),
    (94, 1, 'cast', 'sacrifice', 1, 'each_opponent', 'creature', NULL),
    (95, 1, 'cast', 'sacrifice', 2, 'each_player', 'creature', NULL),
    (96, 1, 'cast', 'untap_chosen', 2, 'you', 'land', NULL),
    (97, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'graveyard_creature', NULL, NULL),
    (97, 2, 'cast', 'lose_life', 0, 'you', NULL, 'target_mana_value');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (98, 'Ambush Gate', '{2}{R}',
         '{R}: You may put a creature card from your hand onto the battlefield. That creature gains haste. Sacrifice the creature at the beginning of the next end step.',
         NULL, NULL),
    (99, 'Fleeting Rise', '{1}{B}',
         'Return the top creature card of your graveyard to the battlefield. That creature gains haste until end of turn. Exile it at the beginning of the next end step.',
         NULL, NULL),
    (100, 'Blink Warden', '{1}{W}{W}',
         'When this creature enters, exile another target permanent. Return that card to the battlefield under its owner''s control at the beginning of the next end step.',
         1, 1),
    (101, 'Swift Recall', '{B}',
         'Return target creature card from your graveyard to the battlefield. It gains trample until end of turn.',
         NULL, NULL);
INSERT INTO card_types VALUES (98, 'Enchantment'), (99, 'Instant'), (100, 'Creature'), (101, 'Sorcery');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (98, 1, '{R}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter,
                          target_filter, then_gains, then_until_end_of_turn, then_delayed) VALUES
    (98, 1, 'activated', 'put_from_hand', 1, 'you', 1, 'creature', NULL, 'haste', NULL, 1),
    (98, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL),
    (99, 1, 'cast', 'return_top_graveyard_creature', 0, 'you', 1, NULL, NULL, 'haste', 1, 1),
    (99, 1, 'delayed', 'exile_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL),
    (100, 1, 'enters', 'exile', 0, 'permanent', 1, NULL, 'another', NULL, NULL, 1),
    (100, 1, 'delayed', 'return_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL),
    (101, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 1, NULL, NULL, 'trample', 1, NULL);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (102, 'Many-Gifted Sentinel', '{4}{W}',
         'Flash. Reach, defender, menace, lifelink, indestructible, hexproof.', 2, 5);
INSERT INTO card_types VALUES (102, 'Creature');
INSERT INTO card_keywords VALUES (102, 'flash'), (102, 'reach'), (102, 'defender'), (102, 'menace'),
                                 (102, 'lifelink'), (102, 'indestructible'), (102, 'hexproof');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (103, 'Warded Sentry', '{1}{U}', 'Ward {2}', 2, 2),
    (104, 'Bloodward Adept', '{1}{B}', 'Ward—Pay 3 life.', 2, 2);
INSERT INTO card_types VALUES (103, 'Creature'), (104, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (103, 1, 'becomes_target', 'self', 'opponent'), (104, 1, 'becomes_target', 'self', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays)
    VALUES (103, 1, 'triggered', 'counter', 0, 'targeting_object', 1, '{2}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays_life)
    VALUES (104, 1, 'triggered', 'counter', 0, 'targeting_object', 1, 3);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (105, 'Ember Adept', '{1}{R}',
         'Prowess. Whenever you cast your second spell each turn, you gain 1 life.', 1, 2),
    (106, 'Swelling Brute', '{2}{G}', '{1}: This creature gets +1/+1 until end of turn.', 2, 2);
INSERT INTO card_types VALUES (105, 'Creature'), (106, 'Creature');
INSERT INTO card_keywords VALUES (105, 'prowess');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (105, 1, 'cast', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (105, 1, 'triggered', 'gain_life', 1, 'you', 1),
           (106, 1, 'activated', 'adjust_stats', 1, 'self', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (106, 1, '{1}', 0);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (107, 'Seasoned Recruit', '{1}{W}', 'This creature enters with two +1/+1 counters on it.', 0, 0),
    (108, 'Withering Shade', '{1}{B}', 'This creature enters with two -1/-1 counters on it.', 3, 3);
INSERT INTO card_types VALUES (107, 'Creature'), (108, 'Creature');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (107, '+1/+1', 2), (108, '-1/-1', 2);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (109, 'Squire', '', '', 1, 1),
    (110, 'Call the Squires', '{1}{W}', 'Create two 1/1 white Squire creature tokens.', NULL, NULL);
INSERT INTO card_types VALUES (109, 'Creature'), (110, 'Sorcery');
INSERT INTO card_subtypes VALUES (109, 'Squire');
INSERT INTO token_cards (card_id, colors) VALUES (109, 'W');
INSERT INTO card_effects (card_id, position, event, action, amount, target, token_card_id)
    VALUES (110, 1, 'cast', 'create_token', 2, 'you', 109);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (111, 'Twin Blessing', '{W}', 'Put a +1/+1 counter on each of up to two target creatures. You gain 1 life.', NULL, NULL),
    (112, 'Stunning Glare', '{U}', 'Put two stun counters on target creature.', NULL, NULL),
    (113, 'Charge Lantern', '{1}', 'This artifact enters with two charge counters on it. {1}, Remove a charge counter from this artifact: Draw a card. {2}: Remove up to two charge counters from target permanent.', NULL, NULL),
    (114, 'Return Postage', '{U}', 'Return target creature to its owner''s hand. Its controller draws a card.', NULL, NULL),
    (115, 'Rallying Captain', '{1}{W}', 'Battle cry. Whenever this creature attacks, create a 1/1 white Squire creature token that''s tapped and attacking.', 2, 2);
INSERT INTO card_types VALUES (111, 'Instant'), (112, 'Sorcery'), (113, 'Artifact'), (114, 'Instant'), (115, 'Creature');
INSERT INTO card_keywords VALUES (115, 'battle_cry');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (113, 'charge', 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, remove_counter_kind, remove_counter_count)
    VALUES (113, 1, '{1}', 'charge', 1), (113, 2, '{2}', NULL, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (115, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          target_optional, target_group, token_card_id, token_tapped, token_attacking) VALUES
    (111, 1, 'cast', 'put_counters', 1, 'creature', 1, '+1/+1', 1, 1, NULL, NULL, NULL),
    (111, 2, 'cast', 'put_counters', 1, 'creature', 1, '+1/+1', 1, 1, NULL, NULL, NULL),
    (111, 3, 'cast', 'gain_life', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (112, 1, 'cast', 'put_counters', 2, 'creature', 1, 'stun', NULL, NULL, NULL, NULL, NULL),
    (113, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (113, 1, 'activated', 'remove_counters', 2, 'permanent', 2, 'charge', NULL, NULL, NULL, NULL, NULL),
    (114, 1, 'cast', 'return_to_hand', 0, 'creature', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (114, 2, 'cast', 'draw', 1, 'target_controller', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (115, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, NULL, 109, 1, 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (116, 'Raiding Hound', '{1}{R}', 'Whenever this creature deals combat damage to a player, draw a card.', 2, 2),
    (117, 'War Chronicler', '{2}{W}', 'Whenever another creature you control deals combat damage to an opponent, you gain 1 life.', 1, 3),
    (118, 'Pyre Scholar', '{1}{R}', 'Discard a card: Put a +1/+1 counter on this creature. {1}, Exile two cards from your graveyard: Draw a card.', 1, 1),
    (119, 'Reckoning Light', '{W}', 'Exile target creature. Its controller gains life equal to its power.', NULL, NULL),
    (120, 'Oracle of Debts', '{B}{B}', 'At the beginning of your upkeep, put the top two cards of your library into your hand. You lose life equal to their total mana value.', 2, 1);
INSERT INTO card_types VALUES (116, 'Creature'), (117, 'Creature'), (118, 'Creature'), (119, 'Instant'), (120, 'Creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, discard_cost, exile_graveyard_cost)
    VALUES (118, 1, '', 1, 0), (118, 2, '{1}', 0, 2);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, step) VALUES
    (116, 1, 'deals_combat_damage', 'self', NULL, 'any', NULL),
    (117, 1, 'deals_combat_damage', 'another', 'creature you_control', 'opponent', NULL),
    (120, 1, 'step_begins', 'any', NULL, 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, amount_from)
    VALUES
    (116, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL),
    (117, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL),
    (118, 1, 'activated', 'put_counters', 1, 'self', 1, '+1/+1', NULL),
    (118, 1, 'activated', 'draw', 1, 'you', 2, NULL, NULL),
    (119, 1, 'cast', 'exile', 0, 'creature', 1, NULL, NULL),
    (119, 2, 'cast', 'gain_life', 0, 'target_controller', 1, NULL, 'target_power'),
    (120, 1, 'triggered', 'top_to_hand', 2, 'you', 1, NULL, NULL),
    (120, 2, 'triggered', 'lose_life', 0, 'you', 1, NULL, 'moved_mana_value');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (121, 'Lone Champion', '{G}', 'Exalted.', 1, 1),
    (122, 'Ridge Outpost', '', 'This land enters tapped unless you control a basic land. {T}: Add {R}.', NULL, NULL),
    (123, 'Deep Burial', '{1}{W}', 'Put target creature into its owner''s library third from the top.', NULL, NULL),
    (124, 'Drill Sergeant', '{1}{W}', 'Whenever another creature you control attacks, put a +1/+1 counter on that creature.', 1, 1),
    (125, 'Lone Hunter', '{G}', 'Whenever a green creature you control attacks alone, it gains trample until end of turn.', 1, 1);
INSERT INTO card_types VALUES (121, 'Creature'), (122, 'Land'), (123, 'Instant'), (124, 'Creature'), (125, 'Creature');
INSERT INTO card_keywords VALUES (121, 'exalted');
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (122, 1, 'enter_tapped_unless_control_basic');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (122, 1, '{R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (124, 1, 'attacks', 'another', 'creature you_control'), (125, 1, 'attacks_alone', 'any', 'green');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (123, 1, 'cast', 'into_library', 3, 'creature', 1, NULL),
    (124, 1, 'triggered', 'put_counters', 1, 'event_object', 1, '+1/+1');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_argument)
    VALUES (125, 1, 'triggered', 'apply_continuous', 0, 'event_object', 1, 'grant_keyword', 'trample');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (126, 'Pocket Vault', '{1}{W}',
         'When this artifact enters, exile target nonland permanent an opponent controls until this artifact leaves the battlefield.',
         NULL, NULL),
    (127, 'Hand Warden', '{W}{B}',
         'When this creature enters, target opponent reveals their hand and you choose a nonland card from it. Exile that card. When this creature leaves the battlefield, return the exiled card to its owner''s hand.',
         2, 1),
    (128, 'Seer''s Trinket', '{0}',
         '{T}, Sacrifice this artifact: Look at the top card of target player''s library. Draw a card at the beginning of the next turn''s upkeep.',
         NULL, NULL),
    (129, 'Peeking Charm', '{U}',
         'Look at a card at random in target player''s hand. Draw a card at the beginning of the next end step.', NULL, NULL);
INSERT INTO card_types VALUES (126, 'Artifact'), (127, 'Creature'), (128, 'Artifact'), (129, 'Instant');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (127, 2, 'leaves_battlefield', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (128, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, look_filter,
                          link, delay_step) VALUES
    (126, 1, 'enters', 'exile', 0, 'permanent', 1, 'nonland opponent_controls', NULL, 'until_source_leaves', NULL),
    (127, 1, 'enters', 'exile_chosen', 1, 'target_opponent', 1, NULL, 'nonland', 'exiled_with_source', NULL),
    (127, 1, 'triggered', 'return_linked', 0, 'none', 2, NULL, NULL, NULL, NULL),
    (128, 1, 'activated', 'look_library_top', 0, 'player', 1, NULL, NULL, NULL, NULL),
    (128, 2, 'activated', 'schedule', 0, 'none', 1, NULL, NULL, NULL, 'upkeep'),
    (128, 1, 'delayed', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL),
    (129, 1, 'cast', 'look_random_hand', 0, 'player', 1, NULL, NULL, NULL, NULL),
    (129, 2, 'cast', 'schedule', 0, 'none', 1, NULL, NULL, NULL, NULL),
    (129, 1, 'delayed', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (130, 'Measured Purge', '{1}{B}',
         'As an additional cost to cast this spell, pay X life. Destroy all creatures with mana value X or less.',
         NULL, NULL),
    (131, 'Seedling Call', '{X}{G}',
         'Search your library for a creature card with mana value X or less, put it onto the battlefield, then shuffle. Shuffle Seedling Call into its owner''s library.',
         NULL, NULL),
    (132, 'Swelling Ooze', '{X}{G}', 'Ravenous', 0, 0),
    (133, 'Pack Caller', '{2}{W}', 'Whenever this creature attacks, create a number of 1/1 white Squire creature tokens equal to its power.', 2, 2),
    (134, 'Blood Reckoner', '{1}{B}',
         '{T}, Sacrifice this creature: Target creature gets -X/-X until end of turn, where X is twice the number of artifacts you control.',
         2, 2),
    (135, 'Sinking Tide', '{X}{U}', 'Put target creature into its owner''s library just beneath the top X cards of that library.', NULL, NULL),
    (136, 'Withering Toll', '{B}', 'As an additional cost to cast this spell, pay X life. All creatures get -X/-X until end of turn.', NULL, NULL),
    (137, 'Charged Golem', '{X}{X}', 'This creature enters with X +1/+1 counters on it.', 0, 0);
INSERT INTO card_types VALUES (130, 'Sorcery'), (131, 'Sorcery'), (132, 'Creature'), (133, 'Creature'), (134, 'Creature'),
    (135, 'Instant'), (136, 'Sorcery'), (137, 'Artifact'), (137, 'Creature');
INSERT INTO card_keywords VALUES (132, 'ravenous');
INSERT INTO card_additional_costs (card_id, position, kind) VALUES (130, 1, 'x_life'), (136, 1, 'x_life');
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (137, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (133, 1, 'attacks', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (134, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, amount_x,
                          amount_from, count_filter, amount_multiplier, token_card_id, search_type, search_destination) VALUES
    (130, 1, 'cast', 'destroy', 0, 'each_permanent', 1, 'creature mv<=x', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (133, 1, 'triggered', 'create_token', 0, 'you', 1, NULL, NULL, 'source_power', NULL, NULL, 109, NULL, NULL),
    (134, 1, 'activated', 'adjust_stats', 0, 'creature', 1, NULL, NULL, 'count', 'artifact', -2, NULL, NULL, NULL),
    (135, 1, 'cast', 'into_library', 0, 'creature', 1, NULL, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (136, 1, 'cast', 'adjust_stats', 0, 'each_creature', 1, NULL, 1, NULL, NULL, -1, NULL, NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_filter, search_destination)
VALUES (131, 1, 'cast', 'search_library', 0, 'you', 'Creature', 'mv<=x', 'battlefield'),
       (131, 2, 'cast', 'shuffle_self_into_library', 0, 'none', NULL, NULL, NULL);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (138, 'Tidal Reversal', '{3}{U}', 'Return all nonland permanents to their owners'' hands.', NULL, NULL),
    (139, 'Second Wind', '{2}{U}',
         'Exile Second Wind. Each player shuffles their hand and graveyard into their library, then draws seven cards.',
         NULL, NULL),
    (140, 'Stolen Hour', '{1}{U}', 'Target player takes an extra turn after this one.', NULL, NULL),
    (141, 'Siphon Denial', '{U}{U}',
         'Counter target spell. At the beginning of your next main phase, add an amount of {C} equal to that spell''s mana value.',
         NULL, NULL),
    (142, 'Vault of Memories', '{4}',
         '{T}, Sacrifice this artifact: Each player exiles all cards from their hand face down and draws seven cards. At the beginning of the next end step, each player discards their hand and returns to their hand each card they exiled this way.',
         NULL, NULL);
INSERT INTO card_types VALUES (138, 'Sorcery'), (139, 'Sorcery'), (140, 'Sorcery'), (141, 'Instant'), (142, 'Artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (142, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, amount_x,
                          amount_from, link, delay_step, mana) VALUES
    (138, 1, 'cast', 'return_to_hand', 0, 'each_permanent', 1, 'nonland', NULL, NULL, NULL, NULL, NULL),
    (139, 1, 'cast', 'exile_self', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (139, 2, 'cast', 'shuffle_hand_graveyard', 0, 'each_player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (139, 3, 'cast', 'draw', 7, 'each_player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (140, 1, 'cast', 'extra_turn', 0, 'player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (141, 1, 'cast', 'counter', 0, 'spell', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (141, 2, 'cast', 'schedule', 0, 'none', 1, NULL, NULL, 'target_mana_value', NULL, 'your_next_main', NULL),
    (141, 1, 'delayed', 'add_mana', 0, 'you', 1, NULL, 1, NULL, NULL, NULL, '{C}'),
    (142, 1, 'activated', 'exile_hand', 0, 'each_player', 1, NULL, NULL, NULL, 'exiled_with_source', NULL, NULL),
    (142, 2, 'activated', 'draw', 7, 'each_player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (142, 3, 'activated', 'schedule', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (142, 1, 'delayed', 'discard_hand', 0, 'each_player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (142, 2, 'delayed', 'return_linked', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (143, 'Scrap Collector', '{1}{R}', 'Whenever you sacrifice an artifact, put a +1/+1 counter on this creature.', 2, 2),
    (144, 'Offering Stone', '{1}', '{1}, Sacrifice a permanent: You gain 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (143, 'Creature'), (144, 'Artifact');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (143, 1, 'sacrificed', 'any', 'you', 'artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES (144, 1, '{1}', 'permanent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (143, 1, 'triggered', 'put_counters', 1, 'self', 1, '+1/+1'),
    (144, 1, 'activated', 'gain_life', 1, 'you', 1, NULL);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (145, 'Waning Idol', '{2}',
         'This artifact enters with two fade counters on it. At the beginning of your upkeep, remove a fade counter from it. If you can''t, sacrifice it.',
         NULL, NULL),
    (146, 'Rallying Banner', '{1}', '{1}: Whenever a creature you control attacks this turn, you gain 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (145, 'Artifact'), (146, 'Artifact');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (145, 'fade', 2);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, filter, granted) VALUES
    (145, 1, 'step_begins', 'any', 'you', 'upkeep', NULL, 0),
    (146, 1, 'attacks', 'any', 'any', NULL, 'creature you_control', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (146, 1, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (145, 1, 'triggered', 'remove_counter_or_sacrifice', 1, 'none', 1, 'fade'),
    (146, 1, 'activated', 'grant_trigger', 1, 'none', 1, NULL),
    (146, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (147, 'Banner Captain', '{1}{W}', 'Other creatures you control get +1/+1.', 2, 2),
    (148, 'Tax Warden', '{W}', 'Noncreature spells cost {1} more to cast.', 1, 1),
    (149, 'Grove Steward', '{G}', 'You may play an additional land on each of your turns.', NULL, NULL),
    (150, 'Raging Brute', '{2}{R}', 'This creature attacks each combat if able.', 3, 3),
    (151, 'Grave Prowler', '{B}',
         'Delirium — This creature gets +2/+2 and has flying as long as there are four or more card types among cards in your graveyard.',
         1, 1),
    (152, 'Arcane Tollkeeper', '{1}{U}', 'Spells your opponents cast cost {1} more to cast.', NULL, NULL),
    (153, 'Rampant Ground', '{1}{G}',
         'Whenever you play a land, if it wasn''t the first land you played this turn, you gain 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (147, 'Creature'), (148, 'Creature'), (149, 'Enchantment'), (150, 'Creature'),
    (151, 'Creature'), (152, 'Artifact'), (153, 'Enchantment');
INSERT INTO card_static_abilities (card_id, position, effect, affects, filter, continuous_operation,
                                   continuous_argument, continuous_power, continuous_toughness, amount, spell_filter,
                                   player, condition) VALUES
    (147, 1, 'adjust_stats', NULL, 'another creature you_control', 'adjust_stats', NULL, 1, 1, 0, NULL, NULL, NULL),
    (148, 1, 'cost_increase', NULL, NULL, NULL, NULL, NULL, NULL, 1, 'noncreature', 'each', NULL),
    (149, 1, 'extra_land_plays', NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL, NULL),
    (150, 1, 'attacks_each_combat', 'self', NULL, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL),
    (151, 1, 'adjust_stats', 'self', NULL, 'adjust_stats', NULL, 2, 2, 0, NULL, NULL, 'delirium'),
    (151, 2, 'grant_keyword', 'self', NULL, 'grant_keyword', 'flying', NULL, NULL, 0, NULL, NULL, 'delirium'),
    (152, 1, 'cost_increase', NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, 'opponent', NULL);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, min_nth_this_turn)
    VALUES (153, 1, 'plays_land', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (153, 1, 'triggered', 'gain_life', 1, 'you', 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (154, 'Tidal Denial', '{2}{U}{U}',
         'You may pay 2 life and exile a blue card from your hand rather than pay this spell''s mana cost. Counter target spell.',
         NULL, NULL),
    (155, 'Swamp Snare', '{3}{B}',
         'If you control a Swamp, you may pay 3 life rather than pay this spell''s mana cost. Destroy target creature.',
         NULL, NULL),
    (156, 'Tidewater Trick', '{1}{U}',
         'If it''s not your turn, you may return a Forest you control to its owner''s hand rather than pay this spell''s mana cost. Draw a card.',
         NULL, NULL),
    (157, 'Kindled Spark', '{R}',
         'Kicker {2}. Kindled Spark deals 1 damage to any target. If this spell was kicked, it deals 3 damage instead and you draw a card.',
         NULL, NULL),
    (158, 'Dawn Herald', '{3}{W}', 'When this creature enters, you gain 3 life. Evoke {W}', 3, 3),
    (159, 'Silt Tide', '{1}{G}',
         'Target player puts all the cards from their graveyard on the bottom of their library in a random order.',
         NULL, NULL),
    (160, 'Quick Ember', '{2}{R}',
         'If it''s your turn, you may pay 2 life rather than pay this spell''s mana cost. Quick Ember deals 2 damage to any target. Flashback {R}',
         NULL, NULL),
    (161, 'Twin Denial', '{3}{U}{U}',
         'You may exile two blue cards from your hand rather than pay this spell''s mana cost. Counter target spell.',
         NULL, NULL);
INSERT INTO card_types VALUES (154, 'Instant'), (155, 'Instant'), (156, 'Instant'), (157, 'Instant'),
    (158, 'Creature'), (159, 'Sorcery'), (160, 'Instant'), (161, 'Instant');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, life, exile_from_hand, exile_filter, return_to_hand,
                               return_filter, condition, condition_filter) VALUES
    (154, 1, 'alternative', '', 2, 1, 'blue', 0, NULL, NULL, NULL),
    (155, 1, 'alternative', '', 3, 0, NULL, 0, NULL, 'control', 'Swamp'),
    (156, 1, 'alternative', '', 0, 0, NULL, 1, 'Forest', 'not_your_turn', NULL),
    (157, 1, 'kicker', '{2}', 0, 0, NULL, 0, NULL, NULL, NULL),
    (158, 1, 'evoke', '{W}', 0, 0, NULL, 0, NULL, NULL, NULL),
    (160, 1, 'alternative', '', 2, 0, NULL, 0, NULL, 'your_turn', NULL),
    (161, 1, 'alternative', '', 0, 2, 'blue', 0, NULL, NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, condition) VALUES
    (154, 1, 'cast', 'counter', 0, 'spell', NULL),
    (155, 1, 'cast', 'destroy', 0, 'creature', NULL),
    (156, 1, 'cast', 'draw', 1, 'you', NULL),
    (157, 1, 'cast', 'damage', 1, 'any', NULL),
    (158, 1, 'enters', 'gain_life', 3, 'you', NULL),
    (159, 1, 'cast', 'graveyard_to_bottom', 0, 'player', NULL),
    (160, 1, 'cast', 'damage', 2, 'any', NULL),
    (161, 1, 'cast', 'counter', 0, 'spell', NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (162, 'Split Decision', '{1}{R}',
         'Choose one — • Split Decision deals 2 damage to target creature. • Destroy target artifact.', NULL, NULL),
    (163, 'Triple Tide', '{3}{U}',
         'Choose three. You may choose the same mode more than once. • Triple Tide deals 1 damage to any target. • You gain 1 life. • Draw a card.',
         NULL, NULL),
    (164, 'Grim Choice', '{B}',
         'Escalate—Discard a card. Choose one or more — • Target opponent loses 2 life and you gain 2 life. • Target creature gets -1/-1 until end of turn. • Draw a card.',
         NULL, NULL),
    (165, 'Azure Snuff', '{R}',
         'Choose one — • Counter target spell if it''s blue. • Destroy target permanent if it''s blue.', NULL, NULL);
INSERT INTO card_types VALUES (162, 'Instant'), (163, 'Instant'), (164, 'Sorcery'), (165, 'Instant');
INSERT INTO card_modes (card_id, choose_min, choose_max, repeatable, escalate_discard) VALUES
    (162, 1, 1, 0, 0), (163, 3, 3, 1, 0), (164, 1, 3, 0, 1), (165, 1, 1, 0, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode, condition,
                          condition_filter) VALUES
    (162, 1, 'cast', 'damage', 2, 'creature', NULL, 1, NULL, NULL),
    (162, 2, 'cast', 'destroy', 0, 'permanent', 'artifact', 2, NULL, NULL),
    (163, 1, 'cast', 'damage', 1, 'any', NULL, 1, NULL, NULL),
    (163, 2, 'cast', 'gain_life', 1, 'you', NULL, 2, NULL, NULL),
    (163, 3, 'cast', 'draw', 1, 'you', NULL, 3, NULL, NULL),
    (164, 1, 'cast', 'lose_life', 2, 'target_opponent', NULL, 1, NULL, NULL),
    (164, 2, 'cast', 'gain_life', 2, 'you', NULL, 1, NULL, NULL),
    (164, 3, 'cast', 'adjust_stats', -1, 'creature', NULL, 2, NULL, NULL),
    (164, 4, 'cast', 'draw', 1, 'you', NULL, 3, NULL, NULL),
    (165, 1, 'cast', 'counter', 0, 'spell', NULL, 1, 'target_matches', 'blue'),
    (165, 2, 'cast', 'destroy', 0, 'permanent', NULL, 2, 'target_matches', 'blue');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces, loyalty) VALUES
    (166, 'Ashen Tactician', '{2}{R}',
         '+1: You gain 2 life. 0: Put a +1/+1 counter on up to one target creature. It gains first strike until end of turn. -2: Ashen Tactician deals 3 damage to target creature. -X: Ashen Tactician deals X damage to any target.',
         NULL, NULL, NULL, 3),
    (167, 'Dawnwatch Sage', '{1}{U}',
         'Flash. As long as Dawnwatch Sage entered this turn, you may activate its loyalty abilities any time you could cast an instant. +1: Draw a card.',
         NULL, NULL, NULL, 2),
    (168, 'Frostbite Shard', '{R}',
         'Frostbite Shard deals 2 damage to target creature or planeswalker. Delirium — It deals 4 damage instead if there are four or more card types among cards in your graveyard.',
         NULL, NULL, NULL, NULL),
    (169, 'Shadow Bargain', '{3}{B}{B}',
         'You may pay {1}{B} rather than pay this spell''s mana cost. If the {1}{B} cost was paid, an opponent draws a card. Exile target creature or planeswalker.',
         NULL, NULL, NULL, NULL);
INSERT INTO card_types VALUES (166, 'Planeswalker'), (167, 'Planeswalker'), (168, 'Instant'), (169, 'Instant');
INSERT INTO card_supertypes VALUES (166, 'Legendary'), (167, 'Legendary');
INSERT INTO card_keywords VALUES (167, 'flash');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty, loyalty_x) VALUES
    (166, 1, 1, 0), (166, 2, 0, 0), (166, 3, -2, 0), (166, 4, 0, 1), (167, 1, 1, 0);
INSERT INTO card_static_abilities (card_id, position, effect, affects, condition)
    VALUES (167, 1, 'instant_speed_loyalty', 'self', 'entered_this_turn');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (169, 1, 'alternative', '{1}{B}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, amount_x, condition, counter_kind, continuous_operation,
                          continuous_argument) VALUES
    (166, 1, 'activated', 'gain_life', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (166, 2, 'activated', 'put_counters', 1, 'creature', 2, NULL, 1, NULL, NULL, '+1/+1', NULL, NULL),
    (166, 3, 'activated', 'apply_continuous', 0, 'previous_target', 2, NULL, NULL, NULL, NULL, NULL,
         'grant_keyword', 'first_strike'),
    (166, 4, 'activated', 'damage', 3, 'creature', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (166, 5, 'activated', 'damage', 0, 'any', 4, NULL, NULL, 1, NULL, NULL, NULL, NULL),
    (167, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (168, 1, 'cast', 'damage', 2, 'permanent', 1, 'creature|planeswalker', NULL, NULL, 'no_delirium', NULL, NULL, NULL),
    (168, 2, 'cast', 'damage', 4, 'previous_target', 1, NULL, NULL, NULL, 'delirium', NULL, NULL, NULL),
    (169, 1, 'cast', 'draw', 1, 'opponent', 1, NULL, NULL, NULL, 'alternative_paid', NULL, NULL, NULL),
    (169, 2, 'cast', 'exile', 0, 'permanent', 1, 'creature|planeswalker', NULL, NULL, NULL, NULL, NULL, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (170, 'Ironbark Gauntlet', '{1}',
         'Equipped creature gets +2/+1 and has first strike. Whenever equipped creature dies, you gain 2 life. Equip {2}',
         NULL, NULL),
    (171, 'Rattlecart', '{2}',
         'Whenever this Vehicle blocks, you gain 1 life. Crew 3', 3, 3),
    (172, 'Deckhand', '{W}', 'This creature crews Vehicles as though its power were 2 greater.', 1, 1),
    (173, 'Charge Battery', '{1}',
         'This artifact enters with two charge counters on it. {T}, Remove a charge counter from this artifact: Draw a card. Then if there are no charge counters on it, you gain 3 life.',
         NULL, NULL);
INSERT INTO card_types VALUES (170, 'Artifact'), (171, 'Artifact'), (172, 'Creature'), (173, 'Artifact');
INSERT INTO card_subtypes VALUES (170, 'Equipment'), (171, 'Vehicle'), (172, 'Human');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (173, 'charge', 2);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, amount) VALUES
    (170, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 2, 1, 0),
    (170, 2, 'grant_keyword', 'attached', 'grant_keyword', 'first_strike', NULL, NULL, 0),
    (172, 1, 'crew_bonus', 'self', NULL, NULL, NULL, NULL, 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, crew, tap_source,
                                      remove_counter_kind, remove_counter_count) VALUES
    (170, 1, '{2}', 1, 0, 0, NULL, 0),
    (171, 1, '', 0, 3, 0, NULL, 0),
    (173, 1, '', 0, 0, 1, 'charge', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone) VALUES
    (170, 2, 'leaves_battlefield', 'attached', 'graveyard'),
    (171, 2, 'blocks', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, condition, counter_kind) VALUES
    (170, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL, NULL, NULL, NULL),
    (170, 2, 'triggered', 'gain_life', 2, 'you', 2, NULL, NULL, NULL, NULL, NULL),
    (171, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'add_type', 'Creature', NULL, NULL),
    (171, 2, 'triggered', 'gain_life', 1, 'you', 2, NULL, NULL, NULL, NULL, NULL),
    (173, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (173, 2, 'activated', 'gain_life', 3, 'you', 1, NULL, NULL, NULL, 'no_source_counters', 'charge');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, is_face) VALUES
    (174, 'Thornwick Courier', '{1}{G}', 'Flying', 2, 2, 0),
    (175, 'Quick Errand', '{G}', 'Quick Errand deals 2 damage to target creature.', NULL, NULL, 1),
    (176, 'Vigil Scholar', '{1}{R}', 'This creature enters prepared. {3}: This creature becomes prepared.', 2, 2, 0),
    (177, 'Spark Lesson', '{R}', 'Spark Lesson deals 2 damage to any target.', NULL, NULL, 1),
    (178, 'Cloudwatch Heron', '{1}{U}', 'Reach. This creature can block only creatures with flying.', 1, 3, 0),
    (179, 'Terrace Sentinel', '{1}{W}',
         'Whenever this creature attacks, if you control three or more lands, put a +1/+1 counter on it.', 2, 2, 0),
    (180, 'Field Tutor', '{2}{G}', 'This creature enters prepared.', 2, 3, 0),
    (181, 'Seed Lesson', '{1}{G}', 'You gain 3 life.', NULL, NULL, 1);
INSERT INTO card_types VALUES (174, 'Creature'), (175, 'Instant'), (176, 'Creature'), (177, 'Instant'),
    (178, 'Creature'), (179, 'Creature'), (180, 'Creature'), (181, 'Sorcery');
INSERT INTO card_subtypes VALUES (174, 'Elf'), (175, 'Adventure'), (176, 'Wizard'), (178, 'Bird'),
    (179, 'Soldier'), (180, 'Druid');
INSERT INTO card_faces (card_id, face_card_id, kind, enters_prepared) VALUES
    (174, 175, 'adventure', 0), (176, 177, 'prepare', 1), (180, 181, 'prepare', 1);
INSERT INTO card_keywords VALUES (174, 'flying'), (178, 'reach');
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (178, 1, 'blocks_only_flying', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (176, 1, '{3}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_controls_filter, if_controls_count)
    VALUES (179, 1, 'attacks', 'self', 'land', 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          condition, condition_filter, condition_count) VALUES
    (175, 1, 'cast', 'damage', 2, 'creature', 1, NULL, NULL, NULL, 0),
    (176, 1, 'activated', 'prepare', 0, 'self', 1, NULL, NULL, NULL, 0),
    (177, 1, 'cast', 'damage', 2, 'any', 1, NULL, NULL, NULL, 0),
    (179, 1, 'triggered', 'put_counters', 1, 'self', 1, '+1/+1', 'controls_at_least', 'land', 3),
    (181, 1, 'cast', 'gain_life', 3, 'you', 1, NULL, NULL, NULL, 0);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, is_face) VALUES
    (182, 'Moonlit Squire', '{1}{W}', '{2}: Transform this creature. Activate only as a sorcery.', 2, 2, 0),
    (183, 'Silver Howler', '',
         'Trample. When this creature transforms into Silver Howler, you gain 3 life. {1}: Transform this creature.',
         4, 4, 1),
    (184, 'Twinned Envoy', '{1}{U}', '{3}: Transform this creature. Activate only as a sorcery.', 1, 3, 0),
    (185, 'Envoy Ascendant', '{3}{U}{U}', 'Flying. Prevent all damage that would be dealt to this creature.', 4, 4, 1);
INSERT INTO card_types VALUES (182, 'Creature'), (183, 'Creature'), (184, 'Creature'), (185, 'Creature');
INSERT INTO card_subtypes VALUES (182, 'Human'), (183, 'Werewolf'), (184, 'Human'), (185, 'Spirit');
INSERT INTO card_keywords VALUES (183, 'trample'), (185, 'flying');
INSERT INTO card_faces (card_id, face_card_id, kind, face_colors) VALUES
    (182, 183, 'transform', 'G'), (184, 185, 'modal', NULL);
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (185, 1, 'prevent_damage_to_self', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES
    (182, 1, '{2}', 1), (183, 2, '{1}', 0), (184, 1, '{3}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (183, 1, 'transforms', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (182, 1, 'activated', 'transform', 0, 'self', 1),
    (183, 1, 'triggered', 'gain_life', 3, 'you', 1),
    (183, 2, 'activated', 'transform', 0, 'self', 2),
    (184, 1, 'activated', 'transform', 0, 'self', 1);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, loyalty, is_face) VALUES
    (186, 'Ember Apprentice', '{1}{R}',
         '{T}: Draw a card, then discard a card. If there are three or more cards in your graveyard, exile this creature, then return it to the battlefield transformed under its owner''s control.',
         1, 2, NULL, 0),
    (187, 'Ember Adept', '',
         '+1: Up to one target creature gets -2/-0 until your next turn. -2: Return target instant or sorcery card from your graveyard to your hand. If it''s a green card, add one mana of any color. -3: You get an emblem with "Whenever you cast a spell, target opponent loses 1 life." -5: Draw cards equal to half the number of cards in your library, rounded up. You get an emblem with "You have no maximum hand size."',
         NULL, NULL, 5, 1),
    (188, 'Hound Keeper', '{1}{W}',
         'Whenever one or more other Hounds you control die, you may exile this creature, then return it to the battlefield transformed under its owner''s control.',
         1, 2, NULL, 0),
    (189, 'Hound Marshal', '',
         '+1: Until your next turn, whenever a creature an opponent controls attacks, it gets -1/-0 until end of turn. 0: Create a 1/1 white Hound creature token. When you do, if you control a red permanent other than Hound Marshal, it deals damage equal to the number of creatures you control to any target. -3: Each opponent chooses an artifact, a creature, an enchantment, and a planeswalker from among the nonland permanents they control, then sacrifices the rest.',
         NULL, NULL, 4, 1),
    (190, 'Hound', '', '', 1, 1, NULL, 0);
INSERT INTO card_types VALUES (186, 'Creature'), (187, 'Planeswalker'), (188, 'Creature'), (189, 'Planeswalker'),
    (190, 'Creature');
INSERT INTO card_supertypes VALUES (187, 'Legendary'), (189, 'Legendary');
INSERT INTO card_subtypes VALUES (186, 'Human'), (187, 'Ember'), (188, 'Human'), (189, 'Hound'), (190, 'Hound');
INSERT INTO token_cards (card_id, colors) VALUES (190, 'W');
INSERT INTO card_faces (card_id, face_card_id, kind, face_colors) VALUES (186, 187, 'transform', 'R'),
    (188, 189, 'transform', 'W');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, loyalty) VALUES
    (186, 1, '', 1, NULL), (187, 1, '', 0, 1), (187, 2, '', 0, -2), (187, 3, '', 0, -3), (187, 4, '', 0, -5),
    (189, 1, '', 0, 1), (189, 2, '', 0, 0), (189, 3, '', 0, -3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, to_zone, granted, once_per_batch)
    VALUES
    (187, 5, 'cast', 'any', NULL, 'you', NULL, 1, 0),
    (188, 1, 'leaves_battlefield', 'another', 'creature Hound you_control', 'any', 'graveyard', 0, 1),
    (189, 5, 'attacks', 'any', 'creature opponent_controls', 'any', NULL, 1, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, condition, condition_filter, condition_count, mana, amount_from,
                          count_filter, continuous_operation, continuous_power, continuous_toughness,
                          until_your_next_turn, optional, token_card_id, choice_filter) VALUES
    (186, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (186, 2, 'activated', 'discard', 1, 'you', 1, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (186, 3, 'activated', 'exile_return_transformed', 0, 'self', 1, NULL, NULL, 'graveyard_at_least', NULL, 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 1, 'activated', 'apply_continuous', 0, 'creature', 1, NULL, 1, NULL, NULL, 0, NULL, NULL, NULL, 'adjust_stats', -2, 0, 1, NULL, NULL, NULL),
    (187, 2, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 2, 'instant|sorcery', NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 3, 'activated', 'add_mana', 0, 'you', 2, NULL, NULL, 'target_card_matches', 'green', 0, '{W}|{U}|{B}|{R}|{G}', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 4, 'activated', 'create_emblem', 5, 'you', 3, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 5, 'triggered', 'lose_life', 1, 'target_opponent', 5, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 6, 'activated', 'draw', 0, 'you', 4, NULL, NULL, NULL, NULL, 0, NULL, 'half_library', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (187, 7, 'activated', 'no_maximum_hand_size', 0, 'you', 4, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (188, 1, 'triggered', 'exile_return_transformed', 0, 'self', 1, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL),
    (189, 1, 'activated', 'grant_trigger', 5, 'none', 1, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL, NULL),
    (189, 2, 'triggered', 'apply_continuous', 0, 'event_object', 5, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, 'adjust_stats', -1, 0, NULL, NULL, NULL, NULL),
    (189, 3, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 190, NULL),
    (189, 4, 'activated', 'reflexive_trigger', 6, 'none', 2, NULL, NULL, 'controls_at_least', 'red another', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (189, 5, 'reflexive', 'damage', 0, 'any', 6, NULL, NULL, 'controls_at_least', 'red another', 1, NULL, 'count', 'creature', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (189, 6, 'activated', 'sacrifice_unchosen', 0, 'each_opponent', 3, NULL, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'artifact|creature|enchantment|planeswalker');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (200, 'Grudging Reprisal', '{1}{B}',
         'Destroy target creature if it has mana value 1 or less. Revolt — Destroy that creature if it has mana value 3 or less instead if a permanent left the battlefield under your control this turn.',
         NULL, NULL),
    (201, 'Tally Totem', '{1}',
         '{1}: Put a +1/+1 counter on target creature. If this is the second time this ability has resolved this turn, double the number of +1/+1 counters on that creature instead. If it''s the third time, you also gain 3 life. Whenever you cast a spell, you gain 1 life if this is the second time this ability has resolved this turn.',
         NULL, NULL),
    (202, 'Lonely Scholar', '{U}',
         'As long as you have one or fewer cards in hand, Lonely Scholar gets +2/+2 and has flying.', 1, 1),
    (203, 'Guarded Smith', '{1}{W}',
         'As long as you control an artifact creature or a Shrine, Guarded Smith has indestructible.', 2, 2),
    (204, 'Quiet Shrine', '{1}', '', NULL, NULL),
    (205, 'Final Ledger', '{U}', 'Draw two cards. Then if your library has no cards in it, you win the game.',
         NULL, NULL),
    (206, 'Shift Gears', '{1}{U}', 'Tap target creature an opponent controls. Untap target permanent you control.',
         NULL, NULL),
    (207, 'Tidal Toggle', '{U}', 'You may tap or untap target creature.', NULL, NULL),
    (208, 'Rune Engraver', '{2}',
         '{1}: Put a flying counter on target creature. {2}: Put a lifelink counter on target creature. {3}: Put a hexproof counter on target creature. {4}: Put an indestructible counter on target creature.',
         NULL, NULL),
    (209, 'Molting Wurm', '{3}{G}',
         'Molting Wurm enters with a hexproof counter and a +1/+1 counter on it. {T}: You may remove a counter from Molting Wurm. When you do, draw a card.',
         3, 3),
    (210, 'Pondering Scout', '{1}{U}',
         'When Pondering Scout enters, you may discard a card. If you do, draw two cards.', 1, 1),
    (211, 'Wide Flare', '{1}{R}',
         'Wide Flare deals 1 damage to each creature and each planeswalker your opponents control.', NULL, NULL),
    (212, 'Brass Sentry', '{2}', '', 1, 1);
INSERT INTO card_types VALUES (200, 'Instant'), (201, 'Artifact'), (202, 'Creature'), (203, 'Creature'),
    (204, 'Enchantment'), (205, 'Sorcery'), (206, 'Instant'), (207, 'Instant'), (208, 'Artifact'), (209, 'Creature'),
    (210, 'Creature'), (211, 'Sorcery'), (212, 'Artifact'), (212, 'Creature');
INSERT INTO card_subtypes VALUES (202, 'Human'), (203, 'Dwarf'), (204, 'Shrine'), (209, 'Wurm'), (210, 'Elf');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_filter,
                                   condition_count) VALUES
    (202, 1, 'adjust_stats', 'self', 'adjust_stats', NULL, 2, 2, 'hand_at_most', NULL, 1),
    (202, 2, 'grant_keyword', 'self', 'grant_keyword', 'flying', NULL, NULL, 'hand_at_most', NULL, 1),
    (203, 1, 'grant_keyword', 'self', 'grant_keyword', 'indestructible', NULL, NULL, 'control',
         'artifact creature|Shrine', NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES
    (201, 1, '{1}', 0), (208, 1, '{1}', 0), (208, 2, '{2}', 0), (208, 3, '{3}', 0), (208, 4, '{4}', 0),
    (209, 1, '', 1);
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (209, 'hexproof', 1), (209, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (210, 1, 'enters', 'self', 'any'), (201, 1, 'cast', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          condition, condition_filter, condition_count, counter_kind, optional) VALUES
    (200, 1, 'cast', 'destroy', 0, 'creature', 1, NULL, 'target_matches', 'mv<=1', 0, NULL, NULL),
    (200, 2, 'cast', 'destroy', 0, 'previous_target', 1, 'mv<=3', 'revolt', NULL, 0, NULL, NULL),
    (201, 1, 'activated', 'put_counters', 1, 'creature', 1, NULL, 'not_nth_resolution', NULL, 2, '+1/+1', NULL),
    (201, 2, 'activated', 'double_counters', 0, 'previous_target', 1, NULL, 'nth_resolution', NULL, 2, '+1/+1', NULL),
    (201, 3, 'activated', 'gain_life', 3, 'you', 1, NULL, 'nth_resolution', NULL, 3, NULL, NULL),
    (201, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, 'nth_resolution', NULL, 2, NULL, NULL),
    (205, 1, 'cast', 'draw', 2, 'you', 1, NULL, NULL, NULL, 0, NULL, NULL),
    (205, 2, 'cast', 'win_game', 0, 'you', 1, NULL, 'library_empty', NULL, 0, NULL, NULL),
    (206, 1, 'cast', 'tap', 0, 'creature', 1, 'opponent_controls', NULL, NULL, 0, NULL, NULL),
    (206, 2, 'cast', 'untap', 0, 'permanent', 1, 'you_control', NULL, NULL, 0, NULL, NULL),
    (207, 1, 'cast', 'tap_or_untap', 0, 'creature', 1, NULL, NULL, NULL, 0, NULL, 1),
    (208, 1, 'activated', 'put_counters', 1, 'creature', 1, NULL, NULL, NULL, 0, 'flying', NULL),
    (208, 1, 'activated', 'put_counters', 1, 'creature', 2, NULL, NULL, NULL, 0, 'lifelink', NULL),
    (208, 1, 'activated', 'put_counters', 1, 'creature', 3, NULL, NULL, NULL, 0, 'hexproof', NULL),
    (208, 1, 'activated', 'put_counters', 1, 'creature', 4, NULL, NULL, NULL, 0, 'indestructible', NULL),
    (209, 1, 'activated', 'remove_counters', 1, 'self', 1, NULL, NULL, NULL, 0, 'any', 1),
    (209, 2, 'activated', 'reflexive_trigger', 2, 'none', 1, NULL, 'if_you_did', NULL, 0, NULL, NULL),
    (209, 1, 'reflexive', 'draw', 1, 'you', 2, NULL, NULL, NULL, 0, NULL, NULL),
    (210, 1, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL, 0, NULL, 1),
    (210, 2, 'triggered', 'draw', 2, 'you', 1, NULL, 'if_you_did', NULL, 0, NULL, NULL),
    (211, 1, 'cast', 'damage', 1, 'each_permanent', 1, 'creature opponent_controls|planeswalker opponent_controls',
         NULL, NULL, 0, NULL, NULL);

INSERT INTO cards (id, name, mana_cost, rules_text)
    VALUES (191, 'Waystone Banishment', '{W}', 'Exile target creature. Its controller may search their library for a basic land card, put it onto the battlefield tapped, then shuffle.');
INSERT INTO card_types VALUES (191, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_supertype,
                          search_destination, search_enters_tapped, optional) VALUES
    (191, 1, 'cast', 'exile', 0, 'creature', NULL, NULL, NULL, NULL, NULL),
    (191, 2, 'cast', 'search_library', 0, 'target_controller', 'Land', 'Basic', 'battlefield', 1, 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (240, 'Chromatic Torrent', '{5}', 'Converge — Chromatic Torrent deals X damage to any target, then you draw X cards and lose X life, where X is the number of colors of mana spent to cast this spell.', NULL, NULL),
    (241, 'Spectral Cleansing', '{X}{W}', 'Converge — Exile target nonland permanent if its mana value is less than or equal to the number of colors of mana spent to cast this spell.', NULL, NULL),
    (242, 'Prism Lattice', '{3}', 'Sunburst
{T}, Remove a charge counter from this artifact: Add {C}{C}.', NULL, NULL),
    (243, 'Chroma Golem', '{4}', 'Sunburst', 0, 0),
    (244, 'Ore Vein', '', 'This land enters with two ore counters on it.
{T}, Remove an ore counter from this land: Add {R}. If there are no ore counters on this land, sacrifice it.', NULL, NULL),
    (245, 'Wayfinder Compass', '{1}', '{1}, {T}: Target creature you control explores. Activate only as a sorcery.', NULL, NULL),
    (246, 'Arena Brute', '{2}{R}', 'When this creature enters, it fights up to one target creature an opponent controls.', 3, 3),
    (247, 'Searing Hold', '{R}', 'Searing Hold deals 2 damage to target creature. If that creature would die this turn, exile it instead.', NULL, NULL),
    (248, 'Pit Grappler', '{3}{R}', '{2}: Pit Grappler fights target creature. If that creature would die this turn, exile it instead.', 4, 4);
INSERT INTO card_types (card_id, type) VALUES
    (240, 'Sorcery'), (241, 'Sorcery'), (242, 'Artifact'), (243, 'Artifact'), (243, 'Creature'), (244, 'Land'),
    (245, 'Artifact'), (246, 'Creature'), (247, 'Instant'), (248, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES
    (243, 'Golem'), (246, 'Ogre'), (248, 'Human'), (248, 'Warrior');
INSERT INTO card_entering_counters (card_id, counter_kind, amount, per_x, per_color_spent) VALUES
    (242, 'charge', NULL, 0, 1),
    (243, '+1/+1', NULL, 0, 1),
    (244, 'ore', 2, 0, 0);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, remove_counter_kind,
                                 remove_counter_count, sacrifice_if_no_counters) VALUES
    (242, 1, 1, '{C}{C}', 'charge', 1, 0),
    (244, 1, 1, '{R}', 'ore', 1, 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sorcery_speed) VALUES
    (245, 1, '{1}', 1, 1),
    (248, 1, '{2}', 0, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (246, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, condition,
                          target_filter, target_optional, exile_if_dies) VALUES
    (240, 1, 'cast', 'damage', 0, 'any', 1, 'colors_spent', NULL, NULL, NULL, NULL),
    (240, 2, 'cast', 'draw', 0, 'you', 1, 'colors_spent', NULL, NULL, NULL, NULL),
    (240, 3, 'cast', 'lose_life', 0, 'you', 1, 'colors_spent', NULL, NULL, NULL, NULL),
    (241, 1, 'cast', 'exile', 0, 'permanent', 1, NULL, 'target_mv_at_most_colors_spent', 'nonland', NULL, NULL),
    (245, 1, 'activated', 'explore', 0, 'creature', 1, NULL, NULL, 'you_control', NULL, NULL),
    (246, 1, 'triggered', 'fight', 0, 'creature', 1, NULL, NULL, 'opponent_controls', 1, NULL),
    (247, 1, 'cast', 'damage', 2, 'creature', 1, NULL, NULL, NULL, NULL, 1),
    (248, 1, 'activated', 'fight', 0, 'creature', 1, NULL, NULL, NULL, NULL, 1);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (300, 'Warband Herald', '{1}{R}', 'Whenever you attack, you may discard a card. If you do, you gain 2 life.', 2, 2),
    (301, 'Watchtower Sentry', '{1}{W}', 'Whenever an opponent attacks, draw a card.', 1, 3),
    (302, 'Toll Bridge', '{2}', 'Whenever one or more creatures an opponent controls attack you and aren''t blocked, you gain 2 life.', NULL, NULL),
    (303, 'Ridgeback Titan', '{4}{R}', 'Menace. This creature can''t be blocked except by three or more creatures.', 4, 4),
    (304, 'Greenshun Stalker', '{2}{B}', 'This creature can''t be blocked by green creatures. Combat damage that would be dealt by creatures you control can''t be prevented.', 3, 2),
    (305, 'Scrap Marshal', '{2}{W}', 'This creature''s power is equal to the number of artifacts you control.', 0, 3),
    (306, 'Veilwalker', '{1}{B}', 'Shadow', 2, 1),
    (307, 'Veil Lurker', '{2}{B}', 'Shadow', 1, 3),
    (308, 'Spiteful Duelist', '{3}{R}', 'Whenever this creature deals combat damage to an opponent, it deals that much damage to target creature that player controls.', 3, 3),
    (309, 'Grim Recruiter', '{1}{B}', 'Whenever you attack, you may sacrifice another creature. If you do, draw a card.', 2, 2),
    (310, 'Hobbling Snare', '{R}', 'Target creature can''t block this turn.', NULL, NULL),
    (311, 'Slipstream Step', '{U}', 'Target creature can''t be blocked this turn.', NULL, NULL),
    (312, 'Rout Horn', '{1}{R}', 'Creatures target player controls can''t block this turn.', NULL, NULL),
    (313, 'Phantom Raider', '{2}{U}', '{U}: This creature can''t be blocked this turn.', 2, 2),
    (314, 'Panic Bell', '{2}{R}', 'Creatures can''t block this turn.', NULL, NULL);
INSERT INTO card_types VALUES (300, 'Creature'), (301, 'Creature'), (302, 'Artifact'), (303, 'Creature'),
    (304, 'Creature'), (305, 'Creature'), (306, 'Creature'), (307, 'Creature'), (308, 'Creature'), (309, 'Creature'),
    (310, 'Instant'), (311, 'Instant'), (312, 'Sorcery'), (313, 'Creature'), (314, 'Sorcery');
INSERT INTO card_keywords VALUES (303, 'menace'), (306, 'shadow'), (307, 'shadow');
INSERT INTO card_static_abilities (card_id, position, effect, affects, filter, amount, object_filter) VALUES
    (303, 1, 'min_blockers', 'self', NULL, 3, NULL),
    (304, 1, 'cant_be_blocked_by', 'self', NULL, 0, 'green'),
    (304, 2, 'combat_damage_unpreventable', NULL, 'creature you_control', 0, NULL),
    (305, 1, 'power_equals_count', 'self', NULL, 0, 'artifact you_control');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (300, 1, 'player_attacks', 'any', 'you'),
    (301, 1, 'player_attacks', 'any', 'opponent'),
    (302, 1, 'attackers_unblocked', 'any', 'opponent'),
    (308, 1, 'deals_combat_damage', 'self', 'opponent'),
    (309, 1, 'player_attacks', 'any', 'you');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (313, 1, '{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition,
                          target_filter, amount_from, choice_filter) VALUES
    (300, 1, 'triggered', 'discard', 1, 'you', 1, 1, NULL, NULL, NULL, NULL),
    (300, 2, 'triggered', 'gain_life', 2, 'you', 1, NULL, 'if_you_did', NULL, NULL, NULL),
    (301, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (302, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (308, 1, 'triggered', 'damage', 0, 'creature', 1, NULL, NULL, 'opponent_controls', 'event_amount', NULL),
    (309, 1, 'triggered', 'sacrifice', 1, 'you', 1, 1, NULL, NULL, NULL, 'another creature'),
    (309, 2, 'triggered', 'draw', 1, 'you', 1, NULL, 'if_you_did', NULL, NULL, NULL),
    (310, 1, 'cast', 'cant_block', 0, 'creature', 1, NULL, NULL, NULL, NULL, NULL),
    (311, 1, 'cast', 'cant_be_blocked', 0, 'creature', 1, NULL, NULL, NULL, NULL, NULL),
    (312, 1, 'cast', 'cant_block', 0, 'player', 1, NULL, NULL, NULL, NULL, NULL),
    (313, 1, 'activated', 'cant_be_blocked', 0, 'self', 1, NULL, NULL, NULL, NULL, NULL),
    (314, 1, 'cast', 'cant_block', 0, 'each_player', 1, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (160, '{R}', 1);
UPDATE card_effects SET amount_kicked = 3 WHERE card_id = 157;
INSERT INTO card_effects (card_id, position, event, action, amount, target, condition)
    VALUES (157, 2, 'cast', 'draw', 1, 'you', 'kicked');


INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (220, 'Bitter Levy', '{1}{B}',
         'As an additional cost to cast this spell, discard a card or pay 3 life. Destroy target creature.'),
    (221, 'Marrow Toll', '{B}',
         'As an additional cost to cast this spell, sacrifice a creature or exile two cards from your graveyard. Draw a card.'),
    (222, 'Reckless Offering', '{R}',
         'As an additional cost to cast this spell, discard two cards. Reckless Offering deals 4 damage to any target.'),
    (223, 'Dust Offering', '{U}',
         'As an additional cost to cast this spell, exile two cards from your graveyard and pay 2 life. Draw two cards.'),
    (224, 'Quarry Collapse', '{3}{R}',
         'If it''s your turn, you may sacrifice a Mountain rather than pay this spell''s mana cost. Quarry Collapse deals 3 damage to target creature.'),
    (225, 'Tomb Scour', '{5}{U}', 'Delve. Draw three cards.'),
    (226, 'Echoing Jolt', '{R}',
         'Buyback {3} (You may pay an additional {3} as you cast this spell. If you do, put this card into your hand as it resolves.) Echoing Jolt deals 1 damage to any target.'),
    (227, 'Shuffle Thoughts', '{U}',
         'Draw two cards, then put two cards from your hand on top of your library in any order.'),
    (228, 'Grave Sift', '{1}{G}',
         'Look at the top three cards of your library. You may put a creature card from among them into your hand. Put the rest into your graveyard.'),
    (229, 'Land Survey', '{U}',
         'Look at the top X cards of your library, where X is the number of lands you control. Put one of them into your hand and the rest on the bottom of your library in a random order.'),
    (230, 'Twin Tutor', '{1}{G}',
         'Search your library for up to two creature cards, reveal them, put them into your hand, then shuffle.'),
    (231, 'Twin Planting', '{2}{G}',
         'Search your library for up to two basic land cards, put them onto the battlefield tapped, then shuffle.'),
    (232, 'Stash Away', '{U}', 'Put a card from your hand on top of your library. You gain 2 life.'),
    (233, 'Ashen Recall', '{3}{B}', 'Delve. Draw a card. Flashback {2}{B}');
INSERT INTO card_types VALUES (220, 'Instant'), (221, 'Sorcery'), (222, 'Instant'), (223, 'Instant'),
    (224, 'Instant'), (225, 'Sorcery'), (226, 'Instant'), (227, 'Instant'), (228, 'Sorcery'), (229, 'Instant'),
    (230, 'Sorcery'), (231, 'Sorcery'), (232, 'Instant'), (233, 'Sorcery');
INSERT INTO card_additional_costs (card_id, position, kind, filter, amount, choice) VALUES
    (220, 1, 'discard', NULL, 1, 1),
    (220, 2, 'life', NULL, 3, 1),
    (221, 1, 'sacrifice', 'creature', 1, 1),
    (221, 2, 'exile_graveyard', NULL, 2, 1),
    (222, 1, 'discard', NULL, 2, 0),
    (223, 1, 'exile_graveyard', NULL, 2, 0),
    (223, 2, 'life', NULL, 2, 0);
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, condition, sacrifice, sacrifice_filter) VALUES
    (224, 1, 'alternative', '', 'your_turn', 1, 'Mountain'),
    (225, 1, 'delve', '', NULL, 0, NULL),
    (226, 1, 'buyback', '{3}', NULL, 0, NULL),
    (233, 1, 'delve', '', NULL, 0, NULL);
INSERT INTO card_graveyard_casting (card_id, mana_cost) VALUES (233, '{2}{B}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_optional,
                          look_rest, amount_from, count_filter, search_type, search_supertype, search_destination,
                          search_enters_tapped) VALUES
    (220, 1, 'cast', 'destroy', 0, 'creature', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (221, 1, 'cast', 'draw', 1, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (222, 1, 'cast', 'damage', 4, 'any', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (223, 1, 'cast', 'draw', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (224, 1, 'cast', 'damage', 3, 'creature', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (225, 1, 'cast', 'draw', 3, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (226, 1, 'cast', 'damage', 1, 'any', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (227, 1, 'cast', 'draw', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (227, 2, 'cast', 'hand_to_library_top', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (228, 1, 'cast', 'look_take', 3, 'you', 1, 'creature', 1, 'graveyard', NULL, NULL, NULL, NULL, NULL, NULL),
    (229, 1, 'cast', 'look_take', 0, 'you', 1, NULL, NULL, 'bottom_random', 'count', 'land', NULL, NULL, NULL, NULL),
    (230, 1, 'cast', 'search_library', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, 'Creature', NULL, NULL, NULL),
    (231, 1, 'cast', 'search_library', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, 'Land', 'Basic', 'battlefield', 1),
    (232, 1, 'cast', 'hand_to_library_top', 1, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (232, 2, 'cast', 'gain_life', 2, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (233, 1, 'cast', 'draw', 1, 'you', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (260, 'Rootbound Kiln', '{2}', 'You may play lands from your graveyard.', NULL, NULL),
    (261, 'Hushing Sigil', '{1}{U}', 'Each opponent can''t draw more than one card each turn.', NULL, NULL),
    (262, 'Quiet Carrel', '{2}', 'Each player can''t draw more than two cards each turn.', NULL, NULL),
    (263, 'Hourglass Warden', '{1}{W}', 'Each opponent can cast spells only any time they could cast a sorcery.', 2, 2),
    (264, 'Quickened Study', '{U}',
         'Until your next turn, you may cast sorcery spells as though they had flash.', NULL, NULL),
    (265, 'Watchful Hermit', '{G}',
         'Whenever you become the target of a spell or ability an opponent controls, you gain 1 life.', 1, 3),
    (266, 'Twin Summons', '{1}{R}', 'Target player loses 1 life. Target player loses 1 life.', NULL, NULL);
INSERT INTO card_types VALUES (260, 'Artifact'), (261, 'Enchantment'), (262, 'Artifact'), (263, 'Creature'),
    (264, 'Instant'), (265, 'Creature'), (266, 'Instant');
INSERT INTO card_static_abilities (card_id, position, effect, amount, player) VALUES
    (260, 1, 'play_lands_from_graveyard', 0, NULL),
    (261, 1, 'draw_limit', 1, 'opponent'),
    (262, 1, 'draw_limit', 2, 'each'),
    (263, 1, 'sorcery_speed_casting', 0, 'opponent');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (265, 1, 'you_become_target', 'any', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, until_your_next_turn) VALUES
    (264, 1, 'cast', 'sorceries_as_flash', 0, 'you', 1, 1),
    (265, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL),
    (266, 1, 'cast', 'lose_life', 1, 'player', 1, NULL),
    (266, 2, 'cast', 'lose_life', 1, 'player', 1, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces) VALUES
    (280, 'Mirefield Shrine', '', 'Each land is a Swamp in addition to its other land types.', NULL, NULL, NULL),
    (281, 'Drifting Bastion', '',
         '{T}: Add {C}. {2}: Until end of turn, this land becomes a 2/2 blue Elemental creature that can''t be blocked. It''s still a land.',
         NULL, NULL, '{C}'),
    (282, 'Ascendant Squire', '{W}',
         '{W}: This creature becomes a Kithkin Knight with base power and toughness 2/2. {2}{W}: If this creature is a Knight, it becomes a Kithkin Knight Paragon with base power and toughness 4/4 and protection from each of your opponents.',
         1, 1, NULL),
    (283, 'Binding Warden', '{1}{U}',
         'When this creature enters, target creature an opponent controls loses all abilities for as long as this creature remains on the battlefield.',
         2, 2, NULL),
    (284, 'Grave Summons', '{2}{B}',
         'Put target creature card from a graveyard onto the battlefield under your control. It''s a Zombie in addition to its other types.',
         NULL, NULL, NULL),
    (285, 'Bog Hex', '{B}', 'Destroy target Swamp.', NULL, NULL, NULL),
    (286, 'Mire Well', '', '{T}: Add {B}. Activate only if you control a Swamp.', NULL, NULL, NULL),
    (287, 'Fenward Idol', '{2}', 'Each Swamp is a Forest in addition to its other land types.', NULL, NULL, NULL);
INSERT INTO card_types VALUES (280, 'Land'), (281, 'Land'), (282, 'Creature'), (283, 'Creature'), (284, 'Sorcery'),
    (285, 'Instant'), (286, 'Land'), (287, 'Artifact');
INSERT INTO card_subtypes VALUES (282, 'Kithkin'), (283, 'Human'), (283, 'Wizard');
INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument) VALUES
    (280, 1, 'add_subtype', 'land', 'add_subtype', 'Swamp'),
    (287, 1, 'add_subtype', 'Swamp', 'add_subtype', 'Forest');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument)
    VALUES (286, 1, '{B}', 'control_subtype', 'Swamp');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES
    (281, 1, '{2}'), (282, 1, '{W}'), (282, 2, '{2}{W}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (283, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness,
                          duration, condition, condition_filter, then_subtype) VALUES
    (281, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'add_type', 'Creature', NULL, NULL, NULL, NULL, NULL, NULL),
    (281, 2, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'add_subtype', 'Elemental', NULL, NULL, NULL, NULL, NULL, NULL),
    (281, 3, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_colors', 'U', NULL, NULL, NULL, NULL, NULL, NULL),
    (281, 4, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_stats', NULL, 2, 2, NULL, NULL, NULL, NULL),
    (281, 5, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'grant_keyword', 'unblockable', NULL, NULL, NULL, NULL, NULL, NULL),
    (282, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_subtypes', 'Kithkin Knight', NULL, NULL, 'indefinite', NULL, NULL, NULL),
    (282, 2, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_stats', NULL, 2, 2, 'indefinite', NULL, NULL, NULL),
    (282, 3, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'set_subtypes', 'Kithkin Knight Paragon', NULL, NULL, 'indefinite', 'source_matches', 'Knight', NULL),
    (282, 4, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'set_stats', NULL, 4, 4, 'indefinite', 'source_matches', 'Knight', NULL),
    (282, 5, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'grant_protection', 'opponents', NULL, NULL, 'indefinite', 'source_matches', 'Knight', NULL),
    (283, 1, 'triggered', 'apply_continuous', 0, 'creature', 1, 'opponent_controls', 'remove_abilities', NULL, NULL, NULL, 'while_source', NULL, NULL, NULL),
    (284, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'graveyard_creature', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'Zombie'),
    (285, 1, 'cast', 'destroy', 0, 'permanent', 1, 'Swamp', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (288, 'Hushing Adept', '{1}{U}',
         'Flash. When this creature enters, counter up to one target activated or triggered ability. If an ability of an artifact or creature is countered this way, that permanent loses all abilities for as long as this creature remains on the battlefield.',
         1, 2),
    (289, 'Quell the Rite', '{U}', 'Counter target activated or triggered ability.', NULL, NULL);
INSERT INTO card_types VALUES (288, 'Creature'), (289, 'Instant');
INSERT INTO card_subtypes VALUES (288, 'Merfolk');
INSERT INTO card_keywords VALUES (288, 'flash');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (288, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, continuous_operation, duration) VALUES
    (288, 1, 'triggered', 'counter', 0, 'ability', 1, NULL, 1, NULL, NULL),
    (288, 2, 'triggered', 'apply_continuous', 0, 'countered_source', 1, 'artifact|creature', NULL, 'remove_abilities',
         'while_source'),
    (289, 1, 'cast', 'counter', 0, 'ability', 1, NULL, NULL, NULL, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (320, 'Gutter Prowler', '{R}',
         'Whenever this creature deals combat damage to a player, exile the top card of that player''s library. Until end of turn, you may cast that card. Dash {1}{R}',
         1, 1),
    (321, 'Ashfall Seer', '{1}{R}',
         'Whenever this creature attacks, exile the top two cards of your library. You may play them this turn. Whenever one or more cards are put into exile from your library and/or your graveyard, put a +1/+1 counter on this creature.',
         1, 3),
    (322, 'Lingering Glimpse', '{1}{U}',
         'Exile the top card of your library. Until the end of your next turn, you may play that card.', NULL, NULL),
    (323, 'Covetous Binder', '{2}{W}',
         'When this creature enters, look at target opponent''s hand. You may exile a nonland card from it. For as long as that card remains exiled, its owner may play it. A spell cast this way costs {2} more to cast.',
         2, 1),
    (324, 'Unbound Archive', '{3}',
         '{2}, {T}: Exile the top card of your library. Until end of turn, you may play that card without paying its mana cost.',
         NULL, NULL),
    (325, 'Cinder Recall', '{1}{R}',
         'Exile target instant or sorcery card from your graveyard. Until the end of your next turn, you may cast that card.',
         NULL, NULL);
INSERT INTO card_types VALUES (320, 'Creature'), (321, 'Creature'), (322, 'Sorcery'), (323, 'Creature'),
    (324, 'Artifact'), (325, 'Instant');
INSERT INTO card_subtypes VALUES (320, 'Rogue'), (321, 'Shaman'), (323, 'Cleric');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (320, 1, 'dash', '{1}{R}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (324, 1, '{2}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, from_zone, once_per_batch) VALUES
    (320, 1, 'deals_combat_damage', 'self', 'any', NULL, 0),
    (321, 1, 'attacks', 'self', 'any', NULL, 0),
    (321, 2, 'put_into_exile', 'any', 'you', 'library|graveyard', 1),
    (323, 1, 'enters', 'self', 'any', NULL, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, optional,
                          look_filter, counter_kind, then_play, then_play_until, then_play_free,
                          then_play_cost_increase, then_play_by_owner) VALUES
    (320, 1, 'triggered', 'exile_library_top', 1, 'opponent', 1, NULL, NULL, NULL, NULL, 'cast', NULL, NULL, NULL, NULL),
    (321, 1, 'triggered', 'exile_library_top', 2, 'you', 1, NULL, NULL, NULL, NULL, 'play', NULL, NULL, NULL, NULL),
    (321, 1, 'triggered', 'put_counters', 1, 'self', 2, NULL, NULL, NULL, '+1/+1', NULL, NULL, NULL, NULL, NULL),
    (322, 1, 'cast', 'exile_library_top', 1, 'you', 1, NULL, NULL, NULL, NULL, 'play', 'end_of_your_next_turn', NULL, NULL, NULL),
    (323, 1, 'triggered', 'look_hand', 0, 'target_opponent', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (323, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 1, NULL, 1, 'nonland', NULL, 'play', 'while_exiled', NULL, 2, 1),
    (324, 1, 'activated', 'exile_library_top', 1, 'you', 1, NULL, NULL, NULL, NULL, 'play', NULL, 1, NULL, NULL),
    (325, 1, 'cast', 'exile_graveyard_card', 0, 'own_graveyard_card', 1, 'instant|sorcery', NULL, NULL, NULL, 'cast', 'end_of_your_next_turn', NULL, NULL, NULL);


INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (326, 'Cinder Gambler', '{1}{R}',
         'When this creature enters, discard up to two cards, then draw that many cards. Whenever this creature attacks, if there are four or more cards in your graveyard, exile a card at random from your graveyard. You may play that card this turn.',
         2, 2);
INSERT INTO card_types VALUES (326, 'Creature');
INSERT INTO card_subtypes VALUES (326, 'Warrior');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_graveyard_count) VALUES
    (326, 1, 'enters', 'self', 0), (326, 2, 'attacks', 'self', 4);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, amount_from,
                          condition, condition_count, then_play) VALUES
    (326, 1, 'triggered', 'discard_chosen', 2, 'you', 1, 1, NULL, NULL, 0, NULL),
    (326, 2, 'triggered', 'draw', 0, 'you', 1, NULL, 'discarded', NULL, 0, NULL),
    (326, 1, 'triggered', 'exile_graveyard_random', 1, 'you', 2, NULL, NULL, 'graveyard_at_least', 4, 'play');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (340, 'Spark Fan', '{1}{R}', 'Spark Fan deals 3 damage divided as you choose among any number of target creatures.', NULL, NULL),
    (341, 'Ember Spray', '{X}{R}', 'Ember Spray deals X damage divided as you choose among any number of targets.', NULL, NULL),
    (342, 'Shard Hurler', '{2}{R}', 'When this creature enters, it deals 2 damage divided as you choose among any number of target creatures and/or planeswalkers.', 2, 2),
    (343, 'Echo Jolt', '{R}', 'Echo Jolt deals 1 damage to any target. Then that player or that permanent''s controller may copy this spell and may choose a new target for that copy.', NULL, NULL),
    (344, 'Toll Echo', '{B}', 'Target player loses 1 life. That player may pay {1}. If they do, they may copy this spell and may choose a new target for that copy.', NULL, NULL),
    (345, 'Storm Pellet', '{R}', 'Storm Pellet deals 1 damage to any target. Storm', NULL, NULL),
    (346, 'Twin Spark', '{R}', 'Replicate {1}. Twin Spark deals 2 damage divided as you choose among any number of target creatures.', NULL, NULL),
    (347, 'Mirror Lesson', '{2}{U}', 'Draw a card. You may copy this spell.', NULL, NULL),
    (348, 'Copy Watcher', '{G}', 'Whenever you cast or copy an instant or sorcery spell, you gain 1 life.', 1, 1),
    (349, 'Cast Watcher', '{G}', 'Whenever you cast an instant or sorcery spell, you gain 1 life.', 1, 1);
INSERT INTO card_types VALUES (340, 'Instant'), (341, 'Sorcery'), (342, 'Creature'), (343, 'Instant'),
    (344, 'Sorcery'), (345, 'Instant'), (346, 'Instant'), (347, 'Sorcery'), (348, 'Creature'), (349, 'Creature');
INSERT INTO card_subtypes VALUES (342, 'Elemental'), (348, 'Elf'), (349, 'Elf');
INSERT INTO card_keywords VALUES (345, 'storm');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (346, 1, 'replicate', '{1}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, or_copy) VALUES
    (348, 1, 'cast', 'any', 'you', 'instant|sorcery', 1),
    (349, 1, 'cast', 'any', 'you', 'instant|sorcery', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_x, divided,
                          optional, unless_pays, ability_index) VALUES
    (340, 1, 'cast', 'damage', 3, 'creature', NULL, NULL, 1, NULL, NULL, 1),
    (341, 1, 'cast', 'damage', 0, 'any', NULL, 1, 1, NULL, NULL, 1),
    (342, 1, 'enters', 'damage', 2, 'permanent', 'creature|planeswalker', NULL, 1, NULL, NULL, 1),
    (343, 1, 'cast', 'damage', 1, 'any', NULL, NULL, NULL, NULL, NULL, 1),
    (343, 2, 'cast', 'copy_spell', 1, 'target_controller', NULL, NULL, NULL, 1, NULL, 1),
    (344, 1, 'cast', 'lose_life', 1, 'player', NULL, NULL, NULL, NULL, NULL, 1),
    (344, 2, 'cast', 'copy_spell', 1, 'target_controller', NULL, NULL, NULL, 1, '{1}', 1),
    (345, 1, 'cast', 'damage', 1, 'any', NULL, NULL, NULL, NULL, NULL, 1),
    (346, 1, 'cast', 'damage', 2, 'creature', NULL, NULL, 1, NULL, NULL, 1),
    (347, 1, 'cast', 'draw', 1, 'you', NULL, NULL, NULL, NULL, NULL, 1),
    (347, 2, 'cast', 'copy_spell', 1, 'you', NULL, NULL, NULL, 1, NULL, 1),
    (348, 1, 'triggered', 'gain_life', 1, 'you', NULL, NULL, NULL, NULL, NULL, 1),
    (349, 1, 'triggered', 'gain_life', 1, 'you', NULL, NULL, NULL, NULL, NULL, 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, loyalty) VALUES
    (420, 'Drill Marshal', '{1}{W}', 'Whenever you cast your second spell each turn, choose one — • Create a 1/1 white Squire creature token. • You gain 3 life.', 2, 2, NULL),
    (421, 'Hooked Glaive', '{1}', 'Equipped creature gets +2/+0. Whenever you cast your second spell each turn, create a 1/1 white Squire creature token. You may attach this Equipment to it. Equip {2}', NULL, NULL, NULL),
    (422, 'Tally Giant', '{3}{R}', 'Whenever you cast a noncreature spell, this creature deals damage equal to that spell''s mana value to any target.', 3, 3, NULL),
    (423, 'Tithe Collector', '{1}{B}', 'Whenever you gain life, target opponent loses that much life.', 1, 1, NULL),
    (424, 'Wild Archivist', '{2}{R}', '+1: Exile the top card of your library. You may cast that card. If you don''t, Wild Archivist deals 2 damage to each opponent. 0: Gain control of target artifact. −1: You get an emblem with "Instant and sorcery cards in your graveyard have retrace." −2: You get an emblem with "Whenever you cast a spell that targets one or more permanents, gain control of those permanents."', NULL, NULL, 4),
    (425, 'Tide Reader', '{1}{U}', '+1: Look at the top card of target player''s library. You may put that card on the bottom of that player''s library. 0: Separate all permanents target player controls into two piles. That player sacrifices all permanents in the pile of their choice. −1: Exile all cards from target player''s library, then that player shuffles their hand into their library.', NULL, NULL, 3),
    (426, 'Token Foundry', '{2}', 'If one or more tokens would be created under your control, twice that many of those tokens are created instead. {T}: Create a 1/1 white Squire creature token.', NULL, NULL, NULL),
    (427, 'Sky Echo', '{1}{W}', 'Flying. When you cast this spell, if you''ve cast another spell this turn, copy this spell.', 1, 1, NULL),
    (428, 'Apprentice Path', '{U}', 'When this Class enters, you gain 1 life. {1}: Level 2. When this Class becomes level 2, draw a card. {2}: Level 3. Whenever you cast a spell, you gain 2 life.', NULL, NULL, NULL);
INSERT INTO card_types VALUES (420, 'Creature'), (421, 'Artifact'), (422, 'Creature'), (423, 'Creature'),
    (424, 'Planeswalker'), (425, 'Planeswalker'), (426, 'Artifact'), (427, 'Creature'), (428, 'Enchantment');
INSERT INTO card_subtypes VALUES (420, 'Soldier'), (421, 'Equipment'), (422, 'Giant'), (423, 'Cleric'),
    (427, 'Bird'), (428, 'Class');
INSERT INTO card_keywords VALUES (427, 'flying');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (420, 'triggered', 1, 1, 1);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness) VALUES
    (421, 1, 'adjust_stats', 'attached', 'adjust_stats', 2, 0),
    (426, 1, 'double_tokens', NULL, NULL, NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sorcery_speed, loyalty, level_up) VALUES
    (421, 1, '{2}', 0, 1, NULL, 0),
    (424, 1, '', 0, 0, 1, 0), (424, 2, '', 0, 0, 0, 0), (424, 3, '', 0, 0, -1, 0), (424, 4, '', 0, 0, -2, 0),
    (425, 1, '', 0, 0, 1, 0), (425, 2, '', 0, 0, 0, 0), (425, 3, '', 0, 0, -1, 0),
    (426, 1, '', 1, 0, NULL, 0),
    (428, 2, '{1}', 0, 1, NULL, 2), (428, 3, '{2}', 0, 1, NULL, 3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, nth_this_turn, min_nth_this_turn,
                           granted, targets_permanent, class_level) VALUES
    (420, 1, 'cast', 'any', 'you', NULL, 2, 0, 0, 0, 0),
    (421, 2, 'cast', 'any', 'you', NULL, 2, 0, 0, 0, 0),
    (422, 1, 'cast', 'any', 'you', 'noncreature', 0, 0, 0, 0, 0),
    (423, 1, 'gains_life', 'any', 'you', NULL, 0, 0, 0, 0, 0),
    (424, 5, 'cast', 'any', 'you', NULL, 0, 0, 1, 1, 0),
    (427, 1, 'cast', 'self', 'you', NULL, 0, 2, 0, 0, 0),
    (428, 1, 'enters', 'self', 'any', NULL, 0, 0, 0, 0, 0),
    (428, 4, 'becomes_level', 'self', 'any', NULL, 0, 0, 0, 0, 2),
    (428, 5, 'cast', 'any', 'you', NULL, 0, 0, 0, 0, 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id, mode, optional, condition, amount_from) VALUES
    (420, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, 109, 1, NULL, NULL, NULL),
    (420, 2, 'triggered', 'gain_life', 3, 'you', 1, NULL, NULL, 2, NULL, NULL, NULL),
    (421, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL, NULL, NULL, NULL, NULL),
    (421, 1, 'triggered', 'create_token', 1, 'you', 2, NULL, 109, NULL, NULL, NULL, NULL),
    (421, 2, 'triggered', 'attach', 0, 'created_token', 2, NULL, NULL, NULL, 1, NULL, NULL),
    (422, 1, 'triggered', 'damage', 0, 'any', 1, NULL, NULL, NULL, NULL, NULL, 'event_amount'),
    (423, 1, 'triggered', 'lose_life', 0, 'target_opponent', 1, NULL, NULL, NULL, NULL, NULL, 'event_amount'),
    (424, 1, 'activated', 'exile_library_top', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (424, 2, 'activated', 'cast_exiled', 0, 'you', 1, NULL, NULL, NULL, 1, NULL, NULL),
    (424, 3, 'activated', 'damage', 2, 'each_opponent', 1, NULL, NULL, NULL, NULL, 'if_you_didnt', NULL),
    (424, 1, 'activated', 'change_control', 0, 'permanent', 2, 'artifact', NULL, NULL, NULL, NULL, NULL),
    (424, 1, 'activated', 'graveyard_retrace', 0, 'you', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (424, 1, 'activated', 'create_emblem', 5, 'you', 4, NULL, NULL, NULL, NULL, NULL, NULL),
    (424, 1, 'triggered', 'change_control', 0, 'event_targets', 5, NULL, NULL, NULL, NULL, NULL, NULL),
    (425, 1, 'activated', 'look_library_top', 0, 'player', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (425, 2, 'activated', 'top_to_bottom', 0, 'target_controller', 1, NULL, NULL, NULL, 1, NULL, NULL),
    (425, 1, 'activated', 'separate_piles', 0, 'player', 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (425, 1, 'activated', 'exile_library', 0, 'player', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (425, 2, 'activated', 'shuffle_hand_into_library', 0, 'target_controller', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (426, 1, 'activated', 'create_token', 1, 'you', 1, NULL, 109, NULL, NULL, NULL, NULL),
    (427, 1, 'triggered', 'copy_spell', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'activated', 'gain_level', 2, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'activated', 'gain_level', 3, 'none', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'triggered', 'draw', 1, 'you', 4, NULL, NULL, NULL, NULL, NULL, NULL),
    (428, 1, 'triggered', 'gain_life', 2, 'you', 5, NULL, NULL, NULL, NULL, NULL, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (380, 'Gambler''s Idol', '{1}',
         'At the beginning of your upkeep, flip a coin. If you lose the flip, this artifact deals 2 damage to you. If you win the flip, you gain 1 life. {T}: Add {C}{C}.',
         NULL, NULL),
    (381, 'Sleeping Dynamo', '{1}',
         'This artifact doesn''t untap during your untap step. At the beginning of your upkeep, you may pay {2}. If you do, untap this artifact. At the beginning of your draw step, if this artifact is tapped, it deals 1 damage to you. {T}: Add {C}{C}.',
         NULL, NULL),
    (382, 'Crumbling Outpost', '', 'When you play another land, sacrifice this land. {T}: Add {C}{C}.', NULL, NULL),
    (383, 'Warding Band', '{2}',
         'When this artifact enters, you gain protection from everything until your next turn. At the beginning of your upkeep, you lose 1 life for each dread counter on this artifact. {T}: Put a dread counter on this artifact, then draw a card for each dread counter on it.',
         NULL, NULL),
    (384, 'Prism Battery', '{2}',
         '{T}: Put a charge counter on this artifact. At the beginning of your first main phase, remove all charge counters from this artifact. Add one mana of any color for each charge counter removed this way.',
         NULL, NULL),
    (385, 'Twinned Relic', '{3}',
         'When this artifact enters, choose one - Draw two cards; or target creature gets -3/-3 until end of turn. {T}: Add {C}{C}. This mana can''t be spent to cast nonartifact spells.',
         NULL, NULL),
    (386, 'Duelist''s Charm', '{2}',
         'Whenever equipped creature deals combat damage, put a charge counter on this Equipment. Remove a charge counter from this Equipment: Equipped creature gets +1/+1 until end of turn. Equip {1}',
         NULL, NULL),
    (387, 'Cinder Savant', '{U}{R}',
         '{0}: Add X mana in any combination of {U} and/or {R}, where X is this creature''s power. Activate only during your turn and only once each turn.',
         2, 3),
    (388, 'Trailblazer', '{1}{G}',
         'Exhaust - {G}, {T}: Add three mana of any one color. Exhaust - {1}: Draw a card.', 2, 2),
    (389, 'Echo Lodestone', '{0}',
         'Imprint - When this artifact enters, you may exile a nonartifact, nonland card from your hand. {T}: Add one mana of any of the exiled card''s colors.',
         NULL, NULL),
    (390, 'Flint Opal', '{0}',
         'If this artifact would enter, you may discard a land card instead. If you do, put this artifact onto the battlefield. If you don''t, put it into its owner''s graveyard. {T}: Add one mana of any color.',
         NULL, NULL),
    (391, 'Tide Lantern', '{1}', '{X}, {T}: Untap X target lands.', NULL, NULL),
    (392, 'Brass Cog', '{1}', '{X}, {T}: You gain X life.', NULL, NULL),
    (393, 'Spark Cell', '{1}',
         '{T}: Put a charge counter on this artifact. At the beginning of your upkeep, remove all charge counters from this artifact. Add {R} for each charge counter removed this way.',
         NULL, NULL);
INSERT INTO card_types VALUES (380, 'Artifact'), (381, 'Artifact'), (382, 'Land'), (383, 'Artifact'), (384, 'Artifact'),
    (385, 'Artifact'), (386, 'Artifact'), (387, 'Creature'), (388, 'Creature'), (389, 'Artifact'), (390, 'Artifact'),
    (391, 'Artifact'), (392, 'Artifact'), (393, 'Artifact');
INSERT INTO card_subtypes VALUES (386, 'Equipment'), (387, 'Wizard'), (388, 'Scout');
UPDATE cards SET produces = '{C}{C}' WHERE id IN (380, 381, 382);
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (381, 1, 'doesnt_untap', 'self');
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (390, 1, 'discard_land_or_graveyard', 0);
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, tap_source, produces, condition, spend_restriction,
                                 variable, exhaust, once_per_turn) VALUES
    (385, 1, '', 1, '{C}{C}', NULL, 'not_nonartifact_spells', NULL, 0, 0),
    (387, 1, '{0}', 0, '{U}|{R}', 'your_turn', 'none', 'source_power', 0, 1),
    (388, 1, '{G}', 1, '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}', NULL, 'none', NULL, 1, 0),
    (389, 1, '', 1, '{W}|{U}|{B}|{R}|{G}', NULL, 'none', 'imprinted_colors', 0, 0),
    (390, 1, '', 1, '{W}|{U}|{B}|{R}|{G}', NULL, 'none', NULL, 0, 0);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sorcery_speed, remove_counter_kind,
                                      remove_counter_count, exhaust) VALUES
    (383, 3, '', 1, 0, NULL, 0, 0),
    (384, 1, '', 1, 0, NULL, 0, 0),
    (386, 2, '', 0, 0, 'charge', 1, 0),
    (386, 3, '{1}', 0, 1, NULL, 0, 0),
    (388, 2, '{1}', 0, 0, NULL, 0, 1),
    (391, 1, '{X}', 1, 0, NULL, 0, 0),
    (392, 1, '{X}', 1, 0, NULL, 0, 0),
    (393, 1, '', 1, 0, NULL, 0, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, from_zone, if_source_matches) VALUES
    (380, 1, 'step_begins', 'any', 'you', 'upkeep', NULL, NULL),
    (381, 1, 'step_begins', 'any', 'you', 'upkeep', NULL, NULL),
    (381, 2, 'step_begins', 'any', 'you', 'draw', NULL, 'tapped'),
    (382, 1, 'plays_land', 'another', 'you', NULL, NULL, NULL),
    (383, 1, 'enters', 'self', 'any', NULL, NULL, NULL),
    (383, 2, 'step_begins', 'any', 'you', 'upkeep', NULL, NULL),
    (384, 2, 'step_begins', 'any', 'you', 'main1', NULL, NULL),
    (385, 2, 'enters', 'self', 'any', NULL, NULL, NULL),
    (386, 1, 'deals_any_combat_damage', 'attached', 'any', NULL, NULL, NULL),
    (389, 2, 'enters', 'self', 'any', NULL, NULL, NULL),
    (393, 2, 'step_begins', 'any', 'you', 'upkeep', NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition, condition_filter,
                          mana, counter_kind, amount_from, until_your_next_turn, amount_x, targets_x, target_filter) VALUES
    (380, 1, 'triggered', 'flip_coin', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (380, 2, 'triggered', 'damage', 2, 'you', 1, 'lost_flip', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (380, 3, 'triggered', 'gain_life', 1, 'you', 1, 'won_flip', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (381, 1, 'triggered', 'pay_mana', 0, 'you', 1, NULL, NULL, '{2}', NULL, NULL, NULL, NULL, NULL, NULL),
    (381, 2, 'triggered', 'untap_source', 0, 'none', 1, 'if_you_did', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (381, 1, 'triggered', 'damage', 1, 'you', 2, 'source_matches', 'tapped', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (382, 1, 'triggered', 'sacrifice_source', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (383, 1, 'triggered', 'player_protection', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL, NULL),
    (383, 1, 'triggered', 'lose_life', 0, 'you', 2, NULL, NULL, NULL, 'dread', 'source_counters', NULL, NULL, NULL, NULL),
    (383, 1, 'activated', 'put_counters', 1, 'self', 3, NULL, NULL, NULL, 'dread', NULL, NULL, NULL, NULL, NULL),
    (383, 2, 'activated', 'draw', 0, 'you', 3, NULL, NULL, NULL, 'dread', 'source_counters', NULL, NULL, NULL, NULL),
    (384, 1, 'activated', 'put_counters', 1, 'self', 1, NULL, NULL, NULL, 'charge', NULL, NULL, NULL, NULL, NULL),
    (384, 1, 'triggered', 'remove_counters_for_mana', 0, 'self', 2, NULL, NULL, '{W}|{U}|{B}|{R}|{G}', 'charge', NULL, NULL, NULL, NULL, NULL),
    (385, 2, 'triggered', 'draw', 2, 'you', 2, 'no_target_chosen', NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (386, 1, 'triggered', 'put_counters', 1, 'self', 1, NULL, NULL, NULL, 'charge', NULL, NULL, NULL, NULL, NULL),
    (386, 1, 'activated', 'attach', 0, 'creature', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'you_control'),
    (388, 1, 'activated', 'draw', 1, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (391, 1, 'activated', 'untap', 0, 'permanent', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 1, 'land'),
    (392, 1, 'activated', 'gain_life', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, 1, NULL, NULL),
    (393, 1, 'activated', 'put_counters', 1, 'self', 1, NULL, NULL, NULL, 'charge', NULL, NULL, NULL, NULL, NULL),
    (393, 1, 'triggered', 'remove_counters_for_mana', 0, 'self', 2, NULL, NULL, '{R}', 'charge', NULL, NULL, NULL, NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_power, continuous_toughness, target_optional) VALUES
    (385, 1, 'triggered', 'apply_continuous', 0, 'creature', 2, 'adjust_stats', -3, -3, 1),
    (386, 1, 'activated', 'apply_continuous', 0, 'attached', 2, 'adjust_stats', 1, 1, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, look_filter, link)
    VALUES (389, 1, 'triggered', 'exile_chosen', 1, 'you', 2, 1, 'nonartifact nonland', 'exiled_with_source');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (360, 'Crown Bearer', '{1}{W}', 'When this creature enters, you become the monarch.', 2, 2),
    (361, 'Throne Guard', '{2}{R}', 'Whenever an opponent attacks you while you''re the monarch, this creature deals damage to that player equal to the number of cards in their hand.', 3, 3),
    (362, 'Court Jailer', '{2}{W}', 'When this creature enters, exile target creature an opponent controls until an opponent becomes the monarch.', 2, 2),
    (363, 'Royal Herald', '{1}{G}', 'Whenever this creature attacks, if you''re the monarch, you gain 2 life.', 2, 2),
    (364, 'Arena Mentor', '{1}{G}', 'At the beginning of combat on your turn, put a +1/+1 counter on target creature. Whenever that creature attacks the monarch this turn, it gains trample until end of turn.', 2, 2),
    (365, 'Rallying Cry', '{R}', 'Whenever one or more creatures you control deal combat damage to one or more players this turn, you gain 3 life.', NULL, NULL),
    (366, 'Vault Warden', '{1}{W}', 'When this creature enters, exile up to one target nonland permanent an opponent controls. When this creature leaves the battlefield, the exiled card''s owner creates an X/X blue Phantom creature token, where X is the mana value of the exiled card.', 2, 2),
    (367, 'Phantom', '', '', 0, 0),
    (368, 'Flicker Adept', '{1}{U}', 'When this creature enters, exile up to one other target permanent, then return that card to the battlefield under its owner''s control.', 1, 1),
    (369, 'Dusk Shepherd', '{1}{W}', 'Whenever this creature attacks, exile up to one other target nonland permanent. At the beginning of the next end step, return that card to the battlefield under its owner''s control. If it entered under your control, put a +1/+1 counter on this creature.', 2, 2),
    (370, 'Fivefold Seal', '{5}{U}', 'This spell costs {1} less to cast for each basic land type among lands you control.', NULL, NULL),
    (371, 'Landbound Beast', '{1}{G}', 'Landbound Beast''s power and toughness are each equal to the number of basic land types among lands you control.', 0, 0),
    (372, 'Tidewater Flat', '', '', NULL, NULL);
INSERT INTO card_types VALUES (360, 'Creature'), (361, 'Creature'), (362, 'Creature'), (363, 'Creature'),
    (364, 'Creature'), (365, 'Sorcery'), (366, 'Creature'), (367, 'Creature'), (368, 'Creature'), (369, 'Creature'),
    (370, 'Enchantment'), (371, 'Creature'), (372, 'Land');
INSERT INTO card_subtypes VALUES (360, 'Human'), (361, 'Giant'), (362, 'Human'), (363, 'Elf'), (364, 'Elf'),
    (366, 'Spirit'), (367, 'Phantom'), (368, 'Wizard'), (369, 'Dog'), (371, 'Beast'), (372, 'Plains'), (372, 'Island');
INSERT INTO token_cards (card_id, colors) VALUES (367, 'U');
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES
    (370, 1, 'domain_cost_reduction', 'self'),
    (371, 1, 'stats_equal_domain', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, filter, granted, once_per_batch, monarch) VALUES
    (360, 1, 'enters', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (361, 1, 'player_attacks', 'any', 'opponent', NULL, NULL, 0, 0, 'you_attacked'),
    (362, 1, 'enters', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (363, 1, 'attacks', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (364, 1, 'step_begins', 'any', 'you', 'begin_combat', NULL, 0, 0, NULL),
    (364, 2, 'attacks', 'any', 'any', NULL, NULL, 1, 0, 'attacked'),
    (365, 1, 'deals_combat_damage', 'any', 'any', NULL, 'creature you_control', 1, 1, NULL),
    (366, 1, 'enters', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (366, 2, 'leaves_battlefield', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (368, 1, 'enters', 'self', 'any', NULL, NULL, 0, 0, NULL),
    (369, 1, 'attacks', 'self', 'any', NULL, NULL, 0, 0, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, condition, amount_from, link, then_delayed, counter_kind, token_card_id,
                          continuous_operation, continuous_argument) VALUES
    (360, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (361, 1, 'triggered', 'damage', 0, 'opponent', 1, NULL, NULL, NULL, 'recipient_hand', NULL, NULL, NULL, NULL, NULL, NULL),
    (362, 1, 'triggered', 'exile', 0, 'creature', 1, 'opponent_controls', NULL, NULL, NULL, 'until_opponent_monarch', NULL, NULL, NULL, NULL, NULL),
    (363, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, 'monarch', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (364, 1, 'triggered', 'put_counters', 1, 'creature', 1, NULL, NULL, NULL, NULL, NULL, NULL, '+1/+1', NULL, NULL, NULL),
    (364, 2, 'triggered', 'grant_trigger', 2, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (364, 1, 'triggered', 'apply_continuous', 0, 'event_object', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'grant_keyword', 'trample'),
    (365, 1, 'cast', 'grant_trigger', 1, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (365, 1, 'triggered', 'gain_life', 3, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (366, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland opponent_controls', 1, NULL, NULL, 'exiled_with_source', NULL, NULL, NULL, NULL, NULL),
    (366, 1, 'triggered', 'create_linked_token', 0, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 367, NULL, NULL),
    (368, 1, 'triggered', 'exile_return', 0, 'permanent', 1, 'another', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (369, 1, 'triggered', 'exile', 0, 'permanent', 1, 'another nonland', 1, NULL, NULL, NULL, 1, NULL, NULL, NULL, NULL),
    (369, 1, 'delayed', 'return_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (369, 2, 'delayed', 'put_counters', 1, 'self', 1, NULL, NULL, 'it_returned_to_you', NULL, NULL, NULL, '+1/+1', NULL, NULL, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (400, 'Tide Returner', '{1}{U}', 'When this creature enters, sacrifice it unless it escaped. Whenever this creature enters or attacks, you gain 1 life. Escape—{U}{U}, Exile two other cards from your graveyard.', 3, 3),
    (401, 'Stubborn Mite', '{1}{G}', 'Persist', 2, 2),
    (402, 'Rooted Giant', '{3}{G}', 'When this creature dies, you gain 2 life. When this card is put into a graveyard from anywhere, shuffle it into its owner''s library.', 5, 5),
    (403, 'Plague Fang', '{1}{B}', 'Infect', 2, 2),
    (404, 'Iron Returner', '{4}', 'If this card would be put into a graveyard from anywhere, reveal it and shuffle it into its owner''s library instead.', 4, 4),
    (405, 'Unstoppable Ogre', '{2}{R}', 'This spell can''t be countered.', 3, 3),
    (406, 'Spellproof Sentry', '{1}{W}', 'Protection from spells that are one or more colors', 2, 2),
    (407, 'Memory Keeper', '{2}{U}', 'When this card is put into a graveyard from anywhere, its owner shuffles their graveyard into their library.', 2, 2),
    (408, 'Scrap Sifter', '{1}{R}', 'When this creature enters, discard two cards, then draw two cards. For each nonland card discarded this way, create a 1/1 white Squire creature token. {2}{R}, Exile this card from your graveyard: Create a 1/1 white Squire creature token.', 2, 2),
    (409, 'Grave Opening', '{1}{B}', 'Until end of turn, you may play lands and cast spells from your graveyard. If a card would be put into your graveyard from anywhere this turn, exile that card instead.', NULL, NULL),
    (410, 'Blank Dart', '{2}', 'Blank Dart deals 2 damage to any target.', NULL, NULL),
    (411, 'Venom Whelp', '{2}{B}', 'Infect. When this creature enters, it deals 1 damage to any target.', 1, 1),
    (412, 'Thorn Dart', '{G}', 'Thorn Dart deals 2 damage to target creature.', NULL, NULL);
INSERT INTO card_types VALUES (400, 'Creature'), (401, 'Creature'), (402, 'Creature'), (403, 'Creature'),
    (404, 'Artifact'), (404, 'Creature'), (405, 'Creature'), (406, 'Creature'), (407, 'Creature'),
    (408, 'Creature'), (409, 'Sorcery'), (410, 'Instant'), (411, 'Creature'), (412, 'Instant');
INSERT INTO card_subtypes VALUES (400, 'Elemental'), (401, 'Insect'), (402, 'Treefolk'), (403, 'Snake'),
    (404, 'Golem'), (405, 'Ogre'), (406, 'Soldier'), (407, 'Wizard'), (408, 'Goblin'), (411, 'Snake');
INSERT INTO card_keywords VALUES (401, 'persist'), (403, 'infect'), (411, 'infect'), (405, 'cant_be_countered'),
    (406, 'protection_from_colored_spells');
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack, escape_exiles) VALUES (400, '{U}{U}', 0, 2);
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (404, 1, 'shuffle_into_library_instead');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard) VALUES (408, 1, '{2}{R}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone) VALUES
    (400, 1, 'enters', 'self', NULL), (400, 2, 'enters', 'self', NULL), (400, 3, 'attacks', 'self', NULL),
    (402, 1, 'leaves_battlefield', 'self', 'graveyard'), (402, 2, 'put_into_graveyard', 'self', NULL),
    (407, 1, 'put_into_graveyard', 'self', NULL),
    (408, 1, 'enters', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition, amount_from,
                          token_card_id) VALUES
    (400, 1, 'triggered', 'sacrifice_source', 0, 'none', 1, 'not_escaped', NULL, NULL),
    (400, 1, 'triggered', 'gain_life', 1, 'you', 2, NULL, NULL, NULL),
    (400, 1, 'triggered', 'gain_life', 1, 'you', 3, NULL, NULL, NULL),
    (402, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, NULL),
    (402, 1, 'triggered', 'shuffle_it_into_library', 0, 'none', 2, NULL, NULL, NULL),
    (407, 1, 'triggered', 'owner_shuffles_graveyard', 0, 'none', 1, NULL, NULL, NULL),
    (408, 1, 'triggered', 'discard', 2, 'you', 1, NULL, NULL, NULL),
    (408, 2, 'triggered', 'draw', 2, 'you', 1, NULL, NULL, NULL),
    (408, 3, 'triggered', 'create_token', 0, 'you', 1, NULL, 'discarded_nonland', 109),
    (408, 1, 'activated', 'create_token', 1, 'you', 1, NULL, NULL, 109),
    (409, 1, 'cast', 'play_from_graveyard', 0, 'you', 1, NULL, NULL, NULL),
    (409, 2, 'cast', 'exile_instead_of_graveyard', 0, 'you', 1, NULL, NULL, NULL),
    (410, 1, 'cast', 'damage', 2, 'any', 1, NULL, NULL, NULL),
    (411, 1, 'enters', 'damage', 1, 'any', 1, NULL, NULL, NULL),
    (412, 1, 'cast', 'damage', 2, 'creature', 1, NULL, NULL, NULL);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces) VALUES
    (480, 'Mossgate Shrine', '', '{T}: Add {G}. Channel — {2}{G}, Discard this card: You gain 4 life. This ability costs {1} less to activate for each legendary creature you control.', NULL, NULL, '{G}'),
    (481, 'Elder Warden', '{1}{W}', '', 2, 2, NULL),
    (482, 'Plain Warden', '{1}{W}', '', 2, 2, NULL),
    (483, 'Grave Lurker', '{1}{G}', 'Grave Lurker''s power is equal to the number of card types among cards in all graveyards and its toughness is equal to that number plus 1.', 0, 1, NULL),
    (484, 'Ember Lurker', '{3}{R}', 'Ember Lurker''s power is equal to the number of card types among cards in all graveyards and its toughness is equal to that number plus 1. Whenever this creature or another Lhurgoyf creature you control enters, that creature deals damage equal to its power to any target.', 0, 1, NULL),
    (485, 'Deep Lurker', '{2}{B}', 'Deathtouch, lifelink. Whenever this creature deals combat damage to a player, you may mill that many cards. If you do, you may put a creature card from among them into your hand.', 2, 3, NULL),
    (486, 'Council Verdict', '{1}{W}{W}', 'Starting with you, each player votes for a nonland permanent you don''t control. Exile each permanent with the most votes or tied for most votes.', NULL, NULL, NULL);
INSERT INTO card_types VALUES (480, 'Land'), (481, 'Creature'), (482, 'Creature'), (483, 'Creature'),
    (484, 'Creature'), (485, 'Creature'), (486, 'Sorcery');
INSERT INTO card_supertypes VALUES (480, 'Legendary'), (481, 'Legendary');
INSERT INTO card_subtypes VALUES (481, 'Human'), (482, 'Human'), (483, 'Lhurgoyf'), (484, 'Lhurgoyf'),
    (485, 'Lhurgoyf');
INSERT INTO card_keywords VALUES (485, 'deathtouch'), (485, 'lifelink');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, cost_reduction_filter) VALUES
    (480, 1, '{2}{G}', 1, 'legendary creature');
INSERT INTO card_static_abilities (card_id, position, effect, affects, amount) VALUES
    (483, 1, 'stats_equal_graveyard_types', 'self', 1),
    (484, 1, 'stats_equal_graveyard_types', 'self', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter) VALUES
    (484, 1, 'enters', 'any', 'Lhurgoyf creature you_control'),
    (485, 1, 'deals_combat_damage', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, look_take,
                          look_filter, look_optional, look_rest, optional, choice_filter) VALUES
    (480, 1, 'activated', 'gain_life', 4, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (484, 1, 'triggered', 'event_object_damage', 0, 'any', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (485, 1, 'triggered', 'look_take', 0, 'you', 1, 'event_amount', 1, 'creature', 1, 'mill', 1, NULL),
    (486, 1, 'cast', 'vote_exile', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, 'nonland');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (440, 'Grave Tether', '{1}{B}', 'Enchant creature card in a graveyard. When this Aura enters, if it''s on the battlefield, return enchanted creature card to the battlefield under your control and attach this Aura to it. When this Aura leaves the battlefield, that creature''s controller sacrifices it. Enchanted creature gets -1/-0.', NULL, NULL),
    (441, 'Binding Glow', '{W}', 'Enchant creature. Enchanted creature gets +2/+2 and has flying.', NULL, NULL),
    (442, 'Night Summons', '{2}{B}', 'You may cast this spell as though it had flash. If you cast it any time a sorcery couldn''t have been cast, the controller of the permanent it becomes sacrifices it at the beginning of the next cleanup step. When this enchantment enters, it becomes an Aura; put target creature card from a graveyard onto the battlefield under your control and attach this to it. When this enchantment leaves the battlefield, that creature''s controller sacrifices it.', NULL, NULL),
    (443, 'Rally Lens', '{1}', 'When this Equipment enters, create a 2/2 red Rebel creature token, then attach this to it. Whenever equipped creature and at least one other creature attack, draw a card. Equip {1}', NULL, NULL),
    (444, 'Rally Rebel', '', '', 2, 2),
    (445, 'Ally Ward', '{U}', 'Enchant creature you control. Enchanted creature has hexproof.', NULL, NULL);
INSERT INTO card_types VALUES (440, 'Enchantment'), (441, 'Enchantment'), (442, 'Enchantment'), (443, 'Artifact'),
    (444, 'Creature'), (445, 'Enchantment');
INSERT INTO card_subtypes VALUES (440, 'Aura'), (441, 'Aura'), (443, 'Equipment'), (444, 'Rebel'), (445, 'Aura');
INSERT INTO card_keywords VALUES (442, 'flash_sacrifice');
INSERT INTO token_cards (card_id, colors) VALUES (444, 'R');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (443, 1, '{1}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, min_attackers) VALUES
    (440, 1, 'enters', 'self', 0), (440, 2, 'leaves_battlefield', 'self', 0),
    (442, 1, 'enters', 'self', 0), (442, 2, 'leaves_battlefield', 'self', 0),
    (443, 1, 'enters', 'self', 0), (443, 2, 'attacks', 'attached', 2);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (440, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, -1, 0),
    (441, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 2, 2),
    (441, 2, 'grant_keyword', 'attached', 'grant_keyword', 'flying', NULL, NULL),
    (445, 1, 'grant_keyword', 'attached', 'grant_keyword', 'hexproof', NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id) VALUES
    (440, 1, 'cast', 'enchant', 0, 'graveyard_creature', 1, NULL, NULL),
    (440, 1, 'triggered', 'return_and_attach', 0, 'none', 1, NULL, NULL),
    (440, 1, 'triggered', 'sacrifice_returned', 0, 'none', 2, NULL, NULL),
    (441, 1, 'cast', 'enchant', 0, 'creature', 1, NULL, NULL),
    (442, 1, 'triggered', 'return_and_attach', 0, 'graveyard_creature', 1, NULL, NULL),
    (442, 1, 'triggered', 'sacrifice_returned', 0, 'none', 2, NULL, NULL),
    (443, 1, 'triggered', 'create_token_attach', 1, 'you', 1, NULL, 444),
    (443, 1, 'triggered', 'draw', 1, 'you', 2, NULL, NULL),
    (443, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL),
    (445, 1, 'cast', 'enchant', 0, 'creature', 1, 'you_control', NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (460, 'Tale of Trials', '{1}{W}', '(As this Saga enters and after your draw step, add a lore counter.) I — You gain 1 life. II — You gain 2 life. III — Tale of Trials deals 2 damage to target creature.', NULL, NULL),
    (461, 'Lore Quill', '{1}', '{0}: Put two lore counters on target permanent.', NULL, NULL),
    (462, 'Choosing Raider', '{1}{R}', 'Whenever this creature attacks, choose one — You gain 2 life; or this creature deals 1 damage to any target.', 2, 2),
    (463, 'Twofold Herald', '{2}{U}', 'When this creature enters, choose one or both — Draw a card; and/or you gain 3 life.', 1, 1),
    (464, 'Mode Engine', '{2}', '{1}: Choose one — You gain 1 life; or Mode Engine deals 1 damage to target player.', NULL, NULL),
    (465, 'Mirror Lens', '{1}', '{T}: Create a token that''s a copy of target nonlegendary creature you control, except it has haste. Sacrifice it at the beginning of the next end step.', NULL, NULL),
    (466, 'Ember Dancer', '{1}{R}', 'Whenever this creature attacks, add {R}{R}. This mana lasts until end of combat.', 1, 1),
    (467, 'Binding Choice', '{2}{W}', 'When this creature enters, choose one — Destroy target creature an opponent controls; or tap target creature an opponent controls.', 2, 2),
    (468, 'Short Tale', '{G}', '(As this Saga enters and after your draw step, add a lore counter.) I — Draw a card. II — You gain 2 life.', NULL, NULL);
INSERT INTO card_types VALUES (460, 'Enchantment'), (461, 'Artifact'), (462, 'Creature'), (463, 'Creature'),
    (464, 'Artifact'), (465, 'Artifact'), (466, 'Creature'), (467, 'Creature'), (468, 'Enchantment');
INSERT INTO card_subtypes VALUES (460, 'Saga'), (462, 'Human'), (462, 'Warrior'), (463, 'Wizard'), (466, 'Human'),
    (467, 'Cleric'), (468, 'Saga');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES
    (461, 1, '{0}', 0), (464, 1, '{1}', 0), (465, 1, '', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, chapter) VALUES
    (460, 1, 'chapter', 'self', 1), (460, 2, 'chapter', 'self', 2), (460, 3, 'chapter', 'self', 3),
    (468, 1, 'chapter', 'self', 1), (468, 2, 'chapter', 'self', 2),
    (462, 1, 'attacks', 'self', 0), (466, 1, 'attacks', 'self', 0), (467, 1, 'enters', 'self', 0);
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES
    (462, 'triggered', 1, 1, 1), (463, 'enters', 1, 1, 2), (464, 'activated', 1, 1, 1), (467, 'triggered', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, counter_kind,
                          target_filter, mana, mana_until_end_of_combat, then_gains, then_delayed) VALUES
    (460, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (460, 1, 'triggered', 'gain_life', 2, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (460, 1, 'triggered', 'damage', 2, 'creature', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (468, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (468, 1, 'triggered', 'gain_life', 2, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (461, 1, 'activated', 'put_counters', 2, 'permanent', 1, NULL, 'lore', NULL, NULL, NULL, NULL, NULL),
    (462, 1, 'triggered', 'gain_life', 2, 'you', 1, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (462, 2, 'triggered', 'damage', 1, 'any', 1, 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (463, 1, 'enters', 'draw', 1, 'you', 1, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (463, 2, 'enters', 'gain_life', 3, 'you', 1, 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (464, 1, 'activated', 'gain_life', 1, 'you', 1, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (464, 2, 'activated', 'damage', 1, 'player', 1, 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (465, 1, 'activated', 'create_token_copy', 0, 'creature', 1, NULL, NULL, 'nonlegendary you_control', NULL, NULL,
         'haste', 1),
    (465, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (466, 1, 'triggered', 'add_mana', 0, 'you', 1, NULL, NULL, NULL, '{R}{R}', 1, NULL, NULL),
    (467, 1, 'triggered', 'destroy', 0, 'creature', 1, 1, NULL, 'opponent_controls', NULL, NULL, NULL, NULL),
    (467, 2, 'triggered', 'tap', 0, 'creature', 1, 2, NULL, 'opponent_controls', NULL, NULL, NULL, NULL);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (500, 'Swap Rune', '{1}{U}', 'Exchange control of target creature you control and target creature an opponent controls.', NULL, NULL),
    (501, 'Beast Mask', '{G}', 'Target creature becomes a Beast in addition to its other types until end of turn. (It loses its other creature types.)', NULL, NULL),
    (502, 'Prism Shot', '{R}', 'Prism Shot deals 2 damage to target creature that''s one or more colors.', NULL, NULL),
    (503, 'Hollow Shot', '{R}', 'Hollow Shot deals 2 damage to target colorless creature.', NULL, NULL),
    (504, 'Keen Shot', '{R}', 'Keen Shot deals 2 damage to target creature with trample or haste.', NULL, NULL);
INSERT INTO card_types VALUES (500, 'Sorcery'), (501, 'Instant'), (502, 'Instant'), (503, 'Instant'), (504, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument) VALUES
    (500, 1, 'cast', 'exchange_control', 0, 'creature', 1, 'you_control', NULL, NULL),
    (500, 2, 'cast', 'exchange_control', 0, 'creature', 1, 'opponent_controls', NULL, NULL),
    (501, 1, 'cast', 'apply_continuous', 0, 'creature', 1, NULL, 'set_creature_types', 'Beast'),
    (502, 1, 'cast', 'damage', 2, 'creature', 1, 'colored', NULL, NULL),
    (503, 1, 'cast', 'damage', 2, 'creature', 1, 'colorless', NULL, NULL),
    (504, 1, 'cast', 'damage', 2, 'creature', 1, 'trample|haste', NULL, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (505, 'Deep Vault', '{2}{U}', 'Search your library for any number of artifact cards, exile them, then shuffle. You may cast those cards this turn.', NULL, NULL);
INSERT INTO card_types VALUES (505, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_destination,
                          then_play) VALUES
    (505, 1, 'cast', 'search_library', -1, 'you', 'Artifact', 'exile', 'cast');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (506, 'Offering Pyre', '{2}', '{1}: Sacrifice a creature. When you do, Offering Pyre deals X damage to any target, where X is that creature''s power. If the sacrificed creature was a Warrior, you gain X life.', NULL, NULL);
INSERT INTO card_types VALUES (506, 'Artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (506, 1, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter, condition,
                          condition_filter, amount_from) VALUES
    (506, 1, 'activated', 'sacrifice', 1, 'you', 1, 'creature', NULL, NULL, NULL),
    (506, 2, 'activated', 'reflexive_trigger', 1, 'none', 1, NULL, 'if_you_did', NULL, NULL),
    (506, 1, 'reflexive', 'damage', 0, 'any', 1, NULL, NULL, NULL, 'event_amount'),
    (506, 2, 'reflexive', 'gain_life', 0, 'you', 1, NULL, 'sacrificed_matches', 'Warrior', 'event_amount');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, loyalty) VALUES
    (507, 'Ember Chanter', '{1}{R}', 'Whenever you tap a Mountain for mana, add an additional {R}{R}.', NULL, NULL, NULL),
    (508, 'Ward Sage', '{2}{U}', '−1: You get an emblem with "Artifacts you control have hexproof."', NULL, NULL, 3);
INSERT INTO card_types VALUES (507, 'Enchantment'), (508, 'Planeswalker');
INSERT INTO card_static_abilities (card_id, position, effect, object_filter, mana) VALUES
    (507, 1, 'extra_mana_when_tapped', 'Mountain', '{R}{R}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES (508, 1, '', -1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument) VALUES
    (508, 1, 'activated', 'emblem_grant_keyword', 0, 'you', 1, 'artifact', 'grant_keyword', 'hexproof');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (520, 'Retrace Totem', '{2}', 'Instant and sorcery cards in your graveyard have retrace.', NULL, NULL),
    (521, 'Escape Hatch', '{1}{B}', 'Each creature card in your graveyard has escape. The escape cost is equal to the card''s mana cost plus exile two other cards from your graveyard.', NULL, NULL),
    (522, 'Hush Warden', '{1}{W}', 'Your opponents can''t cast spells during your turn.', 2, 2);
INSERT INTO card_types VALUES (520, 'Artifact'), (521, 'Enchantment'), (522, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, amount, player, condition) VALUES
    (520, 1, 'grant_retrace', 'instant nonland|sorcery nonland', 0, NULL, NULL),
    (521, 1, 'grant_escape', 'creature nonland', 2, NULL, NULL),
    (522, 1, 'cant_cast_spells', NULL, 0, 'opponent', 'your_turn');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (540, 'Tallying Plate', '{2}', 'Equipped creature gets +1/+0 for each creature you control. Equip {1}', NULL, NULL),
    (541, 'Grafting Hook', '{1}', 'Equipped creature gets +1/+1. Reconfigure {1}', 1, 1),
    (542, 'Waking Totem', '{1}', '{1}: This artifact gains "{T}: Add {G}."', NULL, NULL),
    (543, 'Tuskbreaker', '{3}{G}', 'Whenever this creature deals combat damage to a creature, destroy that creature.', 3, 3),
    (544, 'Trinket Call', '{U}', 'Search your library for an artifact card with mana cost {1}, reveal it, put it into your hand, then shuffle.', NULL, NULL);
INSERT INTO card_types VALUES (540, 'Artifact'), (541, 'Artifact'), (541, 'Creature'), (542, 'Artifact'),
    (543, 'Creature'), (544, 'Sorcery');
INSERT INTO card_subtypes VALUES (540, 'Equipment'), (541, 'Equipment'), (541, 'Insect'), (543, 'Boar');
INSERT INTO card_keywords VALUES (541, 'reconfigure');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness, object_filter) VALUES
    (540, 1, 'adjust_stats', 'attached', 'adjust_stats_per_count', 1, 0, 'creature you_control'),
    (541, 1, 'adjust_stats', 'attached', 'adjust_stats', 1, 1, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, condition) VALUES
    (540, 1, '{1}', 1, NULL), (541, 1, '{1}', 1, NULL), (541, 2, '{1}', 1, 'attached'), (542, 1, '{1}', 0, NULL);
INSERT INTO card_mana_abilities (card_id, ability_index, produces, gained) VALUES (542, 2, '{G}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (543, 1, 'deals_combat_damage_to_creature', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          search_filter, search_destination) VALUES
    (540, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL, NULL),
    (541, 1, 'activated', 'attach', 0, 'creature', 1, 'another you_control', NULL, NULL),
    (541, 1, 'activated', 'unattach', 0, 'none', 2, NULL, NULL, NULL),
    (542, 1, 'activated', 'gain_ability', 1, 'self', 1, NULL, NULL, NULL),
    (543, 1, 'triggered', 'destroy', 0, 'event_object', 1, NULL, NULL, NULL),
    (544, 1, 'cast', 'search_library', 0, 'you', 1, NULL, 'artifact cost={1}', 'hand');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (560, 'Mirror Mimic', '{2}{U}', 'You may have this creature enter as a copy of any creature on the battlefield.', 0, 0),
    (561, 'Grave Mimic', '{3}{B}', 'You may have this creature enter as a copy of a creature card in your graveyard, except its name is Grave Mimic and it''s a 3/3 Zombie in addition to its other types. When you do, exile that card.', 3, 3),
    (562, 'Copy Lantern', '{2}', '{1}: This artifact becomes a copy of target creature until end of turn.', NULL, NULL),
    (563, 'Swap Image', '{1}{U}', 'Target creature you control becomes a copy of another target creature until end of turn.', NULL, NULL),
    (564, 'Echo Beast', '{3}{G}', 'When this creature dies, if it''s not a token, create a token that''s a copy of it, except it''s an artifact in addition to its other types.', 3, 3),
    (565, 'Glade Gate', '', 'This land enters tapped unless you control a Forest or an Island. {T}: Add {G}.', NULL, NULL);
INSERT INTO card_types VALUES (560, 'Creature'), (561, 'Creature'), (562, 'Artifact'), (563, 'Instant'),
    (564, 'Creature'), (565, 'Land');
INSERT INTO card_subtypes VALUES (560, 'Shapeshifter'), (561, 'Zombie'), (564, 'Beast');
INSERT INTO card_copy_entries (card_id, copy_from, filter, keep_name, keep_stats, add_own_subtypes, exile_copied) VALUES
    (560, 'battlefield', 'creature', 0, 0, 0, 0),
    (561, 'graveyard', 'creature you_control', 1, 1, 1, 1);
INSERT INTO card_zone_replacements (card_id, position, kind, subtype)
    VALUES (565, 1, 'enter_tapped_unless_control_subtype', 'Forest|Island');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (565, 1, '{G}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (562, 1, '{1}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone) VALUES
    (564, 1, 'put_into_graveyard', 'self', 'nontoken', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_group, copy_add_type) VALUES
    (562, 1, 'activated', 'become_copy', 0, 'creature', 1, NULL, NULL, NULL),
    (563, 1, 'cast', 'become_copy', 1, 'creature', 1, 'you_control', 1, NULL),
    (563, 2, 'cast', 'become_copy', 0, 'creature', 1, NULL, 1, NULL),
    (564, 1, 'triggered', 'create_token_copy', 0, 'self', 1, NULL, NULL, 'Artifact');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (580, 'Brood Kicker', '{1}{G}', 'Kicker {2}. When you cast this spell, if it was kicked, you gain 2 life. When this creature enters, if it was kicked, create a 1/1 token copy of it.', 3, 3),
    (581, 'Backup Squire', '{1}{W}', 'When this creature enters, put a +1/+1 counter on target creature. If that''s another creature, it gains flying until end of turn.', 2, 2),
    (582, 'Void Sprite', '{U}', 'Devoid', 1, 1);
INSERT INTO card_types VALUES (580, 'Creature'), (581, 'Creature'), (582, 'Creature');
INSERT INTO card_keywords VALUES (582, 'devoid');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (580, 1, 'kicker', '{2}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_kicked) VALUES
    (580, 1, 'cast', 'self', 1),
    (580, 2, 'enters', 'self', 1),
    (581, 1, 'enters', 'self', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, condition,
                          continuous_operation, continuous_argument, copy_power, copy_toughness) VALUES
    (580, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (580, 1, 'triggered', 'create_token_copy', 0, 'self', 2, NULL, NULL, NULL, NULL, 1, 1),
    (581, 1, 'triggered', 'put_counters', 1, 'creature', 1, '+1/+1', NULL, NULL, NULL, NULL, NULL),
    (581, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'another_target', 'grant_keyword',
         'flying', NULL, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (583, 'Charge Cell', '{1}', 'When this artifact enters, you get {E}{E}.', NULL, NULL),
    (584, 'Arc Release', '{R}', 'You get {E}, then you may pay any amount of {E}. This spell deals that much damage to any target.', NULL, NULL),
    (585, 'Energy Tap', '{U}', 'You may pay {E}{E}. If you do, draw a card.', NULL, NULL);
INSERT INTO card_types VALUES (583, 'Artifact'), (584, 'Instant'), (585, 'Sorcery');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (583, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition, amount_from) VALUES
    (583, 1, 'triggered', 'get_energy', 2, 'you', 1, NULL, NULL),
    (584, 1, 'cast', 'get_energy', 1, 'you', 1, NULL, NULL),
    (584, 2, 'cast', 'pay_energy', 0, 'you', 1, NULL, NULL),
    (584, 3, 'cast', 'damage', 0, 'any', 1, NULL, 'energy_paid'),
    (585, 1, 'cast', 'pay_energy', 2, 'you', 1, NULL, NULL),
    (585, 2, 'cast', 'draw', 1, 'you', 1, 'if_you_did', NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (586, 'Boasting Brute', '{1}{R}', 'Boast — Sacrifice another creature: This creature deals damage equal to 1 plus the sacrificed creature''s mana value to any target. (Activate only if this creature attacked this turn and only once each turn.)', 2, 2),
    (587, 'Swollen Wurm', '{G}', '{1}: Monstrosity 2. When this creature becomes monstrous, you gain 3 life.', 1, 1);
INSERT INTO card_types VALUES (586, 'Creature'), (587, 'Creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice, sacrifice_filter, condition,
                                      once_each_turn) VALUES
    (586, 1, '', 'another', 'creature', 'attacked_this_turn', 1),
    (587, 1, '{1}', 'none', NULL, NULL, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (587, 2, 'becomes_monstrous', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (586, 1, 'activated', 'damage', 1, 'any', 1, 'plus_sacrificed'),
    (587, 1, 'activated', 'monstrosity', 2, 'self', 1, NULL),
    (587, 1, 'triggered', 'gain_life', 3, 'you', 2, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (588, 'Discard Muse', '{1}{B}', 'Whenever you discard one or more cards, you gain 1 life.', 1, 1),
    (589, 'Delayed Spark', '{R}', 'Exile the top card of your library. You may play that card until your next end step.', NULL, NULL);
INSERT INTO card_types VALUES (588, 'Creature'), (589, 'Sorcery');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, once_per_batch) VALUES
    (588, 1, 'discards', 'any', 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_play, then_play_until) VALUES
    (588, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL),
    (589, 1, 'cast', 'exile_library_top', 1, 'you', 1, 'play', 'your_next_end_step');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (590, 'Tinker''s Patron', '{2}', 'Activated abilities of creatures you control cost {2} less to activate. This effect can''t reduce the mana in that cost to less than one mana.', NULL, NULL);
INSERT INTO card_types VALUES (590, 'Artifact');
INSERT INTO card_static_abilities (card_id, position, effect, amount, object_filter)
    VALUES (590, 1, 'ability_cost_reduction', 2, 'creature');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (591, 'Pain Sponge', '{1}{G}', 'Whenever this creature is dealt damage, it deals that much damage to target opponent.', 1, 5),
    (592, 'Spiteful Imp', '{B}', 'Whenever another creature you control is dealt damage, target opponent can''t gain life for the rest of the game.', 1, 1);
INSERT INTO card_types VALUES (591, 'Creature'), (592, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter) VALUES
    (591, 1, 'dealt_damage', 'self', NULL),
    (592, 1, 'dealt_damage', 'another', 'creature you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (591, 1, 'triggered', 'damage', 0, 'target_opponent', 1, 'event_amount'),
    (592, 1, 'triggered', 'no_life_gain', 0, 'target_opponent', 1, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (593, 'Trail Mule', '{1}{G}', 'Whenever this creature attacks while saddled, you gain 2 life.
Saddle 2', 2, 2);
INSERT INTO card_types VALUES (593, 'Creature');
INSERT INTO card_subtypes VALUES (593, 'Mount');
INSERT INTO card_activated_abilities (card_id, ability_index, crew, saddle) VALUES (593, 2, 2, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (593, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (593, 1, 'triggered', 'gain_life', 2, 'you', 1, 'source_saddled'),
    (593, 1, 'activated', 'become_saddled', 0, 'self', 2, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (594, 'Embalmed Herald', '{2}{G}', '{T}: Add {W}{W}. Activate only if you control an artifact creature.
Embalm {1}{W}', 2, 3);
INSERT INTO card_types VALUES (594, 'Creature');
INSERT INTO card_subtypes VALUES (594, 'Human');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument)
    VALUES (594, 1, '{W}{W}', 'control_matching', 'artifact creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, from_graveyard)
    VALUES (594, 2, '{1}{W}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, copy_no_mana_cost,
                          copy_colors, copy_subtype)
    VALUES (594, 1, 'activated', 'create_token_copy', 0, 'self', 2, 1, 'W', 'Zombie');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (600, 'Volley Captain', '{1}{R}', 'Multikicker {1}. This creature enters with a +1/+1 counter on it for each time it was kicked. When it enters, it deals 1 damage to each of up to X targets, where X is the number of times it was kicked.', 1, 1),
    (601, 'Squad Recruiter', '{2}', 'Squad {1}. When this creature enters, create that many tokens that are copies of it.', 1, 1),
    (602, 'Scrap Sweep', '{X}{R}', 'Destroy up to X target artifacts.', NULL, NULL),
    (603, 'Mob Boss', '{X}{B}', 'When this creature enters, choose up to X — • You gain 2 life. • Target opponent loses 2 life.', 2, 2);
INSERT INTO card_types VALUES (600, 'Creature'), (601, 'Artifact'), (601, 'Creature'), (602, 'Sorcery'), (603, 'Creature');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES
    (600, 1, 'multikicker', '{1}'),
    (601, 1, 'squad', '{1}');
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (600, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (600, 1, 'enters', 'self'),
    (601, 1, 'enters', 'self'),
    (603, 1, 'enters', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max, max_x) VALUES
    (603, 'triggered', 1, 0, 2, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, targets_x, amount_x, mode) VALUES
    (600, 1, 'triggered', 'damage', 1, 'any', 1, NULL, 1, 1, NULL, NULL),
    (601, 1, 'triggered', 'create_token_copy', 0, 'self', 1, NULL, NULL, NULL, 1, NULL),
    (602, 1, 'cast', 'destroy', 0, 'permanent', 1, 'artifact', 1, 1, NULL, NULL),
    (603, 1, 'triggered', 'gain_life', 2, 'you', 1, NULL, NULL, NULL, NULL, 1),
    (603, 2, 'triggered', 'lose_life', 2, 'target_opponent', 1, NULL, NULL, NULL, NULL, 2);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (604, 'Cascade Herald', '{2}{R}', 'Cascade', 2, 2);
INSERT INTO card_types VALUES (604, 'Creature');
INSERT INTO card_keywords VALUES (604, 'cascade');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (605, 'Echo Familiar', '{1}{U}', 'When this creature enters, if you cast it, copy target instant or sorcery spell you control.', 1, 1);
INSERT INTO card_types VALUES (605, 'Creature');
INSERT INTO card_keywords VALUES (605, 'flash');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_cast) VALUES (605, 1, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (605, 1, 'triggered', 'copy_spell', 1, 'spell', 1, 'instant you_control|sorcery you_control');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (606, 'Grave Patron', '{1}{B}', 'Once during each of your turns, you may cast a creature spell with mana value 2 or less from your graveyard.', 2, 2);
INSERT INTO card_types VALUES (606, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, condition)
    VALUES (606, 1, 'grant_graveyard_cast', 'creature nonland mv<=2', 'your_turn');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (607, 'Tinker Savant', '{1}{R}', 'Abilities you activate that aren''t mana abilities cost {1} less to activate.', 1, 1);
INSERT INTO card_types VALUES (607, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (607, 1, 'ability_cost_reduction', 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (608, 'Ladder Squire', '{W}', 'Level up {1}', 1, 1);
INSERT INTO card_types VALUES (608, 'Creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (608, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (608, 1, 'activated', 'put_counters', 1, 'self', 1, 'level');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_count, condition_max) VALUES
    (608, 1, 'adjust_stats', 'self', 'set_stats', NULL, 3, 3, 'level', 2, 3),
    (608, 2, 'grant_keyword', 'self', 'grant_protection', 'R', NULL, NULL, 'level', 2, 3),
    (608, 3, 'adjust_stats', 'self', 'set_stats', NULL, 5, 5, 'level', 4, NULL);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (609, 'Scrap Colossus', '{4}{U}', 'Improvise', 5, 5);
INSERT INTO card_types VALUES (609, 'Artifact'), (609, 'Creature');
INSERT INTO card_keywords VALUES (609, 'improvise');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (610, 'Blink Courier', '{2}{U}', 'Warp {U}', 2, 2);
INSERT INTO card_types VALUES (610, 'Creature');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (610, 1, 'warp', '{U}');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (611, 'Patient Scheme', '{2}{R}', 'Patient Scheme deals 3 damage to target player. Plot {R}');
INSERT INTO card_types VALUES (611, 'Sorcery');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (611, 1, 'plot', '{R}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (611, 1, 'cast', 'damage', 3, 'player', 1);

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (612, 'Sudden Insight', '{4}{U}', 'Draw two cards. Miracle {U}');
INSERT INTO card_types VALUES (612, 'Sorcery');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (612, 1, 'miracle', '{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (612, 1, 'cast', 'draw', 2, 'you', 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (620, 'Chosen Warden', '{1}{W}', 'As this creature enters, choose a player. This creature has protection from the chosen player.', 2, 2);
INSERT INTO card_types VALUES (620, 'Creature');
INSERT INTO card_entry_choices (card_id, kind) VALUES (620, 'player');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (620, 1, 'grant_keyword', 'self', 'grant_protection', 'chosen_player');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (621, 'Name Lock', '{1}', 'As this artifact enters, choose a nonland card name. Activated abilities of sources with the chosen name can''t be activated.');
INSERT INTO card_types VALUES (621, 'Artifact');
INSERT INTO card_entry_choices (card_id, kind, name_filter) VALUES (621, 'card_name', 'nonland');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (621, 1, 'cant_activate_named');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (622, 'Toll Keeper', '{2}{W}', 'As this creature enters, look at an opponent''s hand, then choose any card name. Spells your opponents cast with the chosen name cost {1} more to cast. Activated abilities of sources with the chosen name cost {1} more to activate unless they''re mana abilities.', 2, 2);
INSERT INTO card_types VALUES (622, 'Creature');
INSERT INTO card_entry_choices (card_id, kind, look_opponent_hand) VALUES (622, 'card_name', 1);
INSERT INTO card_static_abilities (card_id, position, effect, amount, player, chosen_name) VALUES
    (622, 1, 'cost_increase', 1, 'opponent', 1),
    (622, 2, 'ability_cost_increase', 1, NULL, 1);

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (623, 'Shifting Ground', '', 'As this land enters, choose a basic land type. This land is the chosen type.');
INSERT INTO card_types VALUES (623, 'Land');
INSERT INTO card_entry_choices (card_id, kind) VALUES (623, 'basic_land_type');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (623, 1, 'add_subtype', 'self', 'add_subtype', 'chosen_type');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (624, 'Grave Harvest', '{3}{G}', 'Mill four cards. Then put a creature card from among them onto the battlefield.');
INSERT INTO card_types VALUES (624, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter, look_rest)
    VALUES (624, 1, 'cast', 'look_take', 4, 'you', 1, 1, 'creature', 'mill_battlefield');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (625, 'Watchful Sentry', '{2}{R}', 'Whenever a creature you control is dealt damage, you may have this creature deal that much damage to any target. Do this only once each turn.', 2, 4);
INSERT INTO card_types VALUES (625, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, once_each_turn)
    VALUES (625, 1, 'dealt_damage', 'any', 'creature you_control', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, optional)
    VALUES (625, 1, 'triggered', 'damage', 0, 'any', 1, 'event_amount', 1);

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (626, 'Spread the Growth', '{1}{G}', 'Proliferate.');
INSERT INTO card_types VALUES (626, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (626, 1, 'cast', 'proliferate', 0, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (627, 'Dusk Prowler', '{1}{G}', 'Daybound', 2, 2),
    (628, 'Midnight Prowler', '', 'Nightbound', 4, 4);
UPDATE cards SET is_face = 1 WHERE id = 628;
INSERT INTO card_types VALUES (627, 'Creature'), (628, 'Creature');
INSERT INTO card_keywords VALUES (627, 'daybound'), (628, 'nightbound');
INSERT INTO card_faces (card_id, face_card_id, kind, face_colors) VALUES (627, 628, 'transform', 'G');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (629, 'Hidden Grotto', '', 'Hideaway 3 / {T}: You may play the exiled card without paying its mana cost if a library has five or fewer cards in it.');
INSERT INTO card_types VALUES (629, 'Land');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (629, 1, '', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (629, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_rest,
                          optional, condition, condition_count) VALUES
    (629, 1, 'triggered', 'look_take', 3, 'you', 1, 1, 'hideaway', NULL, NULL, 0),
    (629, 1, 'activated', 'play_hidden', 0, 'you', 1, NULL, NULL, 1, 'library_at_most', 5);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (640, 'Toll Diver', '{1}{U}', 'If an opponent would draw a card except the first one they draw in each of their draw steps, instead you create a Squire token.', 1, 1);
INSERT INTO card_types VALUES (640, 'Creature');
INSERT INTO card_draw_replacements (card_id, position, kind, amount, opponent, except_first_draw_step, token_card_id)
    VALUES (640, 1, 'create_token', 1, 1, 1, 109);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (641, 'Riddle Owl', '{2}{U}', 'As long as you have one or fewer cards in hand, if you would draw one or more cards, you draw that many cards plus one instead.', 1, 2);
INSERT INTO card_types VALUES (641, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, amount, condition, condition_count)
    VALUES (641, 1, 'extra_draws', 1, 'hand_at_most', 1);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (642, 'Scheme Mentor', '{1}{U}', 'If a creature you control would connive, instead you draw a card, then that creature connives. {T}: Target creature you control connives.', 1, 1);
INSERT INTO card_types VALUES (642, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (642, 1, 'connive_extra_draw');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (642, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from,
                          target_filter, counter_kind, connive) VALUES
    (642, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, 1),
    (642, 2, 'activated', 'discard', 1, 'you', 1, NULL, NULL, NULL, NULL),
    (642, 3, 'activated', 'put_counters', 0, 'creature', 1, 'discarded_nonland', 'you_control', '+1/+1', NULL);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (643, 'Mending Brute', '{2}{R}', 'If damage would be dealt to this creature, instead that damage is dealt, but all other damage already dealt to it is healed.', 2, 4);
INSERT INTO card_types VALUES (643, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (643, 1, 'damage_heals', 'self');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (644, 'Relic Warden', '{G}', 'As long as there are two or more card types among cards exiled with this creature, it gets +2/+2. {1}: Exile target card from a graveyard.', 1, 1);
INSERT INTO card_types VALUES (644, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness, condition, condition_count)
    VALUES (644, 1, 'adjust_stats', 'self', 'adjust_stats', 2, 2, 'linked_card_types', 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (644, 1, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link)
    VALUES (644, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'exiled_with_source');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (645, 'Spirit Jar', '{1}', '{T}: Exile target card from a graveyard. {2}, {T}, Sacrifice this artifact: Put each creature card exiled with this artifact onto the battlefield under your control with a flying counter on it. Each of them is a 1/1 Spirit in addition to its other types.');
INSERT INTO card_types VALUES (645, 'Artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice) VALUES
    (645, 1, '', 1, 'none'), (645, 2, '{2}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link, choice_filter,
                          counter_kind, then_subtype, then_power, then_toughness) VALUES
    (645, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'exiled_with_source', NULL, NULL, NULL,
         NULL, NULL),
    (645, 1, 'activated', 'linked_to_battlefield', 1, 'none', 2, NULL, 'creature', 'flying', 'Spirit', 1, 1);

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (646, 'Coin Press', '{1}', 'Whenever you discard a card, you may exile that card from your graveyard. {T}: Put a card exiled with this artifact into its owner''s graveyard. If it''s a land card, create a Squire token.');
INSERT INTO card_types VALUES (646, 'Artifact');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES (646, 1, 'discards', 'any', 'you');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (646, 2, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, link,
                          token_card_id, condition, condition_filter) VALUES
    (646, 1, 'triggered', 'exile_it_from_graveyard', 0, 'none', 1, 1, 'exiled_with_source', NULL, NULL, NULL),
    (646, 1, 'activated', 'linked_to_graveyard', 0, 'none', 2, NULL, NULL, NULL, NULL, NULL),
    (646, 2, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, 109, 'target_card_matches', 'land');

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (647, 'Void Reaper', '{B}{B}', 'If a card would be put into an opponent''s graveyard from anywhere, instead exile it with a void counter on it. {T}, Sacrifice this creature: Choose an exiled card an opponent owns with a void counter on it. You may play it this turn without paying its mana cost.', 3, 2);
INSERT INTO card_types VALUES (647, 'Creature');
INSERT INTO card_zone_replacements (card_id, position, kind, exile_counter)
    VALUES (647, 1, 'exile_opponents_graveyard_cards', 'void');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (647, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (647, 1, 'activated', 'play_marked_exiled', 0, 'none', 1, 'void');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (648, 'Eager Start', '{2}{G}', 'If this spell is the first spell you''ve cast this game, you may cast it without paying its mana cost. Draw a card.');
INSERT INTO card_types VALUES (648, 'Sorcery');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, condition)
    VALUES (648, 1, 'alternative', '', 'first_spell_this_game');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (648, 1, 'cast', 'draw', 1, 'you');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (649, 'Sorting Rite', '{X}{U}', 'Draw X cards, then discard X cards. Create a Squire token for each card type among cards discarded this way.');
INSERT INTO card_types VALUES (649, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, amount_from, token_card_id)
VALUES
    (649, 1, 'cast', 'draw', 0, 'you', 1, NULL, NULL),
    (649, 2, 'cast', 'discard', 0, 'you', 1, NULL, NULL),
    (649, 3, 'cast', 'create_token', 0, 'you', NULL, 'discarded_card_types', 109);

INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (650, 'Tinker Adept', '{1}{U}', 'Tap an untapped artifact you control: Add {U}. {1}: Shuffle your library.', 1, 1);
INSERT INTO card_types VALUES (650, 'Creature');
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, tap_filter)
    VALUES (650, 1, 0, '{U}', 'artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (650, 2, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (650, 1, 'activated', 'shuffle_library', 0, 'you', 2);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (651, 'Gloom Tide', '{B}', 'Enters with three -1/-1 counters. Whenever one or more permanent cards are put into your graveyard while it has a -1/-1 counter on it, remove a -1/-1 counter from it.', 4, 4);
INSERT INTO card_types VALUES (651, 'Creature');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (651, '-1/-1', 3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, once_per_batch, if_source_counter)
    VALUES (651, 1, 'put_into_graveyard', 'any', 'you', 'nontoken creature|nontoken artifact|nontoken land', 1, '-1/-1');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (651, 1, 'triggered', 'remove_counters', 1, 'self', 1, '-1/-1');

INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (660, 'Bare Spark', '{R}', 'Damage can''t be prevented this turn. Bare Spark deals 2 damage to any target.');
INSERT INTO card_types VALUES (660, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (660, 1, 'cast', 'damage_cant_be_prevented', 0, 'none'),
    (660, 2, 'cast', 'damage', 2, 'any');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (661, 'Grudge Totem', '{3}{B}', 'When this creature enters, for each opponent, choose a nonland permanent that player controls. Destroy one of them chosen at random.', 2, 2);
INSERT INTO card_types VALUES (661, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (661, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter)
    VALUES (661, 1, 'triggered', 'destroy_chosen_random', 0, 'each_opponent', 1, 'nonland');
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (662, 'Counter Keeper', '{2}', 'Whenever a creature you control with a +1/+1 counter on it leaves the battlefield, create a Squire token for each +1/+1 counter on it.');
INSERT INTO card_types VALUES (662, 'Artifact');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (662, 1, 'leaves_battlefield', 'any', 'creature you_control +1/+1_counter');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, counter_kind,
                          token_card_id)
    VALUES (662, 1, 'triggered', 'create_token', 0, 'you', 1, 'event_counters', '+1/+1', 109);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (663, 'Slim Tinker', '{1}{U}', 'Activated abilities of artifact tokens you control cost {1} less to activate.', 1, 1);
INSERT INTO card_types VALUES (663, 'Creature');
INSERT INTO card_static_abilities (card_id, position, effect, amount, object_filter, no_minimum)
    VALUES (663, 1, 'ability_cost_reduction', 1, 'artifact token', 1);
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (664, 'Lanky Sage', '{2}{U}', 'When this creature enters, draw a card for each creature you control with toughness greater than its power. {U}: This creature assigns combat damage equal to its toughness rather than its power this turn.', 0, 3);
INSERT INTO card_types VALUES (664, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (664, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (664, 2, '{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, count_filter)
VALUES
    (664, 1, 'triggered', 'draw', 0, 'you', 1, 'count', 'creature you_control toughness>power'),
    (664, 1, 'activated', 'assigns_damage_by_toughness', 0, 'self', 2, NULL, NULL);
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (665, 'Spell Watcher', '{1}{U}', 'Whenever a creature spell you control becomes the target of a spell or ability an opponent controls, draw a card.');
INSERT INTO card_types VALUES (665, 'Enchantment');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player)
    VALUES (665, 1, 'spell_becomes_target', 'any', 'creature you_control', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (665, 1, 'triggered', 'draw', 1, 'you', 1);
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (666, 'Stack Snap', '{1}{U}', 'Counter target spell, activated ability, or triggered ability. Its controller draws a card.');
INSERT INTO card_types VALUES (666, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (666, 1, 'cast', 'counter', 0, 'spell_or_ability'),
    (666, 2, 'cast', 'draw', 1, 'target_controller');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (667, 'Lasting Lamb', '{1}{W}', 'When this creature dies, if it was a creature, return it to the battlefield under its owner''s control. It''s an enchantment. (It''s not a creature.)', 2, 1);
INSERT INTO card_types VALUES (667, 'Enchantment'), (667, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone)
    VALUES (667, 1, 'put_into_graveyard', 'self', 'creature', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_not_creature)
    VALUES (667, 1, 'triggered', 'return_it_from_graveyard', 0, 'none', 1, 1);
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (668, 'Hushed Hall', '{1}{G}', 'Spells you control can''t be countered.');
INSERT INTO card_types VALUES (668, 'Enchantment');
INSERT INTO card_static_abilities (card_id, position, effect, player) VALUES (668, 1, 'spells_cant_be_countered', 'you');
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness) VALUES
    (669, 'Grave Brute', '{1}{G}', 'At the beginning of combat on your turn, this creature attacks the defending player this combat if able and gets +1/+1 until end of turn for each card type among cards in your graveyard.', 1, 1);
INSERT INTO card_types VALUES (669, 'Creature');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (669, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_power, continuous_toughness, amount_from) VALUES
    (669, 1, 'triggered', 'attacks_player_this_combat', 0, 'self', 1, NULL, NULL, NULL, NULL),
    (669, 2, 'triggered', 'apply_continuous', 0, 'self', 1, 'adjust_stats', 1, 1, 'graveyard_card_types');
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (670, 'Dormant Lantern', '{2}', '{3}, {T}: This artifact gains "At the beginning of your end step, you gain 1 life."');
INSERT INTO card_types VALUES (670, 'Artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (670, 1, '{3}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, gained)
    VALUES (670, 2, 'step_begins', 'any', 'you', 'end', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (670, 1, 'activated', 'gain_ability', 1, 'self', 1),
    (670, 1, 'triggered', 'gain_life', 1, 'you', 2);
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES
    (671, 'Ash Offering', '{R}', 'Until end of turn, artifacts you control gain "Sacrifice this artifact: Add {R}."');
INSERT INTO card_types VALUES (671, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target, mana, count_filter)
    VALUES (671, 1, 'cast', 'grant_sacrifice_mana', 0, 'you', '{R}', 'artifact');
COMMIT;
