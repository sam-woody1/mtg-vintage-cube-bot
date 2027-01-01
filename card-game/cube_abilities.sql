BEGIN TRANSACTION;

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1093, 1, 'cast', 'draw', 3, 'player');

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1101, 1, 'cast', 'counter', 0, 'spell');

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1180, 1, 'cast', 'draw', 2, 'you'),
           (1180, 2, 'cast', 'lose_life', 2, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1218, 1, 'enters', 'damage', 4, 'creature');

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1228, 1, 'cast', 'damage', 3, 'any');

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1239, 1, 'cast', 'damage', 4, 'creature');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1244, 1, '{R}', 0, 'source'), (1244, 2, '{1}', 0, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1244, 1, 'activated', 'damage', 2, 'any', 1),
           (1244, 1, 'activated', 'draw', 1, 'you', 2);

UPDATE cards SET produces = '{W}' WHERE id IN (1252, 1329);
UPDATE cards SET produces = '{U}' WHERE id = 1331;
UPDATE cards SET produces = '{B}' WHERE id = 1327;
UPDATE cards SET produces = '{R}' WHERE id = 1330;
UPDATE cards SET produces = '{G}' WHERE id IN (1255, 1259, 1326);
UPDATE cards SET produces = '{C}{C}' WHERE id = 1345;
UPDATE cards SET produces = '{C}' WHERE id = 1349;

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1337, 1, '{2}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, target, ability_index, search_type)
    VALUES (1337, 1, 'activated', 'search_library', 'you', 1, 'Land');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1346, 1, '', 1, 'source'), (1346, 2, '{1}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1346, 1, 'enters', 'exile_graveyard_card', 0, 'graveyard_card', 1),
           (1346, 1, 'activated', 'exile_graveyard', 0, 'each_opponent', 1),
           (1346, 1, 'activated', 'draw', 1, 'you', 2);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1349, 1, '{1}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1349, 1, 'activated', 'draw', 1, 'you', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1382, 1, 'enters', 'draw', 1, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1411, 1, 'cast', 'destroy', 0, 'permanent');

INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES
    (1452, 1, 'pay_life_or_enter_tapped', 2),
    (1462, 1, 'pay_life_or_enter_tapped', 2),
    (1466, 1, 'pay_life_or_enter_tapped', 2),
    (1471, 1, 'pay_life_or_enter_tapped', 2),
    (1480, 1, 'pay_life_or_enter_tapped', 2),
    (1483, 1, 'pay_life_or_enter_tapped', 2),
    (1489, 1, 'pay_life_or_enter_tapped', 2),
    (1495, 1, 'pay_life_or_enter_tapped', 2),
    (1500, 1, 'pay_life_or_enter_tapped', 2),
    (1504, 1, 'pay_life_or_enter_tapped', 2);

UPDATE cards SET produces = '{C}' WHERE id IN (1354, 1355, 1356, 1357, 1358, 1359);
INSERT INTO card_mana_abilities (card_id, ability_index, produces, self_damage) VALUES
    (1354, 1, '{R}|{W}', 1),
    (1355, 1, '{U}|{R}', 1),
    (1356, 1, '{G}|{U}', 1),
    (1357, 1, '{U}|{B}', 1),
    (1358, 1, '{B}|{R}', 1),
    (1359, 1, '{W}|{U}', 1);

INSERT INTO card_mana_abilities (card_id, ability_index, life, produces) VALUES
    (1476, 1, 1, '{G}|{W}'),
    (1486, 1, 1, '{W}|{B}'),
    (1487, 1, 1, '{U}|{R}'),
    (1494, 1, 1, '{B}|{G}'),
    (1501, 1, 1, '{R}|{W}'),
    (1508, 1, 1, '{G}|{U}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice) VALUES
    (1476, 1, '{1}', 1, 'source'),
    (1486, 1, '{1}', 1, 'source'),
    (1487, 1, '{1}', 1, 'source'),
    (1494, 1, '{1}', 1, 'source'),
    (1501, 1, '{1}', 1, 'source'),
    (1508, 1, '{1}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1476, 1, 'activated', 'draw', 1, 'you', 1),
    (1486, 1, 'activated', 'draw', 1, 'you', 1),
    (1487, 1, 'activated', 'draw', 1, 'you', 1),
    (1494, 1, 'activated', 'draw', 1, 'you', 1),
    (1501, 1, 'activated', 'draw', 1, 'you', 1),
    (1508, 1, 'activated', 'draw', 1, 'you', 1);

INSERT INTO card_mana_abilities (card_id, ability_index, life, produces) VALUES (1533, 1, 1, '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1253, 1, '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_source, produces)
    VALUES (1318, 1, 1, '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}');

INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_source, produces) VALUES (1322, 1, 1, '{W}|{U}|{B}|{R}|{G}');

UPDATE cards SET produces = '{B}' WHERE id = 1465;
UPDATE cards SET produces = '{R}' WHERE id = 1473;
UPDATE cards SET produces = '{B}' WHERE id = 1481;
UPDATE cards SET produces = '{W}' WHERE id = 1502;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument) VALUES
    (1465, 1, '{R}', 'control_subtype', 'Swamp|Mountain'),
    (1473, 1, '{G}', 'control_subtype', 'Mountain|Forest'),
    (1481, 1, '{W}', 'control_subtype', 'Plains|Swamp'),
    (1502, 1, '{R}', 'control_subtype', 'Mountain|Plains');

UPDATE cards SET produces = '{C}' WHERE id IN (1451, 1458, 1467, 1474, 1475);
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition) VALUES
    (1451, 1, '{W}|{U}', 'entered_this_turn_or_control_basic'),
    (1458, 1, '{U}|{B}', 'entered_this_turn_or_control_basic'),
    (1467, 1, '{B}|{R}', 'entered_this_turn_or_control_basic'),
    (1474, 1, '{R}|{G}', 'entered_this_turn_or_control_basic'),
    (1475, 1, '{G}|{W}', 'entered_this_turn_or_control_basic');

INSERT INTO card_mana_abilities (card_id, ability_index, produces, self_damage) VALUES (1520, 1, '{C}{C}', 2);

UPDATE cards SET produces = '{C}' WHERE id = 1532;
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, condition)
    VALUES (1532, 1, 1, 'exactly_seven_cards_in_hand');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1532, 1, 'activated', 'draw', 1, 'you', 1);

INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, exile_from_hand, produces)
    VALUES (1215, 1, 0, 1, '{R}'), (1274, 1, 0, 1, '{G}');

INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES
    (1454, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1457, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1464, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1470, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1478, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1482, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1488, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1493, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1498, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),
    (1503, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0);
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES
    (1454, 1, '{W}|{U}'),
    (1457, 1, '{U}|{B}'),
    (1464, 1, '{B}|{R}'),
    (1470, 1, '{R}|{G}'),
    (1478, 1, '{G}|{W}'),
    (1482, 1, '{W}|{B}'),
    (1488, 1, '{U}|{R}'),
    (1493, 1, '{B}|{G}'),
    (1498, 1, '{R}|{W}'),
    (1503, 1, '{G}|{U}');

INSERT INTO card_zone_replacements (card_id, position, kind, life)
    VALUES (1544, 1, 'enter_tapped_unless_first_three_turns', 0);
UPDATE cards SET produces = '{C}' WHERE id = 1544;
INSERT INTO card_mana_abilities (card_id, ability_index, life, produces) VALUES (1544, 1, 1, '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice, life) VALUES
    (1522, 1, 1, 'source', 1),
    (1523, 1, 1, 'source', 1),
    (1527, 1, 1, 'source', 1),
    (1534, 1, 1, 'source', 1),
    (1536, 1, 1, 'source', 1),
    (1539, 1, 1, 'source', 1),
    (1541, 1, 1, 'source', 1),
    (1549, 1, 1, 'source', 1),
    (1551, 1, 1, 'source', 1),
    (1552, 1, 1, 'source', 1),
    (1540, 1, 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, target, ability_index, search_type,
                          search_supertype, search_subtype, search_destination, search_enters_tapped) VALUES
    (1522, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Mountain|Plains', 'battlefield', 0),
    (1523, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Swamp|Mountain', 'battlefield', 0),
    (1527, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Plains|Island', 'battlefield', 0),
    (1534, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Plains|Swamp', 'battlefield', 0),
    (1536, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Forest|Island', 'battlefield', 0),
    (1539, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Island|Swamp', 'battlefield', 0),
    (1541, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Island|Mountain', 'battlefield', 0),
    (1549, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Swamp|Forest', 'battlefield', 0),
    (1551, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Forest|Plains', 'battlefield', 0),
    (1552, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Mountain|Forest', 'battlefield', 0),
    (1540, 1, 'activated', 'search_library', 'you', 1, 'Land', 'Basic', NULL, 'battlefield', 0);

INSERT INTO card_effects (card_id, position, event, action, amount, target, mana)
    VALUES (1154, 1, 'cast', 'add_mana', 0, 'you', '{B}{B}{B}');

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1165, 1, 'cast', 'adjust_stats', -5, 'creature');

UPDATE cards SET produces = '{C}' WHERE id = 1459;
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, produces)
    VALUES (1459, 1, '{U/B}', '{U}{U}|{U}{B}|{B}{B}');

INSERT INTO card_effects (card_id, position, event, action, amount, target, mana) VALUES
    (1394, 1, 'cast', 'add_mana', 0, 'you', '{W}{W}|{W}{U}|{W}{B}|{W}{R}|{W}{G}|{U}{U}|{U}{B}|{U}{R}|{U}{G}|{B}{B}|{B}{R}|{B}{G}|{R}{R}|{R}{G}|{G}{G}'),
    (1394, 2, 'cast', 'draw', 1, 'you', NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, mana, condition) VALUES
    (1160, 1, 'cast', 'add_mana', 0, 'you', '{B}{B}{B}', 'no_threshold'),
    (1160, 2, 'cast', 'add_mana', 0, 'you', '{B}{B}{B}{B}{B}', 'threshold');

INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x)
    VALUES (1172, 1, 'cast', 'discard_random', 0, 'player', 1);

INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES
    (1509, 1, 'enter_tapped', 0),
    (1510, 1, 'enter_tapped', 0),
    (1511, 1, 'enter_tapped', 0),
    (1512, 1, 'enter_tapped', 0),
    (1513, 1, 'enter_tapped', 0),
    (1514, 1, 'enter_tapped', 0),
    (1515, 1, 'enter_tapped', 0),
    (1516, 1, 'enter_tapped', 0),
    (1517, 1, 'enter_tapped', 0),
    (1518, 1, 'enter_tapped', 0);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES
    (1509, 1, '{3}', 1),
    (1510, 1, '{3}', 1),
    (1511, 1, '{3}', 1),
    (1512, 1, '{3}', 1),
    (1513, 1, '{3}', 1),
    (1514, 1, '{3}', 1),
    (1515, 1, '{3}', 1),
    (1516, 1, '{3}', 1),
    (1517, 1, '{3}', 1),
    (1518, 1, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1509, 1, 'activated', 'draw', 1, 'you', 1),
    (1510, 1, 'activated', 'draw', 1, 'you', 1),
    (1511, 1, 'activated', 'draw', 1, 'you', 1),
    (1512, 1, 'activated', 'draw', 1, 'you', 1),
    (1513, 1, 'activated', 'draw', 1, 'you', 1),
    (1514, 1, 'activated', 'draw', 1, 'you', 1),
    (1515, 1, 'activated', 'draw', 1, 'you', 1),
    (1516, 1, 'activated', 'draw', 1, 'you', 1),
    (1517, 1, 'activated', 'draw', 1, 'you', 1),
    (1518, 1, 'activated', 'draw', 1, 'you', 1);

UPDATE cards SET produces = '{C}{C}{C}' WHERE id IN (1347, 1362);
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1347, 1, 'doesnt_untap', 'self'),
    (1362, 1, 'doesnt_untap', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1347, 1, '{4}'), (1362, 1, '{3}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1347, 1, 'activated', 'untap_source', 0, 'none', 1),
    (1362, 1, 'activated', 'untap_source', 0, 'none', 1);

INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument)
    VALUES (1328, 1, '{W}|{U}|{B}|{R}|{G}', 'control_artifacts_at_least', '3');

INSERT INTO card_mana_abilities (card_id, ability_index, produces, multiplier) VALUES
    (1528, 1, '{G}', 'creatures_you_control'),
    (1546, 1, '{U}', 'artifacts_you_control');

INSERT INTO card_mana_abilities (card_id, ability_index, produces, spend_restriction)
    VALUES (1535, 1, '{C}{C}{C}', 'artifact_spells');

UPDATE cards SET produces = '{C}' WHERE id = 1254;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, spend_restriction)
    VALUES (1254, 1, '{W}|{U}|{B}|{R}|{G}', 'legendary_spells_uncounterable');

INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1320, 1, '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, sacrifice_source, discard_hand, produces)
    VALUES (1321, 1, 0, 1, 1, '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}');

INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, sacrifice_source, produces)
    VALUES (1335, 1, '{1}', 1, '{W}|{U}|{B}|{R}|{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1335, 1, 'put_into_graveyard_from_battlefield', 'draw', 1, 'you');


UPDATE cards SET produces = '{C}' WHERE id = 1545;
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1545, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1545, 1, 'activated', 'destroy', 0, 'permanent', 1, 'land');

UPDATE cards SET produces = '{C}' WHERE id = 1550;
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1550, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1550, 1, 'activated', 'destroy', 0, 'permanent', 1, 'nonbasic land');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1153, 1, 'cast', 'destroy', 0, 'creature', 'power+toughness<=5');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1049, 1, 'cast', 'exile', 0, 'permanent', 'artifact|enchantment|creature power>=4');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1098, 1, 'cast', 'counter', 0, 'spell', 'creature power<=2|creature toughness<=2');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1175, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 'mv<=3');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1175, 1, '{2}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1175, 1, 'activated', 'draw', 1, 'you', 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES (1256, 1, '{G}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1256, 1, 'dies', 'gain_life', 2, 'you', 1, NULL),
    (1256, 1, 'activated', 'exile', 0, 'permanent', 1, 'noncreature artifact|noncreature enchantment');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1031, 1, '{1}{W}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1031, 1, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 1, 'artifact mv<=1');

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1238, 1, 'cast', 'damage', 2, 'any');
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (1238, '{4}{R}', 1);


INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1178, 1, 'cast', 'search_library', 0, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination) VALUES
    (1158, 1, 'cast', 'search_library', 0, 'you', 'library_top'),
    (1158, 2, 'cast', 'lose_life', 2, 'you', NULL),
    (1170, 1, 'cast', 'search_library', 0, 'you', 'library_top'),
    (1170, 2, 'cast', 'lose_life', 2, 'you', NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination)
    VALUES (1155, 1, 'cast', 'search_library', 0, 'you', 'graveyard');

INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination, search_filter) VALUES
    (1040, 1, 'cast', 'search_library', 0, 'you', 'library_top', 'artifact|enchantment'),
    (1095, 1, 'cast', 'search_library', 0, 'you', 'library_top', 'instant|sorcery');

INSERT INTO card_effects (card_id, position, event, action, amount, target, search_filter, optional) VALUES
    (1077, 1, 'enters', 'search_library', 0, 'you', 'instant mv<=2|sorcery mv<=2', 1),
    (1079, 1, 'enters', 'search_library', 0, 'you', 'artifact mv<=1', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_supertype,
                          optional)
    VALUES (1265, 1, 'enters', 'search_library', 0, 'you', 'Land', 'Basic', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1123, 1, 'cast', 'draw', 3, 'you');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1123, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_subtype)
    VALUES (1123, 1, 'activated', 'search_library', 0, 'you', 1, 'Island');


INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES
    (1453, 1, 'enter_tapped', 0),
    (1460, 1, 'enter_tapped', 0),
    (1468, 1, 'enter_tapped', 0),
    (1469, 1, 'enter_tapped', 0),
    (1477, 1, 'enter_tapped', 0),
    (1485, 1, 'enter_tapped', 0),
    (1490, 1, 'enter_tapped', 0),
    (1496, 1, 'enter_tapped', 0),
    (1497, 1, 'enter_tapped', 0),
    (1505, 1, 'enter_tapped', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1453, 1, 'enters', 'surveil', 1, 'you'),
    (1460, 1, 'enters', 'surveil', 1, 'you'),
    (1468, 1, 'enters', 'surveil', 1, 'you'),
    (1469, 1, 'enters', 'surveil', 1, 'you'),
    (1477, 1, 'enters', 'surveil', 1, 'you'),
    (1485, 1, 'enters', 'surveil', 1, 'you'),
    (1490, 1, 'enters', 'surveil', 1, 'you'),
    (1496, 1, 'enters', 'surveil', 1, 'you'),
    (1497, 1, 'enters', 'surveil', 1, 'you'),
    (1505, 1, 'enters', 'surveil', 1, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1117, 1, 'cast', 'scry', 2, 'you'),
    (1117, 2, 'cast', 'draw', 1, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target, look_shuffle) VALUES
    (1116, 1, 'cast', 'look_arrange', 3, 'you', 1),
    (1116, 2, 'cast', 'draw', 1, 'you', NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take)
    VALUES (1120, 1, 'cast', 'look_take', 5, 'you', 2);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES
    (1343, 1, '{1}', 0),
    (1343, 2, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1343, 1, 'activated', 'look_arrange', 3, 'you', 1),
    (1343, 1, 'activated', 'draw', 1, 'you', 2),
    (1343, 2, 'activated', 'source_to_library_top', 0, 'none', 2);


INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1115, 1, 'cast', 'look_hand', 0, 'player'),
    (1115, 2, 'cast', 'draw', 1, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter)
    VALUES (1169, 1, 'cast', 'discard_chosen', 1, 'target_opponent', 'noncreature nonland');

INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter)
    VALUES (1171, 1, 'cast', 'discard_chosen', 1, 'player', 'nonland mv<=3');

INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter) VALUES
    (1174, 1, 'cast', 'discard_chosen', 1, 'player', 'nonland'),
    (1174, 2, 'cast', 'lose_life', 2, 'you', NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1179, 1, 'cast', 'discard_random', 2, 'player');

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1237, 1, 'cast', 'draw', 2, 'you'),
    (1237, 2, 'cast', 'discard', 2, 'you');
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (1237, '{2}{R}', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1242, 1, 'cast', 'discard_hand', 0, 'each_player'),
    (1242, 2, 'cast', 'draw', 7, 'each_player');

INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x) VALUES
    (1413, 1, 'cast', 'damage', 0, 'any', 1),
    (1413, 2, 'cast', 'draw', 2, 'you', NULL),
    (1413, 3, 'cast', 'discard', 1, 'you', NULL);

INSERT INTO card_mana_abilities (card_id, ability_index, produces)
    VALUES (1442, 1, '{U}{U}|{U}{B}|{U}{R}|{B}{B}|{B}{R}|{R}{R}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source)
    VALUES (1442, 1, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1442, 1, 'activated', 'draw', 2, 'you', 1),
    (1442, 2, 'activated', 'discard', 1, 'you', 1);


INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, unless_pays)
    VALUES (1097, 1, 'cast', 'counter', 0, 'spell', 'noncreature', '{2}');

INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1106, 1, 'cast', 'counter', 0, 'spell', '{3}');

INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1108, 1, 'cast', 'counter', 0, 'spell', '{2}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1108, 1, '{2}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1108, 1, 'activated', 'draw', 1, 'you', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays, spell_destination)
    VALUES (1375, 1, 'cast', 'counter', 0, 'spell', '{3}', 'exile');

INSERT INTO card_effects (card_id, position, event, action, amount, target, spell_destination)
    VALUES (1107, 1, 'cast', 'counter', 0, 'spell', 'library_top');

INSERT INTO card_effects (card_id, position, event, action, amount, target, spell_destination) VALUES
    (1109, 1, 'cast', 'counter', 0, 'spell', 'hand'),
    (1109, 2, 'cast', 'draw', 1, 'you', NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1044, 1, 'cast', 'return_to_hand', 0, 'spell'),
    (1044, 2, 'cast', 'draw', 1, 'you');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES
    (1128, 1, '{U}', 'source'),
    (1128, 2, '{1}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1128, 1, 'activated', 'return_to_hand', 0, 'creature', 1),
    (1128, 1, 'activated', 'draw', 1, 'you', 2);

UPDATE cards SET produces = '{W}' WHERE id = 1531;
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (1531, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1531, 1, 'activated', 'return_to_hand', 0, 'creature', 1, 'legendary');

INSERT INTO card_additional_costs (card_id, position, kind, filter) VALUES (1122, 1, 'sacrifice', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_destination)
    VALUES (1122, 1, 'cast', 'search_library', 0, 'you', 'Artifact', 'battlefield');

INSERT INTO card_additional_costs (card_id, position, kind, filter) VALUES (1303, 1, 'sacrifice', 'creature green');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_filter, search_destination)
    VALUES (1303, 1, 'cast', 'search_library', 0, 'you', 'creature green', 'battlefield');

INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter)
    VALUES (1247, 1, 'permanent', 'creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1247, 1, 'activated', 'damage', 1, 'any', 1);

INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter)
    VALUES (1333, 1, 'permanent', 'land');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1333, 1, 'activated', 'gain_life', 2, 'you', 1);

INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter, return_to_hand,
                                      sorcery_speed)
    VALUES (1190, 1, 'permanent', 'creature', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1190, 1, 'activated', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 1);

INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_filter, produces)
    VALUES (1193, 1, 'Forest', '{R}{R}{R}|{R}{R}{G}|{R}{G}{G}|{G}{G}{G}');

INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter)
    VALUES (1119, 1, 'cast', 'put_from_hand', 1, 'each_player', 'artifact|creature|enchantment|land');

INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter) VALUES
    (1111, 1, 'cast', 'draw', 2, 'you', NULL),
    (1111, 2, 'cast', 'discard', 2, 'you', NULL),
    (1111, 3, 'cast', 'untap_chosen', 3, 'you', 'land');

INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from) VALUES
    (1173, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'graveyard_creature', NULL),
    (1173, 2, 'cast', 'lose_life', 0, 'you', 'target_mana_value');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1250, 1, '{R}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter,
                          then_gains, then_delayed) VALUES
    (1250, 1, 'activated', 'put_from_hand', 1, 'you', 1, 'creature', 'haste', 1),
    (1250, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, then_gains, then_until_end_of_turn,
                          then_delayed) VALUES
    (1162, 1, 'cast', 'return_top_graveyard_creature', 0, 'you', 'haste', 1, 1),
    (1162, 1, 'delayed', 'exile_it', 0, 'none', NULL, NULL, NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, then_delayed) VALUES
    (1025, 1, 'enters', 'exile', 0, 'permanent', 'another', 1),
    (1025, 1, 'delayed', 'return_it', 0, 'none', NULL, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1009, 1, '{1}', 0, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1009, 1, 'activated', 'destroy', 0, 'permanent', 1, 'artifact|enchantment');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1062, 1, 'draws', 'any', 'opponent', 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source)
    VALUES (1062, 1, '{3}{U}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1062, 1, 'triggered', 'draw', 1, 'you', 1),
    (1062, 1, 'activated', 'draw', 1, 'each_player', 1);

INSERT INTO card_effects (card_id, position, event, action, target, target_filter,
                          cast_permission_cost, cast_permission_exile)
    VALUES (1065, 1, 'enters', 'grant_temporary_cast', 'own_graveyard_card', 'instant|sorcery', NULL, 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, life)
    VALUES (1151, 1, '', 0, 7);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1151, 1, 'activated', 'draw', 7, 'you', 1);

INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1273, 1, '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source)
    VALUES (1003, 1, '', 1), (1005, 1, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument) VALUES
    (1003, 1, 'activated', 'apply_continuous', 0, 'creature', 1, 'another you_control',
     'grant_protection', 'chosen_color_or_colorless'),
    (1005, 1, 'activated', 'apply_continuous', 0, 'creature', 1, 'you_control', 'grant_protection', 'chosen_color');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1013, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, counter_kind)
    VALUES (1013, 1, 'triggered', 'put_counters', 1, 'creature', 1, 'you_control', '+1/+1');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1142, 1, 'leaves_battlefield', 'another');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (1142, 1, 'triggered', 'put_counters', 1, 'self', 1, '+1/+1');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1263, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1263, 1, '{3}{G}{G}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, counter_kind)
    VALUES (1263, 1, 'triggered', 'put_counters', 1, 'creature', 1, NULL, '+1/+1'),
           (1263, 1, 'activated', 'double_counters', 0, 'each_creature', 1, 'you_control', '+1/+1');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3001, 'Clue', '{2}, Sacrifice this artifact: Draw a card.', NULL, NULL),
    (3002, 'Monk', 'Prowess', 1, 1),
    (3003, 'Soldier', '', 1, 1),
    (3004, 'Servo', '', 1, 1),
    (3005, 'Thopter', 'Flying', 1, 1),
    (3006, 'Construct', '', 4, 4),
    (3007, 'Golem', '', 3, 3),
    (3008, 'Blue Thopter', 'Flying', 1, 1),
    (3009, 'Spirit', 'Flying', 1, 1),
    (3010, 'Elemental', '', 5, 3),
    (3011, 'Food', '{2}, {T}, Sacrifice this artifact: You gain 3 life.', NULL, NULL),
    (3012, 'Robot', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES
    (3001, 'Artifact'), (3002, 'Creature'), (3003, 'Artifact'), (3003, 'Creature'), (3004, 'Artifact'),
    (3004, 'Creature'), (3005, 'Artifact'), (3005, 'Creature'), (3006, 'Artifact'), (3006, 'Creature'),
    (3007, 'Artifact'), (3007, 'Creature'), (3008, 'Artifact'), (3008, 'Creature'), (3009, 'Creature'),
    (3010, 'Creature'), (3011, 'Artifact'), (3012, 'Artifact'), (3012, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES
    (3001, 'Clue'), (3002, 'Monk'), (3003, 'Soldier'), (3004, 'Servo'), (3005, 'Thopter'), (3006, 'Construct'),
    (3007, 'Golem'), (3008, 'Thopter'), (3009, 'Spirit'), (3010, 'Elemental'), (3011, 'Food'), (3012, 'Robot');
INSERT INTO token_cards (card_id, colors) VALUES
    (3001, ''), (3002, 'W'), (3003, ''), (3004, ''), (3005, ''), (3006, ''), (3007, ''), (3008, 'U'),
    (3009, 'W'), (3010, 'G'), (3011, ''), (3012, '');
INSERT INTO card_keywords (card_id, keyword) VALUES
    (3002, 'prowess'), (3005, 'flying'), (3008, 'flying'), (3009, 'flying');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice) VALUES
    (3001, 1, '{2}', 0, 'source'),
    (3011, 1, '{2}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (3001, 1, 'activated', 'draw', 1, 'you', 1),
    (3011, 1, 'activated', 'gain_life', 3, 'you', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1007, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1007, 1, 'triggered', 'create_token', 1, 'you', 1, 3001);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1027, 1, 'cast', 'any', 'you', 'noncreature'),
    (1412, 1, 'cast', 'any', 'you', 'noncreature'),
    (1205, 1, 'cast', 'any', 'you', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1027, 1, 'triggered', 'create_token', 1, 'you', 1, 3002),
    (1412, 1, 'triggered', 'create_token', 1, 'you', 1, 3003),
    (1205, 1, 'triggered', 'create_token', 1, 'you', 1, 3012);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1205, 1, '{R}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument)
    VALUES (1205, 1, 'activated', 'apply_continuous', 0, 'each_creature', 1, 'token you_control',
            'grant_keyword', 'haste');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter) VALUES
    (1342, 1, '{3}', 0, 'none', NULL),
    (1342, 2, '{2}', 1, 'none', NULL),
    (1342, 3, '{1}', 1, 'permanent', 'Servo'),
    (1342, 4, '', 1, 'permanent', 'Thopter');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1342, 1, 'activated', 'untap_source', 0, 'none', 1, NULL),
    (1342, 1, 'activated', 'create_token', 1, 'you', 2, 3004),
    (1342, 1, 'activated', 'create_token', 1, 'you', 3, 3005),
    (1342, 1, 'activated', 'create_token', 1, 'you', 4, 3006);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1246, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter)
    VALUES (1246, 1, '{2}', 1, 'another', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1246, 1, 'triggered', 'damage', 2, 'any', 1, NULL),
    (1246, 1, 'activated', 'create_token', 1, 'you', 1, 3007);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice, sacrifice_filter)
    VALUES (1439, 1, '{1}', 'permanent', 'artifact nontoken');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1439, 1, 'activated', 'create_token', 1, 'you', 1, 3008),
    (1439, 2, 'activated', 'gain_life', 1, 'you', 1, NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, token_card_id)
    VALUES (1409, 1, 'cast', 'create_token', 2, 'you', 3009);
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (1409, '{1}{B}', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone) VALUES
    (1292, 1, 'enters', 'self', NULL, NULL),
    (1292, 2, 'put_into_graveyard', 'any', 'land you_control', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, token_card_id) VALUES
    (1292, 1, 'triggered', 'return_graveyard_to_battlefield', 0, 'own_graveyard_permanent', 1, 'land', NULL),
    (1292, 1, 'triggered', 'create_token', 1, 'you', 2, NULL, 3010);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1293, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1293, 1, 'triggered', 'create_token', 1, 'you', 1, 3011);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1293, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_type,
                          search_subtype, search_destination)
    VALUES (1293, 1, 'activated', 'search_library', 0, 'you', 1, 'Land', 'Forest', 'hand');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3013, 'Treasure', '{T}, Sacrifice this artifact: Add one mana of any color.', NULL, NULL),
    (3014, 'White Soldier', '', 1, 1),
    (3015, 'Bat', 'Flying', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3013, 'Artifact'), (3014, 'Creature'), (3015, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3013, 'Treasure'), (3014, 'Soldier'), (3015, 'Bat');
INSERT INTO token_cards (card_id, colors) VALUES (3013, ''), (3014, 'W'), (3015, 'B');
INSERT INTO card_keywords (card_id, keyword) VALUES (3015, 'flying');
INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_source, produces)
    VALUES (3013, 1, 1, '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1199, 1, 'step_begins', 'any', 'you', 'upkeep'),
    (1199, 2, 'attacks', 'self', 'any', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          optional, condition, token_tapped, amount_from) VALUES
    (1199, 1, 'triggered', 'create_token', 1, 'you', 1, 3013, 1, NULL, NULL, NULL),
    (1199, 2, 'triggered', 'reflexive_trigger', 1, 'none', 1, NULL, NULL, 'if_you_did', NULL, NULL),
    (1199, 1, 'reflexive', 'create_token', 1, 'target_opponent', 1, 3013, NULL, NULL, 1, NULL),
    (1199, 1, 'triggered', 'damage', 0, 'opponent', 2, NULL, NULL, NULL, NULL, 'recipient_artifacts');

INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1074, '-1/-1', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, remove_counter_kind, remove_counter_count)
    VALUES (1074, 1, '{1}{U}', 'any', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1074, 1, 'activated', 'counter', 0, 'spell', 1, 'noncreature'),
    (1074, 2, 'activated', 'draw', 1, 'target_controller', 1, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1130, 1, 'enters', 'self'), (1130, 2, 'leaves_battlefield', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES (1130, 1, '{1}{U}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, target_optional) VALUES
    (1130, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL),
    (1130, 1, 'triggered', 'draw', 1, 'you', 2, NULL, NULL, NULL),
    (1130, 1, 'activated', 'put_counters', 1, 'creature', 1, 'tapped', 'stun', 1);

INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1186, 'wish', 3);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, condition,
                                      remove_counter_kind, remove_counter_count)
    VALUES (1186, 1, '{1}', 1, 'your_turn', 'wish', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1186, 1, 'activated', 'search_library', 0, 'you', 1),
    (1186, 2, 'activated', 'source_to_opponent', 0, 'none', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1055, 1, 'enters', 'self', 'any', NULL),
    (1055, 2, 'creates_tokens', 'any', 'you', 'creature');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, remove_counter_kind,
                                      remove_counter_count)
    VALUES (1055, 1, '{W}', 1, 'story', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, counter_kind) VALUES
    (1055, 1, 'triggered', 'create_token', 1, 'you', 1, 3009, NULL),
    (1055, 1, 'triggered', 'put_counters', 1, 'self', 2, NULL, 'story'),
    (1055, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1032, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          token_tapped, token_attacking)
    VALUES (1032, 1, 'triggered', 'create_token', 2, 'you', 1, 3014, 1, 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, from_zone) VALUES
    (1029, 1, 'enters', 'self', NULL), (1029, 2, 'put_into_graveyard', 'self', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1029, 1, 'triggered', 'create_token', 1, 'you', 1, 3015),
    (1029, 1, 'triggered', 'create_token', 1, 'you', 2, 3015);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1020, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          target_optional, target_group) VALUES
    (1020, 1, 'triggered', 'put_counters', 1, 'creature', 1, '+1/+1', 1, 1),
    (1020, 2, 'triggered', 'put_counters', 1, 'creature', 1, '+1/+1', 1, 1);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3016, 'Blood', '{1}, {T}, Discard a card, Sacrifice this artifact: Draw a card.', NULL, NULL);
INSERT INTO card_types (card_id, type) VALUES (3016, 'Artifact');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3016, 'Blood');
INSERT INTO token_cards (card_id, colors) VALUES (3016, '');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, discard_cost)
    VALUES (3016, 1, '{1}', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (3016, 1, 'activated', 'draw', 1, 'you', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (1042, 1, 'cast', 'exile', 0, 'creature', 1, NULL),
    (1042, 2, 'cast', 'gain_life', 0, 'target_controller', 1, 'target_power');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1137, 1, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (1137, 1, 'triggered', 'top_to_hand', 1, 'you', 1, NULL),
    (1137, 2, 'triggered', 'lose_life', 0, 'you', 1, 'moved_mana_value');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1203, 1, 'enters', 'self', 'any'),
    (1203, 2, 'deals_combat_damage', 'self', 'any'),
    (1203, 3, 'discards', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          counter_kind) VALUES
    (1203, 1, 'triggered', 'create_token', 1, 'you', 1, 3016, NULL),
    (1203, 1, 'triggered', 'create_token', 1, 'you', 2, 3016, NULL),
    (1203, 1, 'triggered', 'put_counters', 1, 'self', 3, NULL, '+1/+1');

INSERT INTO card_triggers (card_id, ability_index, event, subject, or_planeswalker)
    VALUES (1383, 1, 'deals_combat_damage', 'self', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, discard_cost, exile_graveyard_cost)
    VALUES (1383, 1, '', 1, 0), (1383, 2, '', 0, 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          continuous_operation, continuous_argument) VALUES
    (1383, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL),
    (1383, 1, 'activated', 'put_counters', 1, 'self', 1, '+1/+1', NULL, NULL),
    (1383, 1, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'grant_keyword', 'flying');

INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice) VALUES (1015, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument)
    VALUES (1015, 1, 'activated', 'apply_continuous', 0, 'each_creature', 1, 'you_control',
            'grant_keyword', 'indestructible');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1026, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (1026, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional) VALUES
    (1026, 1, 'triggered', 'destroy', 0, 'permanent', 1, 'artifact|enchantment', 1),
    (1026, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL),
    (1026, 2, 'activated', 'draw', 1, 'target_opponent', 1, NULL, NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1046, 1, 'cast', 'into_library', 2, 'creature'),
    (1046, 2, 'cast', 'gain_life', 3, 'target_controller');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1146, 1, 'draws', 'any', 'you'),
    (1146, 2, 'draws', 'any', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1146, 1, 'triggered', 'gain_life', 2, 'you', 1),
    (1146, 1, 'triggered', 'lose_life', 2, 'opponent', 2);

INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES
    (1258, 1, '{B}|{R}|{G}'),
    (1260, 1, '{G}|{W}|{U}');

INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter)
    VALUES (1261, 1, 'permanent', 'land');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument)
    VALUES (1261, 1, 'activated', 'apply_continuous', 0, 'creature', 1, 'you_control', 'grant_keyword', 'shroud');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1268, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mana)
    VALUES (1268, 1, 'triggered', 'add_mana', 0, 'you', 1, '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1277, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional)
    VALUES (1277, 1, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 1, 1);

INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1519, 1, 'enter_tapped_unless_control_basic');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1519, 1, '{W}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1519, 1, '{3}{W}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind)
    VALUES (1519, 1, 'activated', 'put_counters', 1, 'each_creature', 1, 'you_control', '+1/+1');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1053, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, link)
    VALUES (1053, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland opponent_controls mv<=2', 'until_source_leaves');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1139, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, look_filter,
                          link) VALUES
    (1139, 1, 'triggered', 'look_hand', 0, 'target_opponent', 1, NULL, NULL, NULL),
    (1139, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 1, 1, 'nonland', 'until_source_leaves');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1324, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, delay_step) VALUES
    (1324, 1, 'activated', 'look_library_top', 0, 'player', 1, NULL),
    (1324, 2, 'activated', 'schedule', 0, 'none', 1, 'upkeep'),
    (1324, 1, 'delayed', 'draw', 1, 'you', 1, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1332, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, delay_step) VALUES
    (1332, 1, 'activated', 'look_random_hand', 0, 'player', 1, NULL),
    (1332, 2, 'activated', 'schedule', 0, 'none', 1, 'upkeep'),
    (1332, 1, 'delayed', 'draw', 1, 'you', 1, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject)
    VALUES (1407, 1, 'enters', 'self'), (1407, 2, 'leaves_battlefield', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_filter, link) VALUES
    (1407, 1, 'triggered', 'exile_chosen', 1, 'target_opponent', 1, 'nonland', 'exiled_with_source'),
    (1407, 1, 'triggered', 'return_linked', 0, 'none', 2, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3017, 'Rabbit', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3017, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3017, 'Rabbit');
INSERT INTO token_cards (card_id, colors) VALUES (3017, 'W');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_x)
    VALUES (1045, 1, 'cast', 'into_library', 0, 'permanent', 'nonland', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_filter,
                          search_destination) VALUES
    (1300, 1, 'cast', 'search_library', 0, 'you', 'Creature', 'green mv<=x', 'battlefield'),
    (1300, 2, 'cast', 'shuffle_self_into_library', 0, 'none', NULL, NULL, NULL);

INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (1307, '+1/+1', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1307, 1, '{4}', 0);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, remove_counter_kind,
                                      remove_counter_count) VALUES (1307, 2, '', 0, '+1/+1', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (1307, 1, 'activated', 'put_counters', 1, 'self', 1, '+1/+1'),
    (1307, 1, 'activated', 'damage', 1, 'any', 2, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1011, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, token_card_id)
    VALUES (1011, 1, 'triggered', 'create_token', 0, 'you', 1, 'source_power', 3017);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1288, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          amount_from, counter_kind)
    VALUES (1288, 1, 'triggered', 'put_counters', 0, 'each_creature', 1, 'you_control', 'source_power', '+1/+1');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1388, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sorcery_speed)
    VALUES (1388, 1, '', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          amount_from, count_filter, amount_multiplier) VALUES
    (1388, 1, 'triggered', 'create_token', 1, 'you', 1, 3016, NULL, NULL, NULL),
    (1388, 1, 'activated', 'adjust_stats', 0, 'creature', 1, NULL, 'count', 'token Blood', -2);

INSERT INTO card_additional_costs (card_id, position, kind) VALUES (1183, 1, 'x_life');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, amount_multiplier)
    VALUES (1183, 1, 'cast', 'adjust_stats', 0, 'each_creature', 1, -1);

INSERT INTO card_additional_costs (card_id, position, kind) VALUES (1424, 1, 'x_life');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1424, 1, 'cast', 'destroy', 0, 'each_permanent', 'artifact mv<=x|creature mv<=x');

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1127, 1, 'cast', 'return_to_hand', 0, 'each_permanent');

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1121, 1, 'cast', 'shuffle_hand_graveyard', 0, 'each_player'),
    (1121, 2, 'cast', 'draw', 7, 'each_player');

INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter) VALUES
    (1126, 1, 'cast', 'exile_self', 0, 'none', NULL),
    (1126, 2, 'cast', 'shuffle_hand_graveyard', 0, 'each_player', NULL),
    (1126, 3, 'cast', 'draw', 7, 'each_player', NULL),
    (1126, 4, 'cast', 'untap_chosen', 6, 'you', 'land');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1370, 1, '', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link) VALUES
    (1370, 1, 'activated', 'exile_hand', 0, 'each_player', 1, 'exiled_with_source'),
    (1370, 2, 'activated', 'draw', 7, 'each_player', 1, NULL),
    (1370, 3, 'activated', 'schedule', 0, 'none', 1, NULL),
    (1370, 1, 'delayed', 'discard_hand', 0, 'each_player', 1, NULL),
    (1370, 2, 'delayed', 'return_linked', 0, 'none', 1, NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from, delay_step, amount_x, mana)
VALUES
    (1105, 1, 'cast', 'counter', 0, 'spell', NULL, NULL, NULL, NULL),
    (1105, 2, 'cast', 'schedule', 0, 'none', 'target_mana_value', 'your_next_main', NULL, NULL),
    (1105, 1, 'delayed', 'add_mana', 0, 'you', NULL, NULL, 1, '{C}');

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1118, 1, 'cast', 'extra_turn', 0, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1124, 1, 'cast', 'extra_turn', 0, 'player');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1282, 1, 'enters', 'any', 'any', 'land you_control'),
    (1282, 2, 'sacrificed', 'any', 'you', 'Clue');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          counter_kind) VALUES
    (1282, 1, 'triggered', 'create_token', 1, 'you', 1, 3001, NULL),
    (1282, 1, 'triggered', 'put_counters', 1, 'self', 2, NULL, '+1/+1');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3018, 'Beast', '', 4, 4);
INSERT INTO card_types (card_id, type) VALUES (3018, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3018, 'Beast');
INSERT INTO token_cards (card_id, colors) VALUES (3018, 'G');
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1285, 1, 'enter_tapped');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1285, 'stun', 6);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1285, 1, 'sacrificed', 'any', 'you', 'land');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice, sacrifice_filter)
    VALUES (1285, 2, '{4}', 'permanent', 'land');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, token_tapped)
VALUES
    (1285, 1, 'triggered', 'create_token', 1, 'you', 1, 3018, 1),
    (1285, 2, 'triggered', 'untap_source', 0, 'none', 1, NULL, NULL),
    (1285, 1, 'activated', 'gain_life', 2, 'you', 2, NULL, NULL);

INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1058, 'fade', 5);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1058, 1, 'step_begins', 'any', 'you', 'upkeep'),
    (1058, 2, 'leaves_battlefield', 'self', 'any', NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, remove_counter_kind, remove_counter_count)
    VALUES (1058, 1, '', 'fade', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, link) VALUES
    (1058, 1, 'triggered', 'remove_counter_or_sacrifice', 1, 'none', 1, 'fade', NULL),
    (1058, 1, 'triggered', 'return_linked', 0, 'none', 2, NULL, NULL),
    (1058, 1, 'activated', 'exile', 0, 'creature', 1, NULL, 'exiled_with_source');

INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1061, '-1/-1', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, remove_counter_kind, remove_counter_count)
    VALUES (1061, 1, '{2}{U}', 'any', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, granted, or_planeswalker)
    VALUES (1061, 1, 'deals_combat_damage', 'any', 'creature you_control', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1061, 1, 'activated', 'grant_trigger', 1, 'none', 1),
    (1061, 1, 'triggered', 'draw', 1, 'you', 1);

INSERT INTO card_static_abilities (card_id, position, effect, amount, spell_filter, player)
    VALUES (1017, 1, 'cost_increase', 1, 'noncreature', 'each');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1191, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1191, 1, 'triggered', 'surveil', 1, 'you', 1);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition) VALUES
    (1191, 1, 'adjust_stats', 'self', 'adjust_stats', NULL, 2, 2, 'delirium'),
    (1191, 2, 'grant_keyword', 'self', 'grant_keyword', 'flying', NULL, NULL, 'delirium'),
    (1191, 3, 'attacks_each_combat', 'self', NULL, NULL, NULL, NULL, 'delirium');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3019, 'Goblin', 'Haste', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3019, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3019, 'Goblin');
INSERT INTO token_cards (card_id, colors) VALUES (3019, 'R');
INSERT INTO card_keywords (card_id, keyword) VALUES (3019, 'haste');
INSERT INTO card_static_abilities (card_id, position, effect, filter)
    VALUES (1209, 1, 'attacks_each_combat', 'another creature Goblin you_control');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1209, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1209, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1209, 1, 'triggered', 'create_token', 1, 'you', 1, 3019);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_power, continuous_toughness, amount_from, count_filter)
    VALUES (1209, 1, 'triggered', 'apply_continuous', 0, 'self', 2, 'adjust_stats', 1, 0, 'count',
            'another creature Goblin attacking');

INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (1305, 1, 'extra_land_plays', -1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, min_nth_this_turn)
    VALUES (1305, 1, 'plays_land', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1305, 1, 'triggered', 'damage', 1, 'you', 1);

INSERT INTO card_cost_options (card_id, position, kind, life, exile_from_hand, exile_filter)
    VALUES (1112, 1, 'alternative', 1, 1, 'blue');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1112, 1, 'cast', 'counter', 0, 'spell');

INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter, condition)
    VALUES (1110, 1, 'alternative', 1, 'blue', 'not_your_turn');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, spell_destination)
    VALUES (1110, 1, 'cast', 'counter', 0, 'spell', 'noncreature', 'exile');

INSERT INTO card_cost_options (card_id, position, kind, return_to_hand, return_filter)
    VALUES (1102, 1, 'alternative', 1, 'Island');
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1102, 1, 'cast', 'counter', 0, 'spell', '{1}');

INSERT INTO card_cost_options (card_id, position, kind, life, condition, condition_filter)
    VALUES (1167, 1, 'alternative', 4, 'control', 'Swamp');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1167, 1, 'cast', 'destroy', 0, 'creature', 'nonblack');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1226, 1, 'kicker', '{4}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_kicked)
    VALUES (1226, 1, 'cast', 'damage', 2, 'any', 4);

INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1035, 1, 'evoke', 1, 'white');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional,
                          amount_from) VALUES
    (1035, 1, 'enters', 'exile', 0, 'creature', 'another creature', 1, NULL),
    (1035, 2, 'enters', 'gain_life', 0, 'target_controller', NULL, NULL, 'target_power');

INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1145, 1, 'evoke', 1, 'black');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter)
    VALUES (1145, 1, 'enters', 'discard_chosen', 1, 'target_opponent', 'nonland');

INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1276, 1, 'evoke', 1, 'green');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_optional)
    VALUES (1276, 1, 'enters', 'graveyard_to_bottom', 0, 'player', 1);

INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (1125, '{2}{U}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1125, 1, 'cast', 'shuffle_hand_graveyard', 0, 'each_player'),
    (1125, 2, 'cast', 'draw', 7, 'each_player');


INSERT INTO card_modes (card_id, choose_min, choose_max, repeatable) VALUES (1113, 3, 3, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays, mode) VALUES
    (1113, 1, 'cast', 'counter', 0, 'spell', '{3}', 1),
    (1113, 2, 'cast', 'return_to_hand', 0, 'creature', NULL, 2),
    (1113, 3, 'cast', 'draw', 1, 'you', NULL, 3);

INSERT INTO card_modes (card_id, choose_min, choose_max, repeatable) VALUES (1243, 3, 3, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1243, 1, 'cast', 'damage', 1, 'each_creature', NULL, 1),
    (1243, 2, 'cast', 'damage', 2, 'each_opponent', NULL, 2),
    (1243, 3, 'cast', 'destroy', 0, 'permanent', 'artifact', 3);

INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1392, 2, 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1392, 1, 'cast', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 'creature', 1),
    (1392, 2, 'cast', 'discard', 1, 'player', NULL, 2),
    (1392, 3, 'cast', 'destroy', 0, 'permanent', 'artifact', 3),
    (1392, 4, 'cast', 'damage', 2, 'any', NULL, 4);

INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1231, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1231, 1, 'cast', 'damage', 3, 'creature', NULL, 1),
    (1231, 2, 'cast', 'destroy', 0, 'permanent', 'artifact', 2);

INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1229, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, mode, condition, condition_filter) VALUES
    (1229, 1, 'cast', 'counter', 0, 'spell', 1, 'target_matches', 'blue'),
    (1229, 2, 'cast', 'destroy', 0, 'permanent', 2, 'target_matches', 'blue');

INSERT INTO card_modes (card_id, choose_min, choose_max, escalate_discard) VALUES (1177, 1, 3, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter, mode) VALUES
    (1177, 1, 'cast', 'discard_chosen', 1, 'target_opponent', 'instant|sorcery', 1),
    (1177, 2, 'cast', 'adjust_stats', -2, 'creature', NULL, 2),
    (1177, 3, 'cast', 'lose_life', 2, 'target_opponent', NULL, 3),
    (1177, 4, 'cast', 'gain_life', 2, 'you', NULL, 3);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3020, 'Samurai', 'Vigilance', 2, 2);
INSERT INTO card_types (card_id, type) VALUES (3020, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3020, 'Samurai');
INSERT INTO token_cards (card_id, colors) VALUES (3020, 'W');
INSERT INTO card_keywords (card_id, keyword) VALUES (3020, 'vigilance');

INSERT INTO card_static_abilities (card_id, position, effect, affects, condition)
    VALUES (1038, 1, 'instant_speed_loyalty', 'self', 'entered_this_turn');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES
    (1038, 1, 1), (1038, 2, -1), (1038, 3, -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, counter_kind, continuous_operation, continuous_argument,
                          token_card_id) VALUES
    (1038, 1, 'activated', 'put_counters', 1, 'creature', 1, NULL, 1, '+1/+1', NULL, NULL, NULL),
    (1038, 2, 'activated', 'apply_continuous', 0, 'previous_target', 1, NULL, NULL, NULL,
         'grant_keyword', 'first_strike', NULL),
    (1038, 3, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, NULL, NULL, NULL, 3020),
    (1038, 4, 'activated', 'exile', 0, 'creature', 3, 'tapped', NULL, NULL, NULL, NULL, NULL),
    (1038, 5, 'activated', 'gain_life', 2, 'you', 3, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1150, 1, 'enters', 'self'), (1150, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter) VALUES
    (1150, 1, 'triggered', 'sacrifice', 1, 'target_opponent', 1, 'creature|planeswalker'),
    (1150, 2, 'triggered', 'discard', 1, 'target_controller', 1, NULL),
    (1150, 3, 'triggered', 'lose_life', 3, 'target_controller', 1, NULL),
    (1150, 4, 'triggered', 'draw', 1, 'you', 1, NULL),
    (1150, 5, 'triggered', 'gain_life', 3, 'you', 1, NULL),
    (1150, 6, 'triggered', 'sacrifice', 1, 'target_opponent', 2, 'creature|planeswalker'),
    (1150, 7, 'triggered', 'discard', 1, 'target_controller', 2, NULL),
    (1150, 8, 'triggered', 'lose_life', 3, 'target_controller', 2, NULL),
    (1150, 9, 'triggered', 'draw', 1, 'you', 2, NULL),
    (1150, 10, 'triggered', 'gain_life', 3, 'you', 2, NULL);

INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1163, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter, mode) VALUES
    (1163, 1, 'cast', 'sacrifice', 1, 'each_opponent', 'creature nontoken', 1),
    (1163, 2, 'cast', 'sacrifice', 1, 'each_opponent', 'creature token', 2),
    (1163, 3, 'cast', 'sacrifice', 1, 'each_opponent', 'planeswalker', 3);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1166, 1, 'alternative', '{1}{B}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1166, 1, 'cast', 'draw', 1, 'opponent', NULL, 'alternative_paid'),
    (1166, 2, 'cast', 'exile', 0, 'permanent', 'creature|planeswalker', NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1230, 1, 'cast', 'damage', 2, 'permanent', 'creature|planeswalker', 'no_delirium'),
    (1230, 2, 'cast', 'damage', 6, 'previous_target', NULL, 'delirium');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1232, 1, 'cast', 'damage', 4, 'permanent', 'creature|planeswalker');

INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3021, 'Pilot', 'This token crews Vehicles as though its power were 2 greater.', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3021, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3021, 'Pilot');
INSERT INTO token_cards (card_id, colors) VALUES (3021, '');
INSERT INTO card_static_abilities (card_id, position, effect, affects, amount)
    VALUES (3021, 1, 'crew_bonus', 'self', 2);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1016, 2, '{1}{W}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_filter,
                          choice_filter, optional) VALUES
    (1016, 1, 'enters', 'search_library', 0, 'you', 1, 'Equipment', NULL, 1),
    (1016, 2, 'activated', 'put_from_hand', 1, 'you', 2, NULL, 'Equipment', NULL);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (1339, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 1, 0),
    (1339, 2, 'grant_keyword', 'attached', 'grant_keyword', 'haste', NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1339, 1, '{1}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1339, 2, 'becomes_target', 'attached', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          unless_pays) VALUES
    (1339, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL),
    (1339, 2, 'triggered', 'counter', 0, 'targeting_object', 2, NULL, '{1}');

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation,
                                   continuous_power, continuous_toughness)
    VALUES (1344, 1, 'adjust_stats', 'attached', 'adjust_stats', 1, -1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1344, 1, '{1}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone)
    VALUES (1344, 2, 'leaves_battlefield', 'attached', 'graveyard');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1344, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control'),
    (1344, 2, 'triggered', 'draw', 2, 'you', 2, NULL);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (1348, 1, 'grant_keyword', 'attached', 'grant_keyword', 'haste'),
           (1348, 2, 'grant_keyword', 'attached', 'grant_keyword', 'shroud');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1348, 1, '{0}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1348, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control');

INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1351, 'charge', 3);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, remove_counter_kind,
                                      remove_counter_count, crew) VALUES
    (1351, 1, '{2}', 1, 'charge', 1, 0),
    (1351, 2, '', 0, NULL, 0, 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, condition,
                          counter_kind, continuous_operation, continuous_argument) VALUES
    (1351, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (1351, 2, 'activated', 'create_token', 1, 'you', 1, 3013, 'no_source_counters', 'charge', NULL, NULL),
    (1351, 3, 'activated', 'create_token', 1, 'you', 1, 3021, 'no_source_counters', 'charge', NULL, NULL),
    (1351, 4, 'activated', 'apply_continuous', 0, 'self', 2, NULL, NULL, NULL, 'add_type', 'Creature');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1352, 1, 'attacks', 'self'), (1352, 2, 'blocks', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, crew) VALUES (1352, 3, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition,
                          continuous_operation, continuous_argument) VALUES
    (1352, 1, 'triggered', 'draw', 1, 'you', 1, 1, NULL, NULL, NULL),
    (1352, 2, 'triggered', 'discard', 1, 'you', 1, NULL, 'if_you_did', NULL, NULL),
    (1352, 3, 'triggered', 'draw', 1, 'you', 2, 1, NULL, NULL, NULL),
    (1352, 4, 'triggered', 'discard', 1, 'you', 2, NULL, 'if_you_did', NULL, NULL),
    (1352, 5, 'activated', 'apply_continuous', 0, 'self', 3, NULL, NULL, 'add_type', 'Creature');

INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1072, 1, 'blocks_only_flying', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (4072, 1, 'cast', 'return_to_hand', 0, 'permanent', 'nonland opponent_controls');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (4196, 1, 'cast', 'destroy', 0, 'permanent', 'artifact');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1197, 1, 'cast', 'any', 'you', 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1197, 1, 'triggered', 'prepare', 0, 'self', 1),
    (4197, 1, 'cast', 'damage', 3, 'any', 1);

UPDATE card_faces SET enters_prepared = 1 WHERE card_id = 1275;
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_controls_filter, if_controls_count)
    VALUES (1275, 1, 'attacks', 'self', 'land', 8);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition,
                          condition_filter, condition_count) VALUES
    (1275, 1, 'triggered', 'prepare', 0, 'self', 1, 'controls_at_least', 'land', 8),
    (4275, 1, 'cast', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 1, NULL, NULL, 0);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1133, 1, '{2}{B}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (4133, 1, 'transforms', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_filter, optional,
                          condition) VALUES
    (1133, 1, 'activated', 'transform', 0, 'self', 1, NULL, NULL, NULL),
    (4133, 1, 'triggered', 'discard_chosen', 1, 'target_opponent', 1, 'nonland', 1, NULL),
    (4133, 2, 'triggered', 'draw', 1, 'opponent', 1, NULL, NULL, 'if_you_did');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1291, 1, '{5}{G}{G}');
INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (4291, 1, 'adjust_stats', 'another creature you_control', 'adjust_stats', NULL, 1, 1),
    (4291, 2, 'grant_keyword', 'another creature you_control', 'grant_keyword', 'trample', NULL, NULL),
    (4291, 3, 'grant_keyword', 'another creature you_control', 'grant_keyword', 'haste', NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1291, 1, 'activated', 'transform', 0, 'self', 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1377, 2, '{4}{W}{U}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn) VALUES
    (1377, 1, 'draws', 'any', 'any', 2),
    (4377, 1, 'deals_combat_damage', 'self', 'any', 0);
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (4377, 1, 'prevent_damage_to_self', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1377, 1, 'triggered', 'draw', 1, 'you', 1),
    (1377, 2, 'activated', 'transform', 0, 'self', 2),
    (4377, 1, 'triggered', 'draw', 1, 'you', 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1428, 1, '{2}{R}{W}{W}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (4428, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, counter_kind) VALUES
    (1428, 1, 'activated', 'transform', 0, 'self', 1, NULL, NULL),
    (4428, 1, 'triggered', 'put_counters', 1, 'each_creature', 1, 'another you_control', '+1/+1');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, loyalty) VALUES
    (1063, 1, '', 1, NULL), (4063, 1, '', 0, 1), (4063, 2, '', 0, -3), (4063, 3, '', 0, -9);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, granted)
    VALUES (4063, 4, 'cast', 'any', 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, condition, condition_count, continuous_operation, continuous_power,
                          continuous_toughness, until_your_next_turn, cast_permission_exile) VALUES
    (1063, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL),
    (1063, 2, 'activated', 'discard', 1, 'you', 1, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL),
    (1063, 3, 'activated', 'exile_return_transformed', 0, 'self', 1, NULL, NULL, 'graveyard_at_least', 5, NULL,
         NULL, NULL, NULL, NULL),
    (4063, 1, 'activated', 'apply_continuous', 0, 'creature', 1, NULL, 1, NULL, 0, 'adjust_stats', -2, 0, 1, NULL),
    (4063, 2, 'activated', 'grant_temporary_cast', 0, 'own_graveyard_card', 2, 'instant|sorcery', NULL, NULL, 0,
         NULL, NULL, NULL, NULL, 2),
    (4063, 3, 'activated', 'create_emblem', 4, 'you', 3, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL),
    (4063, 4, 'triggered', 'mill', 5, 'target_opponent', 4, NULL, NULL, NULL, 0, NULL, NULL, NULL, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3022, 'Cat Warrior', '', 2, 1);
INSERT INTO card_types (card_id, type) VALUES (3022, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3022, 'Cat'), (3022, 'Warrior');
INSERT INTO token_cards (card_id, colors) VALUES (3022, 'W');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, to_zone, once_per_batch) VALUES
    (1426, 1, 'enters', 'self', NULL, NULL, 0),
    (1426, 2, 'leaves_battlefield', 'another', 'creature Cat you_control', 'graveyard', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (4426, 1, '', 2), (4426, 2, '', 0), (4426, 3, '', -4);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, token_card_id, optional, condition, condition_filter, condition_count,
                          amount_from, count_filter, choice_filter) VALUES
    (1426, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, 3022, NULL, NULL, NULL, 0, NULL, NULL, NULL),
    (1426, 2, 'triggered', 'exile_return_transformed', 0, 'self', 2, NULL, NULL, NULL, 1, NULL, NULL, 0, NULL,
         NULL, NULL),
    (4426, 1, 'activated', 'put_counters', 1, 'each_creature', 1, 'Cat you_control', '+1/+1', NULL, NULL, NULL,
         NULL, 0, NULL, NULL, NULL),
    (4426, 2, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, 3022, NULL, NULL, NULL, 0, NULL, NULL, NULL),
    (4426, 3, 'activated', 'reflexive_trigger', 4, 'none', 2, NULL, NULL, NULL, NULL, 'controls_at_least',
         'red another', 1, NULL, NULL, NULL),
    (4426, 4, 'reflexive', 'damage', 0, 'any', 4, NULL, NULL, NULL, NULL, 'controls_at_least', 'red another', 1,
         'count', 'creature', NULL),
    (4426, 5, 'activated', 'sacrifice_unchosen', 0, 'each_opponent', 3, NULL, NULL, NULL, NULL, NULL, NULL, 0, NULL,
         NULL, 'artifact|creature|enchantment|planeswalker');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, nth_this_turn, granted) VALUES
    (1434, 1, 'attacks', 'self', NULL, 'any', 0, 0),
    (1434, 2, 'draws', 'any', NULL, 'you', 3, 0),
    (4434, 4, 'attacks', 'any', 'creature opponent_controls', 'any', 0, 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (4434, 1, '', 2), (4434, 2, '', -3), (4434, 3, '', -7);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id, until_your_next_turn, continuous_operation, continuous_power,
                          continuous_toughness, condition, condition_filter, mana, amount_from) VALUES
    (1434, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, 3001, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1434, 2, 'triggered', 'exile_return_transformed', 0, 'self', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
         NULL, NULL),
    (4434, 1, 'activated', 'grant_trigger', 4, 'none', 1, NULL, NULL, 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (4434, 2, 'triggered', 'apply_continuous', 0, 'event_object', 4, NULL, NULL, NULL, 'adjust_stats', -1, 0, NULL,
         NULL, NULL, NULL),
    (4434, 3, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 2, 'instant|sorcery', NULL, NULL,
         NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (4434, 4, 'activated', 'add_mana', 0, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL, 'target_card_matches',
         'green', '{W}|{U}|{B}|{R}|{G}', NULL),
    (4434, 5, 'activated', 'draw', 0, 'you', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'half_library'),
    (4434, 6, 'activated', 'no_maximum_hand_size', 0, 'you', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
         NULL);

INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1010, 1, 'exile_uncast_creature');

INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_supertype,
                          search_destination, search_enters_tapped, optional) VALUES
    (1041, 1, 'cast', 'exile', 0, 'creature', NULL, NULL, NULL, NULL, NULL),
    (1041, 2, 'cast', 'search_library', 0, 'target_controller', 'Land', 'Basic', 'battlefield', 1, 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES
    (1420, 1, '', 1), (1420, 2, '{B}', 1), (1420, 3, '{G}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, mana)
    VALUES
    (1420, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'land', NULL),
    (1420, 2, 'activated', 'add_mana', 0, 'you', 1, NULL, '{W}|{U}|{B}|{R}|{G}'),
    (1420, 3, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 2, 'instant|sorcery', NULL),
    (1420, 4, 'activated', 'lose_life', 2, 'each_opponent', 2, NULL, NULL),
    (1420, 5, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 3, 'creature', NULL),
    (1420, 6, 'activated', 'gain_life', 2, 'you', 3, NULL, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1381, 1, '', 1), (1381, 2, '', -3), (1381, 3, '', -8);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, granted)
    VALUES (1381, 4, 'draws', 'any', 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          choice_filter) VALUES
    (1381, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL),
    (1381, 2, 'activated', 'schedule', 0, 'none', 1, NULL, NULL),
    (1381, 1, 'delayed', 'untap_chosen', 2, 'you', 1, NULL, 'land'),
    (1381, 3, 'activated', 'into_library', 3, 'permanent', 2, 'nonland', NULL),
    (1381, 4, 'activated', 'create_emblem', 4, 'you', 3, NULL, NULL),
    (1381, 5, 'triggered', 'exile', 0, 'permanent', 4, 'opponent_controls', NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone) VALUES
    (1406, 1, 'enters', 'self', NULL),
    (1406, 2, 'leaves_battlefield', 'self', 'graveyard');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest, token_card_id) VALUES
    (1406, 1, 'triggered', 'look_take', 7, 'you', 1, 7, 'creature|land', 1, 'bottom_random', NULL),
    (1406, 2, 'triggered', 'create_token', 7, 'you', 2, NULL, NULL, NULL, NULL, 3014);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3026, 'Doombot', '', 3, 3);
INSERT INTO card_types (card_id, type) VALUES (3026, 'Artifact'), (3026, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3026, 'Robot'), (3026, 'Villain');
INSERT INTO token_cards (card_id, colors) VALUES (3026, '');

UPDATE cards SET produces = '{C}' WHERE id = 1525;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, spend_restriction)
    VALUES (1525, 1, '{W}|{U}|{B}|{R}|{G}', 'artifact_spells');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter,
                                      sorcery_speed)
    VALUES (1525, 1, '{3}', 1, 'permanent', 'artifact', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1525, 1, 'activated', 'create_token', 1, 'you', 1, 3026);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES
    (1008, 1, '{1}', 'none'), (1008, 2, '{1}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument) VALUES
    (1008, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'grant_keyword', 'flying'),
    (1008, 1, 'activated', 'apply_continuous', 0, 'each_creature', 2, 'you_control', 'grant_keyword', 'hexproof'),
    (1008, 2, 'activated', 'apply_continuous', 0, 'each_creature', 2, 'you_control', 'grant_keyword',
         'indestructible');

INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument)
    VALUES
    (1313, 1, 'grant_keyword', 'another artifact creature you_control', 'grant_keyword', 'flying'),
    (1313, 2, 'grant_keyword', 'another artifact creature you_control', 'grant_keyword', 'trample'),
    (1313, 3, 'grant_keyword', 'another artifact creature you_control', 'grant_keyword', 'indestructible'),
    (1313, 4, 'grant_keyword', 'another artifact creature you_control', 'grant_keyword', 'haste');

INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3029, 'Pest', 'When this token dies, you gain 1 life.', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3029, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3029, 'Pest');
INSERT INTO token_cards (card_id, colors) VALUES (3029, 'BG');
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone)
    VALUES (3029, 1, 'leaves_battlefield', 'self', 'graveyard');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (3029, 1, 'triggered', 'gain_life', 1, 'you', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, or_copy) VALUES
    (1144, 1, 'becomes_target', 'self', 'opponent', NULL, 0),
    (1144, 2, 'cast', 'any', 'you', 'instant|sorcery', 1),
    (1422, 1, 'cast', 'any', 'you', 'instant|sorcery', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays_life,
                          token_card_id) VALUES
    (1144, 1, 'triggered', 'counter', 0, 'targeting_object', 1, 3, NULL),
    (1144, 1, 'triggered', 'create_token', 1, 'you', 2, NULL, 3029),
    (1422, 1, 'triggered', 'lose_life', 1, 'each_opponent', 1, NULL, NULL),
    (1422, 2, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1037, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1037, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness,
                          search_subtype) VALUES
    (1037, 1, 'triggered', 'apply_continuous', 0, 'each_creature', 1, 'you_control', 'adjust_stats', NULL, 1, 0,
         NULL),
    (1037, 2, 'triggered', 'apply_continuous', 0, 'each_creature', 1, 'you_control', 'grant_keyword',
         'first_strike', NULL, NULL, NULL),
    (1037, 1, 'activated', 'search_library', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, 'Plains');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1223, 1, 'attacks', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1223, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness,
                          search_subtype) VALUES
    (1223, 1, 'triggered', 'apply_continuous', 0, 'creature', 1, 'another you_control', 'adjust_stats', NULL, 2, 0,
         NULL),
    (1223, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'grant_keyword', 'trample', NULL,
         NULL, NULL),
    (1223, 1, 'activated', 'search_library', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, 'Mountain');


INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition,
                          condition_filter) VALUES
    (1156, 1, 'cast', 'destroy', 0, 'creature', NULL, 'target_matches', 'mv<=2'),
    (1156, 2, 'cast', 'destroy', 0, 'previous_target', 'mv<=4', 'revolt', NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1147, 1, 'enters', 'self', 'any', NULL),
    (1147, 2, 'step_begins', 'any', 'you', 'end');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   condition, condition_filter) VALUES
    (1147, 1, 'grant_keyword', 'self', 'grant_keyword', 'indestructible', 'control', 'artifact creature|Plan');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1147, 1, 'triggered', 'create_token', 2, 'you', 1, 3026),
    (1147, 1, 'triggered', 'draw', 1, 'you', 2, NULL),
    (1147, 2, 'triggered', 'lose_life', 1, 'you', 2, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1390, 1, 'enters', 'self');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_count) VALUES
    (1390, 1, 'adjust_stats', 'self', 'adjust_stats', NULL, 2, 2, 'hand_at_most', 1),
    (1390, 2, 'grant_keyword', 'self', 'grant_keyword', 'menace', NULL, NULL, 'hand_at_most', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1390, 1, 'triggered', 'discard_hand', 0, 'you', 1, NULL),
    (1390, 2, 'triggered', 'create_token', 4, 'you', 1, 3001);

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1271, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          condition, condition_count, counter_kind) VALUES
    (1271, 1, 'triggered', 'put_counters', 1, 'creature', 1, 'you_control', 'not_nth_resolution', 2, '+1/+1'),
    (1271, 2, 'triggered', 'double_counters', 0, 'previous_target', 1, NULL, 'nth_resolution', 2, '+1/+1');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter) VALUES
    (1448, 1, 'enters', 'self', NULL),
    (1448, 2, 'enters', 'any', 'land you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, mana,
                          condition, condition_count) VALUES
    (1448, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, 0),
    (1448, 1, 'triggered', 'gain_life', 4, 'you', 2, NULL, NULL, 'nth_resolution', 1),
    (1448, 2, 'triggered', 'add_mana', 0, 'you', 2, NULL, '{R}{G}{W}{U}', 'nth_resolution', 2),
    (1448, 3, 'triggered', 'damage', 4, 'each_opponent', 2, NULL, NULL, 'nth_resolution', 3),
    (1448, 4, 'triggered', 'damage', 4, 'each_permanent', 2, 'planeswalker opponent_controls', NULL,
         'nth_resolution', 3);

INSERT INTO card_draw_replacements (card_id, position, kind, amount) VALUES (1092, 1, 'win_with_empty_library', 0);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1092, 1, '', 1), (1092, 2, '', -8);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (1092, 1, 'activated', 'mill', 2, 'player', 1, NULL),
    (1092, 2, 'activated', 'draw', 1, 'you', 1, NULL),
    (1092, 1, 'activated', 'draw', 7, 'you', 2, NULL),
    (1092, 2, 'activated', 'win_game', 0, 'you', 2, 'library_empty');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1278, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1278, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          search_filter, condition, optional) VALUES
    (1278, 1, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL, 1),
    (1278, 2, 'triggered', 'search_library', 0, 'you', 1, NULL, 'creature', 'if_you_did', NULL),
    (1278, 1, 'activated', 'untap', 0, 'permanent', 1, 'another', NULL, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1129, 1, 'enters', 'self'), (1129, 2, 'leaves_battlefield', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1129, 1, '{3}{U}', 0, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional) VALUES
    (1129, 1, 'triggered', 'tap_or_untap', 0, 'creature', 1, 1),
    (1129, 1, 'triggered', 'tap_or_untap', 0, 'creature', 2, 1),
    (1129, 1, 'activated', 'draw', 2, 'you', 1, NULL);

INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1287, 'hexproof', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1287, 1, 'deals_combat_damage', 'self', 'any');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, condition, optional) VALUES
    (1287, 1, 'triggered', 'remove_counters', 1, 'self', 1, NULL, 'any', NULL, 1),
    (1287, 2, 'triggered', 'reflexive_trigger', 2, 'none', 1, NULL, NULL, 'if_you_did', NULL),
    (1287, 1, 'reflexive', 'destroy', 0, 'permanent', 2, 'artifact opponent_controls|enchantment opponent_controls',
         NULL, NULL, NULL);

INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1403, 'indestructible', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, remove_counter_kind, remove_counter_count)
    VALUES (1403, 1, '{1}', 'indestructible', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, continuous_operation, continuous_argument) VALUES
    (1403, 1, 'activated', 'apply_continuous', 0, 'creature', 1, 'another', NULL, 'grant_keyword', 'indestructible'),
    (1403, 2, 'activated', 'put_counters', 1, 'previous_target', 1, NULL, '+1/+1', NULL, NULL),
    (1403, 3, 'activated', 'put_counters', 1, 'previous_target', 1, NULL, 'lifelink', NULL, NULL),
    (1403, 4, 'activated', 'put_counters', 1, 'self', 1, NULL, '+1/+1', NULL, NULL),
    (1403, 5, 'activated', 'put_counters', 1, 'self', 1, NULL, 'lifelink', NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1094, 1, 'cast', 'draw', 3, 'you'),
    (1094, 2, 'cast', 'hand_to_library_top', 2, 'you');

INSERT INTO card_cost_options (card_id, position, kind) VALUES (1114, 1, 'delve');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take)
    VALUES (1114, 1, 'cast', 'look_take', 7, 'you', 2);

INSERT INTO card_additional_costs (card_id, position, kind, filter, amount, choice) VALUES
    (1159, 1, 'discard', NULL, 1, 1),
    (1159, 2, 'life', NULL, 3, 1),
    (1168, 1, 'sacrifice', 'creature', 1, 1),
    (1168, 2, 'discard', NULL, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1159, 1, 'cast', 'destroy', 0, 'permanent', 'creature|planeswalker'),
    (1168, 1, 'cast', 'destroy', 0, 'permanent', 'creature|planeswalker');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost, condition, sacrifice, sacrifice_filter)
    VALUES (1233, 1, 'alternative', '', 'your_turn', 1, 'Mountain');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1233, 1, 'cast', 'damage', 5, 'permanent', 'creature|planeswalker');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1164, 1, 'buyback', '{2}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, then_gains, then_until_end_of_turn,
                          then_delayed) VALUES
    (1164, 1, 'cast', 'return_top_graveyard_creature', 0, 'you', 'haste', 1, 1),
    (1164, 1, 'delayed', 'exile_it', 0, 'none', NULL, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3035, 'Eldrazi Spawn', 'Sacrifice this token: Add {C}.', 0, 1);
INSERT INTO card_types (card_id, type) VALUES (3035, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3035, 'Eldrazi'), (3035, 'Spawn');
INSERT INTO token_cards (card_id, colors) VALUES (3035, '');
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, sacrifice_source, produces)
    VALUES (3035, 1, 0, 1, '{C}');

INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_optional,
                          look_rest, token_card_id) VALUES
    (1302, 1, 'cast', 'look_take', 4, 'you', 1, 'artifact|creature|enchantment|land|planeswalker', 1, 'graveyard',
         NULL),
    (1302, 2, 'cast', 'create_token', 1, 'you', NULL, NULL, NULL, NULL, 3035);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1100, 1, 'kicker', '{1}{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_rest, amount_from,
                          count_filter, condition) VALUES
    (1100, 1, 'cast', 'look_take', 0, 'you', 1, 'bottom_random', 'count', 'land', 'not_kicked'),
    (1100, 2, 'cast', 'look_take', 0, 'you', 2, 'bottom_random', 'count', 'land', 'kicked');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1404, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_filter, optional)
    VALUES (1404, 1, 'triggered', 'search_library', 2, 'you', 1,
            'artifact mv<=1|creature mv<=1|enchantment mv<=1', 1);

INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3038, 'Map', '{1}, {T}, Sacrifice this token: Target creature you control explores. Activate only as a sorcery.',
            NULL, NULL);
INSERT INTO card_types (card_id, type) VALUES (3038, 'Artifact');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3038, 'Map');
INSERT INTO token_cards (card_id, colors) VALUES (3038, '');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sorcery_speed)
    VALUES (3038, 1, '{1}', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (3038, 1, 'activated', 'explore', 0, 'creature', 1, 'you_control');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, token_card_id) VALUES
    (1043, 1, 'cast', 'destroy', 0, 'permanent', 'creature|enchantment|planeswalker', NULL),
    (1043, 2, 'cast', 'create_token', 2, 'target_controller', NULL, 3038);

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1047, 1, 'cast', 'exile', 0, 'permanent', 'nonland', 'target_mv_at_most_colors_spent');

INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1241, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode, exile_if_dies) VALUES
    (1241, 1, 'cast', 'damage', 3, 'creature', NULL, 1, 1),
    (1241, 2, 'cast', 'exile', 0, 'permanent', 'artifact', 2, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1279, 1, 'enters', 'self'), (1279, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1279, 1, 'triggered', 'create_token', 1, 'you', 1, 3038),
    (1279, 1, 'triggered', 'create_token', 1, 'you', 2, 3038);

INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from) VALUES
    (1317, 1, 'cast', 'draw', 0, 'player', 'colors_spent'),
    (1317, 2, 'cast', 'damage', 0, 'any', 'colors_spent'),
    (1317, 3, 'cast', 'gain_life', 0, 'you', 'colors_spent');

INSERT INTO card_entering_counters (card_id, counter_kind, per_color_spent) VALUES (1350, 'charge', 1);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, remove_counter_kind,
                                 remove_counter_count)
    VALUES (1350, 1, 0, '{W}|{U}|{B}|{R}|{G}', 'charge', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1395, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, exile_if_dies) VALUES
    (1395, 1, 'triggered', 'fight', 0, 'creature', 1, 'opponent_controls', 1, 1);

INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1530, 'mining', 3);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, remove_counter_kind,
                                 remove_counter_count, sacrifice_if_no_counters)
    VALUES (1530, 1, 1, '{W}|{U}|{B}|{R}|{G}', 'mining', 1, 1);

INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1364, 1, 'play_lands_from_graveyard');

INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES
    (1286, 1, 'extra_land_plays', 1),
    (1286, 2, 'play_lands_from_graveyard', 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1286, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1286, 1, 'triggered', 'mill', 1, 'you', 1);

INSERT INTO card_static_abilities (card_id, position, effect, amount, player)
    VALUES (1090, 1, 'draw_limit', 1, 'opponent');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1090, 1, -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest)
    VALUES (1090, 1, 'activated', 'look_take', 4, 'you', 1, 1, 'noncreature nonland', 1, 'bottom_random');

INSERT INTO card_static_abilities (card_id, position, effect, player)
    VALUES (1379, 1, 'sorcery_speed_casting', 'opponent');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1379, 1, 1), (1379, 2, -3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, until_your_next_turn) VALUES
    (1379, 1, 'activated', 'sorceries_as_flash', 0, 'you', 1, NULL, NULL, 1),
    (1379, 2, 'activated', 'return_to_hand', 0, 'permanent', 2, 'artifact|creature|enchantment', 1, NULL),
    (1379, 3, 'activated', 'draw', 1, 'you', 2, NULL, NULL, NULL);

INSERT INTO card_static_abilities (card_id, position, effect, amount, player)
    VALUES (1445, 1, 'draw_limit', 1, 'opponent');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player) VALUES
    (1445, 1, 'you_become_target', 'any', NULL, 'opponent'),
    (1445, 2, 'becomes_target', 'any', 'you_control', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional) VALUES
    (1445, 1, 'triggered', 'draw', 1, 'you', 1, 1),
    (1445, 2, 'triggered', 'draw', 1, 'you', 2, 1);
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES
    (1450, 1, 'enter_tapped', 0),
    (1456, 1, 'enter_tapped', 0),
    (1506, 1, 'enter_tapped', 0);
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES
    (1450, 1, '{W}|{U}'),
    (1456, 1, '{U}|{B}'),
    (1506, 1, '{G}|{U}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES
    (1450, 1, '{3}{W}{U}'),
    (1456, 1, '{1}{U}{B}'),
    (1506, 1, '{3}{G}{U}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1506, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, continuous_operation, continuous_argument, continuous_power,
                          continuous_toughness) VALUES
    (1450, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'add_type', 'Creature', NULL, NULL),
    (1450, 2, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'add_subtype', 'Elemental', NULL, NULL),
    (1450, 3, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'set_colors', 'WU', NULL, NULL),
    (1450, 4, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'set_stats', NULL, 4, 4),
    (1450, 5, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'grant_keyword', 'flying', NULL, NULL),
    (1450, 6, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'grant_keyword', 'vigilance', NULL, NULL),
    (1456, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'add_type', 'Creature', NULL, NULL),
    (1456, 2, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'add_subtype', 'Elemental', NULL, NULL),
    (1456, 3, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'set_colors', 'UB', NULL, NULL),
    (1456, 4, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'set_stats', NULL, 3, 2),
    (1456, 5, 'activated', 'cant_be_blocked', 0, 'self', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (1506, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'add_type', 'Creature', NULL, NULL),
    (1506, 2, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'add_subtype', 'Plant', NULL, NULL),
    (1506, 3, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'set_colors', 'GU', NULL, NULL),
    (1506, 4, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'set_stats', NULL, 5, 5),
    (1506, 5, 'activated', 'apply_continuous', 0, 'self', 1, NULL, NULL, 'grant_keyword', 'trample', NULL, NULL),
    (1506, 1, 'triggered', 'apply_continuous', 0, 'creature', 2, 'another', 1, 'set_stats', NULL, 3, 3);

INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument) VALUES
    (1547, 1, 'add_subtype', 'land', 'add_subtype', 'Swamp'),
    (1553, 1, 'add_subtype', 'land', 'add_subtype', 'Forest');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES
    (1060, 1, '{R/W}'),
    (1060, 2, '{R/W}{R/W}{R/W}'),
    (1060, 3, '{R/W}{R/W}{R/W}{R/W}{R/W}{R/W}'),
    (1401, 1, '{G/W}'),
    (1401, 2, '{1}{G/W}{G/W}'),
    (1401, 3, '{3}{G/W}{G/W}{G/W}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_argument, continuous_power, continuous_toughness, duration, condition,
                          condition_filter) VALUES
    (1060, 1, 'activated', 'apply_continuous', 0, 'self', 1, 'set_stats', NULL, 2, 2, 'indefinite', NULL, NULL),
    (1060, 2, 'activated', 'apply_continuous', 0, 'self', 1, 'set_creature_types', 'Kithkin Spirit', NULL, NULL,
         'indefinite', NULL, NULL),
    (1060, 3, 'activated', 'apply_continuous', 0, 'self', 2, 'set_stats', NULL, 4, 4, 'indefinite', 'source_matches',
         'Spirit'),
    (1060, 4, 'activated', 'apply_continuous', 0, 'self', 2, 'set_creature_types', 'Kithkin Spirit Warrior', NULL, NULL,
         'indefinite', 'source_matches', 'Spirit'),
    (1060, 5, 'activated', 'apply_continuous', 0, 'self', 3, 'set_stats', NULL, 8, 8, 'indefinite', 'source_matches',
         'Warrior'),
    (1060, 6, 'activated', 'apply_continuous', 0, 'self', 3, 'grant_keyword', 'flying', NULL, NULL, 'indefinite',
         'source_matches', 'Warrior'),
    (1060, 7, 'activated', 'apply_continuous', 0, 'self', 3, 'grant_keyword', 'first_strike', NULL, NULL,
         'indefinite', 'source_matches', 'Warrior'),
    (1060, 8, 'activated', 'apply_continuous', 0, 'self', 3, 'set_creature_types', 'Kithkin Spirit Warrior Avatar', NULL,
         NULL, 'indefinite', 'source_matches', 'Warrior'),
    (1401, 1, 'activated', 'apply_continuous', 0, 'self', 1, 'set_stats', NULL, 2, 3, 'indefinite', NULL, NULL),
    (1401, 2, 'activated', 'apply_continuous', 0, 'self', 1, 'set_creature_types', 'Kithkin Scout', NULL, NULL,
         'indefinite', NULL, NULL),
    (1401, 3, 'activated', 'apply_continuous', 0, 'self', 2, 'set_stats', NULL, 4, 5, 'indefinite', 'source_matches',
         'Scout'),
    (1401, 4, 'activated', 'apply_continuous', 0, 'self', 2, 'set_creature_types', 'Kithkin Soldier', NULL, NULL,
         'indefinite', 'source_matches', 'Scout'),
    (1401, 5, 'activated', 'apply_continuous', 0, 'self', 3, 'set_stats', NULL, 7, 8, 'indefinite', 'source_matches',
         'Soldier'),
    (1401, 6, 'activated', 'apply_continuous', 0, 'self', 3, 'grant_protection', 'opponents', NULL, NULL,
         'indefinite', 'source_matches', 'Soldier'),
    (1401, 7, 'activated', 'apply_continuous', 0, 'self', 3, 'set_creature_types', 'Kithkin Avatar', NULL, NULL,
         'indefinite', 'source_matches', 'Soldier');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1374, 1, 'enters', 'self', 'any', NULL),
    (1374, 2, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter,
                          then_subtype) VALUES
    (1374, 1, 'triggered', 'sacrifice', 3, 'each_opponent', 1, 'creature', NULL),
    (1374, 2, 'triggered', 'return_graveyard_to_battlefield', 0, 'graveyard_creature', 2, NULL, 'Phyrexian');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1078, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, continuous_operation, duration) VALUES
    (1078, 1, 'triggered', 'counter', 0, 'ability', 1, NULL, 1, NULL, NULL),
    (1078, 2, 'triggered', 'apply_continuous', 0, 'countered_source', 1, 'artifact|creature|planeswalker', NULL,
         'remove_abilities', 'while_source');

INSERT INTO card_static_abilities (card_id, position, effect, affects, amount) VALUES (1149, 1, 'min_blockers', 'self', 3);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1149, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_subtype)
    VALUES (1149, 1, 'activated', 'search_library', 0, 'you', 1, 'Swamp');

INSERT INTO card_static_abilities (card_id, position, effect, affects, filter, object_filter) VALUES
    (1289, 1, 'cant_be_blocked_by', 'self', NULL, 'power<=2'),
    (1289, 2, 'combat_damage_unpreventable', NULL, 'creature you_control', NULL);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1289, 1, 'deals_combat_damage', 'self', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, amount_from)
    VALUES (1289, 1, 'triggered', 'damage', 0, 'permanent', 1, 'planeswalker opponent_controls', 'event_amount');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3047, 'Skeleton', 'Menace', 4, 1);
INSERT INTO card_types (card_id, type) VALUES (3047, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3047, 'Skeleton');
INSERT INTO token_cards (card_id, colors) VALUES (3047, 'B');
INSERT INTO card_keywords (card_id, keyword) VALUES (3047, 'menace');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1210, 1, 'player_attacks', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter, optional,
                          condition, token_card_id, token_tapped, token_attacking) VALUES
    (1210, 1, 'triggered', 'sacrifice', 1, 'you', 1, 'another creature|artifact', 1, NULL, NULL, NULL, NULL),
    (1210, 2, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, 'if_you_did', 3047, 1, 1);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3048, 'White Human', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3048, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3048, 'Human');
INSERT INTO token_cards (card_id, colors) VALUES (3048, 'W');

INSERT INTO card_static_abilities (card_id, position, effect, affects, object_filter)
    VALUES (1019, 1, 'power_equals_count', 'self', 'creature you_control');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1019, 1, 'player_attacks', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          token_tapped, token_attacking)
    VALUES (1019, 1, 'triggered', 'create_token', 1, 'you', 1, 3048, 1, 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1372, 1, 'enters', 'self', 'any'),
    (1372, 2, 'attackers_unblocked', 'any', 'opponent');
INSERT INTO card_mana_abilities (card_id, ability_index, produces)
    VALUES (1372, 1, '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1372, 1, 'triggered', 'draw', 3, 'you', 1),
    (1372, 1, 'triggered', 'draw', 3, 'opponent', 2),
    (1372, 2, 'triggered', 'source_to_opponent', 0, 'none', 2),
    (1372, 3, 'triggered', 'untap_source', 0, 'none', 2);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1194, 1, 'deals_combat_damage', 'self');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1194, 1, 'dash', '{1}{R}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          then_play) VALUES
    (1194, 1, 'triggered', 'create_token', 1, 'you', 1, 3013, NULL),
    (1194, 2, 'triggered', 'exile_library_top', 1, 'opponent', 1, NULL, 'cast');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, from_zone, once_per_batch) VALUES
    (1211, 1, 'attacks', 'self', 'any', NULL, 0),
    (1211, 2, 'put_into_exile', 'any', 'you', 'library|graveyard', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          then_play) VALUES
    (1211, 1, 'triggered', 'exile_library_top', 1, 'you', 1, NULL, 'play'),
    (1211, 1, 'triggered', 'put_counters', 1, 'self', 2, '+1/+1', NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1023, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, look_filter,
                          then_play, then_play_until, then_play_cost_increase, then_play_by_owner) VALUES
    (1023, 1, 'triggered', 'look_hand', 0, 'target_opponent', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (1023, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 1, 1, 'nonland', 'play', 'while_exiled', 2, 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1430, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          then_play, then_play_until) VALUES
    (1430, 1, 'triggered', 'exile_graveyard_card', 0, 'own_graveyard_card', 1, 'noncreature nonland', 'cast',
         'end_of_your_next_turn');

INSERT INTO card_triggers (card_id, ability_index, event, subject, if_graveyard_count) VALUES
    (1216, 1, 'enters', 'self', 0), (1216, 2, 'attacks', 'self', 7);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, amount_from,
                          condition, condition_count, then_play) VALUES
    (1216, 1, 'triggered', 'discard_chosen', 2, 'you', 1, 1, NULL, NULL, 0, NULL),
    (1216, 2, 'triggered', 'draw', 0, 'you', 1, NULL, 'discarded', NULL, 0, NULL),
    (1216, 1, 'triggered', 'exile_graveyard_random', 1, 'you', 2, NULL, NULL, 'graveyard_at_least', 7, 'play');
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1221, 1, 'evoke', 1, 'red');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, divided)
    VALUES (1221, 1, 'enters', 'damage', 4, 'permanent', 'creature|planeswalker', 1);

INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1235, 1, 'alternative', 1, 'red');
INSERT INTO card_effects (card_id, position, event, action, amount, target, divided)
    VALUES (1235, 1, 'cast', 'damage', 4, 'creature', 1);

INSERT INTO card_additional_costs (card_id, position, kind) VALUES (1391, 1, 'x_life');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, divided)
    VALUES (1391, 1, 'cast', 'damage', 0, 'creature', 1, 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1099, 1, 'cast', 'mill', 3, 'player');

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1185, 1, 'cast', 'lose_life', 2, 'player'),
    (1185, 2, 'cast', 'gain_life', 2, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target, optional) VALUES
    (1176, 1, 'cast', 'discard', 2, 'player', NULL),
    (1176, 2, 'cast', 'copy_spell', 1, 'target_controller', 1);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1104, 1, 'replicate', '{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1104, 1, 'cast', 'counter', 0, 'spell', '{2}');

INSERT INTO card_effects (card_id, position, event, action, amount, target, optional, unless_pays) VALUES
    (1236, 1, 'cast', 'damage', 3, 'any', NULL, NULL),
    (1236, 2, 'cast', 'copy_spell', 1, 'target_controller', 1, '{R}{R}');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3080, 'Human Soldier', '', 1, 1),
    (3081, 'Otter', 'Prowess', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3080, 'Creature'), (3081, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3080, 'Human'), (3080, 'Soldier'), (3081, 'Otter');
INSERT INTO token_cards (card_id, colors) VALUES (3080, 'W'), (3081, 'UR');
INSERT INTO card_keywords (card_id, keyword) VALUES (3081, 'prowess');

INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (1022, 'triggered', 1, 1, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1022, 1, 'cast', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, token_card_id, mode) VALUES
    (1022, 1, 'triggered', 'create_token', 2, 'you', 1, NULL, NULL, 3080, 1),
    (1022, 2, 'triggered', 'put_counters', 1, 'each_creature', 1, 'you_control', '+1/+1', NULL, 2);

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

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1222, 1, 'enters', 'self', 'any', NULL),
    (1222, 2, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          then_play, then_play_until, amount_from) VALUES
    (1222, 1, 'triggered', 'exile_graveyard_card', 0, 'own_graveyard_card', 1, 'Equipment|instant|sorcery', 'play',
         'end_of_your_next_turn', NULL),
    (1222, 1, 'triggered', 'damage', 0, 'any', 2, NULL, NULL, NULL, 'event_amount');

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

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1397, 1, '', 1), (1397, 2, '', -1), (1397, 3, '', -7);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional) VALUES
    (1397, 1, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 1, 'land', 1),
    (1397, 1, 'activated', 'damage', 1, 'any', 2, NULL, NULL),
    (1397, 1, 'activated', 'graveyard_retrace', 0, 'you', 3, NULL, NULL);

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

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, min_nth_this_turn)
    VALUES (1028, 1, 'cast', 'self', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1028, 1, 'triggered', 'copy_spell', 1, 'you', 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1152, 1, '', 1), (1152, 2, '', -2), (1152, 3, '', -6);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter) VALUES
    (1152, 1, 'activated', 'discard', 1, 'each_player', 1, NULL),
    (1152, 1, 'activated', 'sacrifice', 1, 'player', 2, 'creature'),
    (1152, 1, 'activated', 'separate_piles', 0, 'player', 3, NULL);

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

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1033, 1, 'enters', 'self'), (1033, 2, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, link) VALUES
    (1033, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL),
    (1033, 1, 'triggered', 'exile', 0, 'creature', 2, 'opponent_controls', 'until_opponent_monarch');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, monarch) VALUES
    (1217, 1, 'enters', 'self', 'any', NULL),
    (1217, 2, 'player_attacks', 'any', 'opponent', 'you_attacked');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (1217, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL),
    (1217, 1, 'triggered', 'damage', 0, 'opponent', 2, 'recipient_hand');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, granted, monarch) VALUES
    (1405, 1, 'enters', 'self', 'any', NULL, 0, NULL),
    (1405, 2, 'step_begins', 'any', 'you', 'begin_combat', 0, NULL),
    (1405, 3, 'attacks', 'any', 'any', NULL, 1, 'attacked');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          continuous_operation, continuous_argument) VALUES
    (1405, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL, NULL),
    (1405, 1, 'triggered', 'put_counters', 1, 'creature', 2, '+1/+1', NULL, NULL),
    (1405, 2, 'triggered', 'grant_trigger', 3, 'previous_target', 2, NULL, NULL, NULL),
    (1405, 1, 'triggered', 'apply_continuous', 0, 'event_object', 3, NULL, 'grant_keyword', 'double_strike'),
    (1405, 2, 'triggered', 'apply_continuous', 0, 'event_object', 3, NULL, 'grant_keyword', 'trample');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1444, 1, 'enters', 'self'), (1444, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional, condition) VALUES
    (1444, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL),
    (1444, 1, 'triggered', 'cant_block', 0, 'creature', 2, 1, NULL),
    (1444, 2, 'triggered', 'cant_block', 0, 'each_player', 2, NULL, 'monarch');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3091, 'Human Knight', 'Trample, haste', 2, 2);
INSERT INTO card_types (card_id, type) VALUES (3091, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3091, 'Human'), (3091, 'Knight');
INSERT INTO token_cards (card_id, colors) VALUES (3091, 'R');
INSERT INTO card_keywords (card_id, keyword) VALUES (3091, 'trample'), (3091, 'haste');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, granted, once_per_batch)
    VALUES (1427, 1, 'deals_combat_damage', 'any', 'creature you_control', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_x, token_card_id) VALUES
    (1427, 1, 'cast', 'create_token', 0, 'you', 1, 1, 3091),
    (1427, 2, 'cast', 'grant_trigger', 1, 'none', 1, NULL, NULL),
    (1427, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3090, 'Illusion', '', 0, 0);
INSERT INTO card_types (card_id, type) VALUES (3090, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3090, 'Illusion');
INSERT INTO token_cards (card_id, colors) VALUES (3090, 'U');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1030, 1, 'enters', 'self'), (1030, 2, 'leaves_battlefield', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, link, token_card_id) VALUES
    (1030, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland nontoken opponent_controls mv<=4', 1,
     'exiled_with_source', NULL),
    (1030, 1, 'triggered', 'create_linked_token', 0, 'none', 2, NULL, NULL, NULL, 3090);

INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1059, 1, 'domain_cost_reduction', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1059, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, link)
    VALUES (1059, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland opponent_controls', 'until_source_leaves');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1081, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional)
    VALUES (1081, 1, 'triggered', 'exile_return', 0, 'permanent', 1, 'nonland you_control', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1014, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, then_delayed, condition, counter_kind) VALUES
    (1014, 1, 'triggered', 'exile', 0, 'permanent', 1, 'another nonland', 1, 1, NULL, NULL),
    (1014, 1, 'delayed', 'return_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL),
    (1014, 2, 'delayed', 'put_counters', 1, 'self', 1, NULL, NULL, NULL, 'it_returned_to_you', '+1/+1');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3070, 'Wurm', '', 5, 5),
    (3071, 'Red Elemental', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3070, 'Creature'), (3071, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3070, 'Wurm'), (3071, 'Elemental');
INSERT INTO card_keywords (card_id, keyword) VALUES (3070, 'trample');
INSERT INTO token_cards (card_id, colors) VALUES (3070, 'G'), (3071, 'R');

INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack, escape_exiles)
    VALUES (1437, '{G}{G}{U}{U}', 0, 5);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1437, 1, 'enters', 'self'), (1437, 2, 'enters', 'self'), (1437, 3, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition, choice_filter) VALUES
    (1437, 1, 'triggered', 'sacrifice_source', 0, 'none', 1, 'not_escaped', NULL),
    (1437, 1, 'triggered', 'gain_life', 3, 'you', 2, NULL, NULL),
    (1437, 2, 'triggered', 'draw', 1, 'you', 2, NULL, NULL),
    (1437, 3, 'triggered', 'put_from_hand', 1, 'you', 2, NULL, 'land'),
    (1437, 1, 'triggered', 'gain_life', 3, 'you', 3, NULL, NULL),
    (1437, 2, 'triggered', 'draw', 1, 'you', 3, NULL, NULL),
    (1437, 3, 'triggered', 'put_from_hand', 1, 'you', 3, NULL, 'land');

INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack, escape_exiles)
    VALUES (1429, '{R}{R}{W}{W}', 0, 5);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1429, 1, 'enters', 'self'), (1429, 2, 'enters', 'self'), (1429, 3, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (1429, 1, 'triggered', 'sacrifice_source', 0, 'none', 1, 'not_escaped'),
    (1429, 1, 'triggered', 'damage', 3, 'any', 2, NULL),
    (1429, 2, 'triggered', 'gain_life', 3, 'you', 2, NULL),
    (1429, 1, 'triggered', 'damage', 3, 'any', 3, NULL),
    (1429, 2, 'triggered', 'gain_life', 3, 'you', 3, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1295, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1295, 1, 'triggered', 'destroy', 0, 'permanent', 1, 'noncreature');

INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone) VALUES
    (1296, 1, 'leaves_battlefield', 'self', 'graveyard'),
    (1296, 2, 'put_into_graveyard', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1296, 1, 'triggered', 'create_token', 3, 'you', 1, 3070),
    (1296, 1, 'triggered', 'shuffle_it_into_library', 0, 'none', 2, NULL);

INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1311, 1, 'shuffle_into_library_instead');

INSERT INTO card_keywords (card_id, keyword) VALUES
    (1312, 'cant_be_countered'), (1312, 'protection_from_colored_spells');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1312, 1, 'cast', 'self'), (1312, 2, 'attacks', 'self'), (1312, 3, 'put_into_graveyard', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1312, 1, 'triggered', 'extra_turn', 0, 'you', 1),
    (1312, 1, 'triggered', 'sacrifice', 6, 'each_opponent', 2),
    (1312, 1, 'triggered', 'owner_shuffles_graveyard', 0, 'none', 3);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1214, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard)
    VALUES (1214, 1, '{3}{R}{R}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, token_card_id) VALUES
    (1214, 1, 'triggered', 'discard', 2, 'you', 1, NULL, NULL),
    (1214, 2, 'triggered', 'draw', 2, 'you', 1, NULL, NULL),
    (1214, 3, 'triggered', 'create_token', 0, 'you', 1, 'discarded_nonland', 3071),
    (1214, 1, 'activated', 'create_token', 2, 'you', 1, NULL, 3071);

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1184, 1, 'cast', 'play_from_graveyard', 0, 'you'),
    (1184, 2, 'cast', 'exile_instead_of_graveyard', 0, 'you');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source)
    VALUES (1341, 1, '{1}', 1), (1341, 2, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1341, 1, 'activated', 'untap', 0, 'permanent', 1, 'another artifact'),
    (1341, 1, 'activated', 'cant_be_blocked', 0, 'creature', 2, NULL);

UPDATE cards SET produces = '{C}{C}' WHERE id = 1526;
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES (1526, 1, 'plays_land', 'another', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1526, 1, 'triggered', 'sacrifice_source', 0, 'none', 1);

UPDATE cards SET produces = '{C}{C}' WHERE id = 1323;
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1323, 1, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (1323, 1, 'triggered', 'flip_coin', 0, 'you', 1, NULL),
    (1323, 2, 'triggered', 'damage', 3, 'you', 1, 'lost_flip');

UPDATE cards SET produces = '{C}{C}{C}' WHERE id = 1340;
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1340, 1, 'doesnt_untap', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_source_matches) VALUES
    (1340, 1, 'step_begins', 'any', 'you', 'upkeep', NULL),
    (1340, 2, 'step_begins', 'any', 'you', 'draw', 'tapped');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mana, condition,
                          condition_filter) VALUES
    (1340, 1, 'triggered', 'pay_mana', 0, 'you', 1, '{4}', NULL, NULL),
    (1340, 2, 'triggered', 'untap_source', 0, 'none', 1, NULL, 'if_you_did', NULL),
    (1340, 1, 'triggered', 'damage', 1, 'you', 2, NULL, 'source_matches', 'tapped');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, from_zone) VALUES
    (1369, 1, 'enters', 'self', 'any', NULL, 'stack'),
    (1369, 2, 'step_begins', 'any', 'you', 'upkeep', NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1369, 3, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, amount_from,
                          until_your_next_turn) VALUES
    (1369, 1, 'triggered', 'player_protection', 0, 'you', 1, NULL, NULL, 1),
    (1369, 1, 'triggered', 'lose_life', 0, 'you', 2, 'burden', 'source_counters', NULL),
    (1369, 1, 'activated', 'put_counters', 1, 'self', 3, 'burden', NULL, NULL),
    (1369, 2, 'activated', 'draw', 0, 'you', 3, 'burden', 'source_counters', NULL);

INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1363, 1, '{W}|{U}|{B}|{R}|{G}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1363, 2, '', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1363, 3, 'step_begins', 'any', 'you', 'main1');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, mana) VALUES
    (1363, 1, 'activated', 'put_counters', 1, 'self', 2, 'charge', NULL),
    (1363, 1, 'triggered', 'remove_counters_for_mana', 0, 'self', 3, 'charge', '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1371, 1, 'enters', 'self');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, spend_restriction)
    VALUES (1371, 2, '{C}{C}', 'not_nonartifact_spells');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_power, continuous_toughness, target_optional, condition) VALUES
    (1371, 1, 'triggered', 'apply_continuous', 0, 'creature', 1, 'adjust_stats', -5, -5, 1, NULL),
    (1371, 2, 'triggered', 'draw', 2, 'you', 1, NULL, NULL, NULL, NULL, 'no_target_chosen');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1361, 1, 'deals_any_combat_damage', 'attached');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, remove_counter_kind,
                                      remove_counter_count) VALUES
    (1361, 2, '', 0, 'charge', 1),
    (1361, 3, '', 0, 'charge', 1),
    (1361, 4, '', 0, 'charge', 1),
    (1361, 5, '{2}', 1, NULL, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_power, continuous_toughness, counter_kind, target_filter) VALUES
    (1361, 1, 'triggered', 'put_counters', 2, 'self', 1, NULL, NULL, NULL, 'charge', NULL),
    (1361, 1, 'activated', 'apply_continuous', 0, 'attached', 2, 'adjust_stats', 2, 2, NULL, NULL),
    (1361, 1, 'activated', 'apply_continuous', 0, 'creature', 3, 'adjust_stats', -1, -1, NULL, NULL),
    (1361, 1, 'activated', 'gain_life', 2, 'you', 4, NULL, NULL, NULL, NULL, NULL),
    (1361, 1, 'activated', 'attach', 0, 'creature', 5, NULL, NULL, NULL, NULL, 'you_control');

INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, tap_source, produces, condition, variable,
                                 once_per_turn)
    VALUES (1418, 1, '{0}', 0, '{U}|{R}', 'your_turn', 'source_power', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1418, 2, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (1418, 1, 'triggered', 'put_counters', 1, 'self', 2, '+1/+1'),
    (1418, 2, 'triggered', 'damage', 1, 'each_opponent', 2, NULL);

INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, produces, exhaust)
    VALUES (1443, 1, '{G}', '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, exhaust)
    VALUES (1443, 2, '{U}', 1, 1), (1443, 3, '{R}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1443, 1, 'activated', 'draw', 3, 'you', 2),
    (1443, 1, 'activated', 'damage', 3, 'any', 3);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1319, 2, 'enters', 'self');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, variable)
    VALUES (1319, 1, '{W}|{U}|{B}|{R}|{G}', 'imprinted_colors');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, look_filter, link)
    VALUES (1319, 1, 'triggered', 'exile_chosen', 1, 'you', 2, 1, 'nonartifact nonland', 'exiled_with_source');

INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (1325, 1, 'discard_land_or_graveyard', 0);
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1325, 1, '{W}|{U}|{B}|{R}|{G}');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1334, 1, '{X}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, targets_x)
    VALUES (1334, 1, 'activated', 'untap', 0, 'permanent', 1, 'land', 1);

UPDATE cards SET produces = '{G}' WHERE id = 1524;
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, cost_reduction_filter)
    VALUES (1524, 1, '{1}{G}', 1, 'legendary creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          search_type, search_subtype, search_destination, optional) VALUES
    (1524, 1, 'activated', 'destroy', 0, 'permanent', 1,
     'artifact opponent_controls|enchantment opponent_controls|nonbasic land opponent_controls', NULL, NULL, NULL, NULL),
    (1524, 2, 'activated', 'search_library', 0, 'target_controller', 1, NULL, 'Land',
     'Plains|Island|Swamp|Mountain|Forest', 'battlefield', 1);

UPDATE cards SET produces = '{U}' WHERE id = 1538;
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, cost_reduction_filter)
    VALUES (1538, 1, '{3}{U}', 1, 'legendary creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1538, 1, 'activated', 'return_to_hand', 0, 'permanent', 1, 'artifact|creature|enchantment|planeswalker');

INSERT INTO card_static_abilities (card_id, position, effect, affects, amount)
    VALUES (1143, 1, 'stats_equal_graveyard_types', 'self', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1143, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, look_take,
                          look_filter, look_optional, look_rest, optional)
    VALUES (1143, 1, 'triggered', 'look_take', 0, 'you', 1, 'event_amount', 1, 'creature', 1, 'mill', 1);

INSERT INTO card_static_abilities (card_id, position, effect, affects, amount)
    VALUES (1220, 1, 'stats_equal_graveyard_types', 'self', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1220, 1, 'enters', 'any', 'Lhurgoyf creature you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1220, 1, 'triggered', 'event_object_damage', 0, 'any', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter)
    VALUES (1051, 1, 'cast', 'vote_exile', 0, 'none', 'nonland');

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (1188, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, -1, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1188, 1, 'enters', 'self'), (1188, 2, 'leaves_battlefield', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1188, 1, 'cast', 'enchant', 0, 'graveyard_creature', 1),
    (1188, 1, 'triggered', 'return_and_attach', 0, 'none', 1),
    (1188, 1, 'triggered', 'sacrifice_returned', 0, 'none', 2);

INSERT INTO card_keywords (card_id, keyword) VALUES (1189, 'flash_sacrifice');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1189, 1, 'enters', 'self'), (1189, 2, 'leaves_battlefield', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1189, 1, 'triggered', 'return_and_attach', 0, 'graveyard_creature', 1),
    (1189, 1, 'triggered', 'sacrifice_returned', 0, 'none', 2);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3440, 'Rebel', '', 2, 2);
INSERT INTO card_types (card_id, type) VALUES (3440, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3440, 'Rebel');
INSERT INTO token_cards (card_id, colors) VALUES (3440, 'R');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1054, 1, '{1}{W}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, min_attackers) VALUES
    (1054, 1, 'enters', 'self', 0), (1054, 2, 'attacks', 'attached', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id) VALUES
    (1054, 1, 'triggered', 'create_token_attach', 1, 'you', 1, NULL, 3440),
    (1054, 1, 'triggered', 'draw', 1, 'you', 2, NULL, NULL),
    (1054, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL);

INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1396, 1, 'stats_equal_domain', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1396, 1, 'attacks', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (1396, 'triggered', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, amount_from,
                          target_optional) VALUES
    (1396, 1, 'triggered', 'discard', 1, 'you', 1, 1, NULL, NULL),
    (1396, 2, 'triggered', 'draw', 0, 'you', 1, 1, 'discarded', NULL),
    (1396, 3, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 1, 2, NULL, 1);


INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3161, 'Goblin Shaman', 'Whenever this token attacks, create a Treasure token.', 2, 2);
INSERT INTO card_types (card_id, type) VALUES (3161, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3161, 'Goblin'), (3161, 'Shaman');
INSERT INTO token_cards (card_id, colors) VALUES (3161, 'R');
INSERT INTO card_triggers (card_id, ability_index, event, subject, chapter) VALUES
    (3161, 1, 'attacks', 'self', 0),
    (1249, 1, 'chapter', 'self', 1), (1249, 2, 'chapter', 'self', 2), (1249, 3, 'chapter', 'self', 3);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (4249, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, amount_from,
                          token_card_id, target_filter, then_gains, then_delayed) VALUES
    (3161, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, 3013, NULL, NULL, NULL),
    (1249, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, 3161, NULL, NULL, NULL),
    (1249, 1, 'triggered', 'discard_chosen', 2, 'you', 2, 1, NULL, NULL, NULL, NULL, NULL),
    (1249, 2, 'triggered', 'draw', 0, 'you', 2, NULL, 'discarded', NULL, NULL, NULL, NULL),
    (1249, 1, 'triggered', 'exile_return_transformed', 1, 'self', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (4249, 1, 'activated', 'create_token_copy', 0, 'creature', 1, NULL, NULL, NULL, 'nonlegendary you_control another',
         'haste', 1),
    (4249, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3162, 'Dragon', 'Flying / Firebending 4', 4, 4);
INSERT INTO card_types (card_id, type) VALUES (3162, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3162, 'Dragon');
INSERT INTO card_keywords (card_id, keyword) VALUES (3162, 'flying');
INSERT INTO token_cards (card_id, colors) VALUES (3162, 'R');
INSERT INTO card_triggers (card_id, ability_index, event, subject, chapter) VALUES
    (3162, 1, 'attacks', 'self', 0), (4251, 1, 'attacks', 'self', 0),
    (1251, 1, 'chapter', 'self', 1), (1251, 2, 'chapter', 'self', 2), (1251, 3, 'chapter', 'self', 3);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (4251, 1, '{8}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mana,
                          mana_until_end_of_combat, token_card_id, then_play, then_play_until) VALUES
    (3162, 1, 'triggered', 'add_mana', 0, 'you', 1, '{R}{R}{R}{R}', 1, NULL, NULL, NULL),
    (4251, 1, 'triggered', 'add_mana', 0, 'you', 1, '{R}{R}{R}{R}', 1, NULL, NULL, NULL),
    (4251, 1, 'activated', 'create_token', 1, 'you', 1, NULL, NULL, 3162, NULL, NULL),
    (1251, 1, 'triggered', 'exile_library_top', 3, 'you', 1, NULL, NULL, NULL, 'play', 'end_of_your_next_turn'),
    (1251, 1, 'triggered', 'add_mana', 0, 'you', 2, '{W}|{U}|{B}|{R}|{G}', NULL, NULL, NULL, NULL),
    (1251, 1, 'triggered', 'exile_return_transformed', 1, 'self', 3, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1436, 1, '', 2), (1436, 2, '', 1), (1436, 3, '', -5);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id, continuous_operation, continuous_argument, continuous_power,
                          continuous_toughness, duration) VALUES
    (1436, 1, 'activated', 'create_token', 1, 'you', 1, NULL, 3011, NULL, NULL, NULL, NULL, NULL),
    (1436, 1, 'activated', 'apply_continuous', 0, 'permanent', 2, 'artifact|creature', NULL, 'remove_abilities', NULL,
         NULL, NULL, 'indefinite'),
    (1436, 2, 'activated', 'apply_continuous', 0, 'previous_target', 2, NULL, NULL, 'set_colors', 'G', NULL, NULL,
         'indefinite'),
    (1436, 3, 'activated', 'apply_continuous', 0, 'previous_target', 2, NULL, NULL, 'set_type', 'Creature', NULL, NULL,
         'indefinite'),
    (1436, 4, 'activated', 'apply_continuous', 0, 'previous_target', 2, NULL, NULL, 'set_subtypes', 'Elk', NULL,
         NULL, 'indefinite'),
    (1436, 5, 'activated', 'apply_continuous', 0, 'previous_target', 2, NULL, NULL, 'set_stats', NULL, 3, 3,
         'indefinite'),
    (1436, 1, 'activated', 'exchange_control', 0, 'permanent', 3, 'artifact you_control|creature you_control', NULL,
         NULL, NULL, NULL, NULL, NULL),
    (1436, 2, 'activated', 'exchange_control', 0, 'creature', 3, 'opponent_controls power<=3', NULL, NULL, NULL, NULL,
         NULL, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1314, 1, '', 0), (1314, 2, '', -3), (1314, 3, '', -7);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, step, granted) VALUES
    (1314, 4, 'enters', 'another', 'any', 'artifact you_control', NULL, 0),
    (1314, 5, 'step_begins', 'any', 'you', NULL, 'begin_combat', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, search_filter, continuous_operation, continuous_argument, continuous_power,
                          continuous_toughness, duration) VALUES
    (1314, 1, 'triggered', 'put_counters', 1, 'self', 4, NULL, 'loyalty', NULL, NULL, NULL, NULL, NULL, NULL),
    (1314, 1, 'activated', 'untap', 0, 'permanent', 1, 'artifact|creature', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1314, 2, 'activated', 'put_counters', 1, 'previous_target', 1, 'artifact creature', '+1/+1', NULL, NULL, NULL,
         NULL, NULL, NULL),
    (1314, 1, 'activated', 'search_library', 0, 'you', 2, NULL, NULL, 'artifact mv<=1', NULL, NULL, NULL, NULL, NULL),
    (1314, 1, 'activated', 'create_emblem', 5, 'you', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1314, 1, 'triggered', 'put_counters', 3, 'permanent', 5, 'artifact you_control', '+1/+1', NULL, NULL, NULL, NULL,
         NULL, NULL),
    (1314, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 5, 'noncreature', NULL, NULL, 'set_stats', NULL, 0,
         0, 'indefinite'),
    (1314, 3, 'triggered', 'apply_continuous', 0, 'previous_target', 5, 'noncreature', NULL, NULL, 'add_subtype',
         'Robot', NULL, NULL, 'indefinite'),
    (1314, 4, 'triggered', 'apply_continuous', 0, 'previous_target', 5, 'noncreature', NULL, NULL, 'add_type',
         'Creature', NULL, NULL, 'indefinite');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1316, 1, 'cast', 'self', 'any', NULL), (1316, 2, 'cast', 'any', 'you', 'colorless');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1316, 1, '', 2), (1316, 2, '', 0), (1316, 3, '', -11);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, mana, search_filter, search_destination, then_play, then_play_free) VALUES
    (1316, 1, 'triggered', 'exile', 0, 'permanent', 1, 'colored', 1, NULL, NULL, NULL, NULL, NULL),
    (1316, 1, 'triggered', 'exile', 0, 'permanent', 2, 'colored', 1, NULL, NULL, NULL, NULL, NULL),
    (1316, 1, 'activated', 'gain_life', 3, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1316, 2, 'activated', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1316, 1, 'activated', 'add_mana', 0, 'you', 2, NULL, NULL, '{C}{C}{C}', NULL, NULL, NULL, NULL),
    (1316, 1, 'activated', 'search_library', -1, 'you', 3, NULL, NULL, NULL, 'colorless nonland', 'exile', 'cast', 1);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3500, 'Boo', 'Trample, haste', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3500, 'Creature');
INSERT INTO card_supertypes (card_id, supertype) VALUES (3500, 'Legendary');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3500, 'Hamster');
INSERT INTO card_keywords (card_id, keyword) VALUES (3500, 'trample'), (3500, 'haste');
INSERT INTO token_cards (card_id, colors) VALUES (3500, 'R');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1398, 1, 'enters', 'self', 'any', NULL), (1398, 2, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1398, 1, '', 1), (1398, 2, '', -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, token_card_id,
                          target_filter, target_optional, counter_kind, choice_filter, condition, condition_filter,
                          amount_from) VALUES
    (1398, 1, 'triggered', 'create_token', 1, 'you', 1, 1, 3500, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1398, 1, 'triggered', 'create_token', 1, 'you', 2, 1, 3500, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1398, 1, 'activated', 'put_counters', 3, 'creature', 1, NULL, NULL, 'trample|haste', 1, '+1/+1', NULL, NULL, NULL,
         NULL),
    (1398, 1, 'activated', 'sacrifice', 1, 'you', 2, NULL, NULL, NULL, NULL, NULL, 'creature', NULL, NULL, NULL),
    (1398, 2, 'activated', 'reflexive_trigger', 1, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL, 'if_you_did', NULL,
         NULL),
    (1398, 1, 'reflexive', 'damage', 0, 'any', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'event_amount'),
    (1398, 2, 'reflexive', 'draw', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, 'sacrificed_matches', 'Hamster',
         'event_amount');

INSERT INTO card_static_abilities (card_id, position, effect, object_filter, mana) VALUES
    (1297, 1, 'extra_mana_when_tapped', 'Forest', '{G}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1297, 1, '', 1), (1297, 2, '', -8);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, counter_kind, continuous_operation, continuous_argument, continuous_power,
                          continuous_toughness, duration, search_type, search_subtype, search_destination,
                          search_enters_tapped) VALUES
    (1297, 1, 'activated', 'put_counters', 3, 'permanent', 1, 'noncreature land you_control', 1, '+1/+1', NULL, NULL,
         NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1297, 2, 'activated', 'untap', 0, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
         NULL, NULL, NULL),
    (1297, 3, 'activated', 'apply_continuous', 0, 'previous_target', 1, NULL, NULL, NULL, 'add_type', 'Creature', NULL,
         NULL, 'indefinite', NULL, NULL, NULL, NULL),
    (1297, 4, 'activated', 'apply_continuous', 0, 'previous_target', 1, NULL, NULL, NULL, 'set_stats', NULL, 0, 0,
         'indefinite', NULL, NULL, NULL, NULL),
    (1297, 5, 'activated', 'apply_continuous', 0, 'previous_target', 1, NULL, NULL, NULL, 'add_subtype', 'Elemental',
         NULL, NULL, 'indefinite', NULL, NULL, NULL, NULL),
    (1297, 6, 'activated', 'apply_continuous', 0, 'previous_target', 1, NULL, NULL, NULL, 'grant_keyword', 'vigilance',
         NULL, NULL, 'indefinite', NULL, NULL, NULL, NULL),
    (1297, 7, 'activated', 'apply_continuous', 0, 'previous_target', 1, NULL, NULL, NULL, 'grant_keyword', 'haste',
         NULL, NULL, 'indefinite', NULL, NULL, NULL, NULL),
    (1297, 1, 'activated', 'emblem_grant_keyword', 0, 'you', 2, 'land', NULL, NULL, 'grant_keyword', 'indestructible',
         NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1297, 2, 'activated', 'search_library', -1, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, 'Land',
         'Forest', 'battlefield', 1);

INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, condition) VALUES
    (1280, 1, 'grant_retrace', 'artifact nonland|creature nonland|enchantment nonland|planeswalker nonland',
         'your_turn');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest)
    VALUES (1280, 1, 'triggered', 'look_take', 3, 'you', 1, 1, 'land', 1, 'mill');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1280, 1, 'attacks', 'self');

INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, amount)
    VALUES (1248, 1, 'grant_escape', 'nonland', 3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1248, 1, 'step_begins', 'any', 'any', 'end');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1248, 1, 'triggered', 'sacrifice_source', 0, 'none', 1);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3520, 'Spirit (endure)', '', 1, 1),
    (3521, 'Warrior', '', 1, 1),
    (3522, 'Orc Army', '', 0, 0);
INSERT INTO card_types (card_id, type) VALUES (3520, 'Creature'), (3521, 'Creature'), (3522, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3520, 'Spirit'), (3521, 'Warrior'), (3522, 'Orc'),
    (3522, 'Army');
INSERT INTO token_cards (card_id, colors) VALUES (3520, 'W'), (3521, 'R'), (3522, 'B');

INSERT INTO card_static_abilities (card_id, position, effect, player, condition)
    VALUES (1018, 1, 'cant_cast_spells', 'opponent', 'your_turn');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1018, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          token_tapped, token_attacking, then_delayed) VALUES
    (1018, 1, 'triggered', 'create_token', 2, 'you', 1, 3521, 1, 1, 1),
    (1018, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1002, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mana, condition,
                          token_card_id) VALUES
    (1002, 1, 'triggered', 'pay_mana', 0, 'you', 1, '{1}{W}', NULL, NULL),
    (1002, 2, 'triggered', 'endure', 1, 'self', 1, NULL, 'if_you_did', 3520);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1440, 1, 'becomes_target', 'self', 'opponent'),
    (1440, 2, 'player_attacks', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays,
                          amount_from, count_filter, target_filter, counter_kind, connive) VALUES
    (1440, 1, 'triggered', 'counter', 0, 'targeting_object', 1, '{1}', NULL, NULL, NULL, NULL, NULL),
    (1440, 1, 'triggered', 'draw', 0, 'you', 2, NULL, 'count', 'attacking creature', NULL, NULL, 1),
    (1440, 2, 'triggered', 'discard', 0, 'you', 2, NULL, 'count', 'attacking creature', NULL, NULL, NULL),
    (1440, 3, 'triggered', 'put_counters', 0, 'creature', 2, NULL, 'discarded_nonland', NULL, 'attacking', '+1/+1',
     NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, except_first_draw_step) VALUES
    (1141, 1, 'enters', 'self', 'any', 0),
    (1141, 2, 'draws', 'any', 'opponent', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1141, 1, 'triggered', 'damage', 1, 'any', 1, NULL),
    (1141, 2, 'triggered', 'amass', 1, 'you', 1, 3522),
    (1141, 1, 'triggered', 'damage', 1, 'any', 2, NULL),
    (1141, 2, 'triggered', 'amass', 1, 'you', 2, 3522);

INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter, amount_from) VALUES
    (1048, 1, 'cast', 'sacrifice', 0, 'each_player', 'land', 'over_fewest'),
    (1048, 2, 'cast', 'discard', 0, 'each_player', NULL, 'over_fewest'),
    (1048, 3, 'cast', 'sacrifice', 0, 'each_player', 'creature', 'over_fewest');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1299, 1, 'kicker', '{1}{B}');
INSERT INTO card_modes (card_id, choose_min, choose_max, kicker_picks) VALUES (1299, 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1299, 1, 'cast', 'exile', 0, 'permanent', 'artifact|enchantment', 1),
    (1299, 2, 'cast', 'exile', 0, 'permanent', 'nonland', 2);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1066, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, count_filter,
                          look_take, look_optional, look_rest, condition) VALUES
    (1066, 1, 'triggered', 'look_take', 0, 'you', 1, 'devotion', 'blue', 1, 1, 'keep_top', NULL),
    (1066, 2, 'triggered', 'win_game', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, 'looked_at_library');

INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1084, 1, 'evoke', 1, 'blue');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional)
    VALUES (1084, 1, 'enters', 'spell_to_library', 0, 'spell', 'creature|planeswalker', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter) VALUES
    (1103, 1, 'cast', 'put_from_hand', 1, 'you', 'creature'),
    (1103, 2, 'cast', 'sacrifice_put_unless_pays', 2, 'you', NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1449, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_optional,
                          look_rest, look_one_per_type)
    VALUES (1449, 1, 'triggered', 'look_take', 10, 'you', 1, 7, 1, 'bottom_random', 1);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3540, 'Phyrexian Germ', '', 0, 0),
    (3541, 'Artifact Construct', 'This token gets +1/+1 for each artifact you control.', 0, 0),
    (3542, 'Cat', '', 2, 2),
    (3543, 'Flying Construct', 'Flying, haste', 4, 4);
INSERT INTO card_types (card_id, type) VALUES
    (3540, 'Creature'), (3541, 'Artifact'), (3541, 'Creature'), (3542, 'Creature'), (3543, 'Artifact'),
    (3543, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES
    (3540, 'Phyrexian'), (3540, 'Germ'), (3541, 'Construct'), (3542, 'Cat'), (3543, 'Construct');
INSERT INTO card_keywords (card_id, keyword) VALUES (3543, 'flying'), (3543, 'haste');
INSERT INTO token_cards (card_id, colors) VALUES (3540, 'B'), (3541, ''), (3542, 'G'), (3543, '');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness, object_filter)
    VALUES (3541, 1, 'adjust_stats', 'self', 'adjust_stats_per_count', 1, 1, 'artifact you_control');

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness, object_filter)
    VALUES (1366, 1, 'adjust_stats', 'attached', 'adjust_stats_per_count', 1, 1,
            'artifact you_control|enchantment you_control');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1366, 1, '{2}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1366, 2, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id) VALUES
    (1366, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL),
    (1366, 1, 'triggered', 'create_token_attach', 1, 'you', 2, NULL, 3540);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (1373, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 5, 5),
    (1373, 2, 'grant_keyword', 'attached', 'grant_keyword', 'first_strike', NULL, NULL),
    (1373, 3, 'grant_keyword', 'attached', 'grant_keyword', 'trample', NULL, NULL),
    (1373, 4, 'grant_keyword', 'attached', 'grant_keyword', 'indestructible', NULL, NULL),
    (1373, 5, 'grant_keyword', 'attached', 'grant_keyword', 'haste', NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1373, 1, '{7}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1373, 2, 'enters', 'self'), (1373, 3, 'deals_combat_damage_to_creature', 'attached');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id) VALUES
    (1373, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL),
    (1373, 1, 'triggered', 'create_token_attach', 1, 'you', 2, NULL, 3540),
    (1373, 1, 'triggered', 'exile', 0, 'event_object', 3, NULL, NULL);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness)
    VALUES (1353, 1, 'adjust_stats', 'attached', 'adjust_stats', 1, 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1353, 1, '{2}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_graveyard) VALUES
    (1353, 2, 'enters', 'another', 'creature you_control power>=1 power<=1 toughness>=1 toughness<=1', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, optional)
    VALUES (1353, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL),
           (1353, 1, 'triggered', 'return_self_attach', 0, 'none', 2, NULL, 1);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (1365, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 2, 1),
    (1365, 2, 'grant_keyword', 'attached', 'grant_keyword', 'flying', NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES
    (1365, 1, '{2}', 0), (1365, 2, '{2}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1365, 3, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness,
                          condition, condition_filter, count_filter) VALUES
    (1365, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'set_stats', NULL, 0, 0, 'source_matches',
         'noncreature', NULL),
    (1365, 2, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'add_subtype', 'Construct Hero', NULL, NULL,
         'source_matches', 'noncreature', NULL),
    (1365, 3, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'grant_keyword', 'flying', NULL, NULL,
         'source_matches', 'noncreature', NULL),
    (1365, 4, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'adjust_stats_per_count', NULL, 1, 1,
         'source_matches', 'noncreature', 'artifact you_control'),
    (1365, 5, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'add_type', 'Creature', NULL, NULL,
         'source_matches', 'noncreature', NULL),
    (1365, 1, 'activated', 'attach', 0, 'creature', 2, 'you_control', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1365, 1, 'triggered', 'attach', 0, 'creature', 3, 'you_control', NULL, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness, counter_kind)
    VALUES (1012, 1, 'adjust_stats', 'attached', 'adjust_stats_per_count', 1, 1, '+1/+1');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, condition) VALUES
    (1012, 1, '{W}', 0, NULL), (1012, 2, '{2}', 1, NULL), (1012, 3, '{2}', 1, 'attached');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, condition, condition_filter) VALUES
    (1012, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, NULL, NULL, NULL, NULL),
    (1012, 2, 'activated', 'put_counters', 1, 'self', 1, NULL, '+1/+1', 'target_card_matches',
         'artifact|creature|enchantment|land|planeswalker'),
    (1012, 1, 'activated', 'attach', 0, 'creature', 2, 'another you_control', NULL, NULL, NULL),
    (1012, 1, 'activated', 'unattach', 0, 'none', 3, NULL, NULL, NULL, NULL);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1068, 1, 'kicker', '{X}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, min_source_x) VALUES (1068, 1, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1068, 1, 'triggered', 'change_control', 0, 'permanent', 1, 'artifact mv<=x'),
    (1068, 2, 'triggered', 'attach_to_source', 0, 'previous_target', 1, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sorcery_speed) VALUES
    (1070, 1, '{1}', 1, 0), (1070, 2, '{4}{U}{R}', 0, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (4070, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest, choice_filter) VALUES
    (1070, 1, 'activated', 'look_take', 4, 'you', 1, 1, 'artifact', 1, 'bottom_random', NULL),
    (1070, 1, 'activated', 'transform', 0, 'self', 2, NULL, NULL, NULL, NULL, NULL),
    (4070, 1, 'triggered', 'put_from_hand', 1, 'you', 1, NULL, NULL, NULL, NULL, 'artifact'),
    (4070, 2, 'triggered', 'attach_to_source', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, crew) VALUES (1304, 3, '', 4);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1304, 1, 'enters', 'self'), (1304, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id, continuous_operation, continuous_argument) VALUES
    (1304, 1, 'triggered', 'create_token', 2, 'you', 1, NULL, 3542, NULL, NULL),
    (1304, 1, 'triggered', 'create_token_copy', 0, 'permanent', 2, 'token you_control', NULL, NULL, NULL),
    (1304, 1, 'activated', 'apply_continuous', 0, 'self', 3, NULL, NULL, 'add_type', 'Creature');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, nth_this_turn, nth_noncreature)
    VALUES (1368, 1, 'cast', 'any', 'you', 'noncreature', 0, 0),
           (1368, 2, 'cast', 'any', 'you', 'noncreature', 4, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition,
                          token_card_id, continuous_operation, continuous_argument) VALUES
    (1368, 1, 'triggered', 'apply_continuous', 0, 'self', 1, 1, NULL, NULL, 'add_type', 'Creature'),
    (1368, 1, 'triggered', 'sacrifice_source', 0, 'none', 2, 1, NULL, NULL, NULL, NULL),
    (1368, 2, 'triggered', 'create_token', 4, 'you', 2, NULL, 'if_you_did', 3543, NULL, NULL);

INSERT INTO card_mana_abilities (card_id, ability_index, produces, gained) VALUES (1548, 4, '{C}', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, gained)
    VALUES (1548, 5, '{2}', 1, 2);
INSERT INTO card_triggers (card_id, ability_index, event, subject, chapter) VALUES
    (1548, 1, 'chapter', 'self', 1), (1548, 2, 'chapter', 'self', 2), (1548, 3, 'chapter', 'self', 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          search_filter, search_destination) VALUES
    (1548, 1, 'triggered', 'gain_ability', 1, 'self', 1, NULL, NULL, NULL),
    (1548, 1, 'triggered', 'gain_ability', 2, 'self', 2, NULL, NULL, NULL),
    (1548, 1, 'triggered', 'search_library', 0, 'you', 3, NULL, 'artifact cost={0}|artifact cost={1}', 'battlefield'),
    (1548, 1, 'activated', 'create_token', 1, 'you', 5, 3541, NULL, NULL);

INSERT INTO card_copy_entries (card_id, copy_from, filter, add_type)
    VALUES (1083, 'battlefield', 'artifact|creature', 'Artifact');

INSERT INTO card_copy_entries (card_id, copy_from, filter, keep_name, keep_stats, add_own_subtypes, exile_copied)
    VALUES (1386, 'graveyard', 'creature', 1, 1, 1, 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          copy_for_others) VALUES
    (1380, 1, 'cast', 'exile', 0, 'permanent', 1, 'nonland', NULL),
    (1380, 2, 'cast', 'create_token_copy', 0, 'previous_target', 1, NULL, 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1417, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1417, 2, -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_group, token_card_id, copy_add_type) VALUES
    (1417, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, 3004, NULL),
    (1417, 1, 'activated', 'become_copy', 1, 'permanent', 2, 'artifact you_control', 1, NULL, NULL),
    (1417, 2, 'activated', 'become_copy', 0, 'permanent', 2, 'artifact you_control|creature you_control', 1,
         NULL, 'Artifact');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone) VALUES
    (1294, 1, 'enters', 'self', NULL, NULL),
    (1294, 2, 'enters', 'another', 'creature you_control power>=4', NULL),
    (1294, 3, 'put_into_graveyard', 'self', 'nontoken', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, copy_add_type) VALUES
    (1294, 1, 'triggered', 'gain_life', 3, 'you', 1, NULL),
    (1294, 2, 'triggered', 'draw', 1, 'you', 1, NULL),
    (1294, 1, 'triggered', 'gain_life', 3, 'you', 2, NULL),
    (1294, 2, 'triggered', 'draw', 1, 'you', 2, NULL),
    (1294, 1, 'triggered', 'create_token_copy', 0, 'self', 3, 'Artifact');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter) VALUES
    (1309, 1, 'enters', 'another', 'artifact nontoken you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mana, condition,
                          condition_filter, continuous_operation, continuous_argument, continuous_power,
                          continuous_toughness, duration) VALUES
    (1309, 1, 'triggered', 'pay_mana', 0, 'you', 1, '{2}', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1309, 2, 'triggered', 'create_token_copy', 0, 'event_object', 1, NULL, 'if_you_did', NULL, NULL, NULL,
         NULL, NULL, NULL),
    (1309, 3, 'triggered', 'apply_continuous', 0, 'created_token', 1, NULL, 'target_matches', 'noncreature',
         'set_stats', NULL, 2, 2, 'indefinite'),
    (1309, 4, 'triggered', 'apply_continuous', 0, 'created_token', 1, NULL, 'target_matches', 'noncreature',
         'add_subtype', 'Robot Villain', NULL, NULL, 'indefinite'),
    (1309, 5, 'triggered', 'apply_continuous', 0, 'created_token', 1, NULL, 'target_matches', 'noncreature',
         'add_type', 'Creature', NULL, NULL, 'indefinite');

INSERT INTO card_zone_replacements (card_id, position, kind, subtype)
    VALUES (1543, 1, 'enter_tapped_unless_control_subtype', 'Forest');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1543, 1, '{G}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, condition)
    VALUES (1543, 2, '{2}{G}{G}', 'delirium');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1543, 1, 'activated', 'become_copy', 0, 'own_graveyard_permanent', 2);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1067, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional,
                          continuous_operation, duration) VALUES
    (1067, 1, 'triggered', 'tap', 0, 'creature', 1, 1, NULL, NULL),
    (1067, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'remove_abilities', 'while_source');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1219, 1, 'enters', 'self', 'any', NULL),
    (1219, 2, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_play,
                          exiled_face_down) VALUES
    (1219, 1, 'triggered', 'cant_block', 0, 'player', 1, NULL, NULL),
    (1219, 1, 'triggered', 'exile_library_top', 1, 'you', 2, 'play', 1);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1290, 1, 'kicker', '{1}{C}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_kicked) VALUES
    (1290, 1, 'cast', 'self', 0),
    (1290, 2, 'cast', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_type,
                          search_destination, target_filter) VALUES
    (1290, 1, 'triggered', 'search_library', 0, 'you', 1, 'Land', 'battlefield', NULL),
    (1290, 1, 'triggered', 'exile', 0, 'permanent', 2, NULL, NULL, 'land');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1208, 1, 'dash', '{3}{R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1208, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, condition,
                          continuous_operation, continuous_argument) VALUES
    (1208, 1, 'triggered', 'put_counters', 1, 'creature', 1, '+1/+1', NULL, NULL, NULL),
    (1208, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'another_target', 'grant_keyword',
         'double_strike');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1069, 1, 'kicker', '{4}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_kicked) VALUES
    (1069, 1, 'enters', 'self', 0),
    (1069, 2, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest, copy_power, copy_toughness) VALUES
    (1069, 1, 'triggered', 'look_take', 4, 'you', 1, 1, 'noncreature nonland', 1, 'bottom_random', NULL, NULL),
    (1069, 1, 'triggered', 'create_token_copy', 0, 'self', 2, NULL, NULL, NULL, NULL, 1, 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1004, 1, 'enters', 'another', 'any', 'creature you_control'),
    (1004, 2, 'player_attacks', 'any', 'you', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition, counter_kind,
                          target_filter, continuous_operation, continuous_argument, duration) VALUES
    (1004, 1, 'triggered', 'gain_life', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (1004, 2, 'triggered', 'get_energy', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (1004, 1, 'triggered', 'pay_energy', 3, 'you', 2, NULL, NULL, NULL, NULL, NULL, NULL),
    (1004, 2, 'triggered', 'reflexive_trigger', 1, 'none', 2, 'if_you_did', NULL, NULL, NULL, NULL, NULL),
    (1004, 1, 'reflexive', 'put_counters', 2, 'creature', 1, NULL, '+1/+1', 'attacking', NULL, NULL, NULL),
    (1004, 2, 'reflexive', 'put_counters', 1, 'previous_target', 1, NULL, 'flying', NULL, NULL, NULL, NULL),
    (1004, 3, 'reflexive', 'apply_continuous', 0, 'previous_target', 1, NULL, NULL, NULL, 'add_subtype', 'Angel',
         'indefinite');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from) VALUES
    (1227, 1, 'cast', 'get_energy', 3, 'you', NULL, NULL),
    (1227, 2, 'cast', 'pay_energy', 0, 'you', NULL, NULL),
    (1227, 3, 'cast', 'damage', 0, 'permanent', 'creature|planeswalker', 'energy_paid');

INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter, condition, once_each_turn)
    VALUES (1207, 1, 'another', 'creature|artifact', 'attacked_this_turn', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from)
    VALUES (1207, 1, 'activated', 'damage', 2, 'any', 1, 'plus_sacrificed');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1425, 1, 'enters', 'self'), (1425, 2, 'becomes_monstrous', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1425, 3, '{5}{B}{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1425, 1, 'triggered', 'destroy', 0, 'permanent', 1),
    (1425, 2, 'triggered', 'destroy', 0, 'permanent', 2),
    (1425, 1, 'activated', 'monstrosity', 4, 'self', 3);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, once_per_batch) VALUES
    (1202, 1, 'player_attacks', 'any', 'you', 0),
    (1202, 2, 'discards', 'any', 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition,
                          counter_kind, target_filter, continuous_operation, continuous_argument, then_play,
                          then_play_until) VALUES
    (1202, 1, 'triggered', 'discard', 1, 'you', 1, 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1202, 2, 'triggered', 'reflexive_trigger', 1, 'none', 1, 0, 'if_you_did', NULL, NULL, NULL, NULL, NULL, NULL),
    (1202, 3, 'triggered', 'exile_library_top', 1, 'you', 2, 0, NULL, NULL, NULL, NULL, NULL, 'play',
         'your_next_end_step'),
    (1202, 1, 'reflexive', 'put_counters', 1, 'creature', 1, 0, NULL, '+1/+1', 'attacking', NULL, NULL, NULL, NULL),
    (1202, 2, 'reflexive', 'apply_continuous', 0, 'previous_target', 1, 0, NULL, NULL, NULL, 'grant_keyword',
         'trample', NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1073, 1, 'cast', 'any', 'you', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1073, 1, 'triggered', 'create_token', 1, 'you', 1, 3001);
INSERT INTO card_static_abilities (card_id, position, effect, amount, object_filter)
    VALUES (1073, 1, 'ability_cost_reduction', 1, 'artifact');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, level_up) VALUES
    (1132, 2, '{1}{U}', 1, 2), (1132, 3, '{4}{U}', 1, 3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, class_level) VALUES
    (1132, 1, 'enters', 'self', 'any', NULL, 0),
    (1132, 4, 'becomes_level', 'self', 'any', NULL, 2),
    (1132, 5, 'step_begins', 'any', 'you', 'begin_combat', 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, target_group, counter_kind, continuous_operation, continuous_argument,
                          continuous_power, continuous_toughness, duration, condition, condition_filter) VALUES
    (1132, 1, 'triggered', 'mill', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1132, 2, 'triggered', 'draw', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1132, 3, 'triggered', 'discard', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1132, 1, 'activated', 'gain_level', 2, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
         NULL),
    (1132, 1, 'activated', 'gain_level', 3, 'none', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL,
         NULL),
    (1132, 4, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 4, 'artifact', 1, 1, NULL, NULL,
         NULL, NULL, NULL, NULL, NULL, NULL),
    (1132, 5, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 4, 'artifact', 1, 1, NULL, NULL,
         NULL, NULL, NULL, NULL, NULL, NULL),
    (1132, 6, 'triggered', 'put_counters', 3, 'permanent', 5, 'artifact you_control', NULL, NULL, '+1/+1', NULL,
         NULL, NULL, NULL, NULL, NULL, NULL),
    (1132, 7, 'triggered', 'apply_continuous', 0, 'previous_target', 5, NULL, NULL, NULL, NULL, 'set_stats', NULL,
         0, 0, 'indefinite', 'target_matches', 'noncreature'),
    (1132, 8, 'triggered', 'apply_continuous', 0, 'previous_target', 5, NULL, NULL, NULL, NULL, 'add_subtype',
         'Robot', NULL, NULL, 'indefinite', 'target_matches', 'noncreature'),
    (1132, 9, 'triggered', 'apply_continuous', 0, 'previous_target', 5, NULL, NULL, NULL, NULL, 'add_type',
         'Creature', NULL, NULL, 'indefinite', 'target_matches', 'noncreature');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1213, 1, 'dealt_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, amount_from)
    VALUES (1213, 1, 'triggered', 'damage', 0, 'any', 1, 'another', 'event_amount'),
           (1213, 2, 'triggered', 'no_life_gain', 0, 'previous_target', 1, NULL, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, crew, saddle) VALUES (1136, 2, 3, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1136, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, condition)
    VALUES (1136, 1, 'triggered', 'top_to_hand', 1, 'you', 1, NULL, NULL),
           (1136, 2, 'triggered', 'lose_life', 0, 'you', 1, 'moved_mana_value', 'source_not_saddled'),
           (1136, 3, 'triggered', 'lose_life', 0, 'opponent', 1, 'moved_mana_value', 'source_saddled'),
           (1136, 1, 'activated', 'become_saddled', 0, 'self', 2, NULL, NULL);

UPDATE cards SET produces = '{G}' WHERE id = 1266;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument)
    VALUES (1266, 1, '{G}{G}{G}{G}', 'control_matching', 'creature power>=4');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, from_graveyard)
    VALUES (1266, 2, '{2}{G}{G}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, copy_power,
                          copy_toughness, copy_no_mana_cost, copy_colors, copy_subtype)
    VALUES (1266, 1, 'activated', 'create_token_copy', 0, 'self', 2, 4, 4, 1, 'B', 'Zombie');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1195, 1, 'multikicker', '{2}');
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (1195, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1195, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from,
                          target_optional, targets_x)
    VALUES (1195, 1, 'triggered', 'damage', 0, 'any', 1, 'source_power', 1, 1);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1076, 1, 'squad', '{2}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1076, 1, 'enters', 'self'),
    (1076, 2, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_x) VALUES
    (1076, 1, 'triggered', 'create_token_copy', 0, 'self', 1, 1),
    (1076, 1, 'triggered', 'draw', 1, 'you', 2, NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional,
                          targets_x, amount_x, amount_multiplier, token_card_id) VALUES
    (1301, 1, 'cast', 'destroy', 0, 'permanent', 'artifact|enchantment', 1, 1, NULL, NULL, NULL),
    (1301, 2, 'cast', 'create_token', 0, 'you', NULL, NULL, NULL, 1, 2, 3029);

INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (1389, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1389, 1, 'enters', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max, max_x)
    VALUES (1389, 'triggered', 1, 0, 4, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          choice_filter, mode) VALUES
    (1389, 1, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, 1),
    (1389, 2, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, 1),
    (1389, 3, 'triggered', 'lose_life', 2, 'target_opponent', 1, NULL, NULL, 2),
    (1389, 4, 'triggered', 'destroy', 0, 'permanent', 1, 'token', NULL, 3),
    (1389, 5, 'triggered', 'sacrifice', 1, 'each_player', 1, NULL, 'creature', 4);

INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack, escape_exiles)
    VALUES (1400, '{3}{R}{G}', 0, 3);

INSERT INTO card_companions (card_id, condition, amount) VALUES
    (1410, 'permanents_mv_at_most', 2),
    (1415, 'nonland_names_differ', 0),
    (1431, 'permanents_have_activated_abilities', 0);
INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (1431, 1, 'ability_cost_reduction', 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1431, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1431, 1, 'activated', 'cant_block', 0, 'creature', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, if_cast) VALUES (1415, 1, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1415, 1, 'triggered', 'copy_spell', 1, 'spell', 1, 'instant you_control|sorcery you_control');

INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, condition) VALUES
    (1410, 1, 'grant_graveyard_cast',
         'artifact nonland mv<=2|creature nonland mv<=2|enchantment nonland mv<=2|planeswalker nonland mv<=2',
         'your_turn');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1257, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (1257, 1, 'activated', 'put_counters', 1, 'self', 1, 'level');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_count, condition_max) VALUES
    (1257, 1, 'adjust_stats', 'self', 'set_stats', NULL, 4, 4, 'level', 3, 7),
    (1257, 2, 'grant_keyword', 'self', 'grant_protection', 'instants', NULL, NULL, 'level', 3, 7),
    (1257, 3, 'adjust_stats', 'self', 'set_stats', NULL, 6, 6, 'level', 8, NULL),
    (1257, 4, 'grant_keyword', 'self', 'grant_protection', 'everything', NULL, NULL, 'level', 8, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1089, 1, 'becomes_target', 'self', 'opponent', NULL),
    (1089, 2, 'enters', 'any', 'any', 'artifact you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays, counter_kind) VALUES
    (1089, 1, 'triggered', 'counter', 0, 'targeting_object', 1, '{4}', NULL),
    (1089, 1, 'triggered', 'put_counters', 1, 'self', 2, NULL, '+1/+1'),
    (1089, 2, 'triggered', 'cant_be_blocked', 0, 'self', 2, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3600, 'Drone', 'Flying. This token can block only creatures with flying.', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3600, 'Artifact'), (3600, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3600, 'Drone');
INSERT INTO token_cards (card_id, colors) VALUES (3600, '');
INSERT INTO card_keywords (card_id, keyword) VALUES (3600, 'flying');
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (3600, 1, 'blocks_only_flying', 'self');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1416, 1, 'warp', '{U/R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1416, 1, 'cast', 'any', 'you', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1416, 1, 'triggered', 'create_token', 1, 'you', 1, 3600);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1421, 1, 'plot', '{1}{B}{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, count_filter,
                          amount_multiplier, look_take, look_rest)
    VALUES (1421, 1, 'cast', 'look_take', 0, 'you', 1, 'count', 'land you_control', 2, 1, 'bottom_random');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1148, 1, 'miracle', '{1}{B}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1148, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional, counter_kind)
    VALUES (1148, 1, 'triggered', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 1, 1, 'lifelink');

INSERT INTO card_entry_choices (card_id, kind) VALUES (1080, 'player');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (1080, 1, 'grant_keyword', 'self', 'grant_protection', 'chosen_player');

INSERT INTO card_entry_choices (card_id, kind, name_filter) VALUES (1308, 'card_name', 'nonland');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1308, 1, 'cant_activate_named');

INSERT INTO card_entry_choices (card_id, kind, look_opponent_hand) VALUES (1021, 'card_name', 1);
INSERT INTO card_static_abilities (card_id, position, effect, amount, player, chosen_name) VALUES
    (1021, 1, 'cost_increase', 2, 'opponent', 1),
    (1021, 2, 'ability_cost_increase', 2, NULL, 1);

INSERT INTO card_entry_choices (card_id, kind) VALUES (1537, 'basic_land_type');
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (1537, 1, 'pay_life_or_enter_tapped', 2);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (1537, 1, 'add_subtype', 'self', 'add_subtype', 'chosen_type');

INSERT INTO card_static_abilities (card_id, position, effect, player, condition) VALUES
    (1402, 1, 'cant_cast_spells', 'opponent', 'your_turn'),
    (4402, 1, 'cant_cast_spells', 'opponent', 'your_turn');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1402, 1, '{3}{G}{W}{W}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, once_each_turn)
    VALUES (4402, 1, 'dealt_damage', 'any', 'creature you_control', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, optional) VALUES
    (1402, 1, 'activated', 'transform', 0, 'self', 1, NULL, NULL),
    (4402, 1, 'triggered', 'damage', 0, 'any', 1, 'event_amount', 1);

UPDATE card_faces SET enters_prepared = 1 WHERE card_id = 1284;
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_rest)
    VALUES (4284, 1, 'cast', 'look_take', 7, 'you', 1, 1, 'creature', 'mill_battlefield');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES
    (1264, 1, '{1}', 'source'), (1264, 2, '{1}', 'source'), (1264, 3, '{1}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1264, 1, 'activated', 'destroy', 0, 'permanent', 1, 'artifact'),
    (1264, 1, 'activated', 'destroy', 0, 'permanent', 2, 'enchantment'),
    (1264, 1, 'activated', 'proliferate', 0, 'you', 3, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1212, 1, 'step_begins', 'any', 'you', 'begin_combat'),
    (4212, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness) VALUES
    (1212, 1, 'triggered', 'apply_continuous', 0, 'creature', 1, 'you_control', 'adjust_stats', NULL, 1, 0),
    (1212, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'grant_keyword', 'haste', NULL, NULL),
    (4212, 1, 'triggered', 'apply_continuous', 0, 'creature', 1, 'you_control', 'adjust_stats', NULL, 2, 0),
    (4212, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'grant_keyword', 'trample', NULL, NULL),
    (4212, 3, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'grant_keyword', 'haste', NULL, NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES
    (1270, 1, '{1}', 'source'), (4270, 1, '{1}', 'source');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (4270, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1270, 1, 'activated', 'destroy', 0, 'permanent', 1, 'artifact|enchantment'),
    (4270, 1, 'activated', 'destroy', 0, 'permanent', 1, 'artifact|enchantment'),
    (4270, 1, 'triggered', 'destroy', 0, 'permanent', 1, 'artifact opponent_controls|enchantment opponent_controls');

INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (1542, 1, 'enter_tapped', 0);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces) VALUES (1542, 1, 1, '{U}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1542, 2, '{U}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1542, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_rest,
                          optional, condition, condition_count) VALUES
    (1542, 1, 'triggered', 'look_take', 4, 'you', 1, 1, 'hideaway', NULL, NULL, 0),
    (1542, 1, 'activated', 'play_hidden', 0, 'you', 2, NULL, NULL, 1, 'library_at_most', 20);

INSERT INTO card_draw_replacements (card_id, position, kind, amount, opponent, except_first_draw_step, token_card_id)
    VALUES (1075, 1, 'create_token', 1, 1, 1, 3013);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1087, 1, 'warp', '{1}{U}');
INSERT INTO card_static_abilities (card_id, position, effect, amount, condition, condition_count)
    VALUES (1087, 1, 'extra_draws', 1, 'hand_at_most', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1087, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1087, 1, 'triggered', 'draw', 1, 'you', 1);

INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1082, 1, 'connive_extra_draw');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1082, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from,
                          target_filter, counter_kind, connive) VALUES
    (1082, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, 1),
    (1082, 2, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL, NULL),
    (1082, 3, 'triggered', 'put_counters', 0, 'creature', 1, 'discarded_nonland', 'you_control', '+1/+1', NULL);

INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1399, 1, 'damage_heals', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1399, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional) VALUES
    (1399, 1, 'triggered', 'fight', 0, 'creature', 1, 'another', 1);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_count) VALUES
    (1267, 1, 'adjust_stats', 'self', 'adjust_stats', NULL, 4, 4, 'linked_card_types', 4),
    (1267, 2, 'grant_keyword', 'self', 'grant_keyword', 'trample', NULL, NULL, 'linked_card_types', 4);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1267, 1, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link)
    VALUES (1267, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'exiled_with_source');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3640, 'Rogue', '', 2, 2);
INSERT INTO card_types (card_id, type) VALUES (3640, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3640, 'Rogue');
INSERT INTO token_cards (card_id, colors) VALUES (3640, 'B');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES (1336, 1, 'discards', 'any', 'you');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES
    (1336, 2, '{2}', 1), (1336, 3, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, link,
                          token_card_id, condition, condition_filter) VALUES
    (1336, 1, 'triggered', 'exile_it_from_graveyard', 0, 'none', 1, 1, 'exiled_with_source', NULL, NULL, NULL),
    (1336, 1, 'activated', 'draw', 1, 'you', 2, NULL, NULL, NULL, NULL, NULL),
    (1336, 2, 'activated', 'discard', 1, 'you', 2, NULL, NULL, NULL, NULL, NULL),
    (1336, 1, 'activated', 'linked_to_graveyard', 0, 'none', 3, NULL, NULL, NULL, NULL, NULL),
    (1336, 2, 'activated', 'create_token', 1, 'you', 3, NULL, NULL, 3013, 'target_card_matches', 'land'),
    (1336, 3, 'activated', 'create_token', 1, 'you', 3, NULL, NULL, 3640, 'target_card_matches', 'nonland');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sorcery_speed) VALUES
    (1338, 1, '', 1, 'none', 0), (1338, 2, '{6}', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link, choice_filter,
                          counter_kind, then_subtype, then_power, then_toughness) VALUES
    (1338, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'exiled_with_source', NULL, NULL, NULL,
         NULL, NULL),
    (1338, 1, 'activated', 'linked_to_battlefield', 1, 'none', 2, NULL, 'creature', 'flying', 'Spirit', 1, 1);

INSERT INTO card_zone_replacements (card_id, position, kind, exile_counter)
    VALUES (1138, 1, 'exile_opponents_graveyard_cards', 'void');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1138, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (1138, 1, 'activated', 'play_marked_exiled', 0, 'none', 1, 'void');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost, condition)
    VALUES (1298, 1, 'alternative', '', 'first_spell_this_game');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_optional,
                          look_rest)
    VALUES (1298, 1, 'cast', 'look_take', 5, 'you', 1, 'creature|land', 1, 'bottom_random');

INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, amount_from, token_card_id)
VALUES
    (1096, 1, 'cast', 'draw', 0, 'you', 1, NULL, NULL),
    (1096, 2, 'cast', 'discard', 0, 'you', 1, NULL, NULL),
    (1096, 3, 'cast', 'create_token', 0, 'you', NULL, 'discarded_card_types', 3009);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1085, 1, 'enters', 'self');
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, tap_filter)
    VALUES (1085, 1, 0, '{U}', 'artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1085, 2, '{5}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, then_play,
                          then_play_free) VALUES
    (1085, 1, 'triggered', 'create_token', 1, 'you', 1, 3541, NULL, NULL),
    (1085, 1, 'activated', 'shuffle_library', 0, 'you', 2, NULL, NULL, NULL),
    (1085, 2, 'activated', 'exile_library_top', 1, 'you', 2, NULL, 'play', 1);


INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1134, '-1/-1', 6);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, once_per_batch, if_source_counter)
    VALUES (1134, 1, 'put_into_graveyard', 'any', 'you',
            'nontoken artifact|nontoken creature|nontoken enchantment|nontoken land|nontoken planeswalker', 1, '-1/-1');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (1134, 1, 'triggered', 'remove_counters', 1, 'self', 1, '-1/-1');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional) VALUES
    (1240, 1, 'cast', 'damage_cant_be_prevented', 0, 'none', NULL, NULL),
    (1240, 2, 'cast', 'damage', 3, 'permanent', 'creature|planeswalker', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, from_zone) VALUES
    (1393, 1, 'enters', 'self', NULL), (1393, 2, 'put_into_graveyard', 'self', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter) VALUES
    (1393, 1, 'triggered', 'destroy_chosen_random', 0, 'each_opponent', 1, 'nonland'),
    (1393, 1, 'triggered', 'destroy_chosen_random', 0, 'each_opponent', 2, 'nonland');
INSERT INTO cards (id, name, rules_text) VALUES
    (3660, 'Mutagen', '{1}, {T}, Sacrifice this token: Put a +1/+1 counter on target creature. Activate only as a sorcery.');
INSERT INTO card_types (card_id, type) VALUES (3660, 'Artifact');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3660, 'Mutagen');
INSERT INTO token_cards (card_id, colors) VALUES (3660, '');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sorcery_speed)
    VALUES (3660, 1, '{1}', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (3660, 1, 'activated', 'put_counters', 1, 'creature', 1, '+1/+1');

INSERT INTO card_static_abilities (card_id, position, effect, amount, object_filter, no_minimum)
    VALUES (1269, 1, 'ability_cost_reduction', 1, 'artifact token', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1269, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_x, token_card_id)
    VALUES (1269, 1, 'triggered', 'create_token', 0, 'you', 1, 1, 3660);

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1360, 1, 'leaves_battlefield', 'any', 'creature you_control +1/+1_counter');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1360, 2, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, counter_kind,
                          token_card_id)
VALUES
    (1360, 1, 'triggered', 'create_token', 0, 'you', 1, 'event_counters', '+1/+1', 3660),
    (1360, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 2, NULL, NULL, NULL),
    (1360, 2, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, 3660);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1378, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1378, 2, '{W/U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, count_filter,
                          target_filter)
VALUES
    (1378, 1, 'triggered', 'draw', 0, 'you', 1, 'count', 'creature you_control toughness>power', NULL),
    (1378, 1, 'activated', 'assigns_damage_by_toughness', 0, 'creature', 2, NULL, NULL, 'you_control');

INSERT INTO card_keywords (card_id, keyword) VALUES (1281, 'cant_be_countered');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player) VALUES
    (1281, 1, 'becomes_target', 'any', 'creature you_control', 'opponent'),
    (1281, 2, 'spell_becomes_target', 'any', 'creature you_control', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1281, 1, 'triggered', 'draw', 1, 'you', 1),
    (1281, 2, 'triggered', 'draw', 1, 'you', 2);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1384, 1, 'enters', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (1384, 'triggered', 1, 0, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, target_filter) VALUES
    (1384, 1, 'triggered', 'counter', 0, 'spell_or_ability', 1, 1, NULL),
    (1384, 2, 'triggered', 'draw', 1, 'target_controller', 1, 1, NULL),
    (1384, 3, 'triggered', 'destroy', 0, 'permanent', 1, 2, 'creature|planeswalker another'),
    (1384, 4, 'triggered', 'draw', 1, 'target_controller', 1, 2, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone, once_each_turn) VALUES
    (1024, 1, 'enters', 'another', 'creature you_control power<=2', NULL, 1),
    (1024, 2, 'put_into_graveyard', 'self', 'creature', 'battlefield', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_not_creature) VALUES
    (1024, 1, 'triggered', 'draw', 1, 'you', 1, NULL),
    (1024, 1, 'triggered', 'return_it_from_graveyard', 0, 'none', 2, 1);

INSERT INTO card_keywords (card_id, keyword) VALUES (1201, 'cant_be_countered');
INSERT INTO card_static_abilities (card_id, position, effect, player) VALUES (1201, 1, 'spells_cant_be_countered', 'you');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player) VALUES
    (1201, 1, 'becomes_target', 'self', NULL, 'opponent'),
    (1201, 2, 'becomes_target', 'another', 'creature you_control', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays_life) VALUES
    (1201, 1, 'triggered', 'counter', 0, 'targeting_object', 1, 2),
    (1201, 1, 'triggered', 'counter', 0, 'targeting_object', 2, 2);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1283, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_argument, continuous_power, continuous_toughness, amount_from) VALUES
    (1283, 1, 'triggered', 'mill', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (1283, 2, 'triggered', 'attacks_player_this_combat', 0, 'self', 1, NULL, NULL, NULL, NULL, NULL),
    (1283, 3, 'triggered', 'apply_continuous', 0, 'self', 1, 'grant_keyword', 'indestructible', NULL, NULL, NULL),
    (1283, 4, 'triggered', 'apply_continuous', 0, 'self', 1, 'adjust_stats', NULL, 1, 1, 'graveyard_card_types');

INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1056, 1, '{W}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1056, 2, '{5}{W}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, gained)
    VALUES (1056, 3, 'step_begins', 'any', 'you', 'end', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional) VALUES
    (1056, 1, 'activated', 'gain_ability', 1, 'self', 2, NULL, NULL),
    (1056, 1, 'triggered', 'exile_return', 0, 'permanent', 3, 'another nonland you_control', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, mana, count_filter)
    VALUES (1157, 1, 'cast', 'grant_sacrifice_mana', 0, 'you', '{B}', 'land');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_fewer_creatures)
    VALUES (1306, 1, 'step_begins', 'any', 'any', 'upkeep', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional)
    VALUES (1306, 1, 'triggered', 'oath_reveal', 0, 'none', 1, 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1192, 1, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1192, 1, 'activated', 'weld', 0, 'permanent', 1, 'artifact'),
    (1192, 2, 'activated', 'weld', 0, 'graveyard_card', 1, 'artifact');

INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from) VALUES
    (1181, 1, 'cast', 'keep_cards_exile_rest', 5, 'you', NULL),
    (1181, 2, 'cast', 'lose_life', 0, 'you', 'half_life');

INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1187, 1, 'play_from_library_top');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter,
                                      sacrifice_count) VALUES (1187, 1, '', 1, 'permanent', 'nonland', 10);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1187, 1, 'activated', 'lose_life', 10, 'opponent', 1);

INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_power,
                                   continuous_toughness)
    VALUES (1204, 1, 'adjust_stats', 'Dwarf you_control another', 'adjust_stats', 1, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1204, 1, 'becomes_tapped', 'any', 'Dwarf you_control');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice, sacrifice_filter, sacrifice_count)
    VALUES (1204, 2, '', 'permanent', 'Treasure', 5);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          search_filter, search_destination) VALUES
    (1204, 1, 'triggered', 'create_token', 1, 'you', 1, 3013, NULL, NULL),
    (1204, 2, 'activated', 'search_library', 0, 'you', 2, NULL, 'artifact|creature Dragon', 'battlefield');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1367, 1, 'step_begins', 'any', 'you', 'end');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, optional,
                          condition) VALUES
    (1367, 1, 'triggered', 'put_counters', 1, 'self', 1, 'influence', NULL, NULL),
    (1367, 2, 'triggered', 'scry', 2, 'you', 1, NULL, NULL, NULL),
    (1367, 3, 'triggered', 'let_controller_draw', 1, 'target_opponent', 1, NULL, 1, NULL),
    (1367, 4, 'triggered', 'mill_for_life_loss', 0, 'opponent', 1, 'influence', NULL, 'if_you_didnt');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, then_gains, then_delayed) VALUES
    (1161, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 'legendary', 'haste', 1),
    (1161, 1, 'delayed', 'exile_it', 0, 'none', NULL, NULL, NULL);
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1161, 1, 'splice', '{2}{B}');

INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter, then_gains, then_delayed) VALUES
    (1234, 1, 'cast', 'put_from_hand', 1, 'you', 'creature', 'haste', 1),
    (1234, 1, 'delayed', 'sacrifice_it', 0, 'none', NULL, NULL, NULL);
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1234, 1, 'splice', '{2}{R}{R}');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, ninjutsu)
    VALUES (1387, 1, '{2}{U}{B}', 1, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1387, 2, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_play, then_play_free) VALUES
    (1387, 1, 'activated', 'enter_attacking', 0, 'none', 1, NULL, NULL),
    (1387, 2, 'triggered', 'exile_library_top', 2, 'opponent', 2, 'play', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1419, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          choice_filter, optional, condition, amount_from, search_filter, search_destination,
                          search_enters_tapped) VALUES
    (1419, 1, 'triggered', 'create_token', 1, 'you', 1, 3013, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1419, 2, 'triggered', 'sacrifice', 1, 'you', 1, NULL, 'noncreature artifact', 1, NULL, NULL, NULL, NULL, NULL),
    (1419, 3, 'triggered', 'search_library', 0, 'you', 1, NULL, NULL, NULL, 'if_you_did', 'one_plus_sacrificed',
     'artifact', 'battlefield', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1432, 1, 'attacks', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard, stays_in_graveyard, tap_filter)
    VALUES (1432, 2, '{2}{R}{W}', 1, 1, 'Rebel');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from,
                          token_card_id, token_tapped, token_attacking) VALUES
    (1432, 1, 'triggered', 'get_experience', 1, 'you', 1, NULL, NULL, NULL, NULL),
    (1432, 2, 'triggered', 'create_token', 0, 'you', 1, 'experience', 3440, 1, 1),
    (1432, 3, 'activated', 'return_this_card', 0, 'none', 2, NULL, NULL, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1064, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, optional,
                          condition, condition_count) VALUES
    (1064, 1, 'triggered', 'put_counters', 1, 'self', 1, 'chorus', NULL, NULL, 0),
    (1064, 2, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, 0),
    (1064, 3, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL, 0),
    (1064, 4, 'triggered', 'cast_discarded', 0, 'you', 1, 'chorus', 1, 'source_counters_at_least', 4);

INSERT INTO card_triggers (card_id, ability_index, event, subject, if_delirium, first_attack_each_turn) VALUES
    (1198, 1, 'enters', 'self', 0, 0),
    (1198, 2, 'attacks', 'self', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (1198, 1, 'triggered', 'discard', 1, 'you', 1, NULL),
    (1198, 2, 'triggered', 'draw', 1, 'you', 1, NULL),
    (1198, 3, 'triggered', 'untap', 0, 'creature', 2, 'delirium'),
    (1198, 4, 'triggered', 'additional_combat', 0, 'none', 2, 'delirium');

INSERT INTO cards (id, name, rules_text, power, toughness, is_face) VALUES
    (3690, 'Incubator', '{2}: Transform this token.', NULL, NULL, 0),
    (3691, 'Phyrexian Incubator', '', 0, 0, 1);
INSERT INTO card_types (card_id, type) VALUES (3690, 'Artifact'), (3691, 'Artifact'), (3691, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3690, 'Incubator'), (3691, 'Phyrexian');
INSERT INTO token_cards (card_id, colors) VALUES (3690, '');
INSERT INTO card_faces (card_id, face_card_id, kind, face_colors) VALUES (3690, 3691, 'transform', '');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (3690, 1, '{2}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (3690, 1, 'activated', 'transform', 0, 'self', 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from, token_card_id) VALUES
    (1052, 1, 'cast', 'exile', 0, 'each_permanent', 'creature', NULL, NULL),
    (1052, 2, 'cast', 'incubate', 0, 'you', NULL, 'exiled_this_way', 3690);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1050, 1, 'overload', '{4}{W}{W}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from,
                          search_type, search_supertype, search_destination, search_enters_tapped) VALUES
    (1050, 1, 'cast', 'exile', 0, 'creature', 'opponent_controls', NULL, NULL, NULL, NULL, NULL),
    (1050, 2, 'cast', 'search_library', 0, 'target_controller', NULL, 'exiled_this_way', 'Land', 'Basic',
     'battlefield', 1),
    (1050, 1, 'overloaded', 'exile', 0, 'each_permanent', 'creature opponent_controls', NULL, NULL, NULL, NULL, NULL),
    (1050, 2, 'overloaded', 'search_library', 0, 'opponent', NULL, 'exiled_this_way', 'Land', 'Basic',
     'battlefield', 1);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_argument, continuous_power,
                                   continuous_toughness, condition)
    VALUES (1385, 1, 'become_creature', 'self', 'Ninja', 3, 4, 'your_turn_with_loyalty');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument, condition)
    VALUES (1385, 2, 'grant_keyword', 'self', 'grant_keyword', 'hexproof', 'your_turn_with_loyalty');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, ninjutsu)
    VALUES (1385, 1, '{1}{U}{B}', 1, 1);
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1385, 2, 1), (1385, 3, 0), (1385, 4, -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_power, continuous_toughness, condition, counter_kind) VALUES
    (1385, 1, 'activated', 'enter_attacking', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (1385, 1, 'activated', 'emblem_grant_keyword', 0, 'you', 2, 'Ninja', 'adjust_stats', 1, 1, NULL, NULL),
    (1385, 1, 'activated', 'surveil', 2, 'you', 3, NULL, NULL, NULL, NULL, NULL, NULL),
    (1385, 2, 'activated', 'draw', 1, 'you', 3, NULL, NULL, NULL, NULL, 'opponent_lost_life', NULL),
    (1385, 1, 'activated', 'tap', 0, 'creature', 4, NULL, NULL, NULL, NULL, NULL, NULL),
    (1385, 2, 'activated', 'put_counters', 2, 'previous_target', 4, NULL, NULL, NULL, NULL, NULL, 'stun');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1446, 1, 'enters', 'self'), (1446, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1446, 1, 'triggered', 'random_permanent_copy', 0, 'none', 1),
    (1446, 1, 'triggered', 'random_permanent_copy', 0, 'none', 2);

UPDATE card_faces SET enters_prepared = 1 WHERE card_id = 1086;
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1086, 1, 'becomes_target', 'self', 'opponent'), (1086, 2, 'attacks', 'self', 'any');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays, optional, condition) VALUES
    (1086, 1, 'triggered', 'counter', 0, 'targeting_object', 1, '{2}', NULL, NULL),
    (1086, 1, 'triggered', 'exile_own_graveyard', 8, 'you', 2, NULL, 1, NULL),
    (1086, 2, 'triggered', 'prepare', 0, 'self', 2, NULL, NULL, 'if_you_did'),
    (4086, 1, 'cast', 'draw', 3, 'player', 1, NULL, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3692, 'White Cat', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3692, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3692, 'Cat');
INSERT INTO token_cards (card_id, colors) VALUES (3692, 'W');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_gained_life)
    VALUES (1006, 1, 'step_begins', 'any', 'you', 'end', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, condition) VALUES
    (1006, 1, 'triggered', 'create_token', 1, 'you', 1, 3692, NULL),
    (1006, 2, 'triggered', 'copy_new_tokens', 0, 'none', 1, NULL, 'city_blessing');

INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, object_times_each_turn)
    VALUES (1435, 1, 'becomes_target', 'any', 'creature you_control', 'any', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1435, 1, 'triggered', 'reveal_top_land', 0, 'none', 1);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3693, 'Moogle', 'Lifelink', 1, 2);
INSERT INTO card_types (card_id, type) VALUES (3693, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3693, 'Moogle');
INSERT INTO token_cards (card_id, colors) VALUES (3693, 'W');
INSERT INTO card_keywords (card_id, keyword) VALUES (3693, 'lifelink');
INSERT INTO card_triggers (card_id, ability_index, event, subject, chapter) VALUES
    (1036, 1, 'chapter', 'self', 1), (1036, 2, 'chapter', 'self', 2), (1036, 3, 'chapter', 'self', 3),
    (1036, 4, 'chapter', 'self', 4);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, granted)
    VALUES (1036, 5, 'cast', 'any', 'you', 'noncreature', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, target_filter,
                          counter_kind) VALUES
    (1036, 1, 'triggered', 'create_token', 2, 'you', 1, 3693, NULL, NULL),
    (1036, 1, 'triggered', 'grant_trigger', 5, 'none', 2, NULL, NULL, NULL),
    (1036, 1, 'triggered', 'grant_trigger', 5, 'none', 3, NULL, NULL, NULL),
    (1036, 1, 'triggered', 'put_counters', 2, 'each_creature', 4, NULL, 'another Moogle you_control', '+1/+1'),
    (1036, 1, 'triggered', 'copy_chosen_token', 0, 'none', 5, NULL, NULL, NULL);

INSERT INTO card_static_abilities (card_id, position, effect, object_filter, mana)
    VALUES (1262, 1, 'extra_mana_when_tapped', 'creature', '{G}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone, granted) VALUES
    (1262, 1, 'enters', 'self', NULL, 0),
    (1262, 2, 'leaves_battlefield', 'any', 'graveyard', 1),
    (1262, 3, 'leaves_battlefield', 'any', 'exile', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness, duration,
                          counter_kind) VALUES
    (1262, 1, 'triggered', 'apply_continuous', 0, 'permanent', 1, 'land you_control', 'add_type', 'Creature', NULL, NULL,
         'indefinite', NULL),
    (1262, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'set_stats', NULL, 0, 0, 'indefinite', NULL),
    (1262, 3, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'grant_keyword', 'haste', NULL, NULL,
         'indefinite', NULL),
    (1262, 4, 'triggered', 'put_counters', 1, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, '+1/+1'),
    (1262, 5, 'triggered', 'grant_lasting_trigger', 2, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1262, 6, 'triggered', 'grant_lasting_trigger', 3, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1262, 1, 'triggered', 'return_it_tapped', 0, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1262, 1, 'triggered', 'return_it_tapped', 0, 'none', 3, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject, sticker_goblin) VALUES (1206, 1, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1206, 1, 'triggered', 'roll_for_red_mana', 0, 'none', 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1224, 2, '{9}{G/P}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1224, 1, 'enters', 'self'), (4224, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1224, 1, 'triggered', 'exile_until_nonland_cast', 0, 'none', 1),
    (1224, 1, 'activated', 'transform', 0, 'self', 2),
    (4224, 1, 'triggered', 'poison_event_amount', 0, 'none', 1);

INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1315, 1, 1), (1315, 2, -1), (1315, 3, -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1315, 1, 'activated', 'reveal_two_opponent_chooses', 0, 'none', 1, NULL),
    (1315, 1, 'activated', 'silver_to_hand', 0, 'none', 2, NULL),
    (1315, 1, 'activated', 'create_token', 1, 'you', 3, 3541);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1057, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, waterbend) VALUES (1057, 2, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional,
                          link, condition) VALUES
    (1057, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland another', 1, 'until_source_leaves', NULL),
    (1057, 1, 'activated', 'sacrifice_source', 0, 'none', 2, NULL, NULL, NULL, NULL),
    (1057, 2, 'activated', 'scry', 2, 'you', 2, NULL, NULL, NULL, 'if_you_did');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1376, 1, 'enters', 'self'), (4376, 1, 'attacks', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (1376, 'triggered', 1, 0, 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, waterbend) VALUES (1376, 2, '{8}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, target_filter,
                          counter_kind) VALUES
    (1376, 1, 'triggered', 'airbend', 0, 'creature', 1, 1, 'another', NULL),
    (1376, 2, 'triggered', 'airbend', 0, 'spell', 1, 2, NULL, NULL),
    (1376, 1, 'activated', 'transform', 0, 'self', 2, NULL, NULL, NULL),
    (4376, 1, 'triggered', 'put_counters', 1, 'each_creature', 1, NULL, 'tapped you_control', '+1/+1');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from) VALUES
    (1182, 1, 'cast', 'animate_lands', 0, 'none', NULL, NULL),
    (4182, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', NULL, NULL),
    (4182, 2, 'cast', 'lose_life', 0, 'you', NULL, 'target_mana_value');

INSERT INTO card_triggers (card_id, ability_index, event, subject, chapter) VALUES
    (1433, 1, 'chapter', 'self', 1), (1433, 2, 'chapter', 'self', 2), (1433, 3, 'chapter', 'self', 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional,
                          target_group, group_mana_value, duration, continuous_operation, continuous_argument,
                          continuous_power, continuous_toughness) VALUES
    (1433, 1, 'triggered', 'change_control', 0, 'creature', 1, NULL, 1, 1, 6, 'while_source', NULL, NULL, NULL, NULL),
    (1433, 2, 'triggered', 'change_control', 0, 'creature', 1, NULL, 1, 1, 6, 'while_source', NULL, NULL, NULL, NULL),
    (1433, 1, 'triggered', 'apply_continuous', 0, 'each_creature', 2, 'you_control', NULL, NULL, NULL, NULL,
         'adjust_stats', NULL, 1, 1),
    (1433, 2, 'triggered', 'apply_continuous', 0, 'each_creature', 2, 'you_control', NULL, NULL, NULL, NULL,
         'grant_keyword', 'vigilance', NULL, NULL),
    (1433, 1, 'triggered', 'choose_fighter', 0, 'creature', 3, 'you_control', NULL, 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (1433, 2, 'triggered', 'fighters_fight', 0, 'creature', 3, NULL, 1, 1, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1200, 1, 'becomes_tapped', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max, max_x)
    VALUES (1200, 'reflexive', 2, 0, 3, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, condition) VALUES
    (1200, 1, 'triggered', 'pay_one_repeatedly', 3, 'you', 1, NULL, NULL),
    (1200, 2, 'triggered', 'reflexive_trigger', 2, 'none', 1, NULL, 'if_you_did'),
    (1200, 1, 'reflexive', 'cant_block', 0, 'creature', 2, 1, NULL),
    (1200, 2, 'reflexive', 'damage', 2, 'player', 2, 2, NULL),
    (1200, 3, 'reflexive', 'discard', 1, 'you', 2, 3, NULL),
    (1200, 4, 'reflexive', 'draw', 1, 'you', 2, 3, NULL);

INSERT INTO card_zone_replacements (card_id, position, kind, subtype)
    VALUES (1521, 1, 'enter_tapped_unless_control_subtype', 'Mountain');
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, produces, spend_restriction, exert) VALUES
    (1521, 1, '', '{R}', 'none', 0), (1521, 2, '{R}', '{R}{R}', 'creature_spells_haste', 1);

INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1529, 1, 'begins_on_battlefield');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, variable)
    VALUES (1529, 1, '{C}|{W}|{U}|{B}|{R}|{G}', 'luck_counter');

INSERT INTO card_static_abilities (card_id, position, effect, amount, spell_filter, condition) VALUES
    (1034, 1, 'grant_graveyard_cast', 1,
         'land|artifact nonland mv<=3|creature nonland mv<=3|enchantment nonland mv<=3|planeswalker nonland mv<=3',
         'your_turn');
INSERT INTO card_triggers (card_id, ability_index, event, subject, from_zone, granted)
    VALUES (1034, 1, 'put_into_graveyard', 'any', 'battlefield', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1034, 1, 'triggered', 'exile_it_from_graveyard', 0, 'none', 1), (1034, 2, 'triggered', 'gain_life', 2, 'you', 1);

INSERT INTO card_keywords (card_id, keyword) VALUES (1441, 'unblockable');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1441, 1, 'deals_combat_damage', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1441, 1, '{1}{U}{B}{R}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, counter_kind,
                          connive) VALUES
    (1441, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, 1),
    (1441, 2, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL),
    (1441, 3, 'triggered', 'put_counters', 0, 'self', 1, 'discarded_nonland', '+1/+1', NULL),
    (1441, 1, 'activated', 'transform', 0, 'self', 1, NULL, NULL, NULL);
INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES
    (4441, 1, 'graveyard_spell_reduction', 2), (4441, 2, 'grant_mayhem', 0);

INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3694, 'Colorless Spirit', 'This token can''t block or be blocked by non-Spirit creatures.', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3694, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3694, 'Spirit');
INSERT INTO token_cards (card_id, colors) VALUES (3694, '');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (3694, 1, 'blocks_with_spirits');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1088, 1, 'enters', 'self'), (1088, 2, 'cards_into_library', 'any');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, token_card_id)
    VALUES (1088, 1, 'triggered', 'permanent_to_library', 0, 'permanent', 1, 'nonland', NULL),
           (1088, 1, 'triggered', 'create_token', 2, 'you', 2, NULL, 3694);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1140, 1, 'step_begins', 'any', 'you', 'begin_combat'), (1140, 2, 'plus_counters_put', 'self', 'any', NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1140, 1, '{1}{B}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional, link,
                          choice_filter, linked_one, counter_kind, then_gains, then_delayed) VALUES
    (1140, 1, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 1, 1, 'exiled_with_source', NULL, NULL, NULL,
         NULL, NULL),
    (1140, 1, 'activated', 'adapt', 2, 'self', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1140, 1, 'triggered', 'linked_to_battlefield', 1, 'none', 2, NULL, NULL, 'creature', 1, 'finality', 'haste', 1),
    (1140, 1, 'delayed', 'sacrifice_it', 0, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1408, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional)
    VALUES (1408, 1, 'triggered', 'look_hand', 0, 'target_opponent', 1, NULL, NULL),
           (1408, 2, 'triggered', 'choose_fighter', 0, 'creature', 1, 'opponent_controls', 1),
           (1408, 3, 'triggered', 'exile_hand_or_chosen', 0, 'none', 1, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1135, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1135, 1, 'triggered', 'widow_exile', 0, 'none', 1);

INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1438, 1, 'no_forced_discard');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1438, 1, 1), (1438, 2, -3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1438, 1, 'activated', 'name_card_reveal', 4, 'none', 1),
    (1438, 1, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 2);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_cast_noncreature)
    VALUES (1447, 1, 'step_begins', 'any', 'you', 'begin_combat', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1447, 1, '{R}{G}{W}{U}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1447, 1, 'triggered', 'draw', 1, 'you', 1), (1447, 1, 'activated', 'copy_trigger', 2, 'ability', 1);

INSERT INTO card_additional_costs (card_id, position, kind, amount) VALUES (1071, 1, 'exile_graveyard', 6);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1071, 1, 'step_begins', 'any', 'opponent', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1071, 1, 'triggered', 'manifest_dread', 0, 'none', 1);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3695, 'Insect', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3695, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3695, 'Insect');
INSERT INTO token_cards (card_id, colors) VALUES (3695, 'G');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1272, 1, 'bestow', '{1}{G}');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness) VALUES (1272, 1, 'adjust_stats', 'attached', 'adjust_stats', 1, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter) VALUES (1272, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1272, 1, 'triggered', 'nantuko_landfall', 0, 'none', 1, 3695);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1601, 1, 'overload', '{2}{W}{W}');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1601, 1, 'cast', 'destroy', 0, 'creature'), (1601, 1, 'overloaded', 'destroy', 0, 'each_creature');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, search_type, search_supertype,
                          search_destination, search_enters_tapped, optional) VALUES
    (1602, 1, 'cast', 'destroy', 0, 'permanent', 'creature|planeswalker', NULL, NULL, NULL, NULL, NULL),
    (1602, 2, 'cast', 'search_library', 0, 'target_controller', NULL, 'Land', 'Basic', 'battlefield', 1, 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1603, 1, 'cast', 'counter', 0, 'spell', '{1}');

INSERT INTO card_cost_options (card_id, position, kind) VALUES (1623, 1, 'delve');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1609, 1, 'cast', 'surveil', 1, 'you'), (1609, 2, 'cast', 'draw', 1, 'you'),
    (1615, 1, 'cast', 'mill', 2, 'you'), (1615, 2, 'cast', 'draw', 1, 'you'),
    (1622, 1, 'cast', 'mill', 2, 'player'), (1622, 2, 'cast', 'draw', 1, 'you'),
    (1623, 1, 'cast', 'draw', 3, 'you');

INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1634, 1, 'cast', 'destroy', 0, 'creature'), (1634, 2, 'cast', 'lose_life', 2, 'you'),
    (1630, 1, 'cast', 'destroy', 0, 'each_creature');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1627, 1, 'kicker', '{2}{B}');
INSERT INTO card_modes (card_id, choose_min, choose_max, kicker_picks) VALUES (1627, 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1627, 1, 'cast', 'destroy', 0, 'permanent', 'creature mv<=2|planeswalker mv<=2', 1),
    (1627, 2, 'cast', 'destroy', 0, 'permanent', 'creature|planeswalker', 2);

INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice) VALUES (1655, 1, 'source');
INSERT INTO card_cost_options (card_id, position, kind, sacrifice, sacrifice_filter)
    VALUES (1645, 1, 'alternative', 2, 'Mountain');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1655, 1, 'activated', 'damage', 2, 'any'), (1659, 1, 'cast', 'damage', 2, 'any'),
    (1645, 1, 'cast', 'damage', 4, 'any');

INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1669, 1, '{G}');

INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (1667, 1, 'extra_land_plays', 1);

INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter, condition)
    VALUES (1668, 1, 'alternative', 1, 'green', 'not_your_turn');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional, target_group)
    VALUES (1668, 1, 'cast', 'destroy', 0, 'permanent', 'artifact|enchantment', 1, 1),
           (1668, 2, 'cast', 'destroy', 0, 'permanent', 'artifact|enchantment', 1, 1);

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, continuous_operation,
                          continuous_argument) VALUES
    (1675, 1, 'cast', 'apply_continuous', 0, 'permanent', 'you_control', 'grant_keyword', 'hexproof'),
    (1675, 2, 'cast', 'apply_continuous', 0, 'previous_target', NULL, 'grant_keyword', 'indestructible'),
    (1675, 3, 'cast', 'gain_life', 2, 'you', NULL, NULL, NULL);

INSERT INTO card_modes (card_id) VALUES (1676);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1676, 1, 'cast', 'exile_graveyard_card', 0, 'graveyard_card', NULL, 1),
    (1676, 2, 'cast', 'gain_life', 2, 'you', NULL, 1),
    (1676, 3, 'cast', 'destroy', 0, 'permanent', 'artifact mv<=3|enchantment mv<=3', 2);

INSERT INTO card_modes (card_id) VALUES (1680);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode, unless_pays) VALUES
    (1680, 1, 'cast', 'counter', 0, 'spell', 'noncreature', 1, '{2}'),
    (1680, 2, 'cast', 'adjust_stats', -2, 'creature', NULL, 2, NULL),
    (1680, 3, 'cast', 'mill', 3, 'you', NULL, 3, NULL),
    (1680, 4, 'cast', 'draw', 1, 'you', NULL, 3, NULL);

UPDATE cards SET produces = '{U}' WHERE id = 1679;
UPDATE cards SET produces = '{R}' WHERE id = 1690;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument) VALUES
    (1679, 1, '{B}', 'control_subtype', 'Island|Swamp'),
    (1690, 1, '{U}', 'control_subtype', 'Island|Mountain');

INSERT INTO card_additional_costs (card_id, position, kind, filter) VALUES (1664, 1, 'sacrifice', 'land');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_destination)
    VALUES (1664, 1, 'cast', 'search_library', 0, 'you', 'Land', 'battlefield');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1672, 1, 'enters', 'self'), (1672, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_type,
                          search_destination, search_enters_tapped, optional) VALUES
    (1672, 1, 'triggered', 'search_library', 2, 'you', 1, 'Land', 'battlefield', 1, 1),
    (1672, 1, 'triggered', 'search_library', 2, 'you', 2, 'Land', 'battlefield', 1, 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1647, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter)
    VALUES (1647, 1, '{R}', 1, 'permanent', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_type,
                          search_destination, optional, target_filter) VALUES
    (1647, 1, 'triggered', 'search_library', 0, 'you', 1, 'Artifact', 'graveyard', 1, NULL),
    (1647, 1, 'activated', 'return_graveyard_to_battlefield', 0, 'own_graveyard_permanent', 1, NULL, NULL,
         NULL, 'artifact mv<=3');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1633, 1, 'enters', 'self', 'any', NULL),
    (1625, 1, 'step_begins', 'any', 'you', 'end');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES
    (1633, 1, '{1}{B}', 1), (1625, 1, '{2}{B}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1633, 1, 'triggered', 'adjust_stats', -2, 'each_creature', 'another creature'),
    (1633, 1, 'activated', 'adjust_stats', -2, 'creature', NULL),
    (1625, 1, 'triggered', 'discard', 2, 'target_opponent', NULL),
    (1625, 1, 'activated', 'adjust_stats', -4, 'creature', NULL);

INSERT INTO card_activated_abilities (card_id, ability_index, discard_cost) VALUES (1635, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, continuous_operation, continuous_argument) VALUES
    (1635, 1, 'activated', 'apply_continuous', 0, 'self', 'grant_keyword', 'indestructible'),
    (1635, 2, 'activated', 'tap', 0, 'self', NULL, NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1703, 1, 'cast', 'adjust_stats', 2, 'creature');

INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument)
    VALUES (1654, 1, 'grant_keyword', 'creature you_control', 'grant_keyword', 'haste');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1661, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, token_card_id) VALUES
    (1661, 1, 'triggered', 'damage', 1, 'each_opponent', NULL),
    (1661, 2, 'triggered', 'create_token', 1, 'you', 3016);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3700, 'Myr', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3700, 'Artifact'), (3700, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3700, 'Myr');
INSERT INTO token_cards (card_id, colors) VALUES (3700, '');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1702, 1, 'enters', 'self'), (1702, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, amount_from,
                          count_filter) VALUES
    (1702, 1, 'triggered', 'create_token', 2, 'you', 1, 3700, NULL, NULL),
    (1702, 1, 'triggered', 'draw', 0, 'you', 2, NULL, 'count', 'artifact you_control');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1707, 1, 'enters', 'self');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (1707, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 1, 0),
    (1707, 2, 'grant_keyword', 'attached', 'grant_keyword', 'haste', NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1707, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1707, 1, 'triggered', 'tap', 0, 'permanent', NULL),
    (1707, 1, 'activated', 'attach', 0, 'creature', 'you_control');

INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1710, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1710, 1, 'activated', 'exile_graveyard', 0, 'player');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1656, 1, 'plot', '{1}{R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1656, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, continuous_operation, continuous_power,
                          continuous_toughness)
    VALUES (1656, 1, 'triggered', 'apply_continuous', 0, 'self', 'adjust_stats', 2, 0);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1638, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter, optional, condition) VALUES
    (1638, 1, 'triggered', 'look_hand', 0, 'target_opponent', NULL, NULL, NULL),
    (1638, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 'nonland', 1, NULL),
    (1638, 3, 'triggered', 'draw', 1, 'previous_target', NULL, NULL, 'if_you_did');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1692, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, optional, look_filter, then_play,
                          then_play_until, then_play_cost_increase, then_play_by_owner) VALUES
    (1692, 1, 'triggered', 'look_hand', 0, 'target_opponent', NULL, NULL, NULL, NULL, NULL, NULL),
    (1692, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 1, 'nonland', 'play',
         'while_exiled', 2, 1);

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, crew) VALUES
    (1677, 1, '{1}', 1, 0), (1677, 2, '', 0, 8);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          continuous_operation, continuous_argument) VALUES
    (1677, 1, 'activated', 'draw', 2, 'you', 1, NULL, NULL, NULL),
    (1677, 2, 'activated', 'discard', 1, 'you', 1, NULL, NULL, NULL),
    (1677, 3, 'activated', 'create_token', 1, 'you', 1, 3021, NULL, NULL),
    (1677, 1, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'add_type', 'Creature');

INSERT INTO card_effects (card_id, position, event, action, target, target_filter, cast_permission_cost,
                          cast_permission_exile)
    VALUES (1658, 1, 'enters', 'grant_temporary_cast', 'own_graveyard_card', 'instant|sorcery', NULL, 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1614, 1, 'cast', 'any', 'any', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from, counter_kind, connive) VALUES
    (1614, 1, 'triggered', 'draw', 1, 'you', NULL, NULL, 1),
    (1614, 2, 'triggered', 'discard', 1, 'you', NULL, NULL, NULL),
    (1614, 3, 'triggered', 'put_counters', 0, 'self', 'discarded_nonland', '+1/+1', NULL);

UPDATE card_faces SET enters_prepared = 1 WHERE card_id IN (1663, 1652);
INSERT INTO card_triggers (card_id, ability_index, event, subject)
    VALUES (1663, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, search_type, search_destination)
    VALUES (1663, 1, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 'land', NULL, NULL),
           (4663, 1, 'cast', 'search_library', 0, 'you', NULL, 'Land', 'graveyard');

INSERT INTO card_effects (card_id, position, event, action, amount, target, optional, condition) VALUES
    (4652, 1, 'cast', 'discard', 1, 'you', 1, NULL),
    (4652, 2, 'cast', 'draw', 1, 'you', NULL, 'if_you_did');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1686, 1, 'cast', 'any', 'you', 'white|blue|black|red');
INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind, then_play, then_play_until) VALUES
    (1686, 1, 'triggered', 'put_counters', 1, 'self', '+1/+1', NULL, NULL),
    (4686, 1, 'cast', 'exile_library_top', 2, 'you', NULL, 'play', 'your_next_end_step');

INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone)
    VALUES (1660, 1, 'leaves_battlefield', 'self', 'graveyard');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard, sorcery_speed)
    VALUES (1660, 1, '{2}{R}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, then_play, then_play_until, then_delayed) VALUES
    (1660, 1, 'triggered', 'exile_library_top', 1, 'you', 'play', 'end_of_your_next_turn', NULL),
    (1660, 1, 'activated', 'create_token_copy', 0, 'self', NULL, NULL, 1),
    (1660, 1, 'delayed', 'sacrifice_it', 0, 'none', NULL, NULL, NULL);

INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1662, 1, 'enter_tapped_unless_control_basic');
UPDATE cards SET produces = '{G}' WHERE id = 1662;
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sorcery_speed)
    VALUES (1662, 1, '{2}{G}', 1, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone, granted) VALUES
    (1662, 1, 'leaves_battlefield', 'any', 'graveyard', 1),
    (1662, 2, 'leaves_battlefield', 'any', 'exile', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness, duration,
                          counter_kind) VALUES
    (1662, 1, 'activated', 'apply_continuous', 0, 'permanent', 1, 'land you_control', 'add_type', 'Creature', NULL,
         NULL, 'indefinite', NULL),
    (1662, 2, 'activated', 'apply_continuous', 0, 'previous_target', 1, NULL, 'set_stats', NULL, 0, 0, 'indefinite',
         NULL),
    (1662, 3, 'activated', 'apply_continuous', 0, 'previous_target', 1, NULL, 'grant_keyword', 'haste', NULL, NULL,
         'indefinite', NULL),
    (1662, 4, 'activated', 'put_counters', 2, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, '+1/+1'),
    (1662, 5, 'activated', 'grant_lasting_trigger', 1, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1662, 6, 'activated', 'grant_lasting_trigger', 2, 'previous_target', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1662, 1, 'triggered', 'return_it_tapped', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1662, 1, 'triggered', 'return_it_tapped', 0, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_static_abilities (card_id, position, effect, amount, spell_filter, player)
    VALUES (1612, 1, 'cost_reduction', 1, 'noncreature', 'you');

INSERT INTO card_static_abilities (card_id, position, effect, affects, object_filter)
    VALUES (1611, 1, 'affinity', 'self', 'artifact');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1611, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (1611, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, cast_permission_exile) VALUES
    (1611, 1, 'triggered', 'mill', 4, 'you', NULL, NULL),
    (1611, 1, 'activated', 'grant_temporary_cast', 0, 'own_graveyard_card', 'artifact', 3);

INSERT INTO card_static_abilities (card_id, position, effect, filter)
    VALUES (1610, 1, 'no_legend_rule', 'creature you_control');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_cast_noncreature)
    VALUES (1610, 1, 'step_begins', 'any', 'you', 'begin_combat', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1610, 1, 'triggered', 'create_token_copy', 0, 'self');

INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1618, 1, 'no_max_hand_size');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_cards_drawn) VALUES
    (1618, 1, 'enters', 'self', 'any', NULL, 0),
    (1618, 2, 'step_begins', 'any', 'you', 'begin_combat', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, counter_kind,
                          amount_from, condition, condition_count) VALUES
    (1618, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, 0),
    (1618, 1, 'triggered', 'put_counters', 0, 'creature', 2, 'you_control', '+1/+1',
         'draws_minus_one', 'cards_drawn_at_least', 2);

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1641, 1, 'cast', 'damage', 2, 'creature', NULL),
    (4641, 1, 'cast', 'return_to_hand', 0, 'creature', 'opponent_controls');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1608, 1, 'cast', 'return_to_hand', 0, 'permanent', 'nonland', NULL),
    (1608, 2, 'cast', 'draw', 1, 'you', NULL, 'target_was_yours');

INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack, sacrifice_filter)
    VALUES (1648, '', 1, 'Mountain');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1648, 1, 'cast', 'damage', 1, 'any');

INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3701, 'Moloid', 'Whenever this token attacks, you may mill a card.', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3701, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3701, 'Minion');
INSERT INTO token_cards (card_id, colors) VALUES (3701, 'G');
INSERT INTO card_static_abilities (card_id, position, effect)
    VALUES (1671, 1, 'play_lands_from_graveyard');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter) VALUES
    (1671, 1, 'enters', 'any', 'land you_control'), (3701, 1, 'attacks', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, token_card_id, optional) VALUES
    (1671, 1, 'triggered', 'create_token', 1, 'you', 3701, NULL),
    (3701, 1, 'triggered', 'mill', 1, 'you', NULL, 1);

INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness, object_filter, condition, condition_filter, condition_count) VALUES
    (1683, 1, 'adjust_stats', 'self', 'adjust_stats_per_graveyard_card', 1, 1, 'creature', NULL, NULL, NULL),
    (1666, 1, 'adjust_stats', 'self', 'adjust_stats', 2, 2, NULL, 'graveyard_matching', 'land', 3);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter) VALUES
    (1683, 1, '', 1, 'another', 'creature'), (1666, 1, '{2}', 1, 'permanent', 'land');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_destination,
                          search_enters_tapped) VALUES
    (1683, 1, 'activated', 'search_library', 0, 'you', 'Land', 'battlefield', 1),
    (1666, 1, 'activated', 'search_library', 0, 'you', 'Land', 'battlefield', 1);

INSERT INTO card_zone_replacements (card_id, position, kind)
    VALUES (1678, 1, 'opponents_creatures_enter_tapped');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1699, 1, 'multikicker', '{2}');
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (1699, 'charge', 1);
INSERT INTO card_mana_abilities (card_id, ability_index, produces, multiplier)
    VALUES (1699, 1, '{C}', 'charge_counters');

INSERT INTO card_entering_counters (card_id, counter_kind, per_color_spent) VALUES (1698, 'charge', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice, x_from_counters)
    VALUES (1698, 1, '{2}', 'source', 'charge');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1698, 1, 'activated', 'destroy', 0, 'each_permanent', 'nonland mv<=x mv>=x');

INSERT INTO card_activated_abilities (card_id, ability_index, return_filter, once_each_turn)
    VALUES (1673, 1, 'Forest', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1673, 1, 'activated', 'untap', 0, 'creature');

UPDATE cards SET produces = '{G}' WHERE id = 1674;
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1674, 1, 'enter_tapped');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, if_controls_count, if_controls_filter)
    VALUES (1674, 1, 'enters', 'any', 'Forest you_control', 5, 'another Forest');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition, condition_filter,
                          condition_count)
    VALUES (1674, 1, 'triggered', 'adjust_stats', 3, 'creature', 'you_control', 'controls_at_least',
            'another Forest', 5);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1708, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, exile_source, sorcery_speed)
    VALUES (1708, 1, '{5}', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1708, 1, 'triggered', 'draw', 1, 'you'), (1708, 2, 'triggered', 'discard', 1, 'you'),
    (1708, 1, 'activated', 'destroy', 0, 'each_creature');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1704, 1, 'enters', 'self'), (1704, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, choice_filter) VALUES
    (1704, 1, 'triggered', 'create_token', 4, 'you', 1, 3700, NULL),
    (1704, 1, 'triggered', 'tap_chosen_for_damage', 0, 'you', 2, NULL, 'Myr');

INSERT INTO card_static_abilities (card_id, position, effect, spell_filter)
    VALUES (1705, 1, 'cast_from_library_top', 'artifact|colorless');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, life) VALUES (1705, 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1705, 1, 'activated', 'exile_library_top', 1, 'you');

INSERT INTO card_static_abilities (card_id, position, effect, amount, player)
    VALUES (1607, 1, 'cost_reduction_not_from_hand', 1, 'you');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1607, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, count_filter)
    VALUES (1607, 1, 'triggered', 'cast_from_own_graveyard', 'artifact|instant|sorcery');

INSERT INTO card_effects (card_id, position, event, action) VALUES (1631, 1, 'cast', 'exhume');

INSERT INTO card_effects (card_id, position, event, action) VALUES (1688, 1, 'cast', 'split_top_three');

INSERT INTO card_effects (card_id, position, event, action, amount, target, then_play, then_play_until) VALUES
    (1684, 1, 'cast', 'exile_library_top', 5, 'you', 'play', 'end_of_your_next_turn'),
    (1684, 2, 'cast', 'extra_land_play', 1, 'you', NULL, NULL);

INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument)
    VALUES (1685, 1, 'grant_keyword', 'creature you_control', 'grant_keyword', 'haste');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1685, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_rest)
    VALUES (1685, 1, 'triggered', 'look_take', 5, 'you', 1, 'land', 'graveyard_battlefield_tapped');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3702, 'Borg', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3702, 'Artifact'), (3702, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3702, 'Borg');
INSERT INTO token_cards (card_id, colors) VALUES (3702, '');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from, token_card_id) VALUES
    (1691, 1, 'cast', 'exile', 0, 'permanent', 'artifact|creature', NULL, NULL),
    (1691, 2, 'cast', 'create_token', 0, 'you', NULL, 'target_mana_value', 3702);

INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1694, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, target, search_type, search_supertype, search_destination,
                          search_enters_tapped, condition, condition_filter, condition_count) VALUES
    (1694, 1, 'activated', 'search_library', 'you', 'Land', 'Basic', 'battlefield', 1, NULL, NULL, 0),
    (1694, 2, 'activated', 'untap_put', 'none', NULL, NULL, NULL, NULL, 'controls_at_least', 'land', 4);

INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument)
    VALUES (1687, 1, 'grant_keyword', 'land creature you_control', 'grant_keyword', 'double_strike');
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone, granted) VALUES
    (1687, 1, 'leaves_battlefield', 'any', 'graveyard', 1),
    (1687, 2, 'leaves_battlefield', 'any', 'exile', 1),
    (1687, 3, 'enters', 'self', NULL, 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument, continuous_power, continuous_toughness, duration,
                          counter_kind, amount_from) VALUES
    (1687, 1, 'triggered', 'apply_continuous', 0, 'permanent', 3, 'land you_control', 'add_type',
         'Creature', NULL, NULL, 'indefinite', NULL, NULL),
    (1687, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 3, NULL, 'set_stats', NULL, 0, 0,
         'indefinite', NULL, NULL),
    (1687, 3, 'triggered', 'apply_continuous', 0, 'previous_target', 3, NULL, 'grant_keyword', 'haste',
         NULL, NULL, 'indefinite', NULL, NULL),
    (1687, 4, 'triggered', 'put_counters', 0, 'previous_target', 3, NULL, NULL, NULL, NULL, NULL, NULL,
         '+1/+1', 'mana_spent'),
    (1687, 5, 'triggered', 'grant_lasting_trigger', 1, 'previous_target', 3, NULL, NULL, NULL, NULL,
         NULL, NULL, NULL, NULL),
    (1687, 6, 'triggered', 'grant_lasting_trigger', 2, 'previous_target', 3, NULL, NULL, NULL, NULL,
         NULL, NULL, NULL, NULL),
    (1687, 1, 'triggered', 'return_it_tapped', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1687, 1, 'triggered', 'return_it_tapped', 0, 'none', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1628, 1, 'deals_damage', 'self'), (4628, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from, condition,
                          condition_count, continuous_operation, continuous_argument) VALUES
    (1628, 1, 'triggered', 'lose_life', 0, 'you', NULL, 'event_amount', NULL, 0, NULL, NULL),
    (1628, 2, 'triggered', 'untap_source', 0, 'none', NULL, NULL, 'life_at_most', 10, NULL, NULL),
    (1628, 3, 'triggered', 'transform', 0, 'self', NULL, NULL, 'life_at_most', 10, NULL, NULL),
    (4628, 1, 'triggered', 'apply_continuous', 0, 'each_creature', 'another attacking', NULL, NULL, 0,
         'grant_keyword', 'indestructible');

INSERT INTO card_triggers (card_id, ability_index, event, subject, step, if_card_left_graveyard) VALUES
    (1646, 1, 'attacks', 'self', NULL, 0), (1646, 2, 'step_begins', 'any', 'end', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, amount_from) VALUES
    (1646, 1, 'triggered', 'put_counters', 1, 'self', 1, '+1/+1', NULL),
    (1646, 1, 'triggered', 'damage', 0, 'each_opponent', 2, NULL, 'source_power');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1604, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, graveyard_this_turn)
    VALUES (1604, 1, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_permanent', 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, by_spell)
    VALUES (1640, 1, 'becomes_target', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1640, 1, 'triggered', 'damage', 2, 'event_player'),
    (4640, 1, 'cast', 'damage_cant_be_prevented', 0, 'none'), (4640, 2, 'cast', 'damage', 2, 'any');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3703, 'Trample Beast', 'Trample', 4, 4);
INSERT INTO card_types (card_id, type) VALUES (3703, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3703, 'Beast');
INSERT INTO card_keywords (card_id, keyword) VALUES (3703, 'trample');
INSERT INTO token_cards (card_id, colors) VALUES (3703, 'G');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES
    (1670, 1, 2), (1670, 2, -3), (1670, 3, -4);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, granted) VALUES
    (1670, 1, 'enters', 'any', 'creature you_control power>=4', 'any', 0),
    (1670, 2, 'player_attacks', 'any', NULL, 'you', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional,
                          target_group, token_card_id, until_your_next_turn, continuous_operation, continuous_argument) VALUES
    (1670, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1670, 1, 'activated', 'untap', 0, 'permanent', 1, 'land', 1, 1, NULL, NULL, NULL, NULL),
    (1670, 2, 'activated', 'untap', 0, 'permanent', 1, 'land', 1, 1, NULL, NULL, NULL, NULL),
    (1670, 1, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, NULL, 3703, NULL, NULL, NULL),
    (1670, 1, 'activated', 'grant_trigger', 2, 'none', 3, NULL, NULL, NULL, NULL, 1, NULL, NULL),
    (1670, 1, 'triggered', 'adjust_stats', 2, 'event_attackers', 2, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1670, 2, 'triggered', 'apply_continuous', 0, 'event_attackers', 2, NULL, NULL, NULL, NULL, NULL,
         'grant_keyword', 'trample');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3704, 'Blue Illusion', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3704, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3704, 'Illusion');
INSERT INTO token_cards (card_id, colors) VALUES (3704, 'U');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES
    (1621, 1, 1), (1621, 2, -2), (1621, 3, -6);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1621, 1, 'step_begins', 'any', 'opponent', 'draw');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional,
                          token_card_id, counter_kind, amount_from) VALUES
    (1621, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (1621, 1, 'activated', 'create_token', 1, 'you', 1, NULL, NULL, 3704, NULL, NULL),
    (1621, 1, 'activated', 'return_to_hand', 0, 'permanent', 2,
         'artifact opponent_controls|creature opponent_controls', 1, NULL, NULL, NULL),
    (1621, 1, 'activated', 'draw', 3, 'you', 3, NULL, NULL, NULL, NULL, NULL),
    (1621, 2, 'activated', 'put_counters', 0, 'each_creature', 3, 'you_control', NULL, NULL, '+1/+1',
         'hand_size');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1624, 1, 'enters', 'self', 'any'), (1624, 2, 'searches_library', 'any', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, amount_x, amount_from) VALUES
    (1624, 1, 'triggered', 'put_counters', 0, 'self', 1, '+1/+1', 1, NULL),
    (1624, 2, 'triggered', 'draw', 0, 'you', 1, NULL, NULL, 'half_x'),
    (1624, 1, 'triggered', 'put_counters', 1, 'self', 2, '+1/+1', NULL, NULL),
    (1624, 2, 'triggered', 'draw', 1, 'you', 2, NULL, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3705, 'Fish', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3705, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3705, 'Fish');
INSERT INTO token_cards (card_id, colors) VALUES (3705, 'U');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1613, 1, 'kicker', '{0}');
INSERT INTO card_modes (card_id, choose_min, choose_max, kicker_picks) VALUES (1613, 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode, token_card_id, token_tapped) VALUES
    (1613, 1, 'cast', 'return_to_hand', 0, 'creature', 'opponent_controls', 1, NULL, NULL),
    (1613, 2, 'cast', 'create_token', 1, 'opponent', NULL, 2, 3705, 1),
    (1613, 3, 'cast', 'return_to_hand', 0, 'permanent', 'nonland opponent_controls', 2, NULL, NULL);

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, any_targets, amount_from) VALUES
    (1617, 1, 'cast', 'return_to_hand', 0, 'permanent', 'nonland nontoken you_control', 1, NULL),
    (1617, 2, 'cast', 'draw', 0, 'you', NULL, NULL, 'returned_to_hand');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1619, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard)
    VALUES (1619, 1, '{3}{U}{U}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, condition, target_optional, targets_x) VALUES
    (1619, 1, 'triggered', 'draw', 2, 'you', NULL, NULL, NULL),
    (1619, 2, 'triggered', 'discard', 2, 'you', NULL, NULL, NULL),
    (1619, 3, 'triggered', 'reflexive_trigger', 1, 'none', 'discarded_nonland', NULL, NULL),
    (1619, 1, 'reflexive', 'tap_stun', 0, 'creature', NULL, 1, 1),
    (1619, 1, 'activated', 'draw', 2, 'you', NULL, NULL, NULL);

INSERT INTO card_cost_options (card_id, position, kind) VALUES (1616, 1, 'delve');
INSERT INTO card_entering_counters (card_id, counter_kind, per_delved_spell) VALUES (1616, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1616, 1, 'leaves_graveyard', 'any', 'you', 'instant|sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind)
    VALUES (1616, 1, 'triggered', 'put_counters', 1, 'self', '+1/+1');

INSERT INTO card_modes (card_id, choose_min, choose_max, more_if_controls) VALUES (1689, 1, 2, 'Wizard');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1689, 1, 'cast', 'draw', 2, 'player', NULL, 1),
    (1689, 2, 'cast', 'destroy', 0, 'permanent', 'artifact', 2),
    (1689, 3, 'cast', 'damage', 5, 'creature', NULL, 3);

INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1657, 1, 'noncombat_damage_as_counters');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1700, 1, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1700, 1, 'activated', 'mill_repeat', 2, 'player');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, condition)
    VALUES (1701, 1, '{1}', 1, 'no_charge_counters');
INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind) VALUES
    (1701, 1, 'activated', 'put_counters', 1, 'self', 'charge'),
    (1701, 2, 'activated', 'note_mana', 0, 'self', NULL);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, remove_counter_kind, remove_counter_count, produces, variable)
    VALUES (1701, 1, 1, 'charge', 1, '{W}|{U}|{B}|{R}|{G}|{C}', 'noted_mana');

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3706, 'Plain Goblin', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3706, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3706, 'Goblin');
INSERT INTO token_cards (card_id, colors) VALUES (3706, 'R');
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1643, 1, 'enter_tapped_unless_one_or_fewer_other_lands');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1643, 1, '{R}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1643, 1, '{3}{R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, granted) VALUES (1643, 1, 'attacks', 'any', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, continuous_operation, continuous_argument,
                          continuous_power, continuous_toughness, token_card_id, token_tapped, token_attacking) VALUES
    (1643, 1, 'activated', 'apply_continuous', 0, 'self', 'add_type', 'Creature', NULL, NULL, NULL, NULL, NULL),
    (1643, 2, 'activated', 'apply_continuous', 0, 'self', 'add_subtype', 'Goblin', NULL, NULL, NULL, NULL, NULL),
    (1643, 3, 'activated', 'apply_continuous', 0, 'self', 'set_colors', 'R', NULL, NULL, NULL, NULL, NULL),
    (1643, 4, 'activated', 'apply_continuous', 0, 'self', 'set_stats', NULL, 3, 2, NULL, NULL, NULL),
    (1643, 5, 'activated', 'grant_trigger', 1, 'self', NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1643, 1, 'triggered', 'create_token', 1, 'you', NULL, NULL, NULL, NULL, 3706, 1, 1);

INSERT INTO cards (id, name, rules_text) VALUES (3707, 'Monster', 'Enchant creature / Enchanted creature gets +1/+1 and has trample.');
INSERT INTO card_types (card_id, type) VALUES (3707, 'Enchantment');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3707, 'Aura'), (3707, 'Role');
INSERT INTO token_cards (card_id, colors) VALUES (3707, 'R');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (3707, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 1, 1),
    (3707, 2, 'grant_keyword', 'attached', 'grant_keyword', 'trample', NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, continuous_operation, continuous_power,
                          continuous_toughness, token_card_id) VALUES
    (3707, 1, 'cast', 'enchant', 0, 'creature', NULL, NULL, NULL, NULL),
    (1650, 1, 'cast', 'apply_continuous', 0, 'creature', 'adjust_stats', 2, 0, NULL),
    (1650, 2, 'cast', 'create_token_attach', 1, 'previous_target', NULL, NULL, NULL, 3707);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3708, 'Marit Lage', 'Flying, indestructible', 20, 20);
INSERT INTO card_types (card_id, type) VALUES (3708, 'Creature');
INSERT INTO card_supertypes (card_id, supertype) VALUES (3708, 'Legendary');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3708, 'Avatar');
INSERT INTO card_keywords (card_id, keyword) VALUES (3708, 'flying'), (3708, 'indestructible');
INSERT INTO token_cards (card_id, colors) VALUES (3708, 'B');
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1697, 'ice', 10);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1697, 1, '{3}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_source_counter)
    VALUES (1697, 1, 'no_counters', 'self', 'ice');
INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind, condition, token_card_id) VALUES
    (1697, 1, 'activated', 'remove_counters', 1, 'self', 'ice', NULL, NULL),
    (1697, 1, 'triggered', 'sacrifice_source', 0, 'none', NULL, NULL, NULL),
    (1697, 2, 'triggered', 'create_token', 1, 'you', NULL, 'if_you_did', 3708);

INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1709, 1, '{C}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1709, 1, '{2}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, copy_keeps_ability)
    VALUES (1709, 1, 'activated', 'become_copy', 0, 'permanent', 'land', 1);

INSERT INTO card_static_abilities (card_id, position, effect, affects, amount, player)
    VALUES (1636, 1, 'stats_equal_graveyard_types', 'self', 1, 'you');
INSERT INTO card_graveyard_casting (card_id, mana_cost, escape_types) VALUES (1636, '{2}{B}', 4);

INSERT INTO card_static_abilities (card_id, position, effect, object_filter)
    VALUES (1693, 1, 'extra_produced_mana_when_tapped', 'nonland');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1693, 1, '{5}{G}{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_optional, look_rest)
    VALUES (1693, 1, 'activated', 'look_take', 5, 'you', 1, 'creature non-Human', 1, 'random_battlefield');

INSERT INTO card_triggers (card_id, ability_index, event, subject, from_zone) VALUES (1651, 1, 'enters', 'self', 'graveyard');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard, stays_in_graveyard, sorcery_speed)
    VALUES (1651, 2, '{3}{R}{R}', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition, then_gains, then_delayed) VALUES
    (1651, 1, 'triggered', 'discard_hand', 0, 'you', 1, 1, NULL, NULL, NULL),
    (1651, 2, 'triggered', 'draw', 3, 'you', 1, NULL, 'if_you_did', NULL, NULL),
    (1651, 3, 'activated', 'unearth', 0, 'none', 2, NULL, NULL, 'haste', 1),
    (1651, 4, 'delayed', 'exile_it', 0, 'none', 2, NULL, NULL, NULL, NULL);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost, time_counters) VALUES (1637, 1, 'impending', '{1}{B}', 5);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1637, 1, 'enters', 'self'), (1637, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, count_filter) VALUES
    (1637, 1, 'triggered', 'mill', 4, 'you', 1, NULL),
    (1637, 2, 'triggered', 'graveyard_choice_to_hand', 0, 'none', 1, 'creature non-Avatar|planeswalker'),
    (1637, 3, 'triggered', 'mill', 4, 'you', 2, NULL),
    (1637, 4, 'triggered', 'graveyard_choice_to_hand', 0, 'none', 2, 'creature non-Avatar|planeswalker');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost, sacrifice, sacrifice_filter)
    VALUES (1626, 1, 'kicker', '{0}', 1, 'artifact|enchantment|token');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination) VALUES
    (1626, 1, 'cast', 'search_library', 0, 'you', 'exile_face_down'),
    (1626, 2, 'cast', 'cast_or_take_searched', 4, 'none', NULL);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1642, 1, 'foretell', '{4}{R}{R}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1642, 1, 'cast', 'damage', 2, 'each_opponent', NULL, 'not_cast_from_exile'),
    (1642, 2, 'cast', 'damage', 2, 'each_creature', 'opponent_controls', 'not_cast_from_exile'),
    (1642, 3, 'cast', 'damage', 5, 'each_opponent', NULL, 'cast_from_exile'),
    (1642, 4, 'cast', 'damage', 5, 'each_creature', 'opponent_controls', 'cast_from_exile');

INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, produces) VALUES
    (1695, 1, '{0}', '{C}'), (1695, 2, '{1}', '{W}|{U}|{B}|{R}|{G}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1695, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, stays_in_graveyard)
    VALUES (1695, 2, '{4}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional) VALUES
    (1695, 1, 'triggered', 'phase_out', 0, 'creature', 1, 1),
    (1695, 2, 'activated', 'return_this_card', 0, 'none', 2, NULL);

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1605, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1605, 1, 'triggered', 'destroy', 0, 'permanent', 'artifact opponent_controls|enchantment opponent_controls');
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (4605, 1, 'pay_life_or_enter_tapped', 3);
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (4605, 1, '{W}');

INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1620, 1, 'cast', 'return_to_hand', 0, 'spell_or_permanent', 'nonland opponent_controls');
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (4620, 1, 'pay_life_or_enter_tapped', 3);
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (4620, 1, '{U}');

INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1632, 1, 'becomes_target', 'self', 'opponent'), (4632, 1, 'becomes_target', 'self', 'opponent');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1632, 2, 'enters', 'self'), (1632, 3, 'attacks', 'self'),
    (4632, 2, 'enters', 'self'), (4632, 3, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_discards, target_optional,
                          target_group, amount_from) VALUES
    (1632, 1, 'triggered', 'counter', 0, 'targeting_object', 1, 1, NULL, 0, NULL),
    (1632, 2, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 2, NULL, 1, 0, NULL),
    (1632, 3, 'triggered', 'lose_life', 0, 'each_opponent', 2, NULL, NULL, 0, 'exiled_creatures'),
    (1632, 4, 'triggered', 'gain_life', 0, 'you', 2, NULL, NULL, 0, 'exiled_creatures'),
    (1632, 5, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 3, NULL, 1, 0, NULL),
    (1632, 6, 'triggered', 'lose_life', 0, 'each_opponent', 3, NULL, NULL, 0, 'exiled_creatures'),
    (1632, 7, 'triggered', 'gain_life', 0, 'you', 3, NULL, NULL, 0, 'exiled_creatures'),
    (4632, 1, 'triggered', 'counter', 0, 'targeting_object', 1, 1, NULL, 0, NULL),
    (4632, 2, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 2, NULL, 1, 1, NULL),
    (4632, 3, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 2, NULL, 1, 1, NULL),
    (4632, 4, 'triggered', 'lose_life', 0, 'each_opponent', 2, NULL, NULL, 0, 'exiled_creatures'),
    (4632, 5, 'triggered', 'gain_life', 0, 'you', 2, NULL, NULL, 0, 'exiled_creatures'),
    (4632, 6, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 3, NULL, 1, 1, NULL),
    (4632, 7, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 3, NULL, 1, 1, NULL),
    (4632, 8, 'triggered', 'lose_life', 0, 'each_opponent', 3, NULL, NULL, 0, 'exiled_creatures'),
    (4632, 9, 'triggered', 'gain_life', 0, 'you', 3, NULL, NULL, 0, 'exiled_creatures');

INSERT INTO card_copy_entries (card_id, copy_from, filter, add_own_subtypes, add_own_keywords)
    VALUES (1639, 'graveyard', 'creature', 1, 1);

INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone, granted) VALUES
    (1665, 1, 'enters', 'self', NULL, 0),
    (1665, 2, 'leaves_battlefield', 'any', 'graveyard', 1);
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max)
    VALUES (1665, 'triggered', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, target_filter,
                          target_optional, counter_kind) VALUES
    (1665, 1, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_permanent', 1, 1, 'non-Doctor', NULL, NULL),
    (1665, 2, 'triggered', 'grant_trigger', 2, 'creature', 1, 2, 'another', 1, NULL),
    (1665, 3, 'triggered', 'schedule', 0, 'none', 2, NULL, NULL, NULL, NULL),
    (1665, 1, 'delayed', 'return_it', 0, 'none', 2, NULL, NULL, NULL, '+1/+1');

INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES
    (1682, 1, '{1}'), (1682, 2, '{3}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, gained) VALUES (1682, 1, 'becomes_tapped', 'self', 1);
INSERT INTO card_static_abilities (card_id, position, effect, amount, condition, condition_count) VALUES
    (1682, 1, 'play_lands_from_graveyard', 0, 'gained', 2),
    (1682, 2, 'extra_land_plays', 1, 'gained', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_argument, continuous_power, continuous_toughness, duration, condition,
                          condition_filter) VALUES
    (1682, 1, 'activated', 'apply_continuous', 0, 'self', 1, 'set_stats', NULL, 3, 4, 'indefinite', 'source_matches', 'Rogue'),
    (1682, 2, 'activated', 'gain_ability', 1, 'self', 1, NULL, NULL, NULL, NULL, NULL, 'source_matches', 'Rogue'),
    (1682, 3, 'activated', 'apply_continuous', 0, 'self', 1, 'set_creature_types', 'Ferengi Scout', NULL, NULL,
         'indefinite', 'source_matches', 'Rogue'),
    (1682, 4, 'activated', 'gain_ability', 2, 'self', 2, NULL, NULL, NULL, NULL, NULL, 'source_matches', 'Scout'),
    (1682, 5, 'activated', 'apply_continuous', 0, 'self', 2, 'set_creature_types', 'Ferengi Officer', NULL, NULL,
         'indefinite', 'source_matches', 'Scout'),
    (1682, 1, 'triggered', 'surveil', 2, 'you', 1, NULL, NULL, NULL, NULL, NULL, NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3709, 'Black and Green Insect', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3709, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3709, 'Insect');
INSERT INTO token_cards (card_id, colors) VALUES (3709, 'BG');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1681, 1, 'insect_off_battlefield');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES
    (1681, 1, 1), (1681, 2, -2), (1681, 3, -5);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, optional,
                          condition, target_filter, amount_from, choice_filter) VALUES
    (1681, 1, 'activated', 'create_token', 1, 'you', 1, 3709, NULL, NULL, NULL, NULL, NULL),
    (1681, 2, 'activated', 'grist_mill', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (1681, 1, 'activated', 'sacrifice', 1, 'you', 2, NULL, 1, NULL, NULL, NULL, 'creature'),
    (1681, 2, 'activated', 'reflexive_trigger', 1, 'none', 2, NULL, NULL, 'if_you_did', NULL, NULL, NULL),
    (1681, 1, 'reflexive', 'destroy', 0, 'permanent', 1, NULL, NULL, NULL, 'creature|planeswalker', NULL, NULL),
    (1681, 1, 'activated', 'lose_life', 0, 'each_opponent', 3, NULL, NULL, NULL, NULL, 'graveyard_creatures', NULL);

INSERT INTO card_cost_options (card_id, position, kind, mana_cost, collect_evidence) VALUES (1644, 1, 'bestow', '{R}', 6);
INSERT INTO card_graveyard_casting (card_id, mana_cost, by_bestow) VALUES (1644, '{2}{R}', 1);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument, continuous_power,
                                   continuous_toughness) VALUES
    (1644, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 2, 2),
    (1644, 2, 'grant_keyword', 'attached', 'grant_keyword', 'flying', NULL, NULL),
    (1644, 3, 'grant_keyword', 'attached', 'grant_keyword', 'haste', NULL, NULL);

INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3710, 'Hero', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3710, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3710, 'Hero');
INSERT INTO token_cards (card_id, colors) VALUES (3710, '');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (1606, 1, 'add_subtype', 'attached', 'add_subtype', 'Wizard');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1606, 1, '{2}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, nth_this_turn, equipped_has) VALUES
    (1606, 1, 'enters', 'self', 'any', NULL, 0, 0),
    (1606, 2, 'cast', 'any', 'you', 'noncreature', 0, 1),
    (1606, 3, 'draws', 'any', 'you', NULL, 3, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, token_card_id,
                          counter_kind) VALUES
    (1606, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL, NULL),
    (1606, 1, 'triggered', 'create_token_attach', 1, 'you', 1, NULL, 3710, NULL),
    (1606, 1, 'triggered', 'put_counters', 1, 'self', 2, NULL, NULL, '+1/+1'),
    (1606, 1, 'triggered', 'put_counters', 1, 'self', 3, NULL, NULL, '+1/+1');

INSERT INTO card_cost_options (card_id, position, kind, mana_cost, sacrifice, sacrifice_filter, emerge)
    VALUES (1629, 1, 'alternative', '{5}{B}{B}', 1, 'artifact', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1629, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1629, 1, 'triggered', 'exile_three_cast_one', 0, 'target_opponent', 1);

INSERT INTO card_entry_choices (card_id, kind) VALUES (1706, 'color');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1706, 1, 'paint_everything');

INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1653, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, from_exile, exile_hand_cost, condition)
    VALUES (1653, 1, 1, 1, 'your_turn');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1653, 1, 'triggered', 'exile_copyable', 1, 'none', 1),
    (1653, 1, 'activated', 'cast_copy_of_this', 0, 'none', 1);

INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1696, 1, 'lend_exiled_abilities');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (1696, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, link, condition,
                          counter_kind) VALUES
    (1696, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, NULL, 'exiled_with_source', NULL, NULL),
    (1696, 2, 'activated', 'reflexive_trigger', 2, 'none', 1, NULL, NULL, 'exiled_creature', NULL),
    (1696, 1, 'reflexive', 'put_counters', 1, 'creature', 2, 'you_control', NULL, NULL, '+1/+1');

COMMIT;
