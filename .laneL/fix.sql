-- Fixture cards 420-428, Stage 7 part 4 (lane L): spell-count triggers, emblems and planeswalkers.
-- Drill Marshal (420) has a modal triggered ability; Hooked Glaive (421) attaches itself to the
-- token it creates; Tally Giant (422) reads the mana value of the spell cast and Tithe Collector
-- (423) the life gained. Wild Archivist (424) casts the card it exiles as its ability resolves and
-- makes the retrace and "gain control of those permanents" emblems; Tide Reader (425) handles a
-- library's top card, a whole library and two piles. Token Foundry (426) doubles tokens, a copy of
-- Sky Echo (427) becomes a token, and Apprentice Path (428) is a Class.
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
INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (420, 1, 1);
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

COMMIT;
