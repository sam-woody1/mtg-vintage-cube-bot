
-- Stage 7 part 4 (lane L)
-- Tokens: Human Soldier (white 1/1), Otter (blue and red 1/1 with prowess).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3080, 'Human Soldier', '', 1, 1),
    (3081, 'Otter', 'Prowess', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3080, 'Creature'), (3081, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3080, 'Human'), (3080, 'Soldier'), (3081, 'Otter');
INSERT INTO token_cards (card_id, colors) VALUES (3080, 'W'), (3081, 'UR');
INSERT INTO card_keywords (card_id, keyword) VALUES (3081, 'prowess');

-- Cosmogrand Zenith: Whenever you cast your second spell each turn, choose one —
-- • Create two 1/1 white Human Soldier creature tokens.
-- • Put a +1/+1 counter on each creature you control.
INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1022, 1, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1022, 1, 'cast', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, token_card_id, mode) VALUES
    (1022, 1, 'triggered', 'create_token', 2, 'you', 1, NULL, NULL, 3080, 1),
    (1022, 2, 'triggered', 'put_counters', 1, 'each_creature', 1, 'you_control', '+1/+1', NULL, 2);

-- Cori-Steel Cutter: Equipped creature gets +1/+1 and has trample and haste. / Flurry — Whenever
-- you cast your second spell each turn, create a 1/1 white Monk creature token with prowess. You
-- may attach this Equipment to it. / Equip {1}{R}
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (1245, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 1, 1),
    (1245, 2, 'grant_keyword', 'attached', 'grant_keyword', 'trample', NULL, NULL),
    (1245, 3, 'grant_keyword', 'attached', 'grant_keyword', 'haste', NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1245, 1, '{1}{R}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1245, 2, 'cast', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id, optional) VALUES
    (1245, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL, NULL),
    (1245, 1, 'triggered', 'create_token', 1, 'you', 2, NULL, 3002, NULL),
    (1245, 2, 'triggered', 'attach', 0, 'created_token', 2, NULL, NULL, 1);

-- Thor, God of Thunder: Flying / When Thor enters, exile target Equipment, instant, or sorcery
-- card from your graveyard. Until the end of your next turn, you may play that card. / Whenever
-- you cast a noncreature spell, Thor deals damage equal to that spell's mana value to any target.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1222, 1, 'enters', 'self', 'any', NULL),
    (1222, 2, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          then_play, then_play_until, amount_from) VALUES
    (1222, 1, 'triggered', 'exile_graveyard_card', 0, 'own_graveyard_card', 1, 'Equipment|instant|sorcery', 'play',
         'end_of_your_next_turn', NULL),
    (1222, 1, 'triggered', 'damage', 0, 'any', 2, NULL, NULL, NULL, 'event_amount');

-- Professor Dellian Fel: +2: You gain 3 life. / 0: You draw a card and lose 1 life. / −3: Destroy
-- target creature. / −6: You get an emblem with "Whenever you gain life, target opponent loses
-- that much life."
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1423, 1, '', 2), (1423, 2, '', 0), (1423, 3, '', -3), (1423, 4, '', -6);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, granted)
    VALUES (1423, 5, 'gains_life', 'any', 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (1423, 1, 'activated', 'gain_life', 3, 'you', 1, NULL),
    (1423, 1, 'activated', 'draw', 1, 'you', 2, NULL),
    (1423, 2, 'activated', 'lose_life', 1, 'you', 2, NULL),
    (1423, 1, 'activated', 'destroy', 0, 'creature', 3, NULL),
    (1423, 1, 'activated', 'create_emblem', 5, 'you', 4, NULL),
    (1423, 1, 'triggered', 'lose_life', 0, 'target_opponent', 5, 'event_amount');

-- Chandra, Torch of Defiance: +1: Exile the top card of your library. You may cast that card. If
-- you don't, Chandra deals 2 damage to each opponent. / +1: Add {R}{R}. / −3: Chandra deals 4
-- damage to target creature. / −7: You get an emblem with "Whenever you cast a spell, this emblem
-- deals 5 damage to any target."
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1225, 1, '', 1), (1225, 2, '', 1), (1225, 3, '', -3), (1225, 4, '', -7);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, granted)
    VALUES (1225, 5, 'cast', 'any', 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition,
                          mana) VALUES
    (1225, 1, 'activated', 'exile_library_top', 1, 'you', 1, NULL, NULL, NULL),
    (1225, 2, 'activated', 'cast_exiled', 0, 'you', 1, 1, NULL, NULL),
    (1225, 3, 'activated', 'damage', 2, 'each_opponent', 1, NULL, 'if_you_didnt', NULL),
    (1225, 1, 'activated', 'add_mana', 0, 'you', 2, NULL, NULL, '{R}{R}'),
    (1225, 1, 'activated', 'damage', 4, 'creature', 3, NULL, NULL, NULL),
    (1225, 1, 'activated', 'create_emblem', 5, 'you', 4, NULL, NULL, NULL),
    (1225, 1, 'triggered', 'damage', 5, 'any', 5, NULL, NULL, NULL);

-- Wrenn and Six: +1: Return up to one target land card from your graveyard to your hand. / −1:
-- Wrenn and Six deals 1 damage to any target. / −7: You get an emblem with "Instant and sorcery
-- cards in your graveyard have retrace."
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1397, 1, '', 1), (1397, 2, '', -1), (1397, 3, '', -7);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional) VALUES
    (1397, 1, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 1, 'land', 1),
    (1397, 1, 'activated', 'damage', 1, 'any', 2, NULL, NULL),
    (1397, 1, 'activated', 'graveyard_retrace', 0, 'you', 3, NULL, NULL);

-- Dack Fayden: +1: Target player draws two cards, then discards two cards. / −2: Gain control of
-- target artifact. / −6: You get an emblem with "Whenever you cast a spell that targets one or
-- more permanents, gain control of those permanents."
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1414, 1, '', 1), (1414, 2, '', -2), (1414, 3, '', -6);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, granted, targets_permanent)
    VALUES (1414, 4, 'cast', 'any', 'you', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1414, 1, 'activated', 'draw', 2, 'player', 1, NULL),
    (1414, 2, 'activated', 'discard', 2, 'target_controller', 1, NULL),
    (1414, 1, 'activated', 'change_control', 0, 'permanent', 2, 'artifact'),
    (1414, 1, 'activated', 'create_emblem', 4, 'you', 3, NULL),
    (1414, 1, 'triggered', 'change_control', 0, 'event_targets', 4, NULL);

-- Jace, the Mind Sculptor: +2: Look at the top card of target player's library. You may put that
-- card on the bottom of that player's library. / 0: Draw three cards, then put two cards from
-- your hand on top of your library in any order. / −1: Return target creature to its owner's
-- hand. / −12: Exile all cards from target player's library, then that player shuffles their
-- hand into their library.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1091, 1, '', 2), (1091, 2, '', 0), (1091, 3, '', -1), (1091, 4, '', -12);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional) VALUES
    (1091, 1, 'activated', 'look_library_top', 0, 'player', 1, NULL),
    (1091, 2, 'activated', 'top_to_bottom', 0, 'target_controller', 1, 1),
    (1091, 1, 'activated', 'draw', 3, 'you', 2, NULL),
    (1091, 2, 'activated', 'hand_to_library_top', 2, 'you', 2, NULL),
    (1091, 1, 'activated', 'return_to_hand', 0, 'creature', 3, NULL),
    (1091, 1, 'activated', 'exile_library', 0, 'player', 4, NULL),
    (1091, 2, 'activated', 'shuffle_hand_into_library', 0, 'target_controller', 4, NULL);

-- Elspeth, Storm Slayer: If one or more tokens would be created under your control, twice that
-- many of those tokens are created instead. / +1: Create a 1/1 white Soldier creature token. /
-- 0: Put a +1/+1 counter on each creature you control. Those creatures gain flying until your
-- next turn. / −3: Destroy target creature an opponent controls with mana value 3 or greater.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1039, 1, 'double_tokens');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1039, 1, '', 1), (1039, 2, '', 0), (1039, 3, '', -3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, token_card_id, continuous_operation, continuous_argument,
                          until_your_next_turn) VALUES
    (1039, 1, 'activated', 'create_token', 1, 'you', 1, NULL, NULL, 3014, NULL, NULL, NULL),
    (1039, 1, 'activated', 'put_counters', 1, 'each_creature', 2, 'you_control', '+1/+1', NULL, NULL, NULL, NULL),
    (1039, 2, 'activated', 'apply_continuous', 0, 'each_creature', 2, 'you_control', NULL, NULL, 'grant_keyword',
         'flying', 1),
    (1039, 1, 'activated', 'destroy', 0, 'creature', 3, 'opponent_controls mv>=3', NULL, NULL, NULL, NULL, NULL);

-- Sage of the Skies: When you cast this spell, if you've cast another spell this turn, copy this
-- spell. (The copy becomes a token.) / Flying, lifelink
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, min_nth_this_turn)
    VALUES (1028, 1, 'cast', 'self', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1028, 1, 'triggered', 'copy_spell', 1, 'you', 1);

-- Liliana of the Veil: +1: Each player discards a card. / −2: Target player sacrifices a
-- creature. / −6: Separate all permanents target player controls into two piles. That player
-- sacrifices all permanents in the pile of their choice.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1152, 1, '', 1), (1152, 2, '', -2), (1152, 3, '', -6);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter) VALUES
    (1152, 1, 'activated', 'discard', 1, 'each_player', 1, NULL),
    (1152, 1, 'activated', 'sacrifice', 1, 'player', 2, 'creature'),
    (1152, 1, 'activated', 'separate_piles', 0, 'player', 3, NULL);

-- Stormchaser's Talent: (Gain the next level as a sorcery to add its ability.) / When this Class
-- enters, create a 1/1 blue and red Otter creature token with prowess. / {3}{U}: Level 2 / When
-- this Class becomes level 2, return target instant or sorcery card from your graveyard to your
-- hand. / {5}{U}: Level 3 / Whenever you cast an instant or sorcery spell, create a 1/1 blue and
-- red Otter creature token with prowess.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, level_up) VALUES
    (1131, 2, '{3}{U}', 1, 2), (1131, 3, '{5}{U}', 1, 3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, class_level) VALUES
    (1131, 1, 'enters', 'self', 'any', NULL, 0),
    (1131, 4, 'becomes_level', 'self', 'any', NULL, 2),
    (1131, 5, 'cast', 'any', 'you', 'instant|sorcery', 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id) VALUES
    (1131, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, 3081),
    (1131, 1, 'activated', 'gain_level', 2, 'none', 2, NULL, NULL),
    (1131, 1, 'activated', 'gain_level', 3, 'none', 3, NULL, NULL),
    (1131, 1, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 4, 'instant|sorcery', NULL),
    (1131, 1, 'triggered', 'create_token', 1, 'you', 5, NULL, 3081);
