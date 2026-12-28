-- Rules behaviour of the implemented cube cards. Written by hand; printed data is generated
-- into cube_cards.sql. Card ID = 1000 + CubeList.txt line. Keep each card's rows together,
-- quote its Oracle text, and add a behaviour test in tests/cube_card_tests.cpp.
BEGIN TRANSACTION;

-- Ancestral Recall: Target player draws three cards.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1093, 1, 'cast', 'draw', 3, 'player');

-- Counterspell: Counter target spell.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1101, 1, 'cast', 'counter', 0, 'spell');

-- Night's Whisper: You draw two cards and lose 2 life.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1180, 1, 'cast', 'draw', 2, 'you'),
           (1180, 2, 'cast', 'lose_life', 2, 'you');

-- Flametongue Kavu: When this creature enters, it deals 4 damage to target creature.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1218, 1, 'enters', 'damage', 4, 'creature');

-- Lightning Bolt: Lightning Bolt deals 3 damage to any target.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1228, 1, 'cast', 'damage', 3, 'any');

-- Flame Slash: Flame Slash deals 4 damage to target creature.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1239, 1, 'cast', 'damage', 4, 'creature');

-- Pyrite Spellbomb: {R}, Sacrifice this artifact: It deals 2 damage to any target.
--                   {1}, Sacrifice this artifact: Draw a card.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1244, 1, '{R}', 0, 'source'), (1244, 2, '{1}', 0, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1244, 1, 'activated', 'damage', 2, 'any', 1),
           (1244, 1, 'activated', 'draw', 1, 'you', 2);

-- Mana abilities with a fixed output: {T}: Add ...
UPDATE cards SET produces = '{W}' WHERE id IN (1252, 1329);       -- Avacyn's Pilgrim, Mox Pearl
UPDATE cards SET produces = '{U}' WHERE id = 1331;                -- Mox Sapphire
UPDATE cards SET produces = '{B}' WHERE id = 1327;                -- Mox Jet
UPDATE cards SET produces = '{R}' WHERE id = 1330;                -- Mox Ruby
UPDATE cards SET produces = '{G}' WHERE id IN (1255, 1259, 1326); -- Elvish Mystic, Llanowar Elves, Mox Emerald
UPDATE cards SET produces = '{C}{C}' WHERE id = 1345;             -- Sol Ring
UPDATE cards SET produces = '{C}' WHERE id = 1349;                -- Mind Stone

-- Expedition Map: {2}, {T}, Sacrifice this artifact: Search your library for a land card,
-- reveal it, put it into your hand, then shuffle.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1337, 1, '{2}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, target, ability_index, search_type)
    VALUES (1337, 1, 'activated', 'search_library', 'you', 1, 'Land');

-- Soul-Guide Lantern: When this artifact enters, exile target card from a graveyard.
--                     {T}, Sacrifice this artifact: Exile each opponent's graveyard.
--                     {1}, {T}, Sacrifice this artifact: Draw a card.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1346, 1, '', 1, 'source'), (1346, 2, '{1}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1346, 1, 'enters', 'exile_graveyard_card', 0, 'graveyard_card', 1),
           (1346, 1, 'activated', 'exile_graveyard', 0, 'each_opponent', 1),
           (1346, 1, 'activated', 'draw', 1, 'you', 2);

-- Mind Stone: {1}, {T}, Sacrifice this artifact: Draw a card.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1349, 1, '{1}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1349, 1, 'activated', 'draw', 1, 'you', 1);

-- Baleful Strix: When this creature enters, draw a card. (Flying and deathtouch are keywords.)
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1382, 1, 'enters', 'draw', 1, 'you');

-- Vindicate: Destroy target permanent.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1411, 1, 'cast', 'destroy', 0, 'permanent');

-- ---------------------------------------------------------------------------
-- Stage 1: mana abilities, life costs, activation conditions, enters-tapped rules.
-- Dual lands need no rows: their basic land types give "{T}: Add ..." (rule 305.6).
-- ---------------------------------------------------------------------------

-- Shock lands: As this land enters, you may pay 2 life. If you don't, it enters tapped.
-- Hallowed Fountain, Watery Grave, Blood Crypt, Stomping Ground, Temple Garden,
-- Godless Shrine, Steam Vents, Overgrown Tomb, Sacred Foundry, Breeding Pool.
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

-- Talismans: {T}: Add {C}. / {T}: Add {X} or {Y}. This artifact deals 1 damage to you.
UPDATE cards SET produces = '{C}' WHERE id IN (1354, 1355, 1356, 1357, 1358, 1359);
INSERT INTO card_mana_abilities (card_id, ability_index, produces, self_damage) VALUES
    (1354, 1, '{R}|{W}', 1),   -- Talisman of Conviction
    (1355, 1, '{U}|{R}', 1),   -- Talisman of Creativity
    (1356, 1, '{G}|{U}', 1),   -- Talisman of Curiosity
    (1357, 1, '{U}|{B}', 1),   -- Talisman of Dominance
    (1358, 1, '{B}|{R}', 1),   -- Talisman of Indulgence
    (1359, 1, '{W}|{U}', 1);   -- Talisman of Progress

-- Horizon lands: {T}, Pay 1 life: Add {X} or {Y}. / {1}, {T}, Sacrifice this land: Draw a card.
INSERT INTO card_mana_abilities (card_id, ability_index, life, produces) VALUES
    (1476, 1, 1, '{G}|{W}'),   -- Horizon Canopy
    (1486, 1, 1, '{W}|{B}'),   -- Silent Clearing
    (1487, 1, 1, '{U}|{R}'),   -- Fiery Islet
    (1494, 1, 1, '{B}|{G}'),   -- Nurturing Peatland
    (1501, 1, 1, '{R}|{W}'),   -- Sunbaked Canyon
    (1508, 1, 1, '{G}|{U}');   -- Waterlogged Grove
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

-- Mana Confluence: {T}, Pay 1 life: Add one mana of any color.
INSERT INTO card_mana_abilities (card_id, ability_index, life, produces) VALUES (1533, 1, 1, '{W}|{U}|{B}|{R}|{G}');

-- Birds of Paradise: Flying / {T}: Add one mana of any color.
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1253, 1, '{W}|{U}|{B}|{R}|{G}');

-- Black Lotus: {T}, Sacrifice this artifact: Add three mana of any one color.
INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_source, produces)
    VALUES (1318, 1, 1, '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}');

-- Lotus Petal: {T}, Sacrifice this artifact: Add one mana of any color.
INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_source, produces) VALUES (1322, 1, 1, '{W}|{U}|{B}|{R}|{G}');

-- Verges: {T}: Add {X}. / {T}: Add {Y}. Activate only if you control a <A> or a <B>.
UPDATE cards SET produces = '{B}' WHERE id = 1465;   -- Blazemire Verge
UPDATE cards SET produces = '{R}' WHERE id = 1473;   -- Thornspire Verge
UPDATE cards SET produces = '{B}' WHERE id = 1481;   -- Bleachbone Verge
UPDATE cards SET produces = '{W}' WHERE id = 1502;   -- Sunbillow Verge
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument) VALUES
    (1465, 1, '{R}', 'control_subtype', 'Swamp|Mountain'),
    (1473, 1, '{G}', 'control_subtype', 'Mountain|Forest'),
    (1481, 1, '{W}', 'control_subtype', 'Plains|Swamp'),
    (1502, 1, '{R}', 'control_subtype', 'Mountain|Plains');

-- {T}: Add {C}. / {T}: Add {X} or {Y}. Activate only if this land entered this turn or if you
-- control a basic land. Gleaming Bastion, Hidden Lair, Dark Fortress, Training Compound, Gathering Place.
UPDATE cards SET produces = '{C}' WHERE id IN (1451, 1458, 1467, 1474, 1475);
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition) VALUES
    (1451, 1, '{W}|{U}', 'entered_this_turn_or_control_basic'),
    (1458, 1, '{U}|{B}', 'entered_this_turn_or_control_basic'),
    (1467, 1, '{B}|{R}', 'entered_this_turn_or_control_basic'),
    (1474, 1, '{R}|{G}', 'entered_this_turn_or_control_basic'),
    (1475, 1, '{G}|{W}', 'entered_this_turn_or_control_basic');

-- Ancient Tomb: {T}: Add {C}{C}. This land deals 2 damage to you.
INSERT INTO card_mana_abilities (card_id, ability_index, produces, self_damage) VALUES (1520, 1, '{C}{C}', 2);

-- Library of Alexandria: {T}: Add {C}. / {T}: Draw a card. Activate only if you have exactly
-- seven cards in hand.
UPDATE cards SET produces = '{C}' WHERE id = 1532;
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, condition)
    VALUES (1532, 1, 1, 'exactly_seven_cards_in_hand');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1532, 1, 'activated', 'draw', 1, 'you', 1);

-- Spirit Guides: Exile this card from your hand: Add {R} (Simian) / {G} (Elvish).
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, exile_from_hand, produces)
    VALUES (1215, 1, 0, 1, '{R}'), (1274, 1, 0, 1, '{G}');

-- Fast lands: This land enters tapped unless you control two or fewer other lands. / {T}: Add {X} or {Y}.
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES
    (1454, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Seachrome Coast
    (1457, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Darkslick Shores
    (1464, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Blackcleave Cliffs
    (1470, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Copperline Gorge
    (1478, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Razorverge Thicket
    (1482, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Concealed Courtyard
    (1488, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Spirebluff Canal
    (1493, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Blooming Marsh
    (1498, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0),   -- Inspiring Vantage
    (1503, 1, 'enter_tapped_unless_two_or_fewer_other_lands', 0);   -- Botanical Sanctum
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

-- Starting Town: This land enters tapped unless it's your first, second, or third turn of the game.
-- {T}: Add {C}. / {T}, Pay 1 life: Add one mana of any color.
INSERT INTO card_zone_replacements (card_id, position, kind, life)
    VALUES (1544, 1, 'enter_tapped_unless_first_three_turns', 0);
UPDATE cards SET produces = '{C}' WHERE id = 1544;
INSERT INTO card_mana_abilities (card_id, ability_index, life, produces) VALUES (1544, 1, 1, '{W}|{U}|{B}|{R}|{G}');

-- Fetch lands: {T}, Pay 1 life, Sacrifice this land: Search your library for a <A> or <B> card,
-- put it onto the battlefield, then shuffle. Prismatic Vista finds a basic land card instead.
-- (Every card with a basic land type is a land, so search_type 'Land' loses nothing.)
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
    (1522, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Mountain|Plains', 'battlefield', 0),   -- Arid Mesa
    (1523, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Swamp|Mountain', 'battlefield', 0),   -- Bloodstained Mire
    (1527, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Plains|Island', 'battlefield', 0),   -- Flooded Strand
    (1534, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Plains|Swamp', 'battlefield', 0),   -- Marsh Flats
    (1536, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Forest|Island', 'battlefield', 0),   -- Misty Rainforest
    (1539, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Island|Swamp', 'battlefield', 0),   -- Polluted Delta
    (1541, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Island|Mountain', 'battlefield', 0),   -- Scalding Tarn
    (1549, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Swamp|Forest', 'battlefield', 0),   -- Verdant Catacombs
    (1551, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Forest|Plains', 'battlefield', 0),   -- Windswept Heath
    (1552, 1, 'activated', 'search_library', 'you', 1, 'Land', NULL, 'Mountain|Forest', 'battlefield', 0),   -- Wooded Foothills
    (1540, 1, 'activated', 'search_library', 'you', 1, 'Land', 'Basic', NULL, 'battlefield', 0);   -- Prismatic Vista

-- Dark Ritual: Add {B}{B}{B}.
INSERT INTO card_effects (card_id, position, event, action, amount, target, mana)
    VALUES (1154, 1, 'cast', 'add_mana', 0, 'you', '{B}{B}{B}');

-- ---------------------------------------------------------------------------
-- Stage 1, part 2: hybrid, Phyrexian and X costs, cycling, restricted and variable mana,
-- the legend rule, and untapping artifacts.
-- ---------------------------------------------------------------------------

-- Dismember: ({B/P} can be paid with either {B} or 2 life.) Target creature gets -5/-5 until end of turn.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1165, 1, 'cast', 'adjust_stats', -5, 'creature');

-- Sunken Ruins: {T}: Add {C}. / {U/B}, {T}: Add {U}{U}, {U}{B}, or {B}{B}.
UPDATE cards SET produces = '{C}' WHERE id = 1459;
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, produces)
    VALUES (1459, 1, '{U/B}', '{U}{U}|{U}{B}|{B}{B}');

-- Manamorphose: Add two mana in any combination of colors. / Draw a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, mana) VALUES
    (1394, 1, 'cast', 'add_mana', 0, 'you', '{W}{W}|{W}{U}|{W}{B}|{W}{R}|{W}{G}|{U}{U}|{U}{B}|{U}{R}|{U}{G}|{B}{B}|{B}{R}|{B}{G}|{R}{R}|{R}{G}|{G}{G}'),
    (1394, 2, 'cast', 'draw', 1, 'you', NULL);

-- Cabal Ritual: Add {B}{B}{B}. / Threshold -- Add {B}{B}{B}{B}{B} instead if there are seven
-- or more cards in your graveyard.
INSERT INTO card_effects (card_id, position, event, action, amount, target, mana, condition) VALUES
    (1160, 1, 'cast', 'add_mana', 0, 'you', '{B}{B}{B}', 'no_threshold'),
    (1160, 2, 'cast', 'add_mana', 0, 'you', '{B}{B}{B}{B}{B}', 'threshold');

-- Mind Twist: Target player discards X cards at random.
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x)
    VALUES (1172, 1, 'cast', 'discard_random', 0, 'player', 1);

-- Triomes: ({T}: Add one of three colors.) / This land enters tapped. /
-- Cycling {3} ({3}, Discard this card: Draw a card.)
-- Their three basic land types give the mana ability.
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

-- Grim Monolith: This artifact doesn't untap during your untap step. / {T}: Add {C}{C}{C}. /
-- {4}: Untap this artifact.
-- Basalt Monolith: the same, with {3}: Untap this artifact.
UPDATE cards SET produces = '{C}{C}{C}' WHERE id IN (1347, 1362);
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1347, 1, 'doesnt_untap', 'self'),
    (1362, 1, 'doesnt_untap', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1347, 1, '{4}'), (1362, 1, '{3}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1347, 1, 'activated', 'untap_source', 0, 'none', 1),
    (1362, 1, 'activated', 'untap_source', 0, 'none', 1);

-- Mox Opal (legendary): Metalcraft -- {T}: Add one mana of any color. Activate only if you control
-- three or more artifacts.
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument)
    VALUES (1328, 1, '{W}|{U}|{B}|{R}|{G}', 'control_artifacts_at_least', '3');

-- Gaea's Cradle (legendary): {T}: Add {G} for each creature you control.
-- Tolarian Academy (legendary): {T}: Add {U} for each artifact you control.
INSERT INTO card_mana_abilities (card_id, ability_index, produces, multiplier) VALUES
    (1528, 1, '{G}', 'creatures_you_control'),
    (1546, 1, '{U}', 'artifacts_you_control');

-- Mishra's Workshop: {T}: Add {C}{C}{C}. Spend this mana only to cast artifact spells.
INSERT INTO card_mana_abilities (card_id, ability_index, produces, spend_restriction)
    VALUES (1535, 1, '{C}{C}{C}', 'artifact_spells');

-- Delighted Halfling: {T}: Add {C}. / {T}: Add one mana of any color. Spend this mana only to
-- cast a legendary spell, and that spell can't be countered.
UPDATE cards SET produces = '{C}' WHERE id = 1254;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, spend_restriction)
    VALUES (1254, 1, '{W}|{U}|{B}|{R}|{G}', 'legendary_spells_uncounterable');

-- Gleemox: {T}: Add one mana of any color. / This card is banned. (No effect inside a game.)
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1320, 1, '{W}|{U}|{B}|{R}|{G}');

-- Lion's Eye Diamond: Discard your hand, Sacrifice this artifact: Add three mana of any one color.
-- Activate only as an instant. (Mana abilities here always need priority, which satisfies this.)
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, sacrifice_source, discard_hand, produces)
    VALUES (1321, 1, 0, 1, 1, '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}');

-- Chromatic Star: {1}, {T}, Sacrifice this artifact: Add one mana of any color. / When this artifact
-- is put into a graveyard from the battlefield, draw a card.
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, sacrifice_source, produces)
    VALUES (1335, 1, '{1}', 1, '{W}|{U}|{B}|{R}|{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1335, 1, 'put_into_graveyard_from_battlefield', 'draw', 1, 'you');


-- ---------------------------------------------------------------------------
-- Stage 2: target filters
-- ---------------------------------------------------------------------------

-- Strip Mine: {T}: Add {C}. / {T}, Sacrifice Strip Mine: Destroy target land.
UPDATE cards SET produces = '{C}' WHERE id = 1545;
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1545, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1545, 1, 'activated', 'destroy', 0, 'permanent', 1, 'land');

-- Wasteland: {T}: Add {C}. / {T}, Sacrifice Wasteland: Destroy target nonbasic land.
UPDATE cards SET produces = '{C}' WHERE id = 1550;
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1550, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1550, 1, 'activated', 'destroy', 0, 'permanent', 1, 'nonbasic land');

-- Cut Down: Destroy target creature with total power and toughness 5 or less.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1153, 1, 'cast', 'destroy', 0, 'creature', 'power+toughness<=5');

-- Exorcise: Exile target artifact, enchantment, or creature with power 4 or greater.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1049, 1, 'cast', 'exile', 0, 'permanent', 'artifact|enchantment|creature power>=4');

-- Stern Scolding: Counter target creature spell with power or toughness 2 or less.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1098, 1, 'cast', 'counter', 0, 'spell', 'creature power<=2|creature toughness<=2');

-- Unearth: Return target creature card with mana value 3 or less from your graveyard to the
-- battlefield. / Cycling {2}
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1175, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 'mv<=3');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1175, 1, '{2}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1175, 1, 'activated', 'draw', 1, 'you', 1);

-- Haywire Mite: When this creature dies, you gain 2 life. / {G}, Sacrifice this creature: Exile
-- target noncreature artifact or noncreature enchantment.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES (1256, 1, '{G}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1256, 1, 'dies', 'gain_life', 2, 'you', 1, NULL),
    (1256, 1, 'activated', 'exile', 0, 'permanent', 1, 'noncreature artifact|noncreature enchantment');

-- Auriok Salvagers: {1}{W}: Return target artifact card with mana value 1 or less from your
-- graveyard to your hand.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1031, 1, '{1}{W}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1031, 1, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 1, 'artifact mv<=1');

-- Firebolt: Firebolt deals 2 damage to any target. / Flashback {4}{R}
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1238, 1, 'cast', 'damage', 2, 'any');
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (1238, '{4}{R}', 1);


-- ---------------------------------------------------------------------------
-- Stage 2: library search
-- ---------------------------------------------------------------------------

-- Demonic Tutor: Search your library for a card, put that card into your hand, then shuffle.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1178, 1, 'cast', 'search_library', 0, 'you');

-- Vampiric Tutor / Imperial Seal: Search your library for a card, then shuffle and put that card
-- on top. You lose 2 life.
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination) VALUES
    (1158, 1, 'cast', 'search_library', 0, 'you', 'library_top'),
    (1158, 2, 'cast', 'lose_life', 2, 'you', NULL),
    (1170, 1, 'cast', 'search_library', 0, 'you', 'library_top'),
    (1170, 2, 'cast', 'lose_life', 2, 'you', NULL);

-- Entomb: Search your library for a card, put that card into your graveyard, then shuffle.
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination)
    VALUES (1155, 1, 'cast', 'search_library', 0, 'you', 'graveyard');

-- Enlightened Tutor: Search your library for an artifact or enchantment card, reveal it, then
-- shuffle and put that card on top.
-- Mystical Tutor: the same for an instant or sorcery card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination, search_filter) VALUES
    (1040, 1, 'cast', 'search_library', 0, 'you', 'library_top', 'artifact|enchantment'),
    (1095, 1, 'cast', 'search_library', 0, 'you', 'library_top', 'instant|sorcery');

-- Spellseeker: When this creature enters, you may search your library for an instant or sorcery
-- card with mana value 2 or less, reveal it, put it into your hand, then shuffle.
-- Trinket Mage: ... for an artifact card with mana value 1 or less ...
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_filter, optional) VALUES
    (1077, 1, 'enters', 'search_library', 0, 'you', 'instant mv<=2|sorcery mv<=2', 1),
    (1079, 1, 'enters', 'search_library', 0, 'you', 'artifact mv<=1', 1);

-- Environmental Scientist: When this creature enters, you may search your library for a basic
-- land card, reveal it, put it into your hand, then shuffle.
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_supertype,
                          optional)
    VALUES (1265, 1, 'enters', 'search_library', 0, 'you', 'Land', 'Basic', 1);

-- Lórien Revealed: Draw three cards. / Islandcycling {1} ({1}, Discard this card: Search your
-- library for an Island card, reveal it, put it into your hand, then shuffle.)
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1123, 1, 'cast', 'draw', 3, 'you');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1123, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_subtype)
    VALUES (1123, 1, 'activated', 'search_library', 0, 'you', 1, 'Island');


-- ---------------------------------------------------------------------------
-- Stage 2: library looks
-- ---------------------------------------------------------------------------

-- Surveil lands (Meticulous Archive, Undercity Sewers, Raucous Theater, Commercial District,
-- Lush Portico, Shadowy Backstreet, Thundering Falls, Underground Mortuary, Elegant Parlor,
-- Hedge Maze): This land enters tapped. When this land enters, surveil 1.
-- Their two basic land types give the mana ability.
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

-- Preordain: Scry 2, then draw a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1117, 1, 'cast', 'scry', 2, 'you'),
    (1117, 2, 'cast', 'draw', 1, 'you');

-- Ponder: Look at the top three cards of your library, then put them back in any order. You may
-- shuffle. / Draw a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_shuffle) VALUES
    (1116, 1, 'cast', 'look_arrange', 3, 'you', 1),
    (1116, 2, 'cast', 'draw', 1, 'you', NULL);

-- Stock Up: Look at the top five cards of your library. Put two of them into your hand and the rest
-- on the bottom of your library in any order.
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take)
    VALUES (1120, 1, 'cast', 'look_take', 5, 'you', 2);

-- Sensei's Divining Top: {1}: Look at the top three cards of your library, then put them back in any
-- order. / {T}: Draw a card, then put this artifact on top of its owner's library.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES
    (1343, 1, '{1}', 0),
    (1343, 2, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1343, 1, 'activated', 'look_arrange', 3, 'you', 1),
    (1343, 1, 'activated', 'draw', 1, 'you', 2),
    (1343, 2, 'activated', 'source_to_library_top', 0, 'none', 2);


-- ---------------------------------------------------------------------------
-- Stage 2: hands and discards
-- ---------------------------------------------------------------------------

-- Gitaxian Probe: Look at target player's hand. / Draw a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1115, 1, 'cast', 'look_hand', 0, 'player'),
    (1115, 2, 'cast', 'draw', 1, 'you');

-- Duress: Target opponent reveals their hand. You choose a noncreature, nonland card from it. That
-- player discards that card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter)
    VALUES (1169, 1, 'cast', 'discard_chosen', 1, 'target_opponent', 'noncreature nonland');

-- Inquisition of Kozilek: Target player reveals their hand. You choose a nonland card from it with
-- mana value 3 or less. That player discards that card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter)
    VALUES (1171, 1, 'cast', 'discard_chosen', 1, 'player', 'nonland mv<=3');

-- Thoughtseize: Target player reveals their hand. You choose a nonland card from it. That player
-- discards that card. You lose 2 life.
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter) VALUES
    (1174, 1, 'cast', 'discard_chosen', 1, 'player', 'nonland'),
    (1174, 2, 'cast', 'lose_life', 2, 'you', NULL);

-- Hymn to Tourach: Target player discards two cards at random.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1179, 1, 'cast', 'discard_random', 2, 'player');

-- Faithless Looting: Draw two cards, then discard two cards. / Flashback {2}{R}
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1237, 1, 'cast', 'draw', 2, 'you'),
    (1237, 2, 'cast', 'discard', 2, 'you');
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (1237, '{2}{R}', 1);

-- Wheel of Fortune: Each player discards their hand, then draws seven cards.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1242, 1, 'cast', 'discard_hand', 0, 'each_player'),
    (1242, 2, 'cast', 'draw', 7, 'each_player');

-- Traumatic Critique: Traumatic Critique deals X damage to any target. Draw two cards, then
-- discard a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x) VALUES
    (1413, 1, 'cast', 'damage', 0, 'any', 1),
    (1413, 2, 'cast', 'draw', 2, 'you', NULL),
    (1413, 3, 'cast', 'discard', 1, 'you', NULL);

-- Relic of Sauron: {T}: Add two mana in any combination of {U}, {B}, and/or {R}. / {3}, {T}: Draw
-- two cards, then discard a card.
INSERT INTO card_mana_abilities (card_id, ability_index, produces)
    VALUES (1442, 1, '{U}{U}|{U}{B}|{U}{R}|{B}{B}|{B}{R}|{R}{R}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source)
    VALUES (1442, 1, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1442, 1, 'activated', 'draw', 2, 'you', 1),
    (1442, 2, 'activated', 'discard', 1, 'you', 1);


-- ---------------------------------------------------------------------------
-- Stage 2: counterspell variants and bounce
-- ---------------------------------------------------------------------------

-- Spell Pierce: Counter target noncreature spell unless its controller pays {2}.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, unless_pays)
    VALUES (1097, 1, 'cast', 'counter', 0, 'spell', 'noncreature', '{2}');

-- Mana Leak: Counter target spell unless its controller pays {3}.
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1106, 1, 'cast', 'counter', 0, 'spell', '{3}');

-- Miscalculation: Counter target spell unless its controller pays {2}. / Cycling {2}
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1108, 1, 'cast', 'counter', 0, 'spell', '{2}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1108, 1, '{2}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1108, 1, 'activated', 'draw', 1, 'you', 1);

-- No More Lies: Counter target spell unless its controller pays {3}. If that spell is countered
-- this way, exile it instead of putting it into its owner's graveyard.
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays, spell_destination)
    VALUES (1375, 1, 'cast', 'counter', 0, 'spell', '{3}', 'exile');

-- Memory Lapse: Counter target spell. If that spell is countered this way, put it on top of its
-- owner's library instead of into that player's graveyard.
INSERT INTO card_effects (card_id, position, event, action, amount, target, spell_destination)
    VALUES (1107, 1, 'cast', 'counter', 0, 'spell', 'library_top');

-- Remand: Counter target spell. If that spell is countered this way, put it into its owner's
-- hand instead of into that player's graveyard. / Draw a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, spell_destination) VALUES
    (1109, 1, 'cast', 'counter', 0, 'spell', 'hand'),
    (1109, 2, 'cast', 'draw', 1, 'you', NULL);

-- Reprieve: Return target spell to its owner's hand. / Draw a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1044, 1, 'cast', 'return_to_hand', 0, 'spell'),
    (1044, 2, 'cast', 'draw', 1, 'you');

-- Aether Spellbomb: {U}, Sacrifice this artifact: Return target creature to its owner's hand.
-- / {1}, Sacrifice this artifact: Draw a card.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES
    (1128, 1, '{U}', 'source'),
    (1128, 2, '{1}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1128, 1, 'activated', 'return_to_hand', 0, 'creature', 1),
    (1128, 1, 'activated', 'draw', 1, 'you', 2);

-- Karakas: {T}: Add {W}. / {T}: Return target legendary creature to its owner's hand.
UPDATE cards SET produces = '{W}' WHERE id = 1531;
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (1531, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1531, 1, 'activated', 'return_to_hand', 0, 'creature', 1, 'legendary');

-- ---------------------------------------------------------------------------
-- Stage 2: sacrifice as a cost
-- ---------------------------------------------------------------------------

-- Tinker: As an additional cost to cast this spell, sacrifice an artifact. / Search your library
-- for an artifact card, put that card onto the battlefield, then shuffle.
INSERT INTO card_additional_costs (card_id, position, kind, filter) VALUES (1122, 1, 'sacrifice', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_destination)
    VALUES (1122, 1, 'cast', 'search_library', 0, 'you', 'Artifact', 'battlefield');

-- Natural Order: As an additional cost to cast this spell, sacrifice a green creature. / Search
-- your library for a green creature card, put it onto the battlefield, then shuffle.
INSERT INTO card_additional_costs (card_id, position, kind, filter) VALUES (1303, 1, 'sacrifice', 'creature green');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_filter, search_destination)
    VALUES (1303, 1, 'cast', 'search_library', 0, 'you', 'creature green', 'battlefield');

-- Goblin Bombardment: Sacrifice a creature: This enchantment deals 1 damage to any target.
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter)
    VALUES (1247, 1, 'permanent', 'creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1247, 1, 'activated', 'damage', 1, 'any', 1);

-- Zuran Orb: Sacrifice a land: You gain 2 life.
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter)
    VALUES (1333, 1, 'permanent', 'land');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1333, 1, 'activated', 'gain_life', 2, 'you', 1);

-- Recurring Nightmare: Sacrifice a creature, Return this enchantment to its owner's hand: Return
-- target creature card from your graveyard to the battlefield. Activate only as a sorcery.
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter, return_to_hand,
                                      sorcery_speed)
    VALUES (1190, 1, 'permanent', 'creature', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1190, 1, 'activated', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 1);

-- Orcish Lumberjack: {T}, Sacrifice a Forest: Add three mana in any combination of {R} and/or {G}.
INSERT INTO card_mana_abilities (card_id, ability_index, sacrifice_filter, produces)
    VALUES (1193, 1, 'Forest', '{R}{R}{R}|{R}{R}{G}|{R}{G}{G}|{G}{G}{G}');

-- ---------------------------------------------------------------------------
-- Stage 2: choices while resolving (put from hand, untap, life by mana value)
-- ---------------------------------------------------------------------------

-- Show and Tell: Each player may put an artifact, creature, enchantment, or land card from
-- their hand onto the battlefield.
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter)
    VALUES (1119, 1, 'cast', 'put_from_hand', 1, 'each_player', 'artifact|creature|enchantment|land');

-- Frantic Search: Draw two cards, then discard two cards. Untap up to three lands.
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter) VALUES
    (1111, 1, 'cast', 'draw', 2, 'you', NULL),
    (1111, 2, 'cast', 'discard', 2, 'you', NULL),
    (1111, 3, 'cast', 'untap_chosen', 3, 'you', 'land');

-- Reanimate: Put target creature card from a graveyard onto the battlefield under your
-- control. You lose life equal to that card's mana value.
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from) VALUES
    (1173, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'graveyard_creature', NULL),
    (1173, 2, 'cast', 'lose_life', 0, 'you', 'target_mana_value');

-- ---------------------------------------------------------------------------
-- Stage 2: follow-ups and delayed triggers
-- ---------------------------------------------------------------------------

-- Sneak Attack: {R}: You may put a creature card from your hand onto the battlefield. That
-- creature gains haste. Sacrifice the creature at the beginning of the next end step.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1250, 1, '{R}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter,
                          then_gains, then_delayed) VALUES
    (1250, 1, 'activated', 'put_from_hand', 1, 'you', 1, 'creature', 'haste', 1),
    (1250, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL);

-- Shallow Grave: Return the top creature card of your graveyard to the battlefield. That
-- creature gains haste until end of turn. Exile it at the beginning of the next end step.
INSERT INTO card_effects (card_id, position, event, action, amount, target, then_gains, then_until_end_of_turn,
                          then_delayed) VALUES
    (1162, 1, 'cast', 'return_top_graveyard_creature', 0, 'you', 'haste', 1, 1),
    (1162, 1, 'delayed', 'exile_it', 0, 'none', NULL, NULL, NULL);

-- Flickerwisp: When this creature enters, exile another target permanent. Return that card to
-- the battlefield under its owner's control at the beginning of the next end step.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, then_delayed) VALUES
    (1025, 1, 'enters', 'exile', 0, 'permanent', 'another', 1),
    (1025, 1, 'delayed', 'return_it', 0, 'none', NULL, NULL);

-- Stage 3 part 1: keywords. Flash, reach, defender, menace, lifelink, indestructible, hexproof
-- and shroud come from card_keywords; these rows add each card's other abilities.

-- Cathar Commando: Flash / {1}, Sacrifice this creature: Destroy target artifact or enchantment.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1009, 1, '{1}', 0, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1009, 1, 'activated', 'destroy', 0, 'permanent', 1, 'artifact|enchantment');

-- Faerie Mastermind: Flash / Flying / Whenever an opponent draws their second card each turn,
-- you draw a card. / {3}{U}: Each player draws a card.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1062, 1, 'draws', 'any', 'opponent', 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source)
    VALUES (1062, 1, '{3}{U}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1062, 1, 'triggered', 'draw', 1, 'you', 1),
    (1062, 1, 'activated', 'draw', 1, 'each_player', 1);

-- Snapcaster Mage: Flash / When this creature enters, target instant or sorcery card in your
-- graveyard gains flashback until end of turn. The flashback cost is equal to its mana cost.
-- (Flashback: cast it from the graveyard for that cost, then exile it.)
INSERT INTO card_effects (card_id, position, event, action, target, target_filter,
                          cast_permission_cost, cast_permission_exile)
    VALUES (1065, 1, 'enters', 'grant_temporary_cast', 'own_graveyard_card', 'instant|sorcery', NULL, 1);

-- Griselbrand: Flying, lifelink / Pay 7 life: Draw seven cards.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, life)
    VALUES (1151, 1, '', 0, 7);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1151, 1, 'activated', 'draw', 7, 'you', 1);

-- Sylvan Caryatid: Defender, hexproof / {T}: Add one mana of any color.
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1273, 1, '{W}|{U}|{B}|{R}|{G}');

-- Giver of Runes: {T}: Another target creature you control gains protection from colorless or
-- from the color of your choice until end of turn.
-- Mother of Runes: {T}: Target creature you control gains protection from the color of your
-- choice until end of turn.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source)
    VALUES (1003, 1, '', 1), (1005, 1, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument) VALUES
    (1003, 1, 'activated', 'apply_continuous', 0, 'creature', 1, 'another you_control',
     'grant_protection', 'chosen_color_or_colorless'),
    (1005, 1, 'activated', 'apply_continuous', 0, 'creature', 1, 'you_control', 'grant_protection', 'chosen_color');

-- Stage 3 part 2: counters.

-- Luminarch Aspirant: At the beginning of combat on your turn, put a +1/+1 counter on target
-- creature you control.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1013, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, counter_kind)
    VALUES (1013, 1, 'triggered', 'put_counters', 1, 'creature', 1, 'you_control', '+1/+1');

-- Super Shredder: Menace / Whenever another permanent leaves the battlefield, put a +1/+1
-- counter on Super Shredder.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1142, 1, 'leaves_battlefield', 'another');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (1142, 1, 'triggered', 'put_counters', 1, 'self', 1, '+1/+1');

-- Bristly Bill, Spine Sower: Landfall — Whenever a land you control enters, put a +1/+1 counter
-- on target creature. / {3}{G}{G}: Double the number of +1/+1 counters on each creature you control.
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1263, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1263, 1, '{3}{G}{G}', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, counter_kind)
    VALUES (1263, 1, 'triggered', 'put_counters', 1, 'creature', 1, NULL, '+1/+1'),
           (1263, 1, 'activated', 'double_counters', 0, 'each_creature', 1, 'you_control', '+1/+1');

-- Stage 3 part 3: tokens. Token definitions use IDs from 3001; they aren't cube cards.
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

-- Thraben Inspector: When this creature enters, investigate.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1007, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1007, 1, 'triggered', 'create_token', 1, 'you', 1, 3001);

-- Monastery Mentor: Prowess / Whenever you cast a noncreature spell, create a 1/1 white Monk
-- creature token with prowess.
-- Third Path Iconoclast: Whenever you cast a noncreature spell, create a 1/1 colorless Soldier
-- artifact creature token.
-- Ravenous Robots: Whenever you cast an artifact spell, create a 1/1 colorless Robot artifact
-- creature token. / {R}, {T}: Creature tokens you control gain haste until end of turn.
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

-- Retrofitter Foundry: {3}: Untap this artifact. / {2}, {T}: Create a 1/1 colorless Servo artifact
-- creature token. / {1}, {T}, Sacrifice a Servo: Create a 1/1 colorless Thopter artifact creature
-- token with flying. / {T}, Sacrifice a Thopter: Create a 4/4 colorless Construct artifact creature token.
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

-- Legion Extruder: When this artifact enters, it deals 2 damage to any target. / {2}, {T},
-- Sacrifice another artifact: Create a 3/3 colorless Golem artifact creature token.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1246, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter)
    VALUES (1246, 1, '{2}', 1, 'another', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1246, 1, 'triggered', 'damage', 2, 'any', 1, NULL),
    (1246, 1, 'activated', 'create_token', 1, 'you', 1, 3007);

-- Thopter Foundry: {1}, Sacrifice a nontoken artifact: Create a 1/1 blue Thopter artifact creature
-- token with flying. You gain 1 life.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice, sacrifice_filter)
    VALUES (1439, 1, '{1}', 'permanent', 'artifact nontoken');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1439, 1, 'activated', 'create_token', 1, 'you', 1, 3008),
    (1439, 2, 'activated', 'gain_life', 1, 'you', 1, NULL);

-- Lingering Souls: Create two 1/1 white Spirit creature tokens with flying. / Flashback {1}{B}
INSERT INTO card_effects (card_id, position, event, action, amount, target, token_card_id)
    VALUES (1409, 1, 'cast', 'create_token', 2, 'you', 3009);
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (1409, '{1}{B}', 1);

-- Titania, Protector of Argoth: When Titania enters, return target land card from your graveyard
-- to the battlefield. / Whenever a land you control is put into a graveyard from the battlefield,
-- create a 5/3 green Elemental creature token.
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone) VALUES
    (1292, 1, 'enters', 'self', NULL, NULL),
    (1292, 2, 'put_into_graveyard', 'any', 'land you_control', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, token_card_id) VALUES
    (1292, 1, 'triggered', 'return_graveyard_to_battlefield', 0, 'own_graveyard_permanent', 1, 'land', NULL),
    (1292, 1, 'triggered', 'create_token', 1, 'you', 2, NULL, 3010);

-- Generous Ent: Reach / When this creature enters, create a Food token. / Forestcycling {1}
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1293, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1293, 1, 'triggered', 'create_token', 1, 'you', 1, 3011);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1293, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_type,
                          search_subtype, search_destination)
    VALUES (1293, 1, 'activated', 'search_library', 0, 'you', 1, 'Land', 'Forest', 'hand');

-- Stage 3 part 4: Treasure, counter costs and stun, attacking tokens and battle cry, "up to" targets.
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

-- Generous Plunderer: Menace / At the beginning of your upkeep, you may create a Treasure token.
-- When you do, target opponent creates a tapped Treasure token. / Whenever this creature attacks,
-- it deals damage to defending player equal to the number of artifacts they control.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1199, 1, 'step_begins', 'any', 'you', 'upkeep'),
    (1199, 2, 'attacks', 'self', 'any', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          optional, condition, token_tapped, amount_from) VALUES
    (1199, 1, 'triggered', 'create_token', 1, 'you', 1, 3013, 1, NULL, NULL, NULL),
    (1199, 2, 'triggered', 'reflexive_trigger', 1, 'none', 1, NULL, NULL, 'if_you_did', NULL, NULL),
    (1199, 1, 'reflexive', 'create_token', 1, 'target_opponent', 1, 3013, NULL, NULL, 1, NULL),
    (1199, 1, 'triggered', 'damage', 0, 'opponent', 2, NULL, NULL, NULL, NULL, 'recipient_artifacts');

-- Glen Elendra Guardian: Flash / Flying / This creature enters with a -1/-1 counter on it. /
-- {1}{U}, Remove a counter from this creature: Counter target noncreature spell. Its controller
-- draws a card.
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1074, '-1/-1', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, remove_counter_kind, remove_counter_count)
    VALUES (1074, 1, '{1}{U}', 'any', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1074, 1, 'activated', 'counter', 0, 'spell', 1, 'noncreature'),
    (1074, 2, 'activated', 'draw', 1, 'target_controller', 1, NULL);

-- Cryogen Relic: When this artifact enters or leaves the battlefield, draw a card. / {1}{U},
-- Sacrifice this artifact: Put a stun counter on up to one target tapped creature.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1130, 1, 'enters', 'self'), (1130, 2, 'leaves_battlefield', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES (1130, 1, '{1}{U}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, target_optional) VALUES
    (1130, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL),
    (1130, 1, 'triggered', 'draw', 1, 'you', 2, NULL, NULL, NULL),
    (1130, 1, 'activated', 'put_counters', 1, 'creature', 1, 'tapped', 'stun', 1);

-- Wishclaw Talisman: This artifact enters with three wish counters on it. / {1}, {T}, Remove a
-- wish counter from this artifact: Search your library for a card, put it into your hand, then
-- shuffle. An opponent gains control of this artifact. Activate only during your turn.
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1186, 'wish', 3);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, condition,
                                      remove_counter_kind, remove_counter_count)
    VALUES (1186, 1, '{1}', 1, 'your_turn', 'wish', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1186, 1, 'activated', 'search_library', 0, 'you', 1),
    (1186, 2, 'activated', 'source_to_opponent', 0, 'none', 1);

-- Staff of the Storyteller: When this artifact enters, create a 1/1 white Spirit creature token
-- with flying. / Whenever you create one or more creature tokens, put a story counter on this
-- artifact. / {W}, {T}, Remove a story counter from this artifact: Draw a card.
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

-- Hero of Bladehold: Battle cry / Whenever this creature attacks, create two 1/1 white Soldier
-- creature tokens that are tapped and attacking.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1032, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          token_tapped, token_attacking)
    VALUES (1032, 1, 'triggered', 'create_token', 2, 'you', 1, 3014, 1, 1);

-- Sanguine Evangelist: Battle cry / When this creature enters or dies, create a 1/1 black Bat
-- creature token with flying.
INSERT INTO card_triggers (card_id, ability_index, event, subject, from_zone) VALUES
    (1029, 1, 'enters', 'self', NULL), (1029, 2, 'put_into_graveyard', 'self', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1029, 1, 'triggered', 'create_token', 1, 'you', 1, 3015),
    (1029, 1, 'triggered', 'create_token', 1, 'you', 2, 3015);

-- Agent Bishop, Man in Black: At the beginning of combat on your turn, put a +1/+1 counter on
-- each of up to two target creatures.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1020, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          target_optional, target_group) VALUES
    (1020, 1, 'triggered', 'put_counters', 1, 'creature', 1, '+1/+1', 1, 1),
    (1020, 2, 'triggered', 'put_counters', 1, 'creature', 1, '+1/+1', 1, 1);

-- Stage 3 part 5: combat damage triggers, discard and graveyard-exile costs, amounts from objects.
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3016, 'Blood', '{1}, {T}, Discard a card, Sacrifice this artifact: Draw a card.', NULL, NULL);
INSERT INTO card_types (card_id, type) VALUES (3016, 'Artifact');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3016, 'Blood');
INSERT INTO token_cards (card_id, colors) VALUES (3016, '');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, discard_cost)
    VALUES (3016, 1, '{1}', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (3016, 1, 'activated', 'draw', 1, 'you', 1);

-- Swords to Plowshares: Exile target creature. Its controller gains life equal to its power.
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (1042, 1, 'cast', 'exile', 0, 'creature', 1, NULL),
    (1042, 2, 'cast', 'gain_life', 0, 'target_controller', 1, 'target_power');

-- Dark Confidant: At the beginning of your upkeep, reveal the top card of your library and put
-- that card into your hand. You lose life equal to its mana value.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1137, 1, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (1137, 1, 'triggered', 'top_to_hand', 1, 'you', 1, NULL),
    (1137, 2, 'triggered', 'lose_life', 0, 'you', 1, 'moved_mana_value');

-- Ivora, Insatiable Heir: Trample / When Ivora enters and whenever it deals combat damage to a
-- player, create a Blood token. / Whenever you discard a card, put a +1/+1 counter on Ivora.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1203, 1, 'enters', 'self', 'any'),
    (1203, 2, 'deals_combat_damage', 'self', 'any'),
    (1203, 3, 'discards', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          counter_kind) VALUES
    (1203, 1, 'triggered', 'create_token', 1, 'you', 1, 3016, NULL),
    (1203, 1, 'triggered', 'create_token', 1, 'you', 2, 3016, NULL),
    (1203, 1, 'triggered', 'put_counters', 1, 'self', 3, NULL, '+1/+1');

-- Psychic Frog: Whenever this creature deals combat damage to a player or planeswalker, draw a
-- card. / Discard a card: Put a +1/+1 counter on this creature. / Exile three cards from your
-- graveyard: This creature gains flying until end of turn.
INSERT INTO card_triggers (card_id, ability_index, event, subject, or_planeswalker)
    VALUES (1383, 1, 'deals_combat_damage', 'self', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, discard_cost, exile_graveyard_cost)
    VALUES (1383, 1, '', 1, 0), (1383, 2, '', 0, 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          continuous_operation, continuous_argument) VALUES
    (1383, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL),
    (1383, 1, 'activated', 'put_counters', 1, 'self', 1, '+1/+1', NULL, NULL),
    (1383, 1, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'grant_keyword', 'flying');

-- Stage 3 part 6: exalted, "that creature", basic-land entry, into library, and cards the engine
-- already supported.

-- Selfless Spirit: Flying / Sacrifice this creature: Creatures you control gain indestructible
-- until end of turn.
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice) VALUES (1015, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument)
    VALUES (1015, 1, 'activated', 'apply_continuous', 0, 'each_creature', 1, 'you_control',
            'grant_keyword', 'indestructible');

-- Loran of the Third Path: Vigilance / When Loran enters, destroy up to one target artifact or
-- enchantment. / {T}: You and target opponent each draw a card.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1026, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (1026, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional) VALUES
    (1026, 1, 'triggered', 'destroy', 0, 'permanent', 1, 'artifact|enchantment', 1),
    (1026, 1, 'activated', 'draw', 1, 'you', 1, NULL, NULL),
    (1026, 2, 'activated', 'draw', 1, 'target_opponent', 1, NULL, NULL);

-- Oust: Put target creature into its owner's library second from the top. Its controller gains 3
-- life.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1046, 1, 'cast', 'into_library', 2, 'creature'),
    (1046, 2, 'cast', 'gain_life', 3, 'target_controller');

-- Sheoldred, the Apocalypse: Deathtouch / Whenever you draw a card, you gain 2 life. / Whenever an
-- opponent draws a card, they lose 2 life.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1146, 1, 'draws', 'any', 'you'),
    (1146, 2, 'draws', 'any', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1146, 1, 'triggered', 'gain_life', 2, 'you', 1),
    (1146, 1, 'triggered', 'lose_life', 2, 'opponent', 2);

-- Ignoble Hierarch and Noble Hierarch: Exalted / {T}: Add one of three colors.
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES
    (1258, 1, '{B}|{R}|{G}'),
    (1260, 1, '{G}|{W}|{U}');

-- Sylvan Safekeeper: Sacrifice a land: Target creature you control gains shroud until end of turn.
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter)
    VALUES (1261, 1, 'permanent', 'land');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument)
    VALUES (1261, 1, 'activated', 'apply_continuous', 0, 'creature', 1, 'you_control', 'grant_keyword', 'shroud');

-- Lotus Cobra: Landfall — Whenever a land you control enters, add one mana of any color.
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1268, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mana)
    VALUES (1268, 1, 'triggered', 'add_mana', 0, 'you', 1, '{W}|{U}|{B}|{R}|{G}');

-- Eternal Witness: When this creature enters, you may return target card from your graveyard to
-- your hand.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1277, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional)
    VALUES (1277, 1, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 1, 1);

-- Abandoned Air Temple: This land enters tapped unless you control a basic land. / {T}: Add {W}. /
-- {3}{W}, {T}: Put a +1/+1 counter on each creature you control.
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1519, 1, 'enter_tapped_unless_control_basic');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1519, 1, '{W}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1519, 1, '{3}{W}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind)
    VALUES (1519, 1, 'activated', 'put_counters', 1, 'each_creature', 1, 'you_control', '+1/+1');

-- Portable Hole: When this artifact enters, exile target nonland permanent an opponent controls with
-- mana value 2 or less until this artifact leaves the battlefield.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1053, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, link)
    VALUES (1053, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland opponent_controls mv<=2', 'until_source_leaves');

-- Deep-Cavern Bat: Flying, lifelink. When this creature enters, look at target opponent's hand. You
-- may exile a nonland card from it until this creature leaves the battlefield.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1139, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, look_filter,
                          link) VALUES
    (1139, 1, 'triggered', 'look_hand', 0, 'target_opponent', 1, NULL, NULL, NULL),
    (1139, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 1, 1, 'nonland', 'until_source_leaves');

-- Mishra's Bauble: {T}, Sacrifice this artifact: Look at the top card of target player's library.
-- Draw a card at the beginning of the next turn's upkeep.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1324, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, delay_step) VALUES
    (1324, 1, 'activated', 'look_library_top', 0, 'player', 1, NULL),
    (1324, 2, 'activated', 'schedule', 0, 'none', 1, 'upkeep'),
    (1324, 1, 'delayed', 'draw', 1, 'you', 1, NULL);

-- Urza's Bauble: {T}, Sacrifice this artifact: Look at a card at random in target player's hand.
-- You draw a card at the beginning of the next turn's upkeep.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1332, 1, '{0}', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, delay_step) VALUES
    (1332, 1, 'activated', 'look_random_hand', 0, 'player', 1, NULL),
    (1332, 2, 'activated', 'schedule', 0, 'none', 1, 'upkeep'),
    (1332, 1, 'delayed', 'draw', 1, 'you', 1, NULL);

-- Tidehollow Sculler: When this creature enters, target opponent reveals their hand and you choose a
-- nonland card from it. Exile that card. When this creature leaves the battlefield, return the
-- exiled card to its owner's hand.
INSERT INTO card_triggers (card_id, ability_index, event, subject)
    VALUES (1407, 1, 'enters', 'self'), (1407, 2, 'leaves_battlefield', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_filter, link) VALUES
    (1407, 1, 'triggered', 'exile_chosen', 1, 'target_opponent', 1, 'nonland', 'exiled_with_source'),
    (1407, 1, 'triggered', 'return_linked', 0, 'none', 2, NULL, NULL);

-- Stage 4 part 2: variable amounts.
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3017, 'Rabbit', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3017, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3017, 'Rabbit');
INSERT INTO token_cards (card_id, colors) VALUES (3017, 'W');

-- Unexpectedly Absent: Put target nonland permanent into its owner's library just beneath the top
-- X cards of that library.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_x)
    VALUES (1045, 1, 'cast', 'into_library', 0, 'permanent', 'nonland', 1);

-- Green Sun's Zenith: Search your library for a green creature card with mana value X or less, put it
-- onto the battlefield, then shuffle. Shuffle Green Sun's Zenith into its owner's library.
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_filter,
                          search_destination) VALUES
    (1300, 1, 'cast', 'search_library', 0, 'you', 'Creature', 'green mv<=x', 'battlefield'),
    (1300, 2, 'cast', 'shuffle_self_into_library', 0, 'none', NULL, NULL, NULL);

-- Walking Ballista: This creature enters with X +1/+1 counters on it. {4}: Put a +1/+1 counter on this
-- creature. Remove a +1/+1 counter from this creature: It deals 1 damage to any target.
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (1307, '+1/+1', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1307, 1, '{4}', 0);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, remove_counter_kind,
                                      remove_counter_count) VALUES (1307, 2, '', 0, '+1/+1', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (1307, 1, 'activated', 'put_counters', 1, 'self', 1, '+1/+1'),
    (1307, 1, 'activated', 'damage', 1, 'any', 2, NULL);

-- Jacked Rabbit: Ravenous. Whenever this creature attacks, create a number of 1/1 white Rabbit
-- creature tokens equal to this creature's power.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1011, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, token_card_id)
    VALUES (1011, 1, 'triggered', 'create_token', 0, 'you', 1, 'source_power', 3017);

-- Ouroboroid: At the beginning of combat on your turn, put X +1/+1 counters on each creature you
-- control, where X is this creature's power.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1288, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          amount_from, counter_kind)
    VALUES (1288, 1, 'triggered', 'put_counters', 0, 'each_creature', 1, 'you_control', 'source_power', '+1/+1');

-- Bloodtithe Harvester: When this creature enters, create a Blood token. {T}, Sacrifice this
-- creature: Target creature gets -X/-X until end of turn, where X is twice the number of Blood
-- tokens you control. Activate only as a sorcery.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1388, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sorcery_speed)
    VALUES (1388, 1, '', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          amount_from, count_filter, amount_multiplier) VALUES
    (1388, 1, 'triggered', 'create_token', 1, 'you', 1, 3016, NULL, NULL, NULL),
    (1388, 1, 'activated', 'adjust_stats', 0, 'creature', 1, NULL, 'count', 'token Blood', -2);

-- Toxic Deluge: As an additional cost to cast this spell, pay X life. All creatures get -X/-X until
-- end of turn.
INSERT INTO card_additional_costs (card_id, position, kind) VALUES (1183, 1, 'x_life');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, amount_multiplier)
    VALUES (1183, 1, 'cast', 'adjust_stats', 0, 'each_creature', 1, -1);

-- Vicious Rivalry: As an additional cost to cast this spell, pay X life. Destroy all artifacts and
-- creatures with mana value X or less.
INSERT INTO card_additional_costs (card_id, position, kind) VALUES (1424, 1, 'x_life');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1424, 1, 'cast', 'destroy', 0, 'each_permanent', 'artifact mv<=x|creature mv<=x');

-- Stage 4 part 3: mass effects, wheels and turns.
-- Upheaval: Return all permanents to their owners' hands.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1127, 1, 'cast', 'return_to_hand', 0, 'each_permanent');

-- Timetwister: Each player shuffles their hand and graveyard into their library, then draws seven
-- cards.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1121, 1, 'cast', 'shuffle_hand_graveyard', 0, 'each_player'),
    (1121, 2, 'cast', 'draw', 7, 'each_player');

-- Time Spiral: Exile Time Spiral. Each player shuffles their hand and graveyard into their library,
-- then draws seven cards. You untap up to six lands.
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter) VALUES
    (1126, 1, 'cast', 'exile_self', 0, 'none', NULL),
    (1126, 2, 'cast', 'shuffle_hand_graveyard', 0, 'each_player', NULL),
    (1126, 3, 'cast', 'draw', 7, 'each_player', NULL),
    (1126, 4, 'cast', 'untap_chosen', 6, 'you', 'land');

-- Memory Jar: {T}, Sacrifice this artifact: Each player exiles all cards from their hand face down
-- and draws seven cards. At the beginning of the next end step, each player discards their hand and
-- returns to their hand each card they exiled this way.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1370, 1, '', 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link) VALUES
    (1370, 1, 'activated', 'exile_hand', 0, 'each_player', 1, 'exiled_with_source'),
    (1370, 2, 'activated', 'draw', 7, 'each_player', 1, NULL),
    (1370, 3, 'activated', 'schedule', 0, 'none', 1, NULL),
    (1370, 1, 'delayed', 'discard_hand', 0, 'each_player', 1, NULL),
    (1370, 2, 'delayed', 'return_linked', 0, 'none', 1, NULL);

-- Mana Drain: Counter target spell. At the beginning of your next main phase, add an amount of {C}
-- equal to that spell's mana value.
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from, delay_step, amount_x, mana)
VALUES
    (1105, 1, 'cast', 'counter', 0, 'spell', NULL, NULL, NULL, NULL),
    (1105, 2, 'cast', 'schedule', 0, 'none', 'target_mana_value', 'your_next_main', NULL, NULL),
    (1105, 1, 'delayed', 'add_mana', 0, 'you', NULL, NULL, 1, '{C}');

-- Time Walk: Take an extra turn after this one.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1118, 1, 'cast', 'extra_turn', 0, 'you');

-- Time Warp: Target player takes an extra turn after this one.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1124, 1, 'cast', 'extra_turn', 0, 'player');

-- Stage 4 part 4: sacrifice triggers.
-- Tireless Tracker: Landfall — Whenever a land you control enters, investigate. Whenever you
-- sacrifice a Clue, put a +1/+1 counter on this creature.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1282, 1, 'enters', 'any', 'any', 'land you_control'),
    (1282, 2, 'sacrificed', 'any', 'you', 'Clue');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          counter_kind) VALUES
    (1282, 1, 'triggered', 'create_token', 1, 'you', 1, 3001, NULL),
    (1282, 1, 'triggered', 'put_counters', 1, 'self', 2, NULL, '+1/+1');

-- Baloth Prime: This creature enters tapped with six stun counters on it. Whenever you sacrifice a
-- land, create a tapped 4/4 green Beast creature token and untap this creature. {4}, Sacrifice a
-- land: You gain 2 life.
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

-- Stage 4 part 5: Stage 3 stragglers.
-- Parallax Wave: Fading 5 (This enchantment enters with five fade counters on it. At the beginning
-- of your upkeep, remove a fade counter from it. If you can't, sacrifice it.) Remove a fade counter
-- from this enchantment: Exile target creature. When this enchantment leaves the battlefield, each
-- player returns to the battlefield all cards they own exiled with it.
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

-- Flitterwing Nuisance: Flying. This creature enters with a -1/-1 counter on it. {2}{U}, Remove a
-- counter from this creature: Whenever a creature you control deals combat damage to a player or
-- planeswalker this turn, draw a card.
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1061, '-1/-1', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, remove_counter_kind, remove_counter_count)
    VALUES (1061, 1, '{2}{U}', 'any', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, granted, or_planeswalker)
    VALUES (1061, 1, 'deals_combat_damage', 'any', 'creature you_control', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1061, 1, 'activated', 'grant_trigger', 1, 'none', 1),
    (1061, 1, 'triggered', 'draw', 1, 'you', 1);

-- Stage 5 part 1: static abilities (docs/static-abilities-design.md).
-- Thalia, Guardian of Thraben: First strike. Noncreature spells cost {1} more to cast.
INSERT INTO card_static_abilities (card_id, position, effect, amount, spell_filter, player)
    VALUES (1017, 1, 'cost_increase', 1, 'noncreature', 'each');

-- Dragon's Rage Channeler: Whenever you cast a noncreature spell, surveil 1. Delirium — As long as
-- there are four or more card types among cards in your graveyard, this creature gets +2/+2, has
-- flying, and attacks each combat if able.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1191, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1191, 1, 'triggered', 'surveil', 1, 'you', 1);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition) VALUES
    (1191, 1, 'adjust_stats', 'self', 'adjust_stats', NULL, 2, 2, 'delirium'),
    (1191, 2, 'grant_keyword', 'self', 'grant_keyword', 'flying', NULL, NULL, 'delirium'),
    (1191, 3, 'attacks_each_combat', 'self', NULL, NULL, NULL, NULL, 'delirium');

-- Goblin Rabblemaster: Other Goblin creatures you control attack each combat if able. At the
-- beginning of combat on your turn, create a 1/1 red Goblin creature token with haste. Whenever
-- this creature attacks, it gets +1/+0 until end of turn for each other attacking Goblin.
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

-- Fastbond: You may play any number of lands on each of your turns. Whenever you play a land, if it
-- wasn't the first land you played this turn, this enchantment deals 1 damage to you.
INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (1305, 1, 'extra_land_plays', -1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, min_nth_this_turn)
    VALUES (1305, 1, 'plays_land', 'any', 'you', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1305, 1, 'triggered', 'damage', 1, 'you', 1);

-- Stage 5 part 2: alternative costs, evoke, kicker and flashback.
-- Force of Will: You may pay 1 life and exile a blue card from your hand rather than pay this
-- spell's mana cost. Counter target spell.
INSERT INTO card_cost_options (card_id, position, kind, life, exile_from_hand, exile_filter)
    VALUES (1112, 1, 'alternative', 1, 1, 'blue');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1112, 1, 'cast', 'counter', 0, 'spell');

-- Force of Negation: If it's not your turn, you may exile a blue card from your hand rather than
-- pay this spell's mana cost. Counter target noncreature spell. If that spell is countered this
-- way, exile it instead of putting it into its owner's graveyard.
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter, condition)
    VALUES (1110, 1, 'alternative', 1, 'blue', 'not_your_turn');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, spell_destination)
    VALUES (1110, 1, 'cast', 'counter', 0, 'spell', 'noncreature', 'exile');

-- Daze: You may return an Island you control to its owner's hand rather than pay this spell's
-- mana cost. Counter target spell unless its controller pays {1}.
INSERT INTO card_cost_options (card_id, position, kind, return_to_hand, return_filter)
    VALUES (1102, 1, 'alternative', 1, 'Island');
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1102, 1, 'cast', 'counter', 0, 'spell', '{1}');

-- Snuff Out: If you control a Swamp, you may pay 4 life rather than pay this spell's mana cost.
-- Destroy target nonblack creature. It can't be regenerated. (Nothing in the engine regenerates.)
INSERT INTO card_cost_options (card_id, position, kind, life, condition, condition_filter)
    VALUES (1167, 1, 'alternative', 4, 'control', 'Swamp');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1167, 1, 'cast', 'destroy', 0, 'creature', 'nonblack');

-- Burst Lightning: Kicker {4}. Burst Lightning deals 2 damage to any target. If this spell was
-- kicked, it deals 4 damage instead.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1226, 1, 'kicker', '{4}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_kicked)
    VALUES (1226, 1, 'cast', 'damage', 2, 'any', 4);

-- Solitude: Flash. Lifelink. When this creature enters, exile up to one other target creature.
-- That creature's controller gains life equal to its power. Evoke—Exile a white card from your hand.
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1035, 1, 'evoke', 1, 'white');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional,
                          amount_from) VALUES
    (1035, 1, 'enters', 'exile', 0, 'creature', 'another creature', 1, NULL),
    (1035, 2, 'enters', 'gain_life', 0, 'target_controller', NULL, NULL, 'target_power');

-- Grief: Menace. When this creature enters, target opponent reveals their hand. You choose a
-- nonland card from it. That player discards that card. Evoke—Exile a black card from your hand.
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1145, 1, 'evoke', 1, 'black');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter)
    VALUES (1145, 1, 'enters', 'discard_chosen', 1, 'target_opponent', 'nonland');

-- Endurance: Flash. Reach. When this creature enters, up to one target player puts all the cards
-- from their graveyard on the bottom of their library in a random order. Evoke—Exile a green card
-- from your hand.
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1276, 1, 'evoke', 1, 'green');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_optional)
    VALUES (1276, 1, 'enters', 'graveyard_to_bottom', 0, 'player', 1);

-- Echo of Eons: Each player shuffles their hand and graveyard into their library, then draws seven
-- cards. Flashback {2}{U}.
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack) VALUES (1125, '{2}{U}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1125, 1, 'cast', 'shuffle_hand_graveyard', 0, 'each_player'),
    (1125, 2, 'cast', 'draw', 7, 'each_player');


-- Stage 5 part 3: modal spells.
-- Mystic Confluence: Choose three. You may choose the same mode more than once. • Counter target
-- spell unless its controller pays {3}. • Return target creature to its owner's hand. • Draw a card.
INSERT INTO card_modes (card_id, choose_min, choose_max, repeatable) VALUES (1113, 3, 3, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays, mode) VALUES
    (1113, 1, 'cast', 'counter', 0, 'spell', '{3}', 1),
    (1113, 2, 'cast', 'return_to_hand', 0, 'creature', NULL, 2),
    (1113, 3, 'cast', 'draw', 1, 'you', NULL, 3);

-- Fiery Confluence: Choose three. You may choose the same mode more than once. • 1 damage to each
-- creature. • 2 damage to each opponent. • Destroy target artifact.
INSERT INTO card_modes (card_id, choose_min, choose_max, repeatable) VALUES (1243, 3, 3, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1243, 1, 'cast', 'damage', 1, 'each_creature', NULL, 1),
    (1243, 2, 'cast', 'damage', 2, 'each_opponent', NULL, 2),
    (1243, 3, 'cast', 'destroy', 0, 'permanent', 'artifact', 3);

-- Kolaghan's Command: Choose two — • Return target creature card from your graveyard to your hand.
-- • Target player discards a card. • Destroy target artifact. • 2 damage to any target.
INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1392, 2, 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1392, 1, 'cast', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 'creature', 1),
    (1392, 2, 'cast', 'discard', 1, 'player', NULL, 2),
    (1392, 3, 'cast', 'destroy', 0, 'permanent', 'artifact', 3),
    (1392, 4, 'cast', 'damage', 2, 'any', NULL, 4);

-- Abrade: Choose one — • 3 damage to target creature. • Destroy target artifact.
INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1231, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1231, 1, 'cast', 'damage', 3, 'creature', NULL, 1),
    (1231, 2, 'cast', 'destroy', 0, 'permanent', 'artifact', 2);

-- Pyroblast: Choose one — • Counter target spell if it's blue. • Destroy target permanent if it's blue.
INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1229, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, mode, condition, condition_filter) VALUES
    (1229, 1, 'cast', 'counter', 0, 'spell', 1, 'target_matches', 'blue'),
    (1229, 2, 'cast', 'destroy', 0, 'permanent', 2, 'target_matches', 'blue');

-- Collective Brutality: Escalate—Discard a card. Choose one or more — • Target opponent reveals
-- their hand. You choose an instant or sorcery card from it. That player discards that card.
-- • Target creature gets -2/-2 until end of turn. • Target opponent loses 2 life and you gain 2 life.
INSERT INTO card_modes (card_id, choose_min, choose_max, escalate_discard) VALUES (1177, 1, 3, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter, mode) VALUES
    (1177, 1, 'cast', 'discard_chosen', 1, 'target_opponent', 'instant|sorcery', 1),
    (1177, 2, 'cast', 'adjust_stats', -2, 'creature', NULL, 2),
    (1177, 3, 'cast', 'lose_life', 2, 'target_opponent', NULL, 3),
    (1177, 4, 'cast', 'gain_life', 2, 'you', NULL, 3);

-- Stage 6 part 1: planeswalkers, and removal that reaches them.

-- Samurai: a 2/2 white creature token with vigilance (The Wandering Emperor).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3020, 'Samurai', 'Vigilance', 2, 2);
INSERT INTO card_types (card_id, type) VALUES (3020, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3020, 'Samurai');
INSERT INTO token_cards (card_id, colors) VALUES (3020, 'W');
INSERT INTO card_keywords (card_id, keyword) VALUES (3020, 'vigilance');

-- The Wandering Emperor: Flash / As long as The Wandering Emperor entered this turn, you may
-- activate her loyalty abilities any time you could cast an instant. / +1: Put a +1/+1 counter on
-- up to one target creature. It gains first strike until end of turn. / −1: Create a 2/2 white
-- Samurai creature token with vigilance. / −2: Exile target tapped creature. You gain 2 life.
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

-- Archon of Cruelty: Flying / Whenever this creature enters or attacks, target opponent
-- sacrifices a creature or planeswalker of their choice, discards a card, and loses 3 life. You
-- draw a card and gain 3 life. (One trigger for each event, with the same instructions.)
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

-- Sheoldred's Edict: Choose one — • Each opponent sacrifices a nontoken creature of their choice.
-- • Each opponent sacrifices a creature token of their choice. • Each opponent sacrifices a
-- planeswalker of their choice.
INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1163, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter, mode) VALUES
    (1163, 1, 'cast', 'sacrifice', 1, 'each_opponent', 'creature nontoken', 1),
    (1163, 2, 'cast', 'sacrifice', 1, 'each_opponent', 'creature token', 2),
    (1163, 3, 'cast', 'sacrifice', 1, 'each_opponent', 'planeswalker', 3);

-- Baleful Mastery: You may pay {1}{B} rather than pay this spell's mana cost. / If the {1}{B}
-- cost was paid, an opponent draws a card. / Exile target creature or planeswalker.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1166, 1, 'alternative', '{1}{B}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1166, 1, 'cast', 'draw', 1, 'opponent', NULL, 'alternative_paid'),
    (1166, 2, 'cast', 'exile', 0, 'permanent', 'creature|planeswalker', NULL);

-- Unholy Heat: Unholy Heat deals 2 damage to target creature or planeswalker. / Delirium — Unholy
-- Heat deals 6 damage instead if there are four or more card types among cards in your graveyard.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1230, 1, 'cast', 'damage', 2, 'permanent', 'creature|planeswalker', 'no_delirium'),
    (1230, 2, 'cast', 'damage', 6, 'previous_target', NULL, 'delirium');

-- Sear: Sear deals 4 damage to target creature or planeswalker.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1232, 1, 'cast', 'damage', 4, 'permanent', 'creature|planeswalker');

-- Stage 6 part 2: Equipment and Vehicles.

-- Pilot: a 1/1 colorless creature token with "This token crews Vehicles as though its power
-- were 2 greater" (Reckoner Bankbuster).
INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3021, 'Pilot', 'This token crews Vehicles as though its power were 2 greater.', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3021, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3021, 'Pilot');
INSERT INTO token_cards (card_id, colors) VALUES (3021, '');
INSERT INTO card_static_abilities (card_id, position, effect, affects, amount)
    VALUES (3021, 1, 'crew_bonus', 'self', 2);

-- Stoneforge Mystic: When this creature enters, you may search your library for an Equipment
-- card, reveal it, put it into your hand, then shuffle. / {1}{W}, {T}: You may put an Equipment
-- card from your hand onto the battlefield.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1016, 2, '{1}{W}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_filter,
                          choice_filter, optional) VALUES
    (1016, 1, 'enters', 'search_library', 0, 'you', 1, 'Equipment', NULL, 1),
    (1016, 2, 'activated', 'put_from_hand', 1, 'you', 2, NULL, 'Equipment', NULL);

-- Lavaspur Boots: Equipped creature gets +1/+0 and has haste and ward {1}. / Equip {1}
-- (Ward is the equipped creature's becomes_target trigger, written on the Equipment.)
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

-- Skullclamp: Equipped creature gets +1/-1. / Whenever equipped creature dies, draw two cards. /
-- Equip {1}
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation,
                                   continuous_power, continuous_toughness)
    VALUES (1344, 1, 'adjust_stats', 'attached', 'adjust_stats', 1, -1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1344, 1, '{1}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone)
    VALUES (1344, 2, 'leaves_battlefield', 'attached', 'graveyard');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1344, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control'),
    (1344, 2, 'triggered', 'draw', 2, 'you', 2, NULL);

-- Lightning Greaves: Equipped creature has haste and shroud. / Equip {0}
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (1348, 1, 'grant_keyword', 'attached', 'grant_keyword', 'haste'),
           (1348, 2, 'grant_keyword', 'attached', 'grant_keyword', 'shroud');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1348, 1, '{0}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1348, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control');

-- Reckoner Bankbuster: This Vehicle enters with three charge counters on it. / {2}, {T}, Remove a
-- charge counter from this Vehicle: Draw a card. Then if there are no charge counters on this
-- Vehicle, create a Treasure token and a 1/1 colorless Pilot creature token with "This token
-- crews Vehicles as though its power were 2 greater." / Crew 3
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

-- Smuggler's Copter: Flying / Whenever this Vehicle attacks or blocks, you may draw a card. If
-- you do, discard a card. / Crew 1 (One trigger for each event, with the same instructions.)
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

-- Stage 6 part 3: adventures and prepare. A face's rows use its own ID (4000 + CubeList line).

-- Brazen Borrower: Flash / Flying / This creature can block only creatures with flying.
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1072, 1, 'blocks_only_flying', 'self');
-- Petty Theft: Return target nonland permanent an opponent controls to its owner's hand.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (4072, 1, 'cast', 'return_to_hand', 0, 'permanent', 'nonland opponent_controls');

-- Embereth Shieldbreaker (vanilla 2/1). Battle Display: Destroy target artifact.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (4196, 1, 'cast', 'destroy', 0, 'permanent', 'artifact');

-- Emeritus of Conflict: First strike / Whenever you cast your third spell each turn, this
-- creature becomes prepared. Lightning Bolt: Lightning Bolt deals 3 damage to any target.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1197, 1, 'cast', 'any', 'you', 3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1197, 1, 'triggered', 'prepare', 0, 'self', 1),
    (4197, 1, 'cast', 'damage', 3, 'any', 1);

-- Emeritus of Abundance: Vigilance / This creature enters prepared. / Whenever this creature
-- attacks, if you control eight or more lands, this creature becomes prepared.
-- Regrowth: Return target card from your graveyard to your hand.
UPDATE card_faces SET enters_prepared = 1 WHERE card_id = 1275;
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_controls_filter, if_controls_count)
    VALUES (1275, 1, 'attacks', 'self', 'land', 8);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition,
                          condition_filter, condition_count) VALUES
    (1275, 1, 'triggered', 'prepare', 0, 'self', 1, 'controls_at_least', 'land', 8),
    (4275, 1, 'cast', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 1, NULL, NULL, 0);

-- Stage 6 part 4: transform. Back faces use their own IDs (4000 + CubeList line).

-- Concealing Curtains: Defender / {2}{B}: Transform this creature. Activate only as a sorcery.
-- Revealing Eye: Menace / When this creature transforms into Revealing Eye, target opponent
-- reveals their hand. You may choose a nonland card from it. If you do, that player discards that
-- card, then draws a card.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1133, 1, '{2}{B}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (4133, 1, 'transforms', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_filter, optional,
                          condition) VALUES
    (1133, 1, 'activated', 'transform', 0, 'self', 1, NULL, NULL, NULL),
    (4133, 1, 'triggered', 'discard_chosen', 1, 'target_opponent', 1, 'nonland', 1, NULL),
    (4133, 2, 'triggered', 'draw', 1, 'opponent', 1, NULL, NULL, 'if_you_did');

-- Ulvenwald Oddity: Trample, haste / {5}{G}{G}: Transform this creature.
-- Ulvenwald Behemoth: Trample, haste / Other creatures you control get +1/+1 and have trample and haste.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1291, 1, '{5}{G}{G}');
INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (4291, 1, 'adjust_stats', 'another creature you_control', 'adjust_stats', NULL, 1, 1),
    (4291, 2, 'grant_keyword', 'another creature you_control', 'grant_keyword', 'trample', NULL, NULL),
    (4291, 3, 'grant_keyword', 'another creature you_control', 'grant_keyword', 'haste', NULL, NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1291, 1, 'activated', 'transform', 0, 'self', 1);

-- King T'Challa: Flash / Whenever a player draws their second card each turn, you draw a card. /
-- {4}{W}{U}: Transform King T'Challa. Activate only as a sorcery.
-- Black Panther, Hope Enduring: Flash / Double strike / Prevent all damage that would be dealt to
-- Black Panther. / Whenever Black Panther deals combat damage to a player, draw a card.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1377, 2, '{4}{W}{U}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn) VALUES
    (1377, 1, 'draws', 'any', 'any', 2),
    (4377, 1, 'deals_combat_damage', 'self', 'any', 0);
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (4377, 1, 'prevent_damage_to_self', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1377, 1, 'triggered', 'draw', 1, 'you', 1),
    (1377, 2, 'activated', 'transform', 0, 'self', 2),
    (4377, 1, 'triggered', 'draw', 1, 'you', 1);

-- Monica Rambeau: Flying, prowess / {2}{R}{W}{W}: Transform Monica Rambeau. Activate only as a sorcery.
-- Photon, Living Light: Flying, hexproof, prowess / Whenever you cast a noncreature spell, put a
-- +1/+1 counter on each other creature you control.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1428, 1, '{2}{R}{W}{W}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (4428, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, counter_kind) VALUES
    (1428, 1, 'activated', 'transform', 0, 'self', 1, NULL, NULL),
    (4428, 1, 'triggered', 'put_counters', 1, 'each_creature', 1, 'another you_control', '+1/+1');

-- Stage 6 part 5: transforming cards with planeswalker back faces.

-- Jace, Vryn's Prodigy: {T}: Draw a card, then discard a card. If there are five or more cards in
-- your graveyard, exile Jace, then return him to the battlefield transformed under his owner's
-- control. // Jace, Telepath Unbound: +1: Up to one target creature gets -2/-0 until your next
-- turn. / −3: You may cast target instant or sorcery card from your graveyard this turn. If that
-- spell would be put into your graveyard, exile it instead. / −9: You get an emblem with
-- "Whenever you cast a spell, target opponent mills five cards."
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

-- Cat Warrior: a 2/1 white Cat Warrior creature token (Ajani, Nacatl Pariah).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3022, 'Cat Warrior', '', 2, 1);
INSERT INTO card_types (card_id, type) VALUES (3022, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3022, 'Cat'), (3022, 'Warrior');
INSERT INTO token_cards (card_id, colors) VALUES (3022, 'W');

-- Ajani, Nacatl Pariah: When Ajani enters, create a 2/1 white Cat Warrior creature token. /
-- Whenever one or more other Cats you control die, you may exile Ajani, then return him to the
-- battlefield transformed under his owner's control. // Ajani, Nacatl Avenger: +2: Put a +1/+1
-- counter on each Cat you control. / 0: Create a 2/1 white Cat Warrior creature token. When you
-- do, if you control a red permanent other than Ajani, he deals damage equal to the number of
-- creatures you control to any target. / −4: Each opponent chooses an artifact, a creature, an
-- enchantment, and a planeswalker from among the nonland permanents they control, then
-- sacrifices the rest.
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

-- Tamiyo, Inquisitive Student: Flying / Whenever Tamiyo attacks, investigate. / When you draw your
-- third card in a turn, exile Tamiyo, then return her to the battlefield transformed under her
-- owner's control. // Tamiyo, Seasoned Scholar: +2: Until your next turn, whenever a creature
-- attacks you or a planeswalker you control, it gets -1/-0 until end of turn. (With two players,
-- that is an opponent's attacking creature.) / −3: Return target instant or sorcery card from
-- your graveyard to your hand. If it's a green card, add one mana of any color. / −7: Draw cards
-- equal to half the number of cards in your library, rounded up. You get an emblem with "You
-- have no maximum hand size."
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

-- Stage 7 part 1 (batch a)

-- Containment Priest: Flash / If a nontoken creature would enter and it wasn't cast, exile it
-- instead. (Flash is generated.)
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1010, 1, 'exile_uncast_creature');

-- Path to Exile: Exile target creature. Its controller may search their library for a basic land
-- card, put that card onto the battlefield tapped, then shuffle.
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_supertype,
                          search_destination, search_enters_tapped, optional) VALUES
    (1041, 1, 'cast', 'exile', 0, 'creature', NULL, NULL, NULL, NULL, NULL),
    (1041, 2, 'cast', 'search_library', 0, 'target_controller', 'Land', 'Basic', 'battlefield', 1, 1);

-- Cogwork Librarian: a 4-mana 3/3 artifact creature. Its draft ability does nothing in a game,
-- so it has no rows (docs/cube-implementation-plan.md, "Draft-only text").

-- Deathrite Shaman: {T}: Exile target land card from a graveyard. Add one mana of any color.
-- (Activate only as an instant.) / {B}, {T}: Exile target instant or sorcery card from a
-- graveyard. Each opponent loses 2 life. / {G}, {T}: Exile target creature card from a graveyard.
-- You gain 2 life. The first ability has a target, so it isn't a mana ability (rule 605.1a): it
-- uses the stack.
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
-- Stage 7 part 1 (batch b)

-- Teferi, Hero of Dominaria: +1: Draw a card. At the beginning of the next end step, untap up to
-- two lands. / −3: Put target nonland permanent into its owner's library third from the top. /
-- −8: You get an emblem with "Whenever you draw a card, exile target permanent an opponent controls."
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

-- Torsten, Founder of Benalia: When Torsten enters, reveal the top seven cards of your library. Put
-- any number of creature and/or land cards from among them into your hand and the rest on the
-- bottom of your library in a random order. / When Torsten dies, create seven 1/1 white Soldier
-- creature tokens.
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone) VALUES
    (1406, 1, 'enters', 'self', NULL),
    (1406, 2, 'leaves_battlefield', 'self', 'graveyard');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest, token_card_id) VALUES
    (1406, 1, 'triggered', 'look_take', 7, 'you', 1, 7, 'creature|land', 1, 'bottom_random', NULL),
    (1406, 2, 'triggered', 'create_token', 7, 'you', 2, NULL, NULL, NULL, NULL, 3014);

-- Doombot: a 3/3 colorless Robot Villain artifact creature token (Castle Doom).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3026, 'Doombot', '', 3, 3);
INSERT INTO card_types (card_id, type) VALUES (3026, 'Artifact'), (3026, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3026, 'Robot'), (3026, 'Villain');
INSERT INTO token_cards (card_id, colors) VALUES (3026, '');

-- Castle Doom: {T}: Add {C}. / {T}: Add one mana of any color. Spend this mana only to cast an
-- artifact spell. / {3}, {T}, Sacrifice an artifact: Create a 3/3 colorless Robot Villain artifact
-- creature token named Doombot. Activate only as a sorcery.
UPDATE cards SET produces = '{C}' WHERE id = 1525;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, spend_restriction)
    VALUES (1525, 1, '{W}|{U}|{B}|{R}|{G}', 'artifact_spells');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter,
                                      sorcery_speed)
    VALUES (1525, 1, '{3}', 1, 'permanent', 'artifact', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1525, 1, 'activated', 'create_token', 1, 'you', 1, 3026);
-- Stage 7 part 1 (batch c)

-- Spectacular Spider-Man (CubeList.txt: Ademi of the Silkchutes): Flash / {1}: Spectacular
-- Spider-Man gains flying until end of turn. / {1}, Sacrifice Spectacular Spider-Man: Creatures
-- you control gain hexproof and indestructible until end of turn.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES
    (1008, 1, '{1}', 'none'), (1008, 2, '{1}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          continuous_operation, continuous_argument) VALUES
    (1008, 1, 'activated', 'apply_continuous', 0, 'self', 1, NULL, 'grant_keyword', 'flying'),
    (1008, 1, 'activated', 'apply_continuous', 0, 'each_creature', 2, 'you_control', 'grant_keyword', 'hexproof'),
    (1008, 2, 'activated', 'apply_continuous', 0, 'each_creature', 2, 'you_control', 'grant_keyword',
         'indestructible');

-- Krang, Utrom Warlord: Flying, trample, indestructible, haste / Other artifact creatures you
-- control have flying, trample, indestructible, and haste.
INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument)
    VALUES
    (1313, 1, 'grant_keyword', 'another artifact creature you_control', 'grant_keyword', 'flying'),
    (1313, 2, 'grant_keyword', 'another artifact creature you_control', 'grant_keyword', 'trample'),
    (1313, 3, 'grant_keyword', 'another artifact creature you_control', 'grant_keyword', 'indestructible'),
    (1313, 4, 'grant_keyword', 'another artifact creature you_control', 'grant_keyword', 'haste');

-- Pest: a 1/1 black and green Pest creature token with "When this token dies, you gain 1 life."
-- (Sedgemoor Witch).
INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3029, 'Pest', 'When this token dies, you gain 1 life.', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3029, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3029, 'Pest');
INSERT INTO token_cards (card_id, colors) VALUES (3029, 'BG');
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone)
    VALUES (3029, 1, 'leaves_battlefield', 'self', 'graveyard');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (3029, 1, 'triggered', 'gain_life', 1, 'you', 1);

-- Sedgemoor Witch: Menace / Ward—Pay 3 life. / Magecraft — Whenever you cast or copy an instant or
-- sorcery spell, create a 1/1 black and green Pest creature token with "When this token dies,
-- you gain 1 life."
-- Witherbloom Apprentice: Magecraft — Whenever you cast or copy an instant or sorcery spell, each
-- opponent loses 1 life and you gain 1 life.
-- "Cast or copy": or_copy also sees the copies you make (storm, replicate, Chain Lightning).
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

-- Eagles of the North: Flying / When this creature enters, creatures you control get +1/+0 and
-- gain first strike until end of turn. / Plainscycling {1}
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

-- Oliphaunt: Trample / Whenever this creature attacks, another target creature you control gets
-- +2/+0 and gains trample until end of turn. / Mountaincycling {1}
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

-- Stage 7 part 2 (lane A)

-- Fatal Push: Destroy target creature if it has mana value 2 or less. / Revolt — Destroy that
-- creature if it has mana value 4 or less instead if a permanent left the battlefield under your
-- control this turn.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition,
                          condition_filter) VALUES
    (1156, 1, 'cast', 'destroy', 0, 'creature', NULL, 'target_matches', 'mv<=2'),
    (1156, 2, 'cast', 'destroy', 0, 'previous_target', 'mv<=4', 'revolt', NULL);

-- Doctor Doom: When Doctor Doom enters, create two 3/3 colorless Robot Villain artifact creature
-- tokens named Doombot. / As long as you control an artifact creature or a Plan, Doctor Doom has
-- indestructible. / At the beginning of your end step, you draw a card and lose 1 life.
-- (Doombot is token 3026, from Castle Doom.)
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

-- Carnage Interpreter: When this creature enters, discard your hand, then investigate four times.
-- / As long as you have one or fewer cards in hand, this creature gets +2/+2 and has menace.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1390, 1, 'enters', 'self');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_count) VALUES
    (1390, 1, 'adjust_stats', 'self', 'adjust_stats', NULL, 2, 2, 'hand_at_most', 1),
    (1390, 2, 'grant_keyword', 'self', 'grant_keyword', 'menace', NULL, NULL, 'hand_at_most', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1390, 1, 'triggered', 'discard_hand', 0, 'you', 1, NULL),
    (1390, 2, 'triggered', 'create_token', 4, 'you', 1, 3001);

-- Scythecat Cub: Trample / Landfall — Whenever a land you control enters, put a +1/+1 counter on
-- target creature you control. If this is the second time this ability has resolved this turn,
-- double the number of +1/+1 counters on that creature instead.
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1271, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          condition, condition_count, counter_kind) VALUES
    (1271, 1, 'triggered', 'put_counters', 1, 'creature', 1, 'you_control', 'not_nth_resolution', 2, '+1/+1'),
    (1271, 2, 'triggered', 'double_counters', 0, 'previous_target', 1, NULL, 'nth_resolution', 2, '+1/+1');

-- Omnath, Locus of Creation: When Omnath enters, draw a card. / Landfall — Whenever a land you
-- control enters, you gain 4 life if this is the first time this ability has resolved this turn.
-- If it's the second time, add {R}{G}{W}{U}. If it's the third time, Omnath deals 4 damage to each
-- opponent and each planeswalker you don't control.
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

-- Jace, Wielder of Mysteries: If you would draw a card while your library has no cards in it, you
-- win the game instead. / +1: Target player mills two cards. Draw a card. / −8: Draw seven cards.
-- Then if your library has no cards in it, you win the game.
INSERT INTO card_draw_replacements (card_id, position, kind, amount) VALUES (1092, 1, 'win_with_empty_library', 0);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, loyalty) VALUES
    (1092, 1, '', 1), (1092, 2, '', -8);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (1092, 1, 'activated', 'mill', 2, 'player', 1, NULL),
    (1092, 2, 'activated', 'draw', 1, 'you', 1, NULL),
    (1092, 1, 'activated', 'draw', 7, 'you', 2, NULL),
    (1092, 2, 'activated', 'win_game', 0, 'you', 2, 'library_empty');

-- Formidable Speaker: When this creature enters, you may discard a card. If you do, search your
-- library for a creature card, reveal it, put it into your hand, then shuffle. / {1}, {T}: Untap
-- another target permanent.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1278, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1278, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          search_filter, condition, optional) VALUES
    (1278, 1, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL, 1),
    (1278, 2, 'triggered', 'search_library', 0, 'you', 1, NULL, 'creature', 'if_you_did', NULL),
    (1278, 1, 'activated', 'untap', 0, 'permanent', 1, 'another', NULL, NULL, NULL);

-- Sewer-veillance Cam: Flash / When this artifact enters or leaves the battlefield, you may tap or
-- untap target creature. / {3}{U}, Sacrifice this artifact: Draw two cards.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1129, 1, 'enters', 'self'), (1129, 2, 'leaves_battlefield', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice)
    VALUES (1129, 1, '{3}{U}', 0, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional) VALUES
    (1129, 1, 'triggered', 'tap_or_untap', 0, 'creature', 1, 1),
    (1129, 1, 'triggered', 'tap_or_untap', 0, 'creature', 2, 1),
    (1129, 1, 'activated', 'draw', 2, 'you', 1, NULL);

-- Leatherhead, Swamp Stalker: Trample / Leatherhead enters with a hexproof counter on her. /
-- Whenever Leatherhead deals combat damage to a player, you may remove a counter from her. When
-- you do, destroy target artifact or enchantment that player controls.
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1287, 'hexproof', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1287, 1, 'deals_combat_damage', 'self', 'any');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          counter_kind, condition, optional) VALUES
    (1287, 1, 'triggered', 'remove_counters', 1, 'self', 1, NULL, 'any', NULL, 1),
    (1287, 2, 'triggered', 'reflexive_trigger', 2, 'none', 1, NULL, NULL, 'if_you_did', NULL),
    (1287, 1, 'reflexive', 'destroy', 0, 'permanent', 2, 'artifact opponent_controls|enchantment opponent_controls',
         NULL, NULL, NULL);

-- Arwen, Mortal Queen: Arwen enters with an indestructible counter on her. / {1}, Remove an
-- indestructible counter from Arwen: Another target creature gains indestructible until end of
-- turn. Put a +1/+1 counter and a lifelink counter on that creature and a +1/+1 counter and a
-- lifelink counter on Arwen.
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
-- Stage 7 part 2 (lane B)
-- Brainstorm: Draw three cards, then put two cards from your hand on top of your library in any order.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1094, 1, 'cast', 'draw', 3, 'you'),
    (1094, 2, 'cast', 'hand_to_library_top', 2, 'you');

-- Dig Through Time: Delve / Look at the top seven cards of your library. Put two of them into your
-- hand and the rest on the bottom of your library in any order.
INSERT INTO card_cost_options (card_id, position, kind) VALUES (1114, 1, 'delve');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take)
    VALUES (1114, 1, 'cast', 'look_take', 7, 'you', 2);

-- Bitter Triumph: As an additional cost to cast this spell, discard a card or pay 3 life. / Destroy
-- target creature or planeswalker.
-- Bone Shards: As an additional cost to cast this spell, sacrifice a creature or discard a card. /
-- Destroy target creature or planeswalker.
INSERT INTO card_additional_costs (card_id, position, kind, filter, amount, choice) VALUES
    (1159, 1, 'discard', NULL, 1, 1),
    (1159, 2, 'life', NULL, 3, 1),
    (1168, 1, 'sacrifice', 'creature', 1, 1),
    (1168, 2, 'discard', NULL, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1159, 1, 'cast', 'destroy', 0, 'permanent', 'creature|planeswalker'),
    (1168, 1, 'cast', 'destroy', 0, 'permanent', 'creature|planeswalker');

-- Mine Collapse: If it's your turn, you may sacrifice a Mountain rather than pay this spell's mana
-- cost. / Mine Collapse deals 5 damage to target creature or planeswalker.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, condition, sacrifice, sacrifice_filter)
    VALUES (1233, 1, 'alternative', '', 'your_turn', 1, 'Mountain');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1233, 1, 'cast', 'damage', 5, 'permanent', 'creature|planeswalker');

-- Corpse Dance: Buyback {2} / Return the top creature card of your graveyard to the battlefield.
-- That creature gains haste until end of turn. Exile it at the beginning of the next end step.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1164, 1, 'buyback', '{2}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, then_gains, then_until_end_of_turn,
                          then_delayed) VALUES
    (1164, 1, 'cast', 'return_top_graveyard_creature', 0, 'you', 'haste', 1, 1),
    (1164, 1, 'delayed', 'exile_it', 0, 'none', NULL, NULL, NULL);

-- Eldrazi Spawn: a 0/1 colorless Eldrazi Spawn creature token with "Sacrifice this token: Add {C}."
-- (Malevolent Rumble).
INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3035, 'Eldrazi Spawn', 'Sacrifice this token: Add {C}.', 0, 1);
INSERT INTO card_types (card_id, type) VALUES (3035, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3035, 'Eldrazi'), (3035, 'Spawn');
INSERT INTO token_cards (card_id, colors) VALUES (3035, '');
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, sacrifice_source, produces)
    VALUES (3035, 1, 0, 1, '{C}');

-- Malevolent Rumble: Reveal the top four cards of your library. You may put a permanent card from
-- among them into your hand. Put the rest into your graveyard. Create a 0/1 colorless Eldrazi
-- Spawn creature token with "Sacrifice this token: Add {C}."
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_optional,
                          look_rest, token_card_id) VALUES
    (1302, 1, 'cast', 'look_take', 4, 'you', 1, 'artifact|creature|enchantment|land|planeswalker', 1, 'graveyard',
         NULL),
    (1302, 2, 'cast', 'create_token', 1, 'you', NULL, NULL, NULL, NULL, 3035);

-- Consult the Star Charts: Kicker {1}{U} / Look at the top X cards of your library, where X is the
-- number of lands you control. Put one of those cards into your hand. If this spell was kicked,
-- put two of those cards into your hand instead. Put the rest on the bottom of your library in a
-- random order.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1100, 1, 'kicker', '{1}{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_rest, amount_from,
                          count_filter, condition) VALUES
    (1100, 1, 'cast', 'look_take', 0, 'you', 1, 'bottom_random', 'count', 'land', 'not_kicked'),
    (1100, 2, 'cast', 'look_take', 0, 'you', 2, 'bottom_random', 'count', 'land', 'kicked');

-- Brightglass Gearhulk: First strike, trample / When this creature enters, you may search your
-- library for up to two artifact, creature, and/or enchantment cards with mana value 1 or less,
-- reveal them, put them into your hand, then shuffle.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1404, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_filter, optional)
    VALUES (1404, 1, 'triggered', 'search_library', 2, 'you', 1,
            'artifact mv<=1|creature mv<=1|enchantment mv<=1', 1);
-- Stage 7 part 2 (lane C)

-- Map: an artifact token with "{1}, {T}, Sacrifice this token: Target creature you control
-- explores. Activate only as a sorcery." (Get Lost, Sentinel of the Nameless City)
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

-- Get Lost: Destroy target creature, enchantment, or planeswalker. Its controller creates two Map
-- tokens.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, token_card_id) VALUES
    (1043, 1, 'cast', 'destroy', 0, 'permanent', 'creature|enchantment|planeswalker', NULL),
    (1043, 2, 'cast', 'create_token', 2, 'target_controller', NULL, 3038);

-- Prismatic Ending: Converge — Exile target nonland permanent if its mana value is less than or
-- equal to the number of colors of mana spent to cast this spell.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1047, 1, 'cast', 'exile', 0, 'permanent', 'nonland', 'target_mv_at_most_colors_spent');

-- Suplex: Choose one — • 3 damage to target creature. If that creature would die this turn,
-- exile it instead. • Exile target artifact.
INSERT INTO card_modes (card_id, choose_min, choose_max) VALUES (1241, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode, exile_if_dies) VALUES
    (1241, 1, 'cast', 'damage', 3, 'creature', NULL, 1, 1),
    (1241, 2, 'cast', 'exile', 0, 'permanent', 'artifact', 2, NULL);

-- Sentinel of the Nameless City: Vigilance / Whenever this creature enters or attacks, create a
-- Map token. (Two triggers with the same instruction.)
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1279, 1, 'enters', 'self'), (1279, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1279, 1, 'triggered', 'create_token', 1, 'you', 1, 3038),
    (1279, 1, 'triggered', 'create_token', 1, 'you', 2, 3038);

-- Together as One: Converge — Target player draws X cards, Together as One deals X damage to any
-- target, and you gain X life, where X is the number of colors of mana spent to cast this spell.
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from) VALUES
    (1317, 1, 'cast', 'draw', 0, 'player', 'colors_spent'),
    (1317, 2, 'cast', 'damage', 0, 'any', 'colors_spent'),
    (1317, 3, 'cast', 'gain_life', 0, 'you', 'colors_spent');

-- Pentad Prism: Sunburst / Remove a charge counter from this artifact: Add one mana of any color.
INSERT INTO card_entering_counters (card_id, counter_kind, per_color_spent) VALUES (1350, 'charge', 1);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, remove_counter_kind,
                                 remove_counter_count)
    VALUES (1350, 1, 0, '{W}|{U}|{B}|{R}|{G}', 'charge', 1);

-- Mawloc: Ravenous / Terror from the Deep — When this creature enters, it fights up to one target
-- creature an opponent controls. If that creature would die this turn, exile it instead.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1395, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, exile_if_dies) VALUES
    (1395, 1, 'triggered', 'fight', 0, 'creature', 1, 'opponent_controls', 1, 1);

-- Gemstone Mine: This land enters with three mining counters on it. / {T}, Remove a mining counter
-- from this land: Add one mana of any color. If there are no mining counters on this land,
-- sacrifice it.
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1530, 'mining', 3);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, remove_counter_kind,
                                 remove_counter_count, sacrifice_if_no_counters)
    VALUES (1530, 1, 1, '{W}|{U}|{B}|{R}|{G}', 'mining', 1, 1);
-- Stage 7 part 2 (lane D): player-rule statics. Playing lands from a graveyard, a limit on draws,
-- casting only at sorcery speed, sorceries with flash until your next turn, and "you become the
-- target".

-- Crucible of Worlds: You may play lands from your graveyard.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1364, 1, 'play_lands_from_graveyard');

-- Icetill Explorer: You may play an additional land on each of your turns. / You may play lands
-- from your graveyard. / Landfall — Whenever a land you control enters, mill a card.
INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES
    (1286, 1, 'extra_land_plays', 1),
    (1286, 2, 'play_lands_from_graveyard', 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1286, 1, 'enters', 'any', 'land you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1286, 1, 'triggered', 'mill', 1, 'you', 1);

-- Narset, Parter of Veils: Each opponent can't draw more than one card each turn. / −2: Look at
-- the top four cards of your library. You may reveal a noncreature, nonland card from among them
-- and put it into your hand. Put the rest on the bottom of your library in a random order.
INSERT INTO card_static_abilities (card_id, position, effect, amount, player)
    VALUES (1090, 1, 'draw_limit', 1, 'opponent');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1090, 1, -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest)
    VALUES (1090, 1, 'activated', 'look_take', 4, 'you', 1, 1, 'noncreature nonland', 1, 'bottom_random');

-- Teferi, Time Raveler: Each opponent can cast spells only any time they could cast a sorcery. /
-- +1: Until your next turn, you may cast sorcery spells as though they had flash. / −3: Return up
-- to one target artifact, creature, or enchantment to its owner's hand. Draw a card.
INSERT INTO card_static_abilities (card_id, position, effect, player)
    VALUES (1379, 1, 'sorcery_speed_casting', 'opponent');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1379, 1, 1), (1379, 2, -3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, until_your_next_turn) VALUES
    (1379, 1, 'activated', 'sorceries_as_flash', 0, 'you', 1, NULL, NULL, 1),
    (1379, 2, 'activated', 'return_to_hand', 0, 'permanent', 2, 'artifact|creature|enchantment', 1, NULL),
    (1379, 3, 'activated', 'draw', 1, 'you', 2, NULL, NULL, NULL);

-- Leovold, Emissary of Trest: Each opponent can't draw more than one card each turn. / Whenever
-- you or a permanent you control becomes the target of a spell or ability an opponent controls,
-- you may draw a card. ("You or a permanent" is two triggers with the same instruction.)
INSERT INTO card_static_abilities (card_id, position, effect, amount, player)
    VALUES (1445, 1, 'draw_limit', 1, 'opponent');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player) VALUES
    (1445, 1, 'you_become_target', 'any', NULL, 'opponent'),
    (1445, 2, 'becomes_target', 'any', 'you_control', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional) VALUES
    (1445, 1, 'triggered', 'draw', 1, 'you', 1, 1),
    (1445, 2, 'triggered', 'draw', 1, 'you', 2, 1);
-- Stage 7 part 3 (lane E)
-- Creature lands. Celestial Colonnade: This land enters tapped. / {T}: Add {W} or {U}. /
-- {3}{W}{U}: Until end of turn, this land becomes a 4/4 white and blue Elemental creature with
-- flying and vigilance. It's still a land.
-- Creeping Tar Pit: This land enters tapped. / {T}: Add {U} or {B}. / {1}{U}{B}: Until end of
-- turn, this land becomes a 3/2 blue and black Elemental creature. It's still a land. It can't
-- be blocked this turn.
-- Restless Vinestalk: This land enters tapped. / {T}: Add {G} or {U}. / {3}{G}{U}: Until end of
-- turn, this land becomes a 5/5 green and blue Plant creature with trample. It's still a land. /
-- Whenever this land attacks, up to one other target creature has base power and toughness 3/3
-- until end of turn.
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

-- Urborg, Tomb of Yawgmoth: Each land is a Swamp in addition to its other land types.
-- Yavimaya, Cradle of Growth: Each land is a Forest in addition to its other land types.
INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument) VALUES
    (1547, 1, 'add_subtype', 'land', 'add_subtype', 'Swamp'),
    (1553, 1, 'add_subtype', 'land', 'add_subtype', 'Forest');

-- Figure of Destiny: {R/W}: This creature becomes a Kithkin Spirit with base power and toughness
-- 2/2. / {R/W}{R/W}{R/W}: If this creature is a Spirit, it becomes a Kithkin Spirit Warrior with
-- base power and toughness 4/4. / {R/W}{R/W}{R/W}{R/W}{R/W}{R/W}: If this creature is a Warrior,
-- it becomes a Kithkin Spirit Warrior Avatar with base power and toughness 8/8, flying, and first
-- strike.
-- Figure of Fable: {G/W}: This creature becomes a Kithkin Scout with base power and toughness
-- 2/3. / {1}{G/W}{G/W}: If this creature is a Scout, it becomes a Kithkin Soldier with base power
-- and toughness 4/5. / {3}{G/W}{G/W}{G/W}: If this creature is a Soldier, it becomes a Kithkin
-- Avatar with base power and toughness 7/8 and protection from each of your opponents.
-- (No duration: the changes last as long as it stays on the battlefield.) Each row checks
-- source_matches as it resolves, so the subtype change comes last: a Scout that becomes a Soldier
-- is no longer a Scout for the rows after it.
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

-- Portal to Phyrexia: When this artifact enters, each opponent sacrifices three creatures of their
-- choice. / At the beginning of your upkeep, put target creature card from a graveyard onto the
-- battlefield under your control. It's a Phyrexian in addition to its other types.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1374, 1, 'enters', 'self', 'any', NULL),
    (1374, 2, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter,
                          then_subtype) VALUES
    (1374, 1, 'triggered', 'sacrifice', 3, 'each_opponent', 1, 'creature', NULL),
    (1374, 2, 'triggered', 'return_graveyard_to_battlefield', 0, 'graveyard_creature', 2, NULL, 'Phyrexian');

-- Tishana's Tidebinder: Flash / When this creature enters, counter up to one target activated or
-- triggered ability. If an ability of an artifact, creature, or planeswalker is countered this
-- way, that permanent loses all abilities for as long as this creature remains on the
-- battlefield. (Mana abilities can't be targeted.)
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1078, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, continuous_operation, duration) VALUES
    (1078, 1, 'triggered', 'counter', 0, 'ability', 1, NULL, 1, NULL, NULL),
    (1078, 2, 'triggered', 'apply_continuous', 0, 'countered_source', 1, 'artifact|creature|planeswalker', NULL,
         'remove_abilities', 'while_source');
-- Stage 7 part 3 (lane F)

-- Troll of Khazad-dûm: This creature can't be blocked except by three or more creatures. /
-- Swampcycling {1}
INSERT INTO card_static_abilities (card_id, position, effect, affects, amount) VALUES (1149, 1, 'min_blockers', 'self', 3);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand) VALUES (1149, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_subtype)
    VALUES (1149, 1, 'activated', 'search_library', 0, 'you', 1, 'Swamp');

-- Questing Beast: Vigilance, deathtouch, haste / Questing Beast can't be blocked by creatures with
-- power 2 or less. / Combat damage that would be dealt by creatures you control can't be prevented.
-- / Whenever Questing Beast deals combat damage to an opponent, it deals that much damage to target
-- planeswalker that player controls.
INSERT INTO card_static_abilities (card_id, position, effect, affects, filter, object_filter) VALUES
    (1289, 1, 'cant_be_blocked_by', 'self', NULL, 'power<=2'),
    (1289, 2, 'combat_damage_unpreventable', NULL, 'creature you_control', NULL);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1289, 1, 'deals_combat_damage', 'self', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, amount_from)
    VALUES (1289, 1, 'triggered', 'damage', 0, 'permanent', 1, 'planeswalker opponent_controls', 'event_amount');

-- Skeleton: a 4/1 black Skeleton creature token with menace (Gut, True Soul Zealot).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3047, 'Skeleton', 'Menace', 4, 1);
INSERT INTO card_types (card_id, type) VALUES (3047, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3047, 'Skeleton');
INSERT INTO token_cards (card_id, colors) VALUES (3047, 'B');
INSERT INTO card_keywords (card_id, keyword) VALUES (3047, 'menace');

-- Gut, True Soul Zealot: Whenever you attack, you may sacrifice another creature or an artifact.
-- If you do, create a 4/1 black Skeleton creature token with menace that's tapped and attacking. /
-- Choose a Background (Commander deck building only: nothing in a two-player game).
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1210, 1, 'player_attacks', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter, optional,
                          condition, token_card_id, token_tapped, token_attacking) VALUES
    (1210, 1, 'triggered', 'sacrifice', 1, 'you', 1, 'another creature|artifact', 1, NULL, NULL, NULL, NULL),
    (1210, 2, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, 'if_you_did', 3047, 1, 1);

-- White Human: a 1/1 white Human creature token (Adeline, Resplendent Cathar).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3048, 'White Human', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3048, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3048, 'Human');
INSERT INTO token_cards (card_id, colors) VALUES (3048, 'W');

-- Adeline, Resplendent Cathar: Vigilance / Adeline's power is equal to the number of creatures you
-- control. / Whenever you attack, for each opponent, create a 1/1 white Human creature token that's
-- tapped and attacking that player or a planeswalker they control. (One opponent: one token, which
-- attacks the player, as for every token that enters attacking.)
INSERT INTO card_static_abilities (card_id, position, effect, affects, object_filter)
    VALUES (1019, 1, 'power_equals_count', 'self', 'creature you_control');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player)
    VALUES (1019, 1, 'player_attacks', 'any', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          token_tapped, token_attacking)
    VALUES (1019, 1, 'triggered', 'create_token', 1, 'you', 1, 3048, 1, 1);

-- Coveted Jewel: When this artifact enters, draw three cards. / {T}: Add three mana of any one
-- color. / Whenever one or more creatures an opponent controls attack you and aren't blocked, that
-- player draws three cards and gains control of this artifact. Untap it.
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
-- Stage 7 part 3 (lane G)
-- Ragavan, Nimble Pilferer: Whenever Ragavan deals combat damage to a player, create a Treasure
-- token and exile the top card of that player's library. Until end of turn, you may cast that
-- card. / Dash {1}{R}
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1194, 1, 'deals_combat_damage', 'self');
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1194, 1, 'dash', '{1}{R}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          then_play) VALUES
    (1194, 1, 'triggered', 'create_token', 1, 'you', 1, 3013, NULL),
    (1194, 2, 'triggered', 'exile_library_top', 1, 'opponent', 1, NULL, 'cast');

-- Laelia, the Blade Reforged: Haste / Whenever Laelia attacks, exile the top card of your
-- library. You may play that card this turn. / Whenever one or more cards are put into exile from
-- your library and/or your graveyard, put a +1/+1 counter on Laelia.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, from_zone, once_per_batch) VALUES
    (1211, 1, 'attacks', 'self', 'any', NULL, 0),
    (1211, 2, 'put_into_exile', 'any', 'you', 'library|graveyard', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind,
                          then_play) VALUES
    (1211, 1, 'triggered', 'exile_library_top', 1, 'you', 1, NULL, 'play'),
    (1211, 1, 'triggered', 'put_counters', 1, 'self', 2, '+1/+1', NULL);

-- Elite Spellbinder: Flying / When this creature enters, look at target opponent's hand. You may
-- exile a nonland card from it. For as long as that card remains exiled, its owner may play it. A
-- spell cast this way costs {2} more to cast.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1023, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, look_filter,
                          then_play, then_play_until, then_play_cost_increase, then_play_by_owner) VALUES
    (1023, 1, 'triggered', 'look_hand', 0, 'target_opponent', 1, NULL, NULL, NULL, NULL, NULL, NULL),
    (1023, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 1, 1, 'nonland', 'play', 'while_exiled', 2, 1);

-- Practiced Scrollsmith: First strike / When this creature enters, exile target noncreature,
-- nonland card from your graveyard. Until the end of your next turn, you may cast that card.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1430, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          then_play, then_play_until) VALUES
    (1430, 1, 'triggered', 'exile_graveyard_card', 0, 'own_graveyard_card', 1, 'noncreature nonland', 'cast',
         'end_of_your_next_turn');

-- Tersa Lightshatter: Haste / When Tersa Lightshatter enters, discard up to two cards, then draw
-- that many cards. / Whenever Tersa Lightshatter attacks, if there are seven or more cards in your
-- graveyard, exile a card at random from your graveyard. You may play that card this turn.
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_graveyard_count) VALUES
    (1216, 1, 'enters', 'self', 0), (1216, 2, 'attacks', 'self', 7);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, amount_from,
                          condition, condition_count, then_play) VALUES
    (1216, 1, 'triggered', 'discard_chosen', 2, 'you', 1, 1, NULL, NULL, 0, NULL),
    (1216, 2, 'triggered', 'draw', 0, 'you', 1, NULL, 'discarded', NULL, 0, NULL),
    (1216, 1, 'triggered', 'exile_graveyard_random', 1, 'you', 2, NULL, NULL, 'graveyard_at_least', 7, 'play');
-- Stage 7 part 3 (lane H)
-- Fury: Double strike / When this creature enters, it deals 4 damage divided as you choose among
-- any number of target creatures and/or planeswalkers. / Evoke—Exile a red card from your hand.
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1221, 1, 'evoke', 1, 'red');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, divided)
    VALUES (1221, 1, 'enters', 'damage', 4, 'permanent', 'creature|planeswalker', 1);

-- Pyrokinesis: You may exile a red card from your hand rather than pay this spell's mana cost. /
-- Pyrokinesis deals 4 damage divided as you choose among any number of target creatures.
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1235, 1, 'alternative', 1, 'red');
INSERT INTO card_effects (card_id, position, event, action, amount, target, divided)
    VALUES (1235, 1, 'cast', 'damage', 4, 'creature', 1);

-- Fire Covenant: As an additional cost to cast this spell, pay X life. / Fire Covenant deals X
-- damage divided as you choose among any number of target creatures.
INSERT INTO card_additional_costs (card_id, position, kind) VALUES (1391, 1, 'x_life');
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, divided)
    VALUES (1391, 1, 'cast', 'damage', 0, 'creature', 1, 1);

-- Brain Freeze: Target player mills three cards. / Storm (the storm keyword adds its trigger).
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1099, 1, 'cast', 'mill', 3, 'player');

-- Tendrils of Agony: Target player loses 2 life and you gain 2 life. / Storm
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1185, 1, 'cast', 'lose_life', 2, 'player'),
    (1185, 2, 'cast', 'gain_life', 2, 'you');

-- Chain of Smog: Target player discards two cards. That player may copy this spell and may choose
-- a new target for that copy.
INSERT INTO card_effects (card_id, position, event, action, amount, target, optional) VALUES
    (1176, 1, 'cast', 'discard', 2, 'player', NULL),
    (1176, 2, 'cast', 'copy_spell', 1, 'target_controller', 1);

-- Lose Focus: Replicate {U} (the replicate cost option adds its trigger) / Counter target spell
-- unless its controller pays {2}.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1104, 1, 'replicate', '{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1104, 1, 'cast', 'counter', 0, 'spell', '{2}');

-- Chain Lightning: Chain Lightning deals 3 damage to any target. Then that player or that
-- permanent's controller may pay {R}{R}. If the player does, they may copy this spell and may
-- choose a new target for that copy.
INSERT INTO card_effects (card_id, position, event, action, amount, target, optional, unless_pays) VALUES
    (1236, 1, 'cast', 'damage', 3, 'any', NULL, NULL),
    (1236, 2, 'cast', 'copy_spell', 1, 'target_controller', 1, '{R}{R}');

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
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (1022, 'triggered', 1, 1, 1);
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

-- Stage 7 part 4 (lane I): the monarch, linked exile and blink.

-- Palace Jailer: When this creature enters, you become the monarch. / When this creature enters,
-- exile target creature an opponent controls until an opponent becomes the monarch.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1033, 1, 'enters', 'self'), (1033, 2, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, link) VALUES
    (1033, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL),
    (1033, 1, 'triggered', 'exile', 0, 'creature', 2, 'opponent_controls', 'until_opponent_monarch');

-- Emberwilde Captain: When this creature enters, you become the monarch. / Whenever an opponent
-- attacks you while you're the monarch, this creature deals damage to that player equal to the
-- number of cards in their hand.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, monarch) VALUES
    (1217, 1, 'enters', 'self', 'any', NULL),
    (1217, 2, 'player_attacks', 'any', 'opponent', 'you_attacked');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from) VALUES
    (1217, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL),
    (1217, 1, 'triggered', 'damage', 0, 'opponent', 2, 'recipient_hand');

-- Okoye, Mighty and Adored: When Okoye enters, you become the monarch. / At the beginning of
-- combat on your turn, put a +1/+1 counter on target creature. Whenever that creature attacks the
-- monarch this turn, it gains double strike and trample until end of turn.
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

-- Aragorn, King of Gondor: Vigilance, lifelink / When Aragorn enters, you become the monarch. /
-- Whenever Aragorn attacks, up to one target creature can't block this turn. If you're the
-- monarch, creatures can't block this turn.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1444, 1, 'enters', 'self'), (1444, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional, condition) VALUES
    (1444, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL),
    (1444, 1, 'triggered', 'cant_block', 0, 'creature', 2, 1, NULL),
    (1444, 2, 'triggered', 'cant_block', 0, 'each_player', 2, NULL, 'monarch');

-- Human Knight: a 2/2 red Human Knight creature token with trample and haste (Forth Eorlingas!).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3091, 'Human Knight', 'Trample, haste', 2, 2);
INSERT INTO card_types (card_id, type) VALUES (3091, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3091, 'Human'), (3091, 'Knight');
INSERT INTO token_cards (card_id, colors) VALUES (3091, 'R');
INSERT INTO card_keywords (card_id, keyword) VALUES (3091, 'trample'), (3091, 'haste');

-- Forth Eorlingas!: Create X 2/2 red Human Knight creature tokens with trample and haste. /
-- Whenever one or more creatures you control deal combat damage to one or more players this turn,
-- you become the monarch.
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, granted, once_per_batch)
    VALUES (1427, 1, 'deals_combat_damage', 'any', 'creature you_control', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_x, token_card_id) VALUES
    (1427, 1, 'cast', 'create_token', 0, 'you', 1, 1, 3091),
    (1427, 2, 'cast', 'grant_trigger', 1, 'none', 1, NULL, NULL),
    (1427, 1, 'triggered', 'become_monarch', 0, 'you', 1, NULL, NULL);

-- Illusion: a blue Illusion creature token whose power and toughness are set as it is created
-- (Skyclave Apparition).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3090, 'Illusion', '', 0, 0);
INSERT INTO card_types (card_id, type) VALUES (3090, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3090, 'Illusion');
INSERT INTO token_cards (card_id, colors) VALUES (3090, 'U');

-- Skyclave Apparition: When this creature enters, exile up to one target nonland, nontoken
-- permanent you don't control with mana value 4 or less. / When this creature leaves the
-- battlefield, the exiled card's owner creates an X/X blue Illusion creature token, where X is the
-- mana value of the exiled card.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1030, 1, 'enters', 'self'), (1030, 2, 'leaves_battlefield', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, link, token_card_id) VALUES
    (1030, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland nontoken opponent_controls mv<=4', 1,
     'exiled_with_source', NULL),
    (1030, 1, 'triggered', 'create_linked_token', 0, 'none', 2, NULL, NULL, NULL, 3090);

-- Leyline Binding: Flash / Domain — This spell costs {1} less to cast for each basic land type
-- among lands you control. / When this enchantment enters, exile target nonland permanent an
-- opponent controls until this enchantment leaves the battlefield.
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1059, 1, 'domain_cost_reduction', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1059, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, link)
    VALUES (1059, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland opponent_controls', 'until_source_leaves');

-- Displacer Kitten: Avoidance — Whenever you cast a noncreature spell, exile up to one target
-- nonland permanent you control, then return that card to the battlefield under its owner's control.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1081, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional)
    VALUES (1081, 1, 'triggered', 'exile_return', 0, 'permanent', 1, 'nonland you_control', 1);

-- Phelia, Exuberant Shepherd: Flash / Whenever Phelia attacks, exile up to one other target
-- nonland permanent. At the beginning of the next end step, return that card to the battlefield
-- under its owner's control. If it entered under your control, put a +1/+1 counter on Phelia.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1014, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional, then_delayed, condition, counter_kind) VALUES
    (1014, 1, 'triggered', 'exile', 0, 'permanent', 1, 'another nonland', 1, 1, NULL, NULL),
    (1014, 1, 'delayed', 'return_it', 0, 'none', 1, NULL, NULL, NULL, NULL, NULL),
    (1014, 2, 'delayed', 'put_counters', 1, 'self', 1, NULL, NULL, NULL, 'it_returned_to_you', '+1/+1');
-- Stage 7 part 4 (lane K)
-- Graveyard recursion and finishers: escape, persist, infect, "shuffle into its owner's library",
-- protection from colored spells, abilities activated from the graveyard and Yawgmoth's Will.

-- Wurm: a 5/5 green Wurm creature token with trample (Worldspine Wurm).
-- Red Elemental: a 1/1 red Elemental creature token (Seasoned Pyromancer).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3070, 'Wurm', '', 5, 5),
    (3071, 'Red Elemental', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3070, 'Creature'), (3071, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3070, 'Wurm'), (3071, 'Elemental');
INSERT INTO card_keywords (card_id, keyword) VALUES (3070, 'trample');
INSERT INTO token_cards (card_id, colors) VALUES (3070, 'G'), (3071, 'R');

-- Uro, Titan of Nature's Wrath: When Uro enters, sacrifice it unless it escaped. / Whenever Uro
-- enters or attacks, you gain 3 life and draw a card, then you may put a land card from your hand
-- onto the battlefield. / Escape—{G}{G}{U}{U}, Exile five other cards from your graveyard.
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

-- Phlage, Titan of Fire's Fury: When Phlage enters, sacrifice it unless it escaped. / Whenever
-- Phlage enters or attacks, it deals 3 damage to any target and you gain 3 life. /
-- Escape—{R}{R}{W}{W}, Exile five other cards from your graveyard.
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

-- Woodfall Primus: Trample / When this creature enters, destroy target noncreature permanent. /
-- Persist (the persist keyword adds its trigger).
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1295, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1295, 1, 'triggered', 'destroy', 0, 'permanent', 1, 'noncreature');

-- Worldspine Wurm: Trample / When this creature dies, create three 5/5 green Wurm creature tokens
-- with trample. / When this card is put into a graveyard from anywhere, shuffle it into its
-- owner's library.
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone) VALUES
    (1296, 1, 'leaves_battlefield', 'self', 'graveyard'),
    (1296, 2, 'put_into_graveyard', 'self', NULL);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1296, 1, 'triggered', 'create_token', 3, 'you', 1, 3070),
    (1296, 1, 'triggered', 'shuffle_it_into_library', 0, 'none', 2, NULL);

-- Blightsteel Colossus: Trample, infect, indestructible / If Blightsteel Colossus would be put
-- into a graveyard from anywhere, reveal Blightsteel Colossus and shuffle it into its owner's
-- library instead.
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1311, 1, 'shuffle_into_library_instead');

-- Emrakul, the Aeons Torn: This spell can't be countered. / When you cast this spell, take an
-- extra turn after this one. / Flying, protection from spells that are one or more colors,
-- annihilator 6 / When Emrakul is put into a graveyard from anywhere, its owner shuffles their
-- graveyard into their library. Annihilator 6 is "Whenever this creature attacks, defending player
-- sacrifices six permanents" (rule 702.86a).
INSERT INTO card_keywords (card_id, keyword) VALUES
    (1312, 'cant_be_countered'), (1312, 'protection_from_colored_spells');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1312, 1, 'cast', 'self'), (1312, 2, 'attacks', 'self'), (1312, 3, 'put_into_graveyard', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1312, 1, 'triggered', 'extra_turn', 0, 'you', 1),
    (1312, 1, 'triggered', 'sacrifice', 6, 'each_opponent', 2),
    (1312, 1, 'triggered', 'owner_shuffles_graveyard', 0, 'none', 3);

-- Seasoned Pyromancer: When this creature enters, discard two cards, then draw two cards. For
-- each nonland card discarded this way, create a 1/1 red Elemental creature token. / {3}{R}{R},
-- Exile this card from your graveyard: Create two 1/1 red Elemental creature tokens.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1214, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard)
    VALUES (1214, 1, '{3}{R}{R}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, token_card_id) VALUES
    (1214, 1, 'triggered', 'discard', 2, 'you', 1, NULL, NULL),
    (1214, 2, 'triggered', 'draw', 2, 'you', 1, NULL, NULL),
    (1214, 3, 'triggered', 'create_token', 0, 'you', 1, 'discarded_nonland', 3071),
    (1214, 1, 'activated', 'create_token', 2, 'you', 1, NULL, 3071);

-- Yawgmoth's Will: Until end of turn, you may play lands and cast spells from your graveyard. /
-- If a card would be put into your graveyard from anywhere this turn, exile that card instead.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1184, 1, 'cast', 'play_from_graveyard', 0, 'you'),
    (1184, 2, 'cast', 'exile_instead_of_graveyard', 0, 'you');
-- Stage 7 part 4 (lane J): mana rocks and artifact abilities.

-- Manifold Key: {1}, {T}: Untap another target artifact. / {3}, {T}: Target creature can't be
-- blocked this turn.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source)
    VALUES (1341, 1, '{1}', 1), (1341, 2, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1341, 1, 'activated', 'untap', 0, 'permanent', 1, 'another artifact'),
    (1341, 1, 'activated', 'cant_be_blocked', 0, 'creature', 2, NULL);

-- City of Traitors: When you play another land, sacrifice this land. / {T}: Add {C}{C}.
UPDATE cards SET produces = '{C}{C}' WHERE id = 1526;
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES (1526, 1, 'plays_land', 'another', 'you');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1526, 1, 'triggered', 'sacrifice_source', 0, 'none', 1);

-- Mana Crypt: At the beginning of your upkeep, flip a coin. If you lose the flip, this artifact
-- deals 3 damage to you. / {T}: Add {C}{C}.
UPDATE cards SET produces = '{C}{C}' WHERE id = 1323;
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1323, 1, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (1323, 1, 'triggered', 'flip_coin', 0, 'you', 1, NULL),
    (1323, 2, 'triggered', 'damage', 3, 'you', 1, 'lost_flip');

-- Mana Vault: This artifact doesn't untap during your untap step. / At the beginning of your
-- upkeep, you may pay {4}. If you do, untap this artifact. / At the beginning of your draw step,
-- if this artifact is tapped, it deals 1 damage to you. / {T}: Add {C}{C}{C}.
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

-- The One Ring (legendary): Indestructible / When The One Ring enters, if you cast it, you gain
-- protection from everything until your next turn. / At the beginning of your upkeep, you lose 1
-- life for each burden counter on The One Ring. / {T}: Put a burden counter on The One Ring, then
-- draw a card for each burden counter on The One Ring.
-- ("If you cast it" is entering from the stack: a permanent spell's controller is who cast it.)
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

-- Coalition Relic: {T}: Add one mana of any color. / {T}: Put a charge counter on this artifact. /
-- At the beginning of your first main phase, remove all charge counters from this artifact. Add
-- one mana of any color for each charge counter removed this way.
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1363, 1, '{W}|{U}|{B}|{R}|{G}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1363, 2, '', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1363, 3, 'step_begins', 'any', 'you', 'main1');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, mana) VALUES
    (1363, 1, 'activated', 'put_counters', 1, 'self', 2, 'charge', NULL),
    (1363, 1, 'triggered', 'remove_counters_for_mana', 0, 'self', 3, 'charge', '{W}|{U}|{B}|{R}|{G}');

-- The Mightstone and Weakstone (legendary): When The Mightstone and Weakstone enters, choose one --
-- Draw two cards. / Target creature gets -5/-5 until end of turn. / {T}: Add {C}{C}. This mana
-- can't be spent to cast nonartifact spells. (Melds with Urza, Lord Protector: reminder text; the
-- melding is Urza's ability, and Urza isn't in the cube.)
-- The modes are an "up to one target" row and a row that happens when no target was chosen.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1371, 1, 'enters', 'self');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, spend_restriction)
    VALUES (1371, 2, '{C}{C}', 'not_nonartifact_spells');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_power, continuous_toughness, target_optional, condition) VALUES
    (1371, 1, 'triggered', 'apply_continuous', 0, 'creature', 1, 'adjust_stats', -5, -5, 1, NULL),
    (1371, 2, 'triggered', 'draw', 2, 'you', 1, NULL, NULL, NULL, NULL, 'no_target_chosen');

-- Umezawa's Jitte (legendary): Whenever equipped creature deals combat damage, put two charge
-- counters on Umezawa's Jitte. / Remove a charge counter from Umezawa's Jitte: Choose one --
-- Equipped creature gets +2/+2 until end of turn. / Target creature gets -1/-1 until end of turn. /
-- You gain 2 life. / Equip {2}
-- (The modal ability is three abilities with the same cost, one for each mode.)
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

-- Vivi Ornitier (legendary): {0}: Add X mana in any combination of {U} and/or {R}, where X is Vivi
-- Ornitier's power. Activate only during your turn and only once each turn. / Whenever you cast a
-- noncreature spell, put a +1/+1 counter on Vivi Ornitier and it deals 1 damage to each opponent.
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, tap_source, produces, condition, variable,
                                 once_per_turn)
    VALUES (1418, 1, '{0}', 0, '{U}|{R}', 'your_turn', 'source_power', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1418, 2, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind) VALUES
    (1418, 1, 'triggered', 'put_counters', 1, 'self', 2, '+1/+1'),
    (1418, 2, 'triggered', 'damage', 1, 'each_opponent', 2, NULL);

-- Loot, the Pathfinder (legendary): Double strike, vigilance, haste / Exhaust -- {G}, {T}: Add
-- three mana of any one color. / Exhaust -- {U}, {T}: Draw three cards. / Exhaust -- {R}, {T}:
-- Loot deals 3 damage to any target. (Activate each exhaust ability only once.)
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, produces, exhaust)
    VALUES (1443, 1, '{G}', '{W}{W}{W}|{U}{U}{U}|{B}{B}{B}|{R}{R}{R}|{G}{G}{G}', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, exhaust)
    VALUES (1443, 2, '{U}', 1, 1), (1443, 3, '{R}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1443, 1, 'activated', 'draw', 3, 'you', 2),
    (1443, 1, 'activated', 'damage', 3, 'any', 3);

-- Chrome Mox: Imprint -- When this artifact enters, you may exile a nonartifact, nonland card from
-- your hand. / {T}: Add one mana of any of the exiled card's colors.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1319, 2, 'enters', 'self');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, variable)
    VALUES (1319, 1, '{W}|{U}|{B}|{R}|{G}', 'imprinted_colors');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, look_filter, link)
    VALUES (1319, 1, 'triggered', 'exile_chosen', 1, 'you', 2, 1, 'nonartifact nonland', 'exiled_with_source');

-- Mox Diamond: If this artifact would enter, you may discard a land card instead. If you do, put
-- this artifact onto the battlefield. If you don't, put it into its owner's graveyard. / {T}: Add
-- one mana of any color.
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (1325, 1, 'discard_land_or_graveyard', 0);
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1325, 1, '{W}|{U}|{B}|{R}|{G}');

-- Candelabra of Tawnos: {X}, {T}: Untap X target lands.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1334, 1, '{X}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, targets_x)
    VALUES (1334, 1, 'activated', 'untap', 0, 'permanent', 1, 'land', 1);

-- Stage 7 part 5 (lane O): channel lands, Lhurgoyfs and voting.
-- Boseiju, Who Endures: {T}: Add {G}. / Channel — {1}{G}, Discard this card: Destroy target
-- artifact, enchantment, or nonbasic land an opponent controls. That player may search their
-- library for a land card with a basic land type, put it onto the battlefield, then shuffle. This
-- ability costs {1} less to activate for each legendary creature you control.
UPDATE cards SET produces = '{G}' WHERE id = 1524;
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, cost_reduction_filter)
    VALUES (1524, 1, '{1}{G}', 1, 'legendary creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          search_type, search_subtype, search_destination, optional) VALUES
    (1524, 1, 'activated', 'destroy', 0, 'permanent', 1,
     'artifact opponent_controls|enchantment opponent_controls|nonbasic land opponent_controls', NULL, NULL, NULL, NULL),
    (1524, 2, 'activated', 'search_library', 0, 'target_controller', 1, NULL, 'Land',
     'Plains|Island|Swamp|Mountain|Forest', 'battlefield', 1);

-- Otawara, Soaring City: {T}: Add {U}. / Channel — {3}{U}, Discard this card: Return target
-- artifact, creature, enchantment, or planeswalker to its owner's hand. This ability costs {1}
-- less to activate for each legendary creature you control.
UPDATE cards SET produces = '{U}' WHERE id = 1538;
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, cost_reduction_filter)
    VALUES (1538, 1, '{3}{U}', 1, 'legendary creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1538, 1, 'activated', 'return_to_hand', 0, 'permanent', 1, 'artifact|creature|enchantment|planeswalker');

-- Barrowgoyf: Deathtouch, lifelink / Barrowgoyf's power is equal to the number of card types among
-- cards in all graveyards and its toughness is equal to that number plus 1. / Whenever this
-- creature deals combat damage to a player, you may mill that many cards. If you do, you may put a
-- creature card from among them into your hand.
INSERT INTO card_static_abilities (card_id, position, effect, affects, amount)
    VALUES (1143, 1, 'stats_equal_graveyard_types', 'self', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1143, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, look_take,
                          look_filter, look_optional, look_rest, optional)
    VALUES (1143, 1, 'triggered', 'look_take', 0, 'you', 1, 'event_amount', 1, 'creature', 1, 'mill', 1);

-- Pyrogoyf: Pyrogoyf's power is equal to the number of card types among cards in all graveyards
-- and its toughness is equal to that number plus 1. / Whenever this creature or another Lhurgoyf
-- creature you control enters, that creature deals damage equal to its power to any target.
INSERT INTO card_static_abilities (card_id, position, effect, affects, amount)
    VALUES (1220, 1, 'stats_equal_graveyard_types', 'self', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1220, 1, 'enters', 'any', 'Lhurgoyf creature you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1220, 1, 'triggered', 'event_object_damage', 0, 'any', 1);

-- Council's Judgment: Will of the council — Starting with you, each player votes for a nonland
-- permanent you don't control. Exile each permanent with the most votes or tied for most votes.
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter)
    VALUES (1051, 1, 'cast', 'vote_exile', 0, 'none', 'nonland');

-- Stage 7 part 5 (lane M): Auras (docs/aura-design.md).
-- Animate Dead: Enchant creature card in a graveyard / When this Aura enters, if it's on the
-- battlefield, it loses "enchant creature card in a graveyard" and gains "enchant creature put onto
-- the battlefield with this Aura." Return enchanted creature card to the battlefield under your
-- control and attach this Aura to it. When this Aura leaves the battlefield, that creature's
-- controller sacrifices it. / Enchanted creature gets -1/-0.
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (1188, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, -1, 0);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1188, 1, 'enters', 'self'), (1188, 2, 'leaves_battlefield', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1188, 1, 'cast', 'enchant', 0, 'graveyard_creature', 1),
    (1188, 1, 'triggered', 'return_and_attach', 0, 'none', 1),
    (1188, 1, 'triggered', 'sacrifice_returned', 0, 'none', 2);

-- Necromancy: You may cast this spell as though it had flash. If you cast it any time a sorcery
-- couldn't have been cast, the controller of the permanent it becomes sacrifices it at the
-- beginning of the next cleanup step. / When this enchantment enters, if it's on the battlefield,
-- it becomes an Aura with "enchant creature put onto the battlefield with Necromancy." Put target
-- creature card from a graveyard onto the battlefield under your control and attach this
-- enchantment to it. When this enchantment leaves the battlefield, that creature's controller
-- sacrifices it.
INSERT INTO card_keywords (card_id, keyword) VALUES (1189, 'flash_sacrifice');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1189, 1, 'enters', 'self'), (1189, 2, 'leaves_battlefield', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1189, 1, 'triggered', 'return_and_attach', 0, 'graveyard_creature', 1),
    (1189, 1, 'triggered', 'sacrifice_returned', 0, 'none', 2);

-- Rebel: a 2/2 red Rebel creature token (For Mirrodin!).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3440, 'Rebel', '', 2, 2);
INSERT INTO card_types (card_id, type) VALUES (3440, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3440, 'Rebel');
INSERT INTO token_cards (card_id, colors) VALUES (3440, 'R');

-- Glimmer Lens: For Mirrodin! (When this Equipment enters, create a 2/2 red Rebel creature token,
-- then attach this to it.) / Whenever equipped creature and at least one other creature attack,
-- draw a card. / Equip {1}{W}
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1054, 1, '{1}{W}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, min_attackers) VALUES
    (1054, 1, 'enters', 'self', 0), (1054, 2, 'attacks', 'attached', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id) VALUES
    (1054, 1, 'triggered', 'create_token_attach', 1, 'you', 1, NULL, 3440),
    (1054, 1, 'triggered', 'draw', 1, 'you', 2, NULL, NULL),
    (1054, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL);

-- Stage 7 part 5 (lane N): modal triggered abilities and Sagas.
-- Territorial Kavu: Domain — Territorial Kavu's power and toughness are each equal to the number
-- of basic land types among lands you control. / Whenever this creature attacks, choose one —
-- • Discard a card. If you do, draw a card. • Exile up to one target card from a graveyard.
-- "If you do, draw a card": as many cards as it discarded (none with an empty hand).
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1396, 1, 'stats_equal_domain', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1396, 1, 'attacks', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (1396, 'triggered', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, amount_from,
                          target_optional) VALUES
    (1396, 1, 'triggered', 'discard', 1, 'you', 1, 1, NULL, NULL),
    (1396, 2, 'triggered', 'draw', 0, 'you', 1, 1, 'discarded', NULL),
    (1396, 3, 'triggered', 'exile_graveyard_card', 0, 'graveyard_card', 1, 2, NULL, 1);

-- (Cosmogrand Zenith is with lane L's cards above; its modes are a card_ability_modes row.)

-- Fable of the Mirror-Breaker // Reflection of Kiki-Jiki: (As this Saga enters and after your
-- draw step, add a lore counter.) I — Create a 2/2 red Goblin Shaman creature token with
-- "Whenever this token attacks, create a Treasure token." II — You may discard up to two cards.
-- If you do, draw that many cards. III — Exile this Saga, then return it to the battlefield
-- transformed under your control. // {1}, {T}: Create a token that's a copy of another target
-- nonlegendary creature you control, except it has haste. Sacrifice it at the beginning of the
-- next end step. Chapter III returns it under its owner's control (the same unless control of
-- the Saga changed).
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

-- The Legend of Roku // Avatar Roku: (As this Saga enters and after your draw step, add a lore
-- counter.) I — Exile the top three cards of your library. Until the end of your next turn, you
-- may play those cards. II — Add one mana of any color. III — Exile this Saga, then return it to
-- the battlefield transformed under your control. // Firebending 4 (Whenever this creature
-- attacks, add {R}{R}{R}{R}. This mana lasts until end of combat.) / {8}: Create a 4/4 red Dragon
-- creature token with flying and firebending 4.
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

-- ---------------------------------------------------------------------------
-- Stage 7 part 6 (lane P): the remaining planeswalkers.
-- ---------------------------------------------------------------------------

-- Oko, Thief of Crowns: +2: Create a Food token. (It's an artifact with "{2}, {T}, Sacrifice this
-- token: You gain 3 life.") / +1: Target artifact or creature loses all abilities and becomes a
-- green Elk creature with base power and toughness 3/3. / −5: Exchange control of target artifact
-- or creature you control and target creature an opponent controls with power 3 or less.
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

-- Tezzeret, Cruel Captain: Whenever an artifact you control enters, put a loyalty counter on
-- Tezzeret. / 0: Untap target artifact or creature. If it's an artifact creature, put a +1/+1
-- counter on it. / −3: Search your library for an artifact card with mana value 1 or less, reveal
-- it, put it into your hand, then shuffle. / −7: You get an emblem with "At the beginning of
-- combat on your turn, put three +1/+1 counters on target artifact you control. If it's not a
-- creature, it becomes a 0/0 Robot artifact creature."
-- "If it's ...": a filter on 'previous_target' is checked as the row resolves; the 0/0 comes
-- before it becomes a creature, so every row still sees a noncreature.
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
-- Ugin, Eye of the Storms: When you cast this spell, exile up to one target permanent that's one
-- or more colors. / Whenever you cast a colorless spell, exile up to one target permanent that's
-- one or more colors. / +2: You gain 3 life and draw a card. / 0: Add {C}{C}{C}. / −11: Search
-- your library for any number of colorless nonland cards, exile them, then shuffle. Until end of
-- turn, you may cast those cards without paying their mana costs.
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

-- Minsc & Boo, Timeless Heroes: When Minsc & Boo enters and at the beginning of your upkeep, you
-- may create Boo, a legendary 1/1 red Hamster creature token with trample and haste. / +1: Put
-- three +1/+1 counters on up to one target creature with trample or haste. / −2: Sacrifice a
-- creature. When you do, Minsc & Boo deals X damage to any target, where X is that creature's
-- power. If the sacrificed creature was a Hamster, draw X cards. / (Can be your commander:
-- nothing in a two-player game.) X is the sacrificed creature's power as it last existed.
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

-- Nissa, Who Shakes the World: Whenever you tap a Forest for mana, add an additional {G}. / +1:
-- Put three +1/+1 counters on up to one target noncreature land you control. Untap it. It becomes
-- a 0/0 Elemental creature with vigilance and haste that's still a land. / −8: You get an emblem
-- with "Lands you control have indestructible." Search your library for any number of Forest
-- cards, put them onto the battlefield tapped, then shuffle.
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

-- Stage 7 part 6 (lane Q): classic spells and creatures.
-- Six: Reach / Whenever Six attacks, mill three cards. You may put a land card from among them into
-- your hand. / During your turn, nonland permanent cards in your graveyard have retrace.
INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, condition) VALUES
    (1280, 1, 'grant_retrace', 'artifact nonland|creature nonland|enchantment nonland|planeswalker nonland',
         'your_turn');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest)
    VALUES (1280, 1, 'triggered', 'look_take', 3, 'you', 1, 1, 'land', 1, 'mill');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1280, 1, 'attacks', 'self');

-- Underworld Breach: Each nonland card in your graveyard has escape. The escape cost is equal to the
-- card's mana cost plus exile three other cards from your graveyard. / At the beginning of the end
-- step, sacrifice this enchantment.
INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, amount)
    VALUES (1248, 1, 'grant_escape', 'nonland', 3);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1248, 1, 'step_begins', 'any', 'any', 'end');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1248, 1, 'triggered', 'sacrifice_source', 0, 'none', 1);

-- Lane Q tokens: a white Spirit (endure makes it N/N), a red Warrior (mobilize) and a black Orc
-- Army (amass Orcs).
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES
    (3520, 'Spirit (endure)', '', 1, 1),
    (3521, 'Warrior', '', 1, 1),
    (3522, 'Orc Army', '', 0, 0);
INSERT INTO card_types (card_id, type) VALUES (3520, 'Creature'), (3521, 'Creature'), (3522, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3520, 'Spirit'), (3521, 'Warrior'), (3522, 'Orc'),
    (3522, 'Army');
INSERT INTO token_cards (card_id, colors) VALUES (3520, 'W'), (3521, 'R'), (3522, 'B');

-- Voice of Victory: Mobilize 2 (Whenever this creature attacks, create two tapped and attacking 1/1
-- red Warrior creature tokens. Sacrifice them at the beginning of the next end step.) / Your
-- opponents can't cast spells during your turn.
INSERT INTO card_static_abilities (card_id, position, effect, player, condition)
    VALUES (1018, 1, 'cant_cast_spells', 'opponent', 'your_turn');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1018, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          token_tapped, token_attacking, then_delayed) VALUES
    (1018, 1, 'triggered', 'create_token', 2, 'you', 1, 3521, 1, 1, 1),
    (1018, 1, 'delayed', 'sacrifice_it', 0, 'none', 1, NULL, NULL, NULL, NULL);

-- Descendant of Storms: Whenever this creature attacks, you may pay {1}{W}. If you do, it endures 1.
-- (Put a +1/+1 counter on it or create a 1/1 white Spirit creature token.)
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1002, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mana, condition,
                          token_card_id) VALUES
    (1002, 1, 'triggered', 'pay_mana', 0, 'you', 1, '{1}{W}', NULL, NULL),
    (1002, 2, 'triggered', 'endure', 1, 'self', 1, NULL, 'if_you_did', 3520);

-- Raffine, Scheming Seer: Flying, ward {1} / Whenever you attack, target attacking creature connives
-- X, where X is the number of attacking creatures. (Draw X cards, then discard X cards. Put a +1/+1
-- counter on that creature for each nonland card discarded this way.)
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

-- Orcish Bowmasters: Flash / When this creature enters and whenever an opponent draws a card except
-- the first one they draw in each of their draw steps, this creature deals 1 damage to any target.
-- Then amass Orcs 1.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, except_first_draw_step) VALUES
    (1141, 1, 'enters', 'self', 'any', 0),
    (1141, 2, 'draws', 'any', 'opponent', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1141, 1, 'triggered', 'damage', 1, 'any', 1, NULL),
    (1141, 2, 'triggered', 'amass', 1, 'you', 1, 3522),
    (1141, 1, 'triggered', 'damage', 1, 'any', 2, NULL),
    (1141, 2, 'triggered', 'amass', 1, 'you', 2, 3522);

-- Balance: Each player chooses a number of lands they control equal to the number of lands
-- controlled by the player who controls the fewest, then sacrifices the rest. Players discard cards
-- and sacrifice creatures the same way.
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter, amount_from) VALUES
    (1048, 1, 'cast', 'sacrifice', 0, 'each_player', 'land', 'over_fewest'),
    (1048, 2, 'cast', 'discard', 0, 'each_player', NULL, 'over_fewest'),
    (1048, 3, 'cast', 'sacrifice', 0, 'each_player', 'creature', 'over_fewest');

-- Tear Asunder: Kicker {1}{B} / Exile target artifact or enchantment. If this spell was kicked,
-- exile target nonland permanent instead. (Two modes, the kicker picking one.)
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1299, 1, 'kicker', '{1}{B}');
INSERT INTO card_modes (card_id, choose_min, choose_max, kicker_picks) VALUES (1299, 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1299, 1, 'cast', 'exile', 0, 'permanent', 'artifact|enchantment', 1),
    (1299, 2, 'cast', 'exile', 0, 'permanent', 'nonland', 2);

-- Thassa's Oracle: When this creature enters, look at the top X cards of your library, where X is
-- your devotion to blue. Put up to one of them on top of your library and the rest on the bottom of
-- your library in a random order. If X is greater than or equal to the number of cards in your
-- library, you win the game.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1066, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, count_filter,
                          look_take, look_optional, look_rest, condition) VALUES
    (1066, 1, 'triggered', 'look_take', 0, 'you', 1, 'devotion', 'blue', 1, 1, 'keep_top', NULL),
    (1066, 2, 'triggered', 'win_game', 0, 'you', 1, NULL, NULL, NULL, NULL, NULL, 'looked_at_library');

-- Subtlety: Flash / Flying / When this creature enters, choose up to one target creature spell or
-- planeswalker spell. Its owner puts it on their choice of the top or bottom of their library. /
-- Evoke—Exile a blue card from your hand.
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter)
    VALUES (1084, 1, 'evoke', 1, 'blue');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional)
    VALUES (1084, 1, 'enters', 'spell_to_library', 0, 'spell', 'creature|planeswalker', 1);

-- Flash: You may put a creature card from your hand onto the battlefield. If you do, sacrifice it
-- unless you pay its mana cost reduced by {2}.
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter) VALUES
    (1103, 1, 'cast', 'put_from_hand', 1, 'you', 'creature'),
    (1103, 2, 'cast', 'sacrifice_put_unless_pays', 2, 'you', NULL);

-- Atraxa, Grand Unifier: Flying, vigilance, deathtouch, lifelink / When Atraxa enters, reveal the top
-- ten cards of your library. For each card type, you may put a card of that type from among the
-- revealed cards into your hand. Put the rest on the bottom of your library in a random order.
-- (Seven card types exist in this game; a card counts for only one of its types.)
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1449, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_optional,
                          look_rest, look_one_per_type)
    VALUES (1449, 1, 'triggered', 'look_take', 10, 'you', 1, 7, 1, 'bottom_random', 1);

-- Stage 7 part 6 (lane R): Equipment and attachments.
-- Tokens (names are unique; the Construct token 3006 is taken): a 0/0 black Phyrexian Germ (living
-- weapon); Urza's Saga's 0/0 Construct with "This token
-- gets +1/+1 for each artifact you control"; a 2/2 green Cat; a 4/4 Construct with flying and haste.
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

-- Nettlecyst: Living weapon (When this Equipment enters, create a 0/0 black Phyrexian Germ creature
-- token, then attach this to it.) / Equipped creature gets +1/+1 for each artifact and/or
-- enchantment you control. / Equip {2}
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

-- Kaldra Compleat: Living weapon / Indestructible / Equipped creature gets +5/+5 and has first
-- strike, trample, indestructible, haste, and "Whenever this creature deals combat damage to a
-- creature, exile that creature." / Equip {7}
-- (The granted trigger is the Equipment's, about the creature it equips: the same while attached.)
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

-- Sword of the Meek: Equipped creature gets +1/+2. / Equip {2} / Whenever a 1/1 creature you control
-- enters, you may return this card from your graveyard to the battlefield, then attach it to that
-- creature. (A graveyard ability: it works only while the card is in its owner's graveyard.)
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_power,
                                   continuous_toughness)
    VALUES (1353, 1, 'adjust_stats', 'attached', 'adjust_stats', 1, 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1353, 1, '{2}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_graveyard) VALUES
    (1353, 2, 'enters', 'another', 'creature you_control power>=1 power<=1 toughness>=1 toughness<=1', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, optional)
    VALUES (1353, 1, 'activated', 'attach', 0, 'creature', 1, 'you_control', NULL),
           (1353, 1, 'triggered', 'return_self_attach', 0, 'none', 2, NULL, 1);

-- Iron Man Armor: When this Equipment enters, attach it to target creature you control. / Equipped
-- creature gets +2/+1 and has flying. / {2}: If this Equipment isn't a creature, it becomes a 0/0
-- Construct Hero artifact creature with flying and "This creature gets +1/+1 for each artifact you
-- control" until end of turn. / Equip {2}
-- (It becomes a creature last, so each row still sees a noncreature; then it is unattached.)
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

-- Lion Sash: {W}: Exile target card from a graveyard. If it was a permanent card, put a +1/+1 counter
-- on this permanent. / Equipped creature gets +1/+1 for each +1/+1 counter on this Equipment. /
-- Reconfigure {2} ({2}: Attach to target creature you control; or unattach from a creature.
-- Reconfigure only as a sorcery. While attached, this isn't a creature.)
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

-- Thieving Skydiver: Kicker {X}. X can't be 0. / Flying / When this creature enters, if it was
-- kicked, gain control of target artifact with mana value X or less. If that artifact is an
-- Equipment, attach it to this creature. ("If it was kicked": its X is at least 1.)
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1068, 1, 'kicker', '{X}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, min_source_x) VALUES (1068, 1, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1068, 1, 'triggered', 'change_control', 0, 'permanent', 1, 'artifact mv<=x'),
    (1068, 2, 'triggered', 'attach_to_source', 0, 'previous_target', 1, NULL);

-- Tony Stark: {1}, {T}: Look at the top four cards of your library. You may reveal an artifact card
-- from among them and put it into your hand. Put the rest on the bottom of your library in a random
-- order. / {4}{U}{R}: Transform Tony Stark. Activate only as a sorcery.
-- The Invincible Iron Man: Flying, haste / At the beginning of combat on your turn, you may put an
-- artifact card from your hand onto the battlefield. If it's an Equipment, attach it to The
-- Invincible Iron Man.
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

-- Esika's Chariot: When this Vehicle enters, create two 2/2 green Cat creature tokens. / Whenever this
-- Vehicle attacks, create a token that's a copy of target token you control. / Crew 4
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, crew) VALUES (1304, 3, '', 4);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1304, 1, 'enters', 'self'), (1304, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          token_card_id, continuous_operation, continuous_argument) VALUES
    (1304, 1, 'triggered', 'create_token', 2, 'you', 1, NULL, 3542, NULL, NULL),
    (1304, 1, 'triggered', 'create_token_copy', 0, 'permanent', 2, 'token you_control', NULL, NULL, NULL),
    (1304, 1, 'activated', 'apply_continuous', 0, 'self', 3, NULL, NULL, 'add_type', 'Creature');

-- The Fantasticar: Flying / Whenever you cast a noncreature spell, you may have The Fantasticar become
-- an artifact creature until end of turn. / Whenever you cast your fourth noncreature spell each
-- turn, you may sacrifice The Fantasticar. If you do, create four 4/4 colorless Construct artifact
-- creature tokens with flying and haste.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, nth_this_turn, nth_noncreature)
    VALUES (1368, 1, 'cast', 'any', 'you', 'noncreature', 0, 0),
           (1368, 2, 'cast', 'any', 'you', 'noncreature', 4, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition,
                          token_card_id, continuous_operation, continuous_argument) VALUES
    (1368, 1, 'triggered', 'apply_continuous', 0, 'self', 1, 1, NULL, NULL, 'add_type', 'Creature'),
    (1368, 1, 'triggered', 'sacrifice_source', 0, 'none', 2, 1, NULL, NULL, NULL, NULL),
    (1368, 2, 'triggered', 'create_token', 4, 'you', 2, NULL, 'if_you_did', 3543, NULL, NULL);

-- Urza's Saga: (As this Saga enters and after your draw step, add a lore counter. Sacrifice after
-- III.) I — This Saga gains "{T}: Add {C}." II — This Saga gains "{2}, {T}: Create a 0/0 colorless
-- Construct artifact creature token with 'This token gets +1/+1 for each artifact you control.'"
-- III — Search your library for an artifact card with mana cost {0} or {1}, put it onto the
-- battlefield, then shuffle. (Its gained abilities are its own rows with a `gained` key.)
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

-- ---------------------------------------------------------------------------
-- Stage 7 part 6 (lane S): copy effects and token makers (tests/cube_stage7v_tests.cpp)
-- ---------------------------------------------------------------------------

-- Phyrexian Metamorph: ({U/P} can be paid with either {U} or 2 life.) You may have this creature
-- enter as a copy of any artifact or creature on the battlefield, except it's an artifact in
-- addition to its other types.
INSERT INTO card_copy_entries (card_id, copy_from, filter, add_type)
    VALUES (1083, 'battlefield', 'artifact|creature', 'Artifact');

-- Superior Spider-Man (Kavaero, Mind-Bitten in the list): Mind Swap — You may have Superior
-- Spider-Man enter as a copy of any creature card in a graveyard, except his name is Superior
-- Spider-Man and he's a 4/4 Spider Human Hero in addition to his other types. When you do, exile
-- that card. (The loader adds the reflexive exile.)
INSERT INTO card_copy_entries (card_id, copy_from, filter, keep_name, keep_stats, add_own_subtypes, exile_copied)
    VALUES (1386, 'graveyard', 'creature', 1, 1, 1, 1);

-- Fractured Identity: Exile target nonland permanent. Each player other than its controller
-- creates a token that's a copy of it.
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          copy_for_others) VALUES
    (1380, 1, 'cast', 'exile', 0, 'permanent', 1, 'nonland', NULL),
    (1380, 2, 'cast', 'create_token_copy', 0, 'previous_target', 1, NULL, 1);

-- Saheeli, Sublime Artificer: Whenever you cast a noncreature spell, create a 1/1 colorless Servo
-- artifact creature token. / −2: Target artifact you control becomes a copy of another target
-- artifact or creature you control until end of turn, except it's an artifact in addition to its
-- other types.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1417, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1417, 2, -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_group, token_card_id, copy_add_type) VALUES
    (1417, 1, 'triggered', 'create_token', 1, 'you', 1, NULL, NULL, 3004, NULL),
    (1417, 1, 'activated', 'become_copy', 1, 'permanent', 2, 'artifact you_control', 1, NULL, NULL),
    (1417, 2, 'activated', 'become_copy', 0, 'permanent', 2, 'artifact you_control|creature you_control', 1,
         NULL, 'Artifact');

-- Vaultborn Tyrant: Trample / Whenever this creature or another creature you control with power 4 or
-- greater enters, you gain 3 life and draw a card. / When this creature dies, if it's not a token,
-- create a token that's a copy of it, except it's an artifact in addition to its other types.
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

-- Ultron, Artificial Malevolence: Whenever another nontoken artifact you control enters, you may
-- pay {2}. If you do, create a token that's a copy of it. If the token isn't a creature, it
-- becomes a 2/2 Robot Villain creature in addition to its other types. (Each "becomes" row checks
-- that it isn't a creature; the row that makes it one is last.)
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

-- Shifting Woodland: This land enters tapped unless you control a Forest. / {T}: Add {G}. /
-- Delirium — {2}{G}{G}: This land becomes a copy of target permanent card in your graveyard until
-- end of turn. Activate only if there are four or more card types among cards in your graveyard.
INSERT INTO card_zone_replacements (card_id, position, kind, subtype)
    VALUES (1543, 1, 'enter_tapped_unless_control_subtype', 'Forest');
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1543, 1, '{G}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, condition)
    VALUES (1543, 2, '{2}{G}{G}', 'delirium');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1543, 1, 'activated', 'become_copy', 0, 'own_graveyard_permanent', 2);

-- Stage 7 part 6 (lane T): creatures with counters, triggers and small statics

-- The Wondrous Wasp: Flash / Flying / Wasp's Sting — When The Wondrous Wasp enters, tap up to one
-- target creature. It loses all abilities for as long as The Wondrous Wasp remains on the
-- battlefield.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1067, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional,
                          continuous_operation, duration) VALUES
    (1067, 1, 'triggered', 'tap', 0, 'creature', 1, 1, NULL, NULL),
    (1067, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'remove_abilities', 'while_source');

-- Headliner Scarlett: Haste / When Headliner Scarlett enters, creatures target player controls can't
-- block this turn. / At the beginning of your upkeep, exile the top card of your library face down.
-- You may look at and play that card this turn.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step) VALUES
    (1219, 1, 'enters', 'self', 'any', NULL),
    (1219, 2, 'step_begins', 'any', 'you', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_play,
                          exiled_face_down) VALUES
    (1219, 1, 'triggered', 'cant_block', 0, 'player', 1, NULL, NULL),
    (1219, 1, 'triggered', 'exile_library_top', 1, 'you', 2, 'play', 1);

-- Sowing Mycospawn: Devoid / Kicker {1}{C} / When you cast this spell, search your library for a land
-- card, put it onto the battlefield, then shuffle. / When you cast this spell, if it was kicked,
-- exile target land.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1290, 1, 'kicker', '{1}{C}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_kicked) VALUES
    (1290, 1, 'cast', 'self', 0),
    (1290, 2, 'cast', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_type,
                          search_destination, target_filter) VALUES
    (1290, 1, 'triggered', 'search_library', 0, 'you', 1, 'Land', 'battlefield', NULL),
    (1290, 1, 'triggered', 'exile', 0, 'permanent', 2, NULL, NULL, 'land');

-- Death-Greeter's Champion: Dash {3}{R} / Backup 1 (When this creature enters, put a +1/+1 counter
-- on target creature. If that's another creature, it gains the following ability until end of
-- turn.) / Double strike
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1208, 1, 'dash', '{3}{R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1208, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, condition,
                          continuous_operation, continuous_argument) VALUES
    (1208, 1, 'triggered', 'put_counters', 1, 'creature', 1, '+1/+1', NULL, NULL, NULL),
    (1208, 2, 'triggered', 'apply_continuous', 0, 'previous_target', 1, NULL, 'another_target', 'grant_keyword',
         'double_strike');

-- Thundertrap Trainer: Offspring {4} (You may pay an additional {4} as you cast this spell. If you
-- do, when this creature enters, create a 1/1 token copy of it.) / When this creature enters, look at
-- the top four cards of your library. You may reveal a noncreature, nonland card from among them and
-- put it into your hand. Put the rest on the bottom of your library in a random order.
-- Offspring is a kicker; its trigger is an enters trigger with if_kicked.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1069, 1, 'kicker', '{4}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_kicked) VALUES
    (1069, 1, 'enters', 'self', 0),
    (1069, 2, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_optional, look_rest, copy_power, copy_toughness) VALUES
    (1069, 1, 'triggered', 'look_take', 4, 'you', 1, 1, 'noncreature nonland', 1, 'bottom_random', NULL, NULL),
    (1069, 1, 'triggered', 'create_token_copy', 0, 'self', 2, NULL, NULL, NULL, NULL, 1, 1);

-- Guide of Souls: Whenever another creature you control enters, you gain 1 life and get {E} (an
-- energy counter). / Whenever you attack, you may pay {E}{E}{E}. When you do, put two +1/+1 counters
-- and a flying counter on target attacking creature. It becomes an Angel in addition to its other
-- types.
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

-- Galvanic Discharge: Choose target creature or planeswalker. You get {E}{E}{E} (three energy
-- counters), then you may pay any amount of {E}. Galvanic Discharge deals that much damage to that
-- permanent.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from) VALUES
    (1227, 1, 'cast', 'get_energy', 3, 'you', NULL, NULL),
    (1227, 2, 'cast', 'pay_energy', 0, 'you', NULL, NULL),
    (1227, 3, 'cast', 'damage', 0, 'permanent', 'creature|planeswalker', 'energy_paid');

-- Broadside Bombardiers: Menace, haste / Boast — Sacrifice another creature or artifact: This
-- creature deals damage equal to 2 plus the sacrificed permanent's mana value to any target.
-- (Activate only if this creature attacked this turn and only once each turn.)
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice, sacrifice_filter, condition, once_each_turn)
    VALUES (1207, 1, 'another', 'creature|artifact', 'attacked_this_turn', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from)
    VALUES (1207, 1, 'activated', 'damage', 2, 'any', 1, 'plus_sacrificed');

-- Alpha Deathclaw: Menace, trample / When this creature enters or becomes monstrous, destroy target
-- permanent. / {5}{B}{G}: Monstrosity 4.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1425, 1, 'enters', 'self'), (1425, 2, 'becomes_monstrous', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1425, 3, '{5}{B}{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1425, 1, 'triggered', 'destroy', 0, 'permanent', 1),
    (1425, 2, 'triggered', 'destroy', 0, 'permanent', 2),
    (1425, 1, 'activated', 'monstrosity', 4, 'self', 3);

-- Inti, Seneschal of the Sun: Whenever you attack, you may discard a card. When you do, put a +1/+1
-- counter on target attacking creature. It gains trample until end of turn. / Whenever you discard
-- one or more cards, exile the top card of your library. You may play that card until your next end
-- step.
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

-- Forensic Gadgeteer: Whenever you cast an artifact spell, investigate. / Activated abilities of
-- artifacts you control cost {1} less to activate. This effect can't reduce the mana in that cost to
-- less than one mana. (Mana abilities aren't included: see the plan's lane T limits.)
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1073, 1, 'cast', 'any', 'you', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1073, 1, 'triggered', 'create_token', 1, 'you', 1, 3001);
INSERT INTO card_static_abilities (card_id, position, effect, amount, object_filter)
    VALUES (1073, 1, 'ability_cost_reduction', 1, 'artifact');

-- Does Machines: When this Class enters, mill two cards, draw two cards, then discard two cards. /
-- {1}{U}: Level 2 / When this Class becomes level 2, return up to two target artifact cards from
-- your graveyard to your hand. / {4}{U}: Level 3 / At the beginning of combat on your turn, put
-- three +1/+1 counters on target artifact you control. If it isn't a creature, it becomes a 0/0
-- Robot creature in addition to its other types.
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

-- Screaming Nemesis: Haste / Whenever this creature is dealt damage, it deals that much damage to any
-- other target. If a player is dealt damage this way, they can't gain life for the rest of the game.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1213, 1, 'dealt_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, amount_from)
    VALUES (1213, 1, 'triggered', 'damage', 0, 'any', 1, 'another', 'event_amount'),
           (1213, 2, 'triggered', 'no_life_gain', 0, 'previous_target', 1, NULL, NULL);

-- Caustic Bronco: Whenever this creature attacks, reveal the top card of your library and put it into
-- your hand. You lose life equal to that card's mana value if this creature isn't saddled.
-- Otherwise, each opponent loses that much life. / Saddle 3
INSERT INTO card_activated_abilities (card_id, ability_index, crew, saddle) VALUES (1136, 2, 3, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1136, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, condition)
    VALUES (1136, 1, 'triggered', 'top_to_hand', 1, 'you', 1, NULL, NULL),
           (1136, 2, 'triggered', 'lose_life', 0, 'you', 1, 'moved_mana_value', 'source_not_saddled'),
           (1136, 3, 'triggered', 'lose_life', 0, 'opponent', 1, 'moved_mana_value', 'source_saddled'),
           (1136, 1, 'activated', 'become_saddled', 0, 'self', 2, NULL, NULL);

-- Fanatic of Rhonas: {T}: Add {G}. / Ferocious — {T}: Add {G}{G}{G}{G}. Activate only if you control
-- a creature with power 4 or greater. / Eternalize {2}{G}{G} ({2}{G}{G}, Exile this card from your
-- graveyard: Create a token that's a copy of it, except it's a 4/4 black Zombie Snake Druid with no
-- mana cost. Eternalize only as a sorcery.)
UPDATE cards SET produces = '{G}' WHERE id = 1266;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument)
    VALUES (1266, 1, '{G}{G}{G}{G}', 'control_matching', 'creature power>=4');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed, from_graveyard)
    VALUES (1266, 2, '{2}{G}{G}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, copy_power,
                          copy_toughness, copy_no_mana_cost, copy_colors, copy_subtype)
    VALUES (1266, 1, 'activated', 'create_token_copy', 0, 'self', 2, 4, 4, 1, 'B', 'Zombie');

-- Stage 7 part 6 (lane U): named keyword mechanics.
-- Batroc the Leaper: Multikicker {2} / Batroc enters with a +1/+1 counter on him for each time he was
-- kicked. / When Batroc enters, he deals damage equal to his power to each of up to X targets, where X
-- is the number of times he was kicked.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1195, 1, 'multikicker', '{2}');
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (1195, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1195, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from,
                          target_optional, targets_x)
    VALUES (1195, 1, 'triggered', 'damage', 0, 'any', 1, 'source_power', 1, 1);

-- Sicarian Infiltrator: Flash / Squad {2} (As an additional cost to cast this spell, you may pay {2}
-- any number of times. When this creature enters, create that many tokens that are copies of it.) /
-- Benediction of the Omnissiah — When this creature enters, draw a card.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1076, 1, 'squad', '{2}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1076, 1, 'enters', 'self'),
    (1076, 2, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_x) VALUES
    (1076, 1, 'triggered', 'create_token_copy', 0, 'self', 1, 1),
    (1076, 1, 'triggered', 'draw', 1, 'you', 2, NULL);

-- Pest Infestation: Destroy up to X target artifacts and/or enchantments. Create twice X 1/1 black and
-- green Pest creature tokens with "When this token dies, you gain 1 life." (Pest: 3029.)
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional,
                          targets_x, amount_x, amount_multiplier, token_card_id) VALUES
    (1301, 1, 'cast', 'destroy', 0, 'permanent', 'artifact|enchantment', 1, 1, NULL, NULL, NULL),
    (1301, 2, 'cast', 'create_token', 0, 'you', NULL, NULL, NULL, 1, 2, 3029);

-- The Ruinous Wrecking Crew: The Ruinous Wrecking Crew enters with X +1/+1 counters on it. / When The
-- Ruinous Wrecking Crew enters, choose up to X — • Discard a card, then draw a card. • Target opponent
-- loses 2 life. • Destroy target token. • Each player sacrifices a creature of their choice.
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

-- Bloodbraid Challenger: Cascade / Haste / Escape—{3}{R}{G}, Exile three other cards from your graveyard.
-- (The cascade keyword is generated; the loader adds its cast trigger.)
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack, escape_exiles)
    VALUES (1400, '{3}{R}{G}', 0, 3);

-- The companions (rule 702.139): Lurrus, "Each permanent card in your starting deck has mana value 2 or less";
-- Lutri, "Each nonland card in your starting deck has a different name"; Zirda, "Each permanent card in your
-- starting deck has an activated ability".
INSERT INTO card_companions (card_id, condition, amount) VALUES
    (1410, 'permanents_mv_at_most', 2),
    (1415, 'nonland_names_differ', 0),
    (1431, 'permanents_have_activated_abilities', 0);
-- Zirda, the Dawnwaker: Abilities you activate that aren't mana abilities cost {2} less to
-- activate. This effect can't reduce the mana in that cost to less than one mana. / {1}, {T}:
-- Target creature can't block this turn.
INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (1431, 1, 'ability_cost_reduction', 2);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1431, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1431, 1, 'activated', 'cant_block', 0, 'creature', 1);

-- Lutri, the Spellchaser: Flash / When Lutri enters, if you cast it, copy target instant or sorcery
-- spell you control. You may choose new targets for the copy.
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_cast) VALUES (1415, 1, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter)
    VALUES (1415, 1, 'triggered', 'copy_spell', 1, 'spell', 1, 'instant you_control|sorcery you_control');

-- Lurrus of the Dream-Den: Lifelink / Once during each of your turns, you may cast a permanent spell
-- with mana value 2 or less from your graveyard.
INSERT INTO card_static_abilities (card_id, position, effect, spell_filter, condition) VALUES
    (1410, 1, 'grant_graveyard_cast',
         'artifact nonland mv<=2|creature nonland mv<=2|enchantment nonland mv<=2|planeswalker nonland mv<=2',
         'your_turn');

-- Hexdrinker: Level up {1} ({1}: Put a level counter on this. Level up only as a sorcery.) /
-- LEVEL 3-7: 4/4, Protection from instants / LEVEL 8+: 6/6, Protection from everything
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1257, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (1257, 1, 'activated', 'put_counters', 1, 'self', 1, 'level');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_count, condition_max) VALUES
    (1257, 1, 'adjust_stats', 'self', 'set_stats', NULL, 4, 4, 'level', 3, 7),
    (1257, 2, 'grant_keyword', 'self', 'grant_protection', 'instants', NULL, NULL, 'level', 3, 7),
    (1257, 3, 'adjust_stats', 'self', 'set_stats', NULL, 6, 6, 'level', 8, NULL),
    (1257, 4, 'grant_keyword', 'self', 'grant_protection', 'everything', NULL, NULL, 'level', 8, NULL);

-- Kappa Cannoneer: Improvise / Ward {4} / Whenever this creature or another artifact you control
-- enters, put a +1/+1 counter on this creature. It can't be blocked this turn. (The improvise
-- keyword is generated.)
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter) VALUES
    (1089, 1, 'becomes_target', 'self', 'opponent', NULL),
    (1089, 2, 'enters', 'any', 'any', 'artifact you_control');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays, counter_kind) VALUES
    (1089, 1, 'triggered', 'counter', 0, 'targeting_object', 1, '{4}', NULL),
    (1089, 1, 'triggered', 'put_counters', 1, 'self', 2, NULL, '+1/+1'),
    (1089, 2, 'triggered', 'cant_be_blocked', 0, 'self', 2, NULL, NULL);

-- Drone: a 1/1 colorless Drone artifact creature token with flying and "This token can block only
-- creatures with flying." (Pinnacle Emissary).
INSERT INTO cards (id, name, rules_text, power, toughness)
    VALUES (3600, 'Drone', 'Flying. This token can block only creatures with flying.', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3600, 'Artifact'), (3600, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3600, 'Drone');
INSERT INTO token_cards (card_id, colors) VALUES (3600, '');
INSERT INTO card_keywords (card_id, keyword) VALUES (3600, 'flying');
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (3600, 1, 'blocks_only_flying', 'self');

-- Pinnacle Emissary: Whenever you cast an artifact spell, create a 1/1 colorless Drone artifact
-- creature token with flying and "This token can block only creatures with flying." / Warp {U/R}
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1416, 1, 'warp', '{U/R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1416, 1, 'cast', 'any', 'you', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id)
    VALUES (1416, 1, 'triggered', 'create_token', 1, 'you', 1, 3600);

-- Pillage the Bog: Look at the top X cards of your library, where X is twice the number of lands you
-- control. Put one of them into your hand and the rest on the bottom of your library in a random
-- order. / Plot {1}{B}{G}
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1421, 1, 'plot', '{1}{B}{G}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, count_filter,
                          amount_multiplier, look_take, look_rest)
    VALUES (1421, 1, 'cast', 'look_take', 0, 'you', 1, 'count', 'land you_control', 2, 1, 'bottom_random');

-- Metamorphosis Fanatic: Lifelink / When this creature enters, return up to one target creature card
-- from your graveyard to the battlefield with a lifelink counter on it. / Miracle {1}{B}
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1148, 1, 'miracle', '{1}{B}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1148, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional, counter_kind)
    VALUES (1148, 1, 'triggered', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 1, 1, 'lifelink');

-- Stage 7 part 6 (lane V): choices made as a permanent enters (rule 614.12; card_entry_choices).

-- True-Name Nemesis: As this creature enters, choose a player. / This creature has protection from
-- the chosen player.
INSERT INTO card_entry_choices (card_id, kind) VALUES (1080, 'player');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (1080, 1, 'grant_keyword', 'self', 'grant_protection', 'chosen_player');

-- Phyrexian Revoker: As this creature enters, choose a nonland card name. / Activated abilities of
-- sources with the chosen name can't be activated.
INSERT INTO card_entry_choices (card_id, kind, name_filter) VALUES (1308, 'card_name', 'nonland');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1308, 1, 'cant_activate_named');

-- Anointed Peacekeeper: Vigilance / As this creature enters, look at an opponent's hand, then choose
-- any card name. / Spells your opponents cast with the chosen name cost {2} more to cast. /
-- Activated abilities of sources with the chosen name cost {2} more to activate unless they're mana
-- abilities.
INSERT INTO card_entry_choices (card_id, kind, look_opponent_hand) VALUES (1021, 'card_name', 1);
INSERT INTO card_static_abilities (card_id, position, effect, amount, player, chosen_name) VALUES
    (1021, 1, 'cost_increase', 2, 'opponent', 1),
    (1021, 2, 'ability_cost_increase', 2, NULL, 1);

-- Multiversal Passage: As this land enters, choose a basic land type. Then you may pay 2 life. If you
-- don't, it enters tapped. / This land is the chosen type.
INSERT INTO card_entry_choices (card_id, kind) VALUES (1537, 'basic_land_type');
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (1537, 1, 'pay_life_or_enter_tapped', 2);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument)
    VALUES (1537, 1, 'add_subtype', 'self', 'add_subtype', 'chosen_type');

-- Jennifer Walters: Your opponents can't cast spells during your turn. / {3}{G}{W}{W}: Transform
-- Jennifer Walters. Activate only as a sorcery.
-- The Sensational She-Hulk: Reach, trample / Your opponents can't cast spells during your turn. /
-- Whenever a creature you control is dealt damage, you may have The Sensational She-Hulk deal that
-- much damage to any target. Do this only once each turn.
INSERT INTO card_static_abilities (card_id, position, effect, player, condition) VALUES
    (1402, 1, 'cant_cast_spells', 'opponent', 'your_turn'),
    (4402, 1, 'cant_cast_spells', 'opponent', 'your_turn');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1402, 1, '{3}{G}{W}{W}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, once_each_turn)
    VALUES (4402, 1, 'dealt_damage', 'any', 'creature you_control', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, optional) VALUES
    (1402, 1, 'activated', 'transform', 0, 'self', 1, NULL, NULL),
    (4402, 1, 'triggered', 'damage', 0, 'any', 1, 'event_amount', 1);

-- Vastlands Scavenger: Deathtouch / This creature enters prepared.
-- Bind to Life: Mill seven cards. Then put a creature card from among them onto the battlefield.
UPDATE card_faces SET enters_prepared = 1 WHERE card_id = 1284;
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_filter,
                          look_rest)
    VALUES (4284, 1, 'cast', 'look_take', 7, 'you', 1, 1, 'creature', 'mill_battlefield');

-- Cankerbloom: {1}, Sacrifice this creature: Choose one — • Destroy target artifact. • Destroy target
-- enchantment. • Proliferate. (Written as one ability for each mode, like Umezawa's Jitte.)
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES
    (1264, 1, '{1}', 'source'), (1264, 2, '{1}', 'source'), (1264, 3, '{1}', 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1264, 1, 'activated', 'destroy', 0, 'permanent', 1, 'artifact'),
    (1264, 1, 'activated', 'destroy', 0, 'permanent', 2, 'enchantment'),
    (1264, 1, 'activated', 'proliferate', 0, 'you', 3, NULL);

-- Day and night (rule 726): daybound and nightbound are generated keywords; the engine transforms
-- the permanents as it becomes night or day.

-- Reckless Stormseeker: At the beginning of combat on your turn, target creature you control gets
-- +1/+0 and gains haste until end of turn. / Daybound
-- Storm-Charged Slasher: At the beginning of combat on your turn, target creature you control gets
-- +2/+0 and gains trample and haste until end of turn. / Nightbound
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

-- Outland Liberator: {1}, Sacrifice this creature: Destroy target artifact or enchantment. / Daybound
-- Frenzied Trapbreaker: {1}, Sacrifice this creature: Destroy target artifact or enchantment. /
-- Whenever this creature attacks, destroy target artifact or enchantment defending player controls.
-- / Nightbound
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice) VALUES
    (1270, 1, '{1}', 'source'), (4270, 1, '{1}', 'source');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (4270, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1270, 1, 'activated', 'destroy', 0, 'permanent', 1, 'artifact|enchantment'),
    (4270, 1, 'activated', 'destroy', 0, 'permanent', 1, 'artifact|enchantment'),
    (4270, 1, 'triggered', 'destroy', 0, 'permanent', 1, 'artifact opponent_controls|enchantment opponent_controls');

-- Shelldock Isle: Hideaway 4 (When this land enters, look at the top four cards of your library,
-- exile one face down, then put the rest on the bottom in a random order.) / This land enters
-- tapped. / {T}: Add {U}. / {U}, {T}: You may play the exiled card without paying its mana cost if a
-- library has twenty or fewer cards in it. (A land card exiled this way can't be played: the engine
-- only casts it.)
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (1542, 1, 'enter_tapped', 0);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces) VALUES (1542, 1, 1, '{U}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1542, 2, '{U}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1542, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, look_take, look_rest,
                          optional, condition, condition_count) VALUES
    (1542, 1, 'triggered', 'look_take', 4, 'you', 1, 1, 'hideaway', NULL, NULL, 0),
    (1542, 1, 'activated', 'play_hidden', 0, 'you', 2, NULL, NULL, 1, 'library_at_most', 20);

-- ---------------------------------------------------------------------------
-- Stage 7 part 6, lane W: replacement effects, linked exile and the library.
-- ---------------------------------------------------------------------------

-- Hullbreacher: Flash / If an opponent would draw a card except the first one they draw in each of
-- their draw steps, instead you create a Treasure token.
INSERT INTO card_draw_replacements (card_id, position, kind, amount, opponent, except_first_draw_step, token_card_id)
    VALUES (1075, 1, 'create_token', 1, 1, 1, 3013);

-- Quantum Riddler: Flying / When this creature enters, draw a card. / As long as you have one or
-- fewer cards in hand, if you would draw one or more cards, you draw that many cards plus one
-- instead. / Warp {1}{U}
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1087, 1, 'warp', '{1}{U}');
INSERT INTO card_static_abilities (card_id, position, effect, amount, condition, condition_count)
    VALUES (1087, 1, 'extra_draws', 1, 'hand_at_most', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1087, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1087, 1, 'triggered', 'draw', 1, 'you', 1);

-- Leader, Super-Genius: If a creature you control would connive, instead you draw a card, then that
-- creature connives. / At the beginning of combat on your turn, target creature you control connives.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1082, 1, 'connive_extra_draw');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1082, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from,
                          target_filter, counter_kind, connive) VALUES
    (1082, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, 1),
    (1082, 2, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL, NULL),
    (1082, 3, 'triggered', 'put_counters', 0, 'creature', 1, 'discarded_nonland', 'you_control', '+1/+1', NULL);

-- Wolverine, Fierce Fighter: Haste / When Wolverine enters, he fights up to one other target
-- creature. / If damage would be dealt to Wolverine, instead that damage is dealt, but all other
-- damage already dealt to him is healed.
INSERT INTO card_static_abilities (card_id, position, effect, affects) VALUES (1399, 1, 'damage_heals', 'self');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1399, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional) VALUES
    (1399, 1, 'triggered', 'fight', 0, 'creature', 1, 'another', 1);

-- Lane W: cards exiled with a permanent (link 'exiled_with_source') and marked exiled cards.
-- Keen-Eyed Curator: As long as there are four or more card types among cards exiled with this
-- creature, it gets +4/+4 and has trample. / {1}: Exile target card from a graveyard.
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness, condition, condition_count) VALUES
    (1267, 1, 'adjust_stats', 'self', 'adjust_stats', NULL, 4, 4, 'linked_card_types', 4),
    (1267, 2, 'grant_keyword', 'self', 'grant_keyword', 'trample', NULL, NULL, 'linked_card_types', 4);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1267, 1, '{1}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link)
    VALUES (1267, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'exiled_with_source');

-- Currency Converter: Whenever you discard a card, you may exile that card from your graveyard. /
-- {2}, {T}: Draw a card, then discard a card. / {T}: Put a card exiled with this artifact into its
-- owner's graveyard. If it's a land card, create a Treasure token. If it's a nonland card, create a
-- 2/2 black Rogue creature token.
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

-- Ghost Vacuum: {T}: Exile target card from a graveyard. / {6}, {T}, Sacrifice this artifact: Put each
-- creature card exiled with this artifact onto the battlefield under your control with a flying
-- counter on it. Each of them is a 1/1 Spirit in addition to its other types. Activate only as a
-- sorcery.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sorcery_speed) VALUES
    (1338, 1, '', 1, 'none', 0), (1338, 2, '{6}', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, link, choice_filter,
                          counter_kind, then_subtype, then_power, then_toughness) VALUES
    (1338, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, 'exiled_with_source', NULL, NULL, NULL,
         NULL, NULL),
    (1338, 1, 'activated', 'linked_to_battlefield', 1, 'none', 2, NULL, 'creature', 'flying', 'Spirit', 1, 1);

-- Dauthi Voidwalker: Shadow / If a card would be put into an opponent's graveyard from anywhere,
-- instead exile it with a void counter on it. / {T}, Sacrifice this creature: Choose an exiled card
-- an opponent owns with a void counter on it. You may play it this turn without paying its mana cost.
INSERT INTO card_zone_replacements (card_id, position, kind, exile_counter)
    VALUES (1138, 1, 'exile_opponents_graveyard_cards', 'void');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1138, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (1138, 1, 'activated', 'play_marked_exiled', 0, 'none', 1, 'void');

-- Lane W: the library and graveyard.
-- Once Upon a Time: If this spell is the first spell you've cast this game, you may cast it without
-- paying its mana cost. / Look at the top five cards of your library. You may reveal a creature or
-- land card from among them and put it into your hand. Put the rest on the bottom of your library in
-- a random order.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, condition)
    VALUES (1298, 1, 'alternative', '', 'first_spell_this_game');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_optional,
                          look_rest)
    VALUES (1298, 1, 'cast', 'look_take', 5, 'you', 1, 'creature|land', 1, 'bottom_random');

-- Occult Epiphany: Draw X cards, then discard X cards. Create a 1/1 white Spirit creature token with
-- flying for each card type among cards discarded this way.
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_x, amount_from, token_card_id)
VALUES
    (1096, 1, 'cast', 'draw', 0, 'you', 1, NULL, NULL),
    (1096, 2, 'cast', 'discard', 0, 'you', 1, NULL, NULL),
    (1096, 3, 'cast', 'create_token', 0, 'you', NULL, 'discarded_card_types', 3009);

-- Urza, Lord High Artificer: When Urza enters, create a 0/0 colorless Construct artifact creature
-- token with "This token gets +1/+1 for each artifact you control." / Tap an untapped artifact you
-- control: Add {U}. / {5}: Shuffle your library, then exile the top card. Until end of turn, you may
-- play that card without paying its mana cost.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1085, 1, 'enters', 'self');
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, produces, tap_filter)
    VALUES (1085, 1, 0, '{U}', 'artifact');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1085, 2, '{5}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, then_play,
                          then_play_free) VALUES
    (1085, 1, 'triggered', 'create_token', 1, 'you', 1, 3541, NULL, NULL),
    (1085, 1, 'activated', 'shuffle_library', 0, 'you', 2, NULL, NULL, NULL),
    (1085, 2, 'activated', 'exile_library_top', 1, 'you', 2, NULL, 'play', 1);


-- Moonshadow: Menace / This creature enters with six -1/-1 counters on it. / Whenever one or more
-- permanent cards are put into your graveyard from anywhere while this creature has a -1/-1 counter
-- on it, remove a -1/-1 counter from this creature.
INSERT INTO card_entering_counters (card_id, counter_kind, amount) VALUES (1134, '-1/-1', 6);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter, once_per_batch, if_source_counter)
    VALUES (1134, 1, 'put_into_graveyard', 'any', 'you',
            'nontoken artifact|nontoken creature|nontoken enchantment|nontoken land|nontoken planeswalker', 1, '-1/-1');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (1134, 1, 'triggered', 'remove_counters', 1, 'self', 1, '-1/-1');

-- ---------------------------------------------------------------------------
-- Stage 7 part 6, lane X: one-off pieces.
-- ---------------------------------------------------------------------------

-- Impractical Joke: Damage can't be prevented this turn. Impractical Joke deals 3 damage to up to one
-- target creature or planeswalker.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional) VALUES
    (1240, 1, 'cast', 'damage_cant_be_prevented', 0, 'none', NULL, NULL),
    (1240, 2, 'cast', 'damage', 3, 'permanent', 'creature|planeswalker', 1);
-- Chaos Defiler: Trample / Battle Cannon — When this creature enters or dies, for each opponent, choose
-- a nonland permanent that player controls. Destroy one of them chosen at random.
INSERT INTO card_triggers (card_id, ability_index, event, subject, from_zone) VALUES
    (1393, 1, 'enters', 'self', NULL), (1393, 2, 'put_into_graveyard', 'self', 'battlefield');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, choice_filter) VALUES
    (1393, 1, 'triggered', 'destroy_chosen_random', 0, 'each_opponent', 1, 'nonland'),
    (1393, 1, 'triggered', 'destroy_chosen_random', 0, 'each_opponent', 2, 'nonland');
-- Mutagen token (lane X): an artifact with "{1}, {T}, Sacrifice this token: Put a +1/+1 counter on target
-- creature. Activate only as a sorcery."
INSERT INTO cards (id, name, rules_text) VALUES
    (3660, 'Mutagen', '{1}, {T}, Sacrifice this token: Put a +1/+1 counter on target creature. Activate only as a sorcery.');
INSERT INTO card_types (card_id, type) VALUES (3660, 'Artifact');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3660, 'Mutagen');
INSERT INTO token_cards (card_id, colors) VALUES (3660, '');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sorcery_speed)
    VALUES (3660, 1, '{1}', 1, 'source', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind)
    VALUES (3660, 1, 'activated', 'put_counters', 1, 'creature', 1, '+1/+1');

-- Mutagen Man, Living Ooze: Trample / Activated abilities of artifact tokens you control cost {1} less
-- to activate. / When Mutagen Man enters, create X Mutagen tokens.
INSERT INTO card_static_abilities (card_id, position, effect, amount, object_filter, no_minimum)
    VALUES (1269, 1, 'ability_cost_reduction', 1, 'artifact token', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1269, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_x, token_card_id)
    VALUES (1269, 1, 'triggered', 'create_token', 0, 'you', 1, 1, 3660);

-- The Ooze: Whenever a creature you control with a +1/+1 counter on it leaves the battlefield, create
-- a Mutagen token for each +1/+1 counter on it. / {T}: Exile target card from a graveyard. Create a
-- Mutagen token.
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter)
    VALUES (1360, 1, 'leaves_battlefield', 'any', 'creature you_control +1/+1_counter');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1360, 2, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, counter_kind,
                          token_card_id)
VALUES
    (1360, 1, 'triggered', 'create_token', 0, 'you', 1, 'event_counters', '+1/+1', 3660),
    (1360, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 2, NULL, NULL, NULL),
    (1360, 2, 'activated', 'create_token', 1, 'you', 2, NULL, NULL, 3660);

-- Plagon, Lord of the Beach: When Plagon enters, draw a card for each creature you control with
-- toughness greater than its power. / {W/U}: Target creature you control assigns combat damage equal to
-- its toughness rather than its power this turn.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1378, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1378, 2, '{W/U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from, count_filter,
                          target_filter)
VALUES
    (1378, 1, 'triggered', 'draw', 0, 'you', 1, 'count', 'creature you_control toughness>power', NULL),
    (1378, 1, 'activated', 'assigns_damage_by_toughness', 0, 'creature', 2, NULL, NULL, 'you_control');

-- Surrak, Elusive Hunter: This spell can't be countered. / Trample / Whenever a creature you control or a
-- creature spell you control becomes the target of a spell or ability an opponent controls, draw a card.
-- (Two triggers with the same instruction: the permanent and the spell.)
INSERT INTO card_keywords (card_id, keyword) VALUES (1281, 'cant_be_countered');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player) VALUES
    (1281, 1, 'becomes_target', 'any', 'creature you_control', 'opponent'),
    (1281, 2, 'spell_becomes_target', 'any', 'creature you_control', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1281, 1, 'triggered', 'draw', 1, 'you', 1),
    (1281, 2, 'triggered', 'draw', 1, 'you', 2);

-- Ertai Resurrected: Flash / When Ertai Resurrected enters, choose up to one — • Counter target spell,
-- activated ability, or triggered ability. Its controller draws a card. • Destroy another target creature or
-- planeswalker. Its controller draws a card.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1384, 1, 'enters', 'self');
INSERT INTO card_ability_modes (card_id, event, ability_index, choose_min, choose_max) VALUES (1384, 'triggered', 1, 0, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, mode, target_filter) VALUES
    (1384, 1, 'triggered', 'counter', 0, 'spell_or_ability', 1, 1, NULL),
    (1384, 2, 'triggered', 'draw', 1, 'target_controller', 1, 1, NULL),
    (1384, 3, 'triggered', 'destroy', 0, 'permanent', 1, 2, 'creature|planeswalker another'),
    (1384, 4, 'triggered', 'draw', 1, 'target_controller', 1, 2, NULL);

-- Enduring Innocence: Lifelink / Whenever one or more other creatures you control with power 2 or less
-- enter, draw a card. This ability triggers only once each turn. / When Enduring Innocence dies, if it was a
-- creature, return it to the battlefield under its owner's control. It's an enchantment. (It's not a
-- creature.) (Once each turn, "one or more" is any one of them.)
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, from_zone, once_each_turn) VALUES
    (1024, 1, 'enters', 'another', 'creature you_control power<=2', NULL, 1),
    (1024, 2, 'put_into_graveyard', 'self', 'creature', 'battlefield', 0);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_not_creature) VALUES
    (1024, 1, 'triggered', 'draw', 1, 'you', 1, NULL),
    (1024, 1, 'triggered', 'return_it_from_graveyard', 0, 'none', 2, 1);

-- Hexing Squelcher: This spell can't be countered. / Ward—Pay 2 life. / Spells you control can't be
-- countered. / Other creatures you control have "Ward—Pay 2 life." (The granted ward is this creature's
-- trigger about another creature you control; it differs only if that creature loses its abilities.)
INSERT INTO card_keywords (card_id, keyword) VALUES (1201, 'cant_be_countered');
INSERT INTO card_static_abilities (card_id, position, effect, player) VALUES (1201, 1, 'spells_cant_be_countered', 'you');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player) VALUES
    (1201, 1, 'becomes_target', 'self', NULL, 'opponent'),
    (1201, 2, 'becomes_target', 'another', 'creature you_control', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays_life) VALUES
    (1201, 1, 'triggered', 'counter', 0, 'targeting_object', 1, 2),
    (1201, 1, 'triggered', 'counter', 0, 'targeting_object', 2, 2);

-- Ursine Monstrosity: Trample / At the beginning of combat on your turn, mill a card and choose an opponent
-- at random. This creature attacks that player this combat if able. Until end of turn, this creature gains
-- indestructible and gets +1/+1 for each card type among cards in your graveyard. (Two players: the
-- opponent.)
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1283, 1, 'step_begins', 'any', 'you', 'begin_combat');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, continuous_operation,
                          continuous_argument, continuous_power, continuous_toughness, amount_from) VALUES
    (1283, 1, 'triggered', 'mill', 1, 'you', 1, NULL, NULL, NULL, NULL, NULL),
    (1283, 2, 'triggered', 'attacks_player_this_combat', 0, 'self', 1, NULL, NULL, NULL, NULL, NULL),
    (1283, 3, 'triggered', 'apply_continuous', 0, 'self', 1, 'grant_keyword', 'indestructible', NULL, NULL, NULL),
    (1283, 4, 'triggered', 'apply_continuous', 0, 'self', 1, 'adjust_stats', NULL, 1, 1, 'graveyard_card_types');

-- The Mind Stone: Indestructible / {T}: Add {W}. / {5}{W}, {T}: Harness The Mind Stone. (Once harnessed, its
-- ∞ ability is active.) / ∞ — At the beginning of your end step, exile up to one other target nonland
-- permanent you control, then return that card to the battlefield under its owner's control. (Harness is a
-- gain_ability naming the ∞ trigger's `gained` key.)
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1056, 1, '{W}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1056, 2, '{5}{W}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, gained)
    VALUES (1056, 3, 'step_begins', 'any', 'you', 'end', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter,
                          target_optional) VALUES
    (1056, 1, 'activated', 'gain_ability', 1, 'self', 2, NULL, NULL),
    (1056, 1, 'triggered', 'exile_return', 0, 'permanent', 3, 'another nonland you_control', 1);

-- Rain of Filth: Until end of turn, lands you control gain "Sacrifice this land: Add {B}." (The lands it
-- resolves with, rule 611.2c.)
INSERT INTO card_effects (card_id, position, event, action, amount, target, mana, count_filter)
    VALUES (1157, 1, 'cast', 'grant_sacrifice_mana', 0, 'you', '{B}', 'land');
-- (lane X cube rows end)

-- Stage 7 part 6, lane Y: rules-heavy cards.

-- Oath of Druids: At the beginning of each player's upkeep, that player chooses target player who controls more
-- creatures than they do and is their opponent. The first player may reveal cards from the top of their library
-- until they reveal a creature card. If the first player does, that player puts that card onto the battlefield
-- and all other cards revealed this way into their graveyard. (Two players: the target is automatic.)
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_fewer_creatures)
    VALUES (1306, 1, 'step_begins', 'any', 'any', 'upkeep', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional)
    VALUES (1306, 1, 'triggered', 'oath_reveal', 0, 'none', 1, 1);

-- Goblin Welder: {T}: Choose target artifact a player controls and target artifact card in that player's
-- graveyard. If both targets are still legal as this ability resolves, that player simultaneously sacrifices the
-- artifact and returns the artifact card to the battlefield.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1192, 1, '', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter) VALUES
    (1192, 1, 'activated', 'weld', 0, 'permanent', 1, 'artifact'),
    (1192, 2, 'activated', 'weld', 0, 'graveyard_card', 1, 'artifact');

-- Doomsday: Search your library and graveyard for five cards and exile the rest. Put the chosen cards on top of
-- your library in any order. You lose half your life, rounded up.
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from) VALUES
    (1181, 1, 'cast', 'keep_cards_exile_rest', 5, 'you', NULL),
    (1181, 2, 'cast', 'lose_life', 0, 'you', 'half_life');

-- Bolas's Citadel: You may look at the top card of your library any time. / You may play lands and cast spells
-- from the top of your library. If you cast a spell this way, pay life equal to its mana value rather than pay
-- its mana cost. / {T}, Sacrifice ten nonland permanents: Each opponent loses 10 life.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1187, 1, 'play_from_library_top');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter,
                                      sacrifice_count) VALUES (1187, 1, '', 1, 'permanent', 'nonland', 10);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1187, 1, 'activated', 'lose_life', 10, 'opponent', 1);

-- Magda, Brazen Outlaw: Other Dwarves you control get +1/+0. / Whenever a Dwarf you control becomes tapped, create
-- a Treasure token. / Sacrifice five Treasures: Search your library for an artifact or Dragon card, put that card
-- onto the battlefield, then shuffle. (Every Dragon card in the cube is a creature card.)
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

-- Palantír of Orthanc: At the beginning of your end step, put an influence counter on Palantír of Orthanc and scry
-- 2. Then target opponent may have you draw a card. If that player doesn't, you mill X cards, where X is the number
-- of influence counters on Palantír of Orthanc, and that player loses life equal to the total mana value of those
-- cards.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1367, 1, 'step_begins', 'any', 'you', 'end');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, optional,
                          condition) VALUES
    (1367, 1, 'triggered', 'put_counters', 1, 'self', 1, 'influence', NULL, NULL),
    (1367, 2, 'triggered', 'scry', 2, 'you', 1, NULL, NULL, NULL),
    (1367, 3, 'triggered', 'let_controller_draw', 1, 'target_opponent', 1, NULL, 1, NULL),
    (1367, 4, 'triggered', 'mill_for_life_loss', 0, 'opponent', 1, 'influence', NULL, 'if_you_didnt');

-- Goryo's Vengeance: Return target legendary creature card from your graveyard to the battlefield. That creature
-- gains haste. Exile it at the beginning of the next end step. / Splice onto Arcane {2}{B}
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, then_gains, then_delayed) VALUES
    (1161, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', 'legendary', 'haste', 1),
    (1161, 1, 'delayed', 'exile_it', 0, 'none', NULL, NULL, NULL);
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1161, 1, 'splice', '{2}{B}');

-- Through the Breach: You may put a creature card from your hand onto the battlefield. That creature gains haste.
-- Sacrifice that creature at the beginning of the next end step. / Splice onto Arcane {2}{R}{R}
INSERT INTO card_effects (card_id, position, event, action, amount, target, choice_filter, then_gains, then_delayed) VALUES
    (1234, 1, 'cast', 'put_from_hand', 1, 'you', 'creature', 'haste', 1),
    (1234, 1, 'delayed', 'sacrifice_it', 0, 'none', NULL, NULL, NULL);
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1234, 1, 'splice', '{2}{R}{R}');

-- Fallen Shinobi: Ninjutsu {2}{U}{B} / Whenever this creature deals combat damage to a player, that player exiles
-- the top two cards of their library. Until end of turn, you may play those cards without paying their mana costs.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, ninjutsu)
    VALUES (1387, 1, '{2}{U}{B}', 1, 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1387, 2, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, then_play, then_play_free) VALUES
    (1387, 1, 'activated', 'enter_attacking', 0, 'none', 1, NULL, NULL),
    (1387, 2, 'triggered', 'exile_library_top', 2, 'opponent', 2, 'play', 1);

-- Iron Man, Titan of Innovation: Flying, haste / Genius Industrialist — Whenever Iron Man attacks, create a Treasure
-- token, then you may sacrifice a noncreature artifact. If you do, search your library for an artifact card with
-- mana value equal to 1 plus the sacrificed artifact's mana value, put it onto the battlefield tapped, then shuffle.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1419, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          choice_filter, optional, condition, amount_from, search_filter, search_destination,
                          search_enters_tapped) VALUES
    (1419, 1, 'triggered', 'create_token', 1, 'you', 1, 3013, NULL, NULL, NULL, NULL, NULL, NULL, NULL),
    (1419, 2, 'triggered', 'sacrifice', 1, 'you', 1, NULL, 'noncreature artifact', 1, NULL, NULL, NULL, NULL, NULL),
    (1419, 3, 'triggered', 'search_library', 0, 'you', 1, NULL, NULL, NULL, 'if_you_did', 'one_plus_sacrificed',
     'artifact', 'battlefield', 1);

-- Otharri, Suns' Glory: Flying, lifelink, haste / Whenever Otharri attacks, you get an experience counter. Then
-- create a 2/2 red Rebel creature token that's tapped and attacking for each experience counter you have. /
-- {2}{R}{W}, Tap an untapped Rebel you control: Return this card from your graveyard to the battlefield tapped.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1432, 1, 'attacks', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard, stays_in_graveyard, tap_filter)
    VALUES (1432, 2, '{2}{R}{W}', 1, 1, 'Rebel');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, amount_from,
                          token_card_id, token_tapped, token_attacking) VALUES
    (1432, 1, 'triggered', 'get_experience', 1, 'you', 1, NULL, NULL, NULL, NULL),
    (1432, 2, 'triggered', 'create_token', 0, 'you', 1, 'experience', 3440, 1, 1),
    (1432, 3, 'activated', 'return_this_card', 0, 'none', 2, NULL, NULL, NULL, NULL);

-- Malcolm, Alluring Scoundrel: Flash / Flying / Whenever Malcolm deals combat damage to a player, put a chorus
-- counter on it. Draw a card, then discard a card. If there are four or more chorus counters on Malcolm, you may
-- cast the discarded card without paying its mana cost.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1064, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, optional,
                          condition, condition_count) VALUES
    (1064, 1, 'triggered', 'put_counters', 1, 'self', 1, 'chorus', NULL, NULL, 0),
    (1064, 2, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, 0),
    (1064, 3, 'triggered', 'discard', 1, 'you', 1, NULL, NULL, NULL, 0),
    (1064, 4, 'triggered', 'cast_discarded', 0, 'you', 1, 'chorus', 1, 'source_counters_at_least', 4);

-- Fear of Missing Out: When this creature enters, discard a card, then draw a card. / Delirium — Whenever this
-- creature attacks for the first time each turn, if there are four or more card types among cards in your
-- graveyard, untap target creature. After this phase, there is an additional combat phase.
INSERT INTO card_triggers (card_id, ability_index, event, subject, if_delirium, first_attack_each_turn) VALUES
    (1198, 1, 'enters', 'self', 0, 0),
    (1198, 2, 'attacks', 'self', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, condition) VALUES
    (1198, 1, 'triggered', 'discard', 1, 'you', 1, NULL),
    (1198, 2, 'triggered', 'draw', 1, 'you', 1, NULL),
    (1198, 3, 'triggered', 'untap', 0, 'creature', 2, 'delirium'),
    (1198, 4, 'triggered', 'additional_combat', 0, 'none', 2, 'delirium');

-- Incubator: a colorless artifact token with "{2}: Transform this token." Its back face is a 0/0 Phyrexian
-- artifact creature (rule 111.10i).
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

-- Sunfall: Exile all creatures. Incubate X, where X is the number of creatures exiled this way.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from, token_card_id) VALUES
    (1052, 1, 'cast', 'exile', 0, 'each_permanent', 'creature', NULL, NULL),
    (1052, 2, 'cast', 'incubate', 0, 'you', NULL, 'exiled_this_way', 3690);

-- Winds of Abandon: Exile target creature you don't control. For each creature exiled this way, its controller
-- searches their library for a basic land card. Those players put those cards onto the battlefield tapped, then
-- shuffle. / Overload {4}{W}{W}
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1050, 1, 'overload', '{4}{W}{W}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from,
                          search_type, search_supertype, search_destination, search_enters_tapped) VALUES
    (1050, 1, 'cast', 'exile', 0, 'creature', 'opponent_controls', NULL, NULL, NULL, NULL, NULL),
    (1050, 2, 'cast', 'search_library', 0, 'target_controller', NULL, 'exiled_this_way', 'Land', 'Basic',
     'battlefield', 1),
    (1050, 1, 'overloaded', 'exile', 0, 'each_permanent', 'creature opponent_controls', NULL, NULL, NULL, NULL, NULL),
    (1050, 2, 'overloaded', 'search_library', 0, 'opponent', NULL, 'exiled_this_way', 'Land', 'Basic',
     'battlefield', 1);

-- Kaito, Bane of Nightmares: Ninjutsu {1}{U}{B} / During your turn, as long as Kaito has one or more loyalty
-- counters on him, he's a 3/4 Ninja creature and has hexproof. / +1: You get an emblem with "Ninjas you control get
-- +1/+1." / 0: Surveil 2. Then draw a card for each opponent who lost life this turn. / −2: Tap target creature.
-- Put two stun counters on it.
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

-- Sin, Spira's Punishment: Flying / Whenever Sin enters or attacks, exile a permanent card from your graveyard at
-- random, then create a tapped token that's a copy of that card. If the exiled card is a land card, repeat this
-- process. (Two triggers with the same instruction.)
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1446, 1, 'enters', 'self'), (1446, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1446, 1, 'triggered', 'random_permanent_copy', 0, 'none', 1),
    (1446, 1, 'triggered', 'random_permanent_copy', 0, 'none', 2);

-- Emeritus of Ideation: Flying, ward {2} / This creature enters prepared. / Whenever this creature attacks, you may
-- exile eight cards from your graveyard. If you do, this creature becomes prepared.
-- Ancestral Recall: Target player draws three cards.
UPDATE card_faces SET enters_prepared = 1 WHERE card_id = 1086;
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1086, 1, 'becomes_target', 'self', 'opponent'), (1086, 2, 'attacks', 'self', 'any');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, unless_pays, optional, condition) VALUES
    (1086, 1, 'triggered', 'counter', 0, 'targeting_object', 1, '{2}', NULL, NULL),
    (1086, 1, 'triggered', 'exile_own_graveyard', 8, 'you', 2, NULL, 1, NULL),
    (1086, 2, 'triggered', 'prepare', 0, 'self', 2, NULL, NULL, 'if_you_did'),
    (4086, 1, 'cast', 'draw', 3, 'player', 1, NULL, NULL, NULL);

-- Ocelot Pride: First strike, lifelink / Ascend / At the beginning of your end step, if you gained life this turn,
-- create a 1/1 white Cat creature token. Then if you have the city's blessing, for each token you control that
-- entered this turn, create a token that's a copy of it. (The keywords are generated.)
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3692, 'White Cat', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3692, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3692, 'Cat');
INSERT INTO token_cards (card_id, colors) VALUES (3692, 'W');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_gained_life)
    VALUES (1006, 1, 'step_begins', 'any', 'you', 'end', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, condition) VALUES
    (1006, 1, 'triggered', 'create_token', 1, 'you', 1, 3692, NULL),
    (1006, 2, 'triggered', 'copy_new_tokens', 0, 'none', 1, NULL, 'city_blessing');

-- Nadu, Winged Wisdom: Flying / Creatures you control have "Whenever this creature becomes the target of a spell or
-- ability, reveal the top card of your library. If it's a land card, put it onto the battlefield. Otherwise, put it
-- into your hand. This ability triggers only twice each turn." (One trigger of Nadu's, limited for each creature.)
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, player, object_times_each_turn)
    VALUES (1435, 1, 'becomes_target', 'any', 'creature you_control', 'any', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1435, 1, 'triggered', 'reveal_top_land', 0, 'none', 1);

-- Summon: Good King Mog XII: I — Create two 1/2 white Moogle creature tokens with lifelink. II, III — Whenever you
-- cast a noncreature spell this turn, create a token that's a copy of a non-Saga token you control. IV — Put two
-- +1/+1 counters on each other Moogle you control. Flying, lifelink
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

-- Badgermole Cub: When this creature enters, earthbend 1. (Target land you control becomes a 0/0 creature with haste
-- that's still a land. Put a +1/+1 counter on it. When it dies or is exiled, return it to the battlefield tapped.) /
-- Whenever you tap a creature for mana, add an additional {G}.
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

-- "Name Sticker" Goblin: When this creature enters from anywhere other than a graveyard or exile, if it's on the
-- battlefield and you control 9 or fewer creatures named "Name Sticker" Goblin, roll a 20-sided die. 1-6 | Add
-- {R}{R}{R}{R}. 7-14 | Add {R}{R}{R}{R}{R}. 15-20 | Add {R}{R}{R}{R}{R}{R}.
INSERT INTO card_triggers (card_id, ability_index, event, subject, sticker_goblin) VALUES (1206, 1, 'enters', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1206, 1, 'triggered', 'roll_for_red_mana', 0, 'none', 1);

-- Etali, Primal Conqueror: Trample / When Etali enters, each player exiles cards from the top of their library until
-- they exile a nonland card. You may cast any number of spells from among the nonland cards exiled this way without
-- paying their mana costs. / {9}{G/P}: Transform Etali. Activate only as a sorcery.
-- Etali, Primal Sickness: Trample, indestructible / Whenever Etali deals combat damage to a player, they get that many
-- poison counters. (A player with ten or more poison counters loses the game.)
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1224, 2, '{9}{G/P}', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1224, 1, 'enters', 'self'), (4224, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1224, 1, 'triggered', 'exile_until_nonland_cast', 0, 'none', 1),
    (1224, 1, 'activated', 'transform', 0, 'self', 2),
    (4224, 1, 'triggered', 'poison_event_amount', 0, 'none', 1);

-- Karn, Scion of Urza: +1: Reveal the top two cards of your library. An opponent chooses one of them. Put that card
-- into your hand and exile the other with a silver counter on it. / −1: Put a card you own with a silver counter on it
-- from exile into your hand. / −2: Create a 0/0 colorless Construct artifact creature token with "This token gets
-- +1/+1 for each artifact you control."
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1315, 1, 1), (1315, 2, -1), (1315, 3, -2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id) VALUES
    (1315, 1, 'activated', 'reveal_two_opponent_chooses', 0, 'none', 1, NULL),
    (1315, 1, 'activated', 'silver_to_hand', 0, 'none', 2, NULL),
    (1315, 1, 'activated', 'create_token', 1, 'you', 3, 3541);

-- Aang's Iceberg: Flash / When this enchantment enters, exile up to one other target nonland permanent until this
-- enchantment leaves the battlefield. / Waterbend {3}: Sacrifice this enchantment. If you do, scry 2.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1057, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, waterbend) VALUES (1057, 2, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional,
                          link, condition) VALUES
    (1057, 1, 'triggered', 'exile', 0, 'permanent', 1, 'nonland another', 1, 'until_source_leaves', NULL),
    (1057, 1, 'activated', 'sacrifice_source', 0, 'none', 2, NULL, NULL, NULL, NULL),
    (1057, 2, 'activated', 'scry', 2, 'you', 2, NULL, NULL, NULL, 'if_you_did');

-- Aang, Swift Savior: Flash / Flying / When Aang enters, airbend up to one other target creature or spell. (Exile it.
-- While it's exiled, its owner may cast it for {2} rather than its mana cost.) / Waterbend {8}: Transform Aang.
-- (The one "up to one" target is two modes, as in Ertai Resurrected.)
-- Aang and La, Ocean's Fury: Reach, trample / Whenever Aang and La attack, put a +1/+1 counter on each tapped creature
-- you control.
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

-- Life // Death: All lands you control become 1/1 creatures until end of turn. They're still lands. // Return target
-- creature card from your graveyard to the battlefield. You lose life equal to its mana value.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from) VALUES
    (1182, 1, 'cast', 'animate_lands', 0, 'none', NULL, NULL),
    (4182, 1, 'cast', 'return_graveyard_to_battlefield', 0, 'own_graveyard_creature', NULL, NULL),
    (4182, 2, 'cast', 'lose_life', 0, 'you', NULL, 'target_mana_value');

-- The Super Hero Civil War: I — Gain control of up to two target creatures with total mana value 6 or less for as long
-- as this Saga remains on the battlefield. II — Creatures you control get +1/+1 and gain vigilance until end of turn.
-- III — Target creature you control fights up to one other target creature.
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

-- Hawkeye, Master Marksman: Reach, first strike / Trick Arrows — Whenever Hawkeye becomes tapped, you may pay {1} up to
-- three times. When you do, choose up to that many — • Net — Target creature can't block this turn. • Explosive —
-- Hawkeye deals 2 damage to target player. • Boomerang — Discard a card, then draw a card.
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

-- Arena of Glory: This land enters tapped unless you control a Mountain. / {T}: Add {R}. / {R}, {T}, Exert this land:
-- Add {R}{R}. If any of that mana is spent on a creature spell, it gains haste until end of turn.
INSERT INTO card_zone_replacements (card_id, position, kind, subtype)
    VALUES (1521, 1, 'enter_tapped_unless_control_subtype', 'Mountain');
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, produces, spend_restriction, exert) VALUES
    (1521, 1, '', '{R}', 'none', 0), (1521, 2, '{R}', '{R}{R}', 'creature_spells_haste', 1);

-- Gemstone Caverns: If this card is in your opening hand and you're not the starting player, you may begin the game with
-- Gemstone Caverns on the battlefield with a luck counter on it. If you do, exile a card from your hand. / {T}: Add {C}.
-- If Gemstone Caverns has a luck counter on it, instead add one mana of any color.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1529, 1, 'begins_on_battlefield');
INSERT INTO card_mana_abilities (card_id, ability_index, produces, variable)
    VALUES (1529, 1, '{C}|{W}|{U}|{B}|{R}|{G}', 'luck_counter');

-- Serra Paragon: Flying / Once during each of your turns, you may play a land from your graveyard or cast a permanent
-- spell with mana value 3 or less from your graveyard. If you do, it gains "When this permanent is put into a graveyard
-- from the battlefield, exile it and you gain 2 life." (The static ability's amount: the granted trigger it gains.)
INSERT INTO card_static_abilities (card_id, position, effect, amount, spell_filter, condition) VALUES
    (1034, 1, 'grant_graveyard_cast', 1,
         'land|artifact nonland mv<=3|creature nonland mv<=3|enchantment nonland mv<=3|planeswalker nonland mv<=3',
         'your_turn');
INSERT INTO card_triggers (card_id, ability_index, event, subject, from_zone, granted)
    VALUES (1034, 1, 'put_into_graveyard', 'any', 'battlefield', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1034, 1, 'triggered', 'exile_it_from_graveyard', 0, 'none', 1), (1034, 2, 'triggered', 'gain_life', 2, 'you', 1);

-- Norman Osborn: Norman Osborn can't be blocked. / Whenever Norman Osborn deals combat damage to a player, he connives.
-- / {1}{U}{B}{R}: Transform Norman Osborn. Activate only as a sorcery. // Green Goblin: Flying, menace / Spells you
-- cast from your graveyard cost {2} less to cast. / Each nonland card in your graveyard has mayhem. The mayhem cost is
-- equal to its mana cost.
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

-- Wan Shi Tong, All-Knowing: Flying / When Wan Shi Tong enters, target nonland permanent's owner puts it into their
-- library second from the top or on the bottom. / Whenever one or more cards are put into a library from anywhere,
-- create two 1/1 colorless Spirit creature tokens with "This token can't block or be blocked by non-Spirit creatures."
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

-- Emperor of Bones: At the beginning of combat on your turn, exile up to one target card from a graveyard. / {1}{B}:
-- Adapt 2. / Whenever one or more +1/+1 counters are put on this creature, put a creature card exiled with this creature
-- onto the battlefield under your control with a finality counter on it. It gains haste. Sacrifice it at the beginning of
-- the next end step.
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

-- Cloak and Dagger, Entwined: Deathtouch, lifelink / When Cloak and Dagger enter, choose target opponent and up to one
-- target creature they control. They reveal their hand. You may exile a nonland card from their hand or the chosen
-- creature until Cloak and Dagger leave the battlefield.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1408, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, target_optional)
    VALUES (1408, 1, 'triggered', 'look_hand', 0, 'target_opponent', 1, NULL, NULL),
           (1408, 2, 'triggered', 'choose_fighter', 0, 'creature', 1, 'opponent_controls', 1),
           (1408, 3, 'triggered', 'exile_hand_or_chosen', 0, 'none', 1, NULL, NULL);

-- Black Widow, Super Spy: Menace / Whenever Black Widow deals combat damage to a player, that player exiles cards from
-- the top of their library until they exile a nonland card. You may put a +1/+1 counter on Black Widow. If you don't,
-- you may cast the exiled nonland card until end of turn and mana of any type can be spent to cast that spell.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1135, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1135, 1, 'triggered', 'widow_exile', 0, 'none', 1);

-- Tamiyo, Collector of Tales: Spells and abilities your opponents control can't cause you to discard cards or sacrifice
-- permanents. / +1: Choose a nonland card name, then reveal the top four cards of your library. Put all cards with the
-- chosen name from among them into your hand and the rest into your graveyard. / -3: Return target card from your
-- graveyard to your hand.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1438, 1, 'no_forced_discard');
INSERT INTO card_activated_abilities (card_id, ability_index, loyalty) VALUES (1438, 1, 1), (1438, 2, -3);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1438, 1, 'activated', 'name_card_reveal', 4, 'none', 1),
    (1438, 1, 'activated', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 2);

-- Mister Fantastic: Reach, vigilance / At the beginning of combat on your turn, if you've cast a noncreature spell this
-- turn, draw a card. / {R}{G}{W}{U}, {T}: Copy target triggered ability you control twice. You may choose new targets
-- for the copies.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_cast_noncreature)
    VALUES (1447, 1, 'step_begins', 'any', 'you', 'begin_combat', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1447, 1, '{R}{G}{W}{U}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1447, 1, 'triggered', 'draw', 1, 'you', 1), (1447, 1, 'activated', 'copy_trigger', 2, 'ability', 1);

-- Abhorrent Oculus: As an additional cost to cast this spell, exile six cards from your graveyard. / Flying / At the
-- beginning of each opponent's upkeep, manifest dread.
INSERT INTO card_additional_costs (card_id, position, kind, amount) VALUES (1071, 1, 'exile_graveyard', 6);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step)
    VALUES (1071, 1, 'step_begins', 'any', 'opponent', 'upkeep');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1071, 1, 'triggered', 'manifest_dread', 0, 'none', 1);

-- Springheart Nantuko: Bestow {1}{G} / Enchanted creature gets +1/+1. / Landfall — Whenever a land you control enters,
-- you may pay {1}{G} if this permanent is attached to a creature you control. If you do, create a token that's a copy of
-- that creature. If you didn't create a token this way, create a 1/1 green Insect creature token.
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
-- (lane Y cube rows end)

-- Damn: Destroy target creature. A creature destroyed this way can't be regenerated (nothing in the
-- engine regenerates). / Overload {2}{W}{W}
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1601, 1, 'overload', '{2}{W}{W}');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1601, 1, 'cast', 'destroy', 0, 'creature'), (1601, 1, 'overloaded', 'destroy', 0, 'each_creature');

-- Erode: Destroy target creature or planeswalker. Its controller may search their library for a basic
-- land card, put it onto the battlefield tapped, then shuffle.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, search_type, search_supertype,
                          search_destination, search_enters_tapped, optional) VALUES
    (1602, 1, 'cast', 'destroy', 0, 'permanent', 'creature|planeswalker', NULL, NULL, NULL, NULL, NULL),
    (1602, 2, 'cast', 'search_library', 0, 'target_controller', NULL, 'Land', 'Basic', 'battlefield', 1, 1);

-- Mana Tithe: Counter target spell unless its controller pays {1}.
INSERT INTO card_effects (card_id, position, event, action, amount, target, unless_pays)
    VALUES (1603, 1, 'cast', 'counter', 0, 'spell', '{1}');

-- Consider: Surveil 1. / Draw a card. Mental Note: Mill two cards. / Draw a card. Thought Scour:
-- Target player mills two cards. / Draw a card. Treasure Cruise: Delve / Draw three cards.
INSERT INTO card_cost_options (card_id, position, kind) VALUES (1623, 1, 'delve');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1609, 1, 'cast', 'surveil', 1, 'you'), (1609, 2, 'cast', 'draw', 1, 'you'),
    (1615, 1, 'cast', 'mill', 2, 'you'), (1615, 2, 'cast', 'draw', 1, 'you'),
    (1622, 1, 'cast', 'mill', 2, 'player'), (1622, 2, 'cast', 'draw', 1, 'you'),
    (1623, 1, 'cast', 'draw', 3, 'you');

-- Infernal Grasp: Destroy target creature. You lose 2 life. Damnation: Destroy all creatures. They
-- can't be regenerated.
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1634, 1, 'cast', 'destroy', 0, 'creature'), (1634, 2, 'cast', 'lose_life', 2, 'you'),
    (1630, 1, 'cast', 'destroy', 0, 'each_creature');

-- Bloodchief's Thirst: Kicker {2}{B} / Destroy target creature or planeswalker with mana value 2 or
-- less. If this spell was kicked, instead destroy target creature or planeswalker.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1627, 1, 'kicker', '{2}{B}');
INSERT INTO card_modes (card_id, choose_min, choose_max, kicker_picks) VALUES (1627, 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1627, 1, 'cast', 'destroy', 0, 'permanent', 'creature mv<=2|planeswalker mv<=2', 1),
    (1627, 2, 'cast', 'destroy', 0, 'permanent', 'creature|planeswalker', 2);

-- Seal of Fire: Sacrifice this enchantment: It deals 2 damage to any target. Tarfire: 2 damage to any
-- target. Fireblast: You may sacrifice two Mountains rather than pay this spell's mana cost. / Fireblast
-- deals 4 damage to any target.
INSERT INTO card_activated_abilities (card_id, ability_index, sacrifice) VALUES (1655, 1, 'source');
INSERT INTO card_cost_options (card_id, position, kind, sacrifice, sacrifice_filter)
    VALUES (1645, 1, 'alternative', 2, 'Mountain');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1655, 1, 'activated', 'damage', 2, 'any'), (1659, 1, 'cast', 'damage', 2, 'any'),
    (1645, 1, 'cast', 'damage', 4, 'any');

-- Fyndhorn Elves: {T}: Add {G}.
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1669, 1, '{G}');

-- Exploration: You may play an additional land on each of your turns.
INSERT INTO card_static_abilities (card_id, position, effect, amount) VALUES (1667, 1, 'extra_land_plays', 1);

-- Force of Vigor: If it's not your turn, you may exile a green card from your hand rather than pay this
-- spell's mana cost. / Destroy up to two target artifacts and/or enchantments.
INSERT INTO card_cost_options (card_id, position, kind, exile_from_hand, exile_filter, condition)
    VALUES (1668, 1, 'alternative', 1, 'green', 'not_your_turn');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, target_optional, target_group)
    VALUES (1668, 1, 'cast', 'destroy', 0, 'permanent', 'artifact|enchantment', 1, 1),
           (1668, 2, 'cast', 'destroy', 0, 'permanent', 'artifact|enchantment', 1, 1);

-- Tamiyo's Safekeeping: Target permanent you control gains hexproof and indestructible until end of
-- turn. You gain 2 life.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, continuous_operation,
                          continuous_argument) VALUES
    (1675, 1, 'cast', 'apply_continuous', 0, 'permanent', 'you_control', 'grant_keyword', 'hexproof'),
    (1675, 2, 'cast', 'apply_continuous', 0, 'previous_target', NULL, 'grant_keyword', 'indestructible'),
    (1675, 3, 'cast', 'gain_life', 2, 'you', NULL, NULL, NULL);

-- Test of Courage: Choose one — Exile target card from a graveyard. You gain 2 life; or destroy target
-- artifact or enchantment with mana value 3 or less.
INSERT INTO card_modes (card_id) VALUES (1676);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1676, 1, 'cast', 'exile_graveyard_card', 0, 'graveyard_card', NULL, 1),
    (1676, 2, 'cast', 'gain_life', 2, 'you', NULL, 1),
    (1676, 3, 'cast', 'destroy', 0, 'permanent', 'artifact mv<=3|enchantment mv<=3', 2);

-- Theorix Charm: Choose one — Counter target noncreature spell unless its controller pays {2}; or target
-- creature gets -2/-2 until end of turn; or mill three cards, then draw a card.
INSERT INTO card_modes (card_id) VALUES (1680);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode, unless_pays) VALUES
    (1680, 1, 'cast', 'counter', 0, 'spell', 'noncreature', 1, '{2}'),
    (1680, 2, 'cast', 'adjust_stats', -2, 'creature', NULL, 2, NULL),
    (1680, 3, 'cast', 'mill', 3, 'you', NULL, 3, NULL),
    (1680, 4, 'cast', 'draw', 1, 'you', NULL, 3, NULL);

-- Gloomlake Verge: {T}: Add {U}. / {T}: Add {B}. Activate only if you control an Island or a Swamp.
-- Riverpyre Verge: {T}: Add {R}. / {T}: Add {U}. Activate only if you control an Island or a Mountain.
UPDATE cards SET produces = '{U}' WHERE id = 1679;
UPDATE cards SET produces = '{R}' WHERE id = 1690;
INSERT INTO card_mana_abilities (card_id, ability_index, produces, condition, condition_argument) VALUES
    (1679, 1, '{B}', 'control_subtype', 'Island|Swamp'),
    (1690, 1, '{U}', 'control_subtype', 'Island|Mountain');

-- Crop Rotation: As an additional cost to cast this spell, sacrifice a land. / Search your library for a
-- land card, put that card onto the battlefield, then shuffle.
INSERT INTO card_additional_costs (card_id, position, kind, filter) VALUES (1664, 1, 'sacrifice', 'land');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_type, search_destination)
    VALUES (1664, 1, 'cast', 'search_library', 0, 'you', 'Land', 'battlefield');

-- Primeval Titan: Trample / Whenever this creature enters or attacks, you may search your library for up
-- to two land cards, put them onto the battlefield tapped, then shuffle.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1672, 1, 'enters', 'self'), (1672, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_type,
                          search_destination, search_enters_tapped, optional) VALUES
    (1672, 1, 'triggered', 'search_library', 2, 'you', 1, 'Land', 'battlefield', 1, 1),
    (1672, 1, 'triggered', 'search_library', 2, 'you', 2, 'Land', 'battlefield', 1, 1);

-- Goblin Engineer: When this creature enters, you may search your library for an artifact card, put it
-- into your graveyard, then shuffle. / {R}, {T}, Sacrifice an artifact: Return target artifact card with
-- mana value 3 or less from your graveyard to the battlefield.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1647, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, sacrifice, sacrifice_filter)
    VALUES (1647, 1, '{R}', 1, 'permanent', 'artifact');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, search_type,
                          search_destination, optional, target_filter) VALUES
    (1647, 1, 'triggered', 'search_library', 0, 'you', 1, 'Artifact', 'graveyard', 1, NULL),
    (1647, 1, 'activated', 'return_graveyard_to_battlefield', 0, 'own_graveyard_permanent', 1, NULL, NULL,
         NULL, 'artifact mv<=3');

-- Harvester of Misery: Menace / When this creature enters, other creatures get -2/-2 until end of turn. /
-- {1}{B}, Discard this card: Target creature gets -2/-2 until end of turn.
-- Armus, Skin of Evil: Menace / At the beginning of your end step, target opponent discards two cards. /
-- {2}{B}, Discard this card: Target creature gets -4/-4 until end of turn.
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

-- Iron-Shield Elf: Discard a card: This creature gains indestructible until end of turn. Tap it.
INSERT INTO card_activated_abilities (card_id, ability_index, discard_cost) VALUES (1635, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, continuous_operation, continuous_argument) VALUES
    (1635, 1, 'activated', 'apply_continuous', 0, 'self', 'grant_keyword', 'indestructible'),
    (1635, 2, 'activated', 'tap', 0, 'self', NULL, NULL);

-- Mutagenic Growth: ({G/P} can be paid with either {G} or 2 life.) Target creature gets +2/+2 until end of turn.
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1703, 1, 'cast', 'adjust_stats', 2, 'creature');

-- Samut, Hazoret's Champion: Creatures you control have haste.
INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument)
    VALUES (1654, 1, 'grant_keyword', 'creature you_control', 'grant_keyword', 'haste');

-- Voldaren Epicure: When this creature enters, it deals 1 damage to each opponent. Create a Blood token.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1661, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, token_card_id) VALUES
    (1661, 1, 'triggered', 'damage', 1, 'each_opponent', NULL),
    (1661, 2, 'triggered', 'create_token', 1, 'you', 3016);

-- Memnarch, the Warden: Indestructible / When Memnarch enters, create two 1/1 colorless Myr artifact
-- creature tokens. / Whenever Memnarch attacks, draw a card for each artifact you control.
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

-- Skateboard: When this Equipment enters, tap target permanent. / Equipped creature gets +1/+0 and has
-- haste. / Equip {1}
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1707, 1, 'enters', 'self');
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument,
                                   continuous_power, continuous_toughness) VALUES
    (1707, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 1, 0),
    (1707, 2, 'grant_keyword', 'attached', 'grant_keyword', 'haste', NULL, NULL);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sorcery_speed) VALUES (1707, 1, '{1}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1707, 1, 'triggered', 'tap', 0, 'permanent', NULL),
    (1707, 1, 'activated', 'attach', 0, 'creature', 'you_control');

-- Tormod's Crypt: {T}, Sacrifice this artifact: Exile target player's graveyard.
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1710, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1710, 1, 'activated', 'exile_graveyard', 0, 'player');

-- Slickshot Show-Off: Flying, haste / Whenever you cast a noncreature spell, this creature gets +2/+0
-- until end of turn. / Plot {1}{R}
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1656, 1, 'plot', '{1}{R}');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1656, 1, 'cast', 'any', 'you', 'noncreature');
INSERT INTO card_effects (card_id, position, event, action, amount, target, continuous_operation, continuous_power,
                          continuous_toughness)
    VALUES (1656, 1, 'triggered', 'apply_continuous', 0, 'self', 'adjust_stats', 2, 0);

-- Salt Vampire: Lifelink / When this creature enters, look at target opponent's hand. You may choose a
-- nonland card from it. If you do, that player exiles that card, then draws a card.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1638, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_filter, optional, condition) VALUES
    (1638, 1, 'triggered', 'look_hand', 0, 'target_opponent', NULL, NULL, NULL),
    (1638, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 'nonland', 1, NULL),
    (1638, 3, 'triggered', 'draw', 1, 'previous_target', NULL, NULL, 'if_you_did');

-- Zero, Incorporeal Sensate: Lifelink / When Zero enters, look at target opponent's hand. You may exile a
-- nonland card from it. For as long as that card remains exiled, its owner may play it. A spell cast this
-- way costs {2} more to cast.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1692, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, optional, look_filter, then_play,
                          then_play_until, then_play_cost_increase, then_play_by_owner) VALUES
    (1692, 1, 'triggered', 'look_hand', 0, 'target_opponent', NULL, NULL, NULL, NULL, NULL, NULL),
    (1692, 2, 'triggered', 'exile_chosen', 1, 'previous_target', 1, 'nonland', 'play',
         'while_exiled', 2, 1);

-- Shorikai, Genesis Engine: {1}, {T}: Draw two cards, then discard a card. Create a 1/1 colorless Pilot
-- creature token with "This token crews Vehicles as though its power were 2 greater." / Crew 8
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, crew) VALUES
    (1677, 1, '{1}', 1, 0), (1677, 2, '', 0, 8);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id,
                          continuous_operation, continuous_argument) VALUES
    (1677, 1, 'activated', 'draw', 2, 'you', 1, NULL, NULL, NULL),
    (1677, 2, 'activated', 'discard', 1, 'you', 1, NULL, NULL, NULL),
    (1677, 3, 'activated', 'create_token', 1, 'you', 1, 3021, NULL, NULL),
    (1677, 1, 'activated', 'apply_continuous', 0, 'self', 2, NULL, 'add_type', 'Creature');

-- Stingcaster Mage: Haste / When this creature enters, target instant or sorcery card in your graveyard
-- gains flashback until end of turn. The flashback cost is equal to its mana cost.
INSERT INTO card_effects (card_id, position, event, action, target, target_filter, cast_permission_cost,
                          cast_permission_exile)
    VALUES (1658, 1, 'enters', 'grant_temporary_cast', 'own_graveyard_card', 'instant|sorcery', NULL, 1);

-- Ledger Shredder: Flying / Whenever a player casts their second spell each turn, this creature connives.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, nth_this_turn)
    VALUES (1614, 1, 'cast', 'any', 'any', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, amount_from, counter_kind, connive) VALUES
    (1614, 1, 'triggered', 'draw', 1, 'you', NULL, NULL, 1),
    (1614, 2, 'triggered', 'discard', 1, 'you', NULL, NULL, NULL),
    (1614, 3, 'triggered', 'put_counters', 0, 'self', 'discarded_nonland', '+1/+1', NULL);

-- Carnivorous Cultivator: Deathtouch / This creature enters prepared. / Whenever this creature deals combat
-- damage to a player, return target land card from your graveyard to your hand. // Enroot: Search your
-- library for a land card, put it into your graveyard, then shuffle.
UPDATE card_faces SET enters_prepared = 1 WHERE card_id IN (1663, 1652);
INSERT INTO card_triggers (card_id, ability_index, event, subject)
    VALUES (1663, 1, 'deals_combat_damage', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, search_type, search_destination)
    VALUES (1663, 1, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_card', 'land', NULL, NULL),
           (4663, 1, 'cast', 'search_library', 0, 'you', NULL, 'Land', 'graveyard');

-- Pompous Battlemage: Prowess / This creature enters prepared. // Improvised Act: You may discard a card.
-- If you do, draw a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, optional, condition) VALUES
    (4652, 1, 'cast', 'discard', 1, 'you', 1, NULL),
    (4652, 2, 'cast', 'draw', 1, 'you', NULL, 'if_you_did');

-- Questing Druid: Whenever you cast a spell that's white, blue, black, or red, put a +1/+1 counter on this
-- creature. // Seek the Beast: Exile the top two cards of your library. Until your next end step, you may
-- play those cards.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1686, 1, 'cast', 'any', 'you', 'white|blue|black|red');
INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind, then_play, then_play_until) VALUES
    (1686, 1, 'triggered', 'put_counters', 1, 'self', '+1/+1', NULL, NULL),
    (4686, 1, 'cast', 'exile_library_top', 2, 'you', NULL, 'play', 'your_next_end_step');

-- Tasha Yar, Out of Time: Haste / When Tasha Yar dies, exile the top card of your library. Until the end of
-- your next turn, you may play that card. / {2}{R}, Exile this card from your graveyard: Create a token
-- that's a copy of this card. Sacrifice it at the beginning of the next end step. Activate only as a sorcery.
INSERT INTO card_triggers (card_id, ability_index, event, subject, to_zone)
    VALUES (1660, 1, 'leaves_battlefield', 'self', 'graveyard');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard, sorcery_speed)
    VALUES (1660, 1, '{2}{R}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, then_play, then_play_until, then_delayed) VALUES
    (1660, 1, 'triggered', 'exile_library_top', 1, 'you', 'play', 'end_of_your_next_turn', NULL),
    (1660, 1, 'activated', 'create_token_copy', 0, 'self', NULL, NULL, 1),
    (1660, 1, 'delayed', 'sacrifice_it', 0, 'none', NULL, NULL, NULL);

-- Ba Sing Se: This land enters tapped unless you control a basic land. / {T}: Add {G}. / {2}{G}, {T}:
-- Earthbend 2. Activate only as a sorcery.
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

-- No rules beyond printed keywords: Monastery Swiftspear

-- MTGO Vintage Cube additions, batch 2.
-- Geist of Saint Thalia: Flying / Noncreature spells you cast cost {1} less to cast.
INSERT INTO card_static_abilities (card_id, position, effect, amount, spell_filter, player)
    VALUES (1612, 1, 'cost_reduction', 1, 'noncreature', 'you');

-- Emry, Lurker of the Loch: Affinity for artifacts / When Emry enters, mill four cards. / {T}: Choose target
-- artifact card in your graveyard. You may cast that card this turn.
INSERT INTO card_static_abilities (card_id, position, effect, affects, object_filter)
    VALUES (1611, 1, 'affinity', 'self', 'artifact');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1611, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (1611, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, cast_permission_exile) VALUES
    (1611, 1, 'triggered', 'mill', 4, 'you', NULL, NULL),
    (1611, 1, 'activated', 'grant_temporary_cast', 0, 'own_graveyard_card', 'artifact', 3);

-- Council of Reeds: The "legend rule" doesn't apply to creatures you control. / At the beginning of combat on
-- your turn, if you've cast a noncreature spell this turn, create a token that's a copy of Council of Reeds.
INSERT INTO card_static_abilities (card_id, position, effect, filter)
    VALUES (1610, 1, 'no_legend_rule', 'creature you_control');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_cast_noncreature)
    VALUES (1610, 1, 'step_begins', 'any', 'you', 'begin_combat', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1610, 1, 'triggered', 'create_token_copy', 0, 'self');

-- Proft's Eidetic Memory: When this enters, draw a card. / You have no maximum hand size. / At the beginning of
-- combat on your turn, if you've drawn more than one card this turn, put X +1/+1 counters on target creature you
-- control, where X is the number of cards you've drawn this turn minus one.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1618, 1, 'no_max_hand_size');
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, step, if_cards_drawn) VALUES
    (1618, 1, 'enters', 'self', 'any', NULL, 0),
    (1618, 2, 'step_begins', 'any', 'you', 'begin_combat', 2);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, counter_kind,
                          amount_from, condition, condition_count) VALUES
    (1618, 1, 'triggered', 'draw', 1, 'you', 1, NULL, NULL, NULL, NULL, 0),
    (1618, 1, 'triggered', 'put_counters', 0, 'creature', 2, 'you_control', '+1/+1',
         'draws_minus_one', 'cards_drawn_at_least', 2);

-- Dead // Gone: Dead deals 2 damage to target creature. // Return target creature you don't control to its
-- owner's hand.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1641, 1, 'cast', 'damage', 2, 'creature', NULL),
    (4641, 1, 'cast', 'return_to_hand', 0, 'creature', 'opponent_controls');

-- Boomerang Basics: Return target nonland permanent to its owner's hand. If you controlled that permanent, draw
-- a card.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1608, 1, 'cast', 'return_to_hand', 0, 'permanent', 'nonland', NULL),
    (1608, 2, 'cast', 'draw', 1, 'you', NULL, 'target_was_yours');

-- Lava Dart: 1 damage to any target. / Flashback—Sacrifice a Mountain.
INSERT INTO card_graveyard_casting (card_id, mana_cost, exile_on_leave_stack, sacrifice_filter)
    VALUES (1648, '', 1, 'Mountain');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (1648, 1, 'cast', 'damage', 1, 'any');

-- Mole Man, Moloid Master: You may play lands from your graveyard. / Landfall — Whenever a land you control enters,
-- create a 1/1 green Minion creature token named Moloid with "Whenever this token attacks, you may mill a card."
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

-- Wight of the Reliquary: Vigilance / +1/+1 for each creature card in your graveyard. / {T}, Sacrifice another
-- creature: Search your library for a land card, put it onto the battlefield tapped, then shuffle.
-- Elvish Reclaimer: +2/+2 as long as there are three or more land cards in your graveyard. / {2}, {T}, Sacrifice
-- a land: Search your library for a land card, put it onto the battlefield tapped, then shuffle.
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

-- Spider-Woman, Stunning Savior: Flying / Artifacts and creatures your opponents control enter tapped.
INSERT INTO card_zone_replacements (card_id, position, kind)
    VALUES (1678, 1, 'opponents_creatures_enter_tapped');

-- Everflowing Chalice: Multikicker {2} / Enters with a charge counter for each time it was kicked. / {T}: Add {C}
-- for each charge counter on this artifact.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1699, 1, 'multikicker', '{2}');
INSERT INTO card_entering_counters (card_id, counter_kind, per_x) VALUES (1699, 'charge', 1);
INSERT INTO card_mana_abilities (card_id, ability_index, produces, multiplier)
    VALUES (1699, 1, '{C}', 'charge_counters');

-- Engineered Explosives: Sunburst / {2}, Sacrifice this artifact: Destroy each nonland permanent with mana value
-- equal to the number of charge counters on this artifact.
INSERT INTO card_entering_counters (card_id, counter_kind, per_color_spent) VALUES (1698, 'charge', 1);
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, sacrifice, x_from_counters)
    VALUES (1698, 1, '{2}', 'source', 'charge');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter)
    VALUES (1698, 1, 'activated', 'destroy', 0, 'each_permanent', 'nonland mv<=x mv>=x');

-- Quirion Ranger: Return a Forest you control to its owner's hand: Untap target creature. Activate only once each
-- turn.
INSERT INTO card_activated_abilities (card_id, ability_index, return_filter, once_each_turn)
    VALUES (1673, 1, 'Forest', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1673, 1, 'activated', 'untap', 0, 'creature');

-- Roiling Canopy: This land enters tapped. / Whenever a Forest you control enters, if you control at least five
-- other Forests, target creature you control gets +3/+3 until end of turn. / {T}: Add {G}.
UPDATE cards SET produces = '{G}' WHERE id = 1674;
INSERT INTO card_zone_replacements (card_id, position, kind) VALUES (1674, 1, 'enter_tapped');
INSERT INTO card_triggers (card_id, ability_index, event, subject, filter, if_controls_count, if_controls_filter)
    VALUES (1674, 1, 'enters', 'any', 'Forest you_control', 5, 'another Forest');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition, condition_filter,
                          condition_count)
    VALUES (1674, 1, 'triggered', 'adjust_stats', 3, 'creature', 'you_control', 'controls_at_least',
            'another Forest', 5);

-- The Echoverse Fulcrum: When this enters, draw a card, then discard a card. / {5}, {T}, Exile this: Destroy all
-- creatures. Activate only as a sorcery.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1708, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, exile_source, sorcery_speed)
    VALUES (1708, 1, '{5}', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1708, 1, 'triggered', 'draw', 1, 'you'), (1708, 2, 'triggered', 'discard', 1, 'you'),
    (1708, 1, 'activated', 'destroy', 0, 'each_creature');

-- Myr Battlesphere: When this creature enters, create four 1/1 colorless Myr artifact creature tokens. / Whenever
-- this creature attacks, you may tap X untapped Myr you control. If you do, this creature gets +X/+0 until end of
-- turn and deals X damage to the player or planeswalker it's attacking.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1704, 1, 'enters', 'self'), (1704, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, token_card_id, choice_filter) VALUES
    (1704, 1, 'triggered', 'create_token', 4, 'you', 1, 3700, NULL),
    (1704, 1, 'triggered', 'tap_chosen_for_damage', 0, 'you', 2, NULL, 'Myr');

-- Mystic Forge: You may look at the top card of your library any time. / You may cast artifact spells and colorless
-- spells from the top of your library. / {T}, Pay 1 life: Exile the top card of your library.
INSERT INTO card_static_abilities (card_id, position, effect, spell_filter)
    VALUES (1705, 1, 'cast_from_library_top', 'artifact|colorless');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, life) VALUES (1705, 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1705, 1, 'activated', 'exile_library_top', 1, 'you');

-- MTGO Vintage Cube additions, batch 3.
-- Bilbo, Thief in the Night: Spells you cast from anywhere other than your hand cost {1} less to cast. / Whenever
-- Bilbo attacks, you may cast an artifact, instant, or sorcery spell from your graveyard. If an instant or sorcery
-- spell cast this way would be put into your graveyard, exile it instead.
INSERT INTO card_static_abilities (card_id, position, effect, amount, player)
    VALUES (1607, 1, 'cost_reduction_not_from_hand', 1, 'you');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1607, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, count_filter)
    VALUES (1607, 1, 'triggered', 'cast_from_own_graveyard', 'artifact|instant|sorcery');

-- Exhume: Each player puts a creature card from their graveyard onto the battlefield.
INSERT INTO card_effects (card_id, position, event, action) VALUES (1631, 1, 'cast', 'exhume');

-- Expressive Iteration: Look at the top three cards of your library. Put one of them into your hand, put one of them
-- on the bottom of your library, and exile one of them. You may play the exiled card this turn.
INSERT INTO card_effects (card_id, position, event, action) VALUES (1688, 1, 'cast', 'split_top_three');

-- Escape to the Wilds: Exile the top five cards of your library. You may play cards exiled this way until the end of
-- your next turn. / You may play an additional land this turn.
INSERT INTO card_effects (card_id, position, event, action, amount, target, then_play, then_play_until) VALUES
    (1684, 1, 'cast', 'exile_library_top', 5, 'you', 'play', 'end_of_your_next_turn'),
    (1684, 2, 'cast', 'extra_land_play', 1, 'you', NULL, NULL);

-- Hit It!: Creatures you control have haste. / When this enchantment enters, reveal the top five cards of your
-- library. Put a land card from among them onto the battlefield tapped and the rest into your graveyard.
INSERT INTO card_static_abilities (card_id, position, effect, filter, continuous_operation, continuous_argument)
    VALUES (1685, 1, 'grant_keyword', 'creature you_control', 'grant_keyword', 'haste');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1685, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_rest)
    VALUES (1685, 1, 'triggered', 'look_take', 5, 'you', 1, 'land', 'graveyard_battlefield_tapped');

-- Deliver from Chaos: Exile target artifact or creature. Create X 1/1 colorless Borg artifact creature tokens, where
-- X is that permanent's mana value.
INSERT INTO cards (id, name, rules_text, power, toughness) VALUES (3702, 'Borg', '', 1, 1);
INSERT INTO card_types (card_id, type) VALUES (3702, 'Artifact'), (3702, 'Creature');
INSERT INTO card_subtypes (card_id, subtype) VALUES (3702, 'Borg');
INSERT INTO token_cards (card_id, colors) VALUES (3702, '');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from, token_card_id) VALUES
    (1691, 1, 'cast', 'exile', 0, 'permanent', 'artifact|creature', NULL, NULL),
    (1691, 2, 'cast', 'create_token', 0, 'you', NULL, 'target_mana_value', 3702);

-- Fabled Passage: {T}, Sacrifice this land: Search your library for a basic land card, put it onto the battlefield
-- tapped, then shuffle. Then if you control four or more lands, untap that land.
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source, sacrifice) VALUES (1694, 1, 1, 'source');
INSERT INTO card_effects (card_id, position, event, action, target, search_type, search_supertype, search_destination,
                          search_enters_tapped, condition, condition_filter, condition_count) VALUES
    (1694, 1, 'activated', 'search_library', 'you', 'Land', 'Basic', 'battlefield', 1, NULL, NULL, 0),
    (1694, 2, 'activated', 'untap_put', 'none', NULL, NULL, NULL, NULL, 'controls_at_least', 'land', 4);

-- Toph, Greatest Earthbender: When Toph enters, earthbend X, where X is the amount of mana spent to cast her. / Land
-- creatures you control have double strike.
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

-- Cecil, Dark Knight: Darkness — Whenever Cecil deals damage, you lose that much life. Then if your life total is less
-- than or equal to half your starting life total, untap Cecil and transform it. // Cecil, Redeemed Paladin: Protect —
-- Whenever Cecil attacks, other attacking creatures gain indestructible until end of turn.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1628, 1, 'deals_damage', 'self'), (4628, 1, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, amount_from, condition,
                          condition_count, continuous_operation, continuous_argument) VALUES
    (1628, 1, 'triggered', 'lose_life', 0, 'you', NULL, 'event_amount', NULL, 0, NULL, NULL),
    (1628, 2, 'triggered', 'untap_source', 0, 'none', NULL, NULL, 'life_at_most', 10, NULL, NULL),
    (1628, 3, 'triggered', 'transform', 0, 'self', NULL, NULL, 'life_at_most', 10, NULL, NULL),
    (4628, 1, 'triggered', 'apply_continuous', 0, 'each_creature', 'another attacking', NULL, NULL, 0,
         'grant_keyword', 'indestructible');

-- Gau, Feral Youth: Rage — Whenever Gau attacks, put a +1/+1 counter on it. / At the beginning of each end step, if a
-- card left your graveyard this turn, Gau deals damage equal to its power to each opponent.
INSERT INTO card_triggers (card_id, ability_index, event, subject, step, if_card_left_graveyard) VALUES
    (1646, 1, 'attacks', 'self', NULL, 0), (1646, 2, 'step_begins', 'any', 'end', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, amount_from) VALUES
    (1646, 1, 'triggered', 'put_counters', 1, 'self', 1, '+1/+1', NULL),
    (1646, 1, 'triggered', 'damage', 0, 'each_opponent', 2, NULL, 'source_power');

-- Night Nurse, Healer of Heroes: Flash / Lifelink / When Night Nurse enters, choose target permanent card in your
-- graveyard that was put there from anywhere this turn. Return it to your hand.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1604, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, graveyard_this_turn)
    VALUES (1604, 1, 'triggered', 'return_graveyard_to_hand', 0, 'own_graveyard_permanent', 1);

-- Bonecrusher Giant: Whenever this creature becomes the target of a spell, this creature deals 2 damage to that spell's
-- controller. // Stomp: Damage can't be prevented this turn. Stomp deals 2 damage to any target.
INSERT INTO card_triggers (card_id, ability_index, event, subject, by_spell)
    VALUES (1640, 1, 'becomes_target', 'self', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES
    (1640, 1, 'triggered', 'damage', 2, 'event_player'),
    (4640, 1, 'cast', 'damage_cant_be_prevented', 0, 'none'), (4640, 2, 'cast', 'damage', 2, 'any');

-- Garruk, Curse Breaker: Whenever a creature you control with power 4 or greater enters, draw a card. / +2: Untap up to
-- two target lands. / −3: Create a 4/4 green Beast creature token with trample. / −4: Until your next turn, whenever one
-- or more creatures attack one of your opponents, those creatures get +2/+2 and gain trample until end of turn.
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

-- The Theorist, Jace Beleren: At the beginning of each opponent's draw step, you draw a card. / +1: Create a 1/1 blue
-- Illusion creature token. / −2: For each opponent, return up to one target artifact or creature that player controls to
-- its owner's hand. / −6: Draw three cards. Then put X +1/+1 counters on each creature you control, where X is the number
-- of cards in your hand.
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

-- Wan Shi Tong, Librarian: When Wan Shi Tong enters, put X +1/+1 counters on him. Then draw half X cards, rounded down. /
-- Whenever an opponent searches their library, put a +1/+1 counter on Wan Shi Tong and draw a card.
INSERT INTO card_triggers (card_id, ability_index, event, subject, player) VALUES
    (1624, 1, 'enters', 'self', 'any'), (1624, 2, 'searches_library', 'any', 'opponent');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, counter_kind, amount_x, amount_from) VALUES
    (1624, 1, 'triggered', 'put_counters', 0, 'self', 1, '+1/+1', 1, NULL),
    (1624, 2, 'triggered', 'draw', 0, 'you', 1, NULL, NULL, 'half_x'),
    (1624, 1, 'triggered', 'put_counters', 1, 'self', 2, '+1/+1', NULL, NULL),
    (1624, 2, 'triggered', 'draw', 1, 'you', 2, NULL, NULL, NULL);

-- Into the Flood Maw: Gift a tapped Fish / Return target creature an opponent controls to its owner's hand. If the gift
-- was promised, instead return target nonland permanent an opponent controls to its owner's hand. (The gift is written
-- as a kicker of {0}; the Fish comes before the other effects.)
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

-- Paradoxical Outcome: Return any number of target nonland, nontoken permanents you control to their owners' hands. Draw
-- a card for each card returned to your hand this way.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, any_targets, amount_from) VALUES
    (1617, 1, 'cast', 'return_to_hand', 0, 'permanent', 'nonland nontoken you_control', 1, NULL),
    (1617, 2, 'cast', 'draw', 0, 'you', NULL, NULL, 'returned_to_hand');

-- Seasoned Cryomancer: When this creature enters, draw two cards, then discard two cards. When you discard one or more
-- nonland cards this way, tap up to that many target creatures and put a stun counter on each of them. / {3}{U}{U}, Exile
-- this card from your graveyard: Draw two cards.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1619, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard)
    VALUES (1619, 1, '{3}{U}{U}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, condition, target_optional, targets_x) VALUES
    (1619, 1, 'triggered', 'draw', 2, 'you', NULL, NULL, NULL),
    (1619, 2, 'triggered', 'discard', 2, 'you', NULL, NULL, NULL),
    (1619, 3, 'triggered', 'reflexive_trigger', 1, 'none', 'discarded_nonland', NULL, NULL),
    (1619, 1, 'reflexive', 'tap_stun', 0, 'creature', NULL, 1, 1),
    (1619, 1, 'activated', 'draw', 2, 'you', NULL, NULL, NULL);

-- Murktide Regent: Delve / Flying / This creature enters with a +1/+1 counter on it for each instant and sorcery card
-- exiled with it. / Whenever an instant or sorcery card leaves your graveyard, put a +1/+1 counter on this creature.
INSERT INTO card_cost_options (card_id, position, kind) VALUES (1616, 1, 'delve');
INSERT INTO card_entering_counters (card_id, counter_kind, per_delved_spell) VALUES (1616, '+1/+1', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject, player, filter)
    VALUES (1616, 1, 'leaves_graveyard', 'any', 'you', 'instant|sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind)
    VALUES (1616, 1, 'triggered', 'put_counters', 1, 'self', '+1/+1');

-- MTGO cube, part 4: Flame of Anor to Thespian's Stage.

-- Flame of Anor: Choose one. If you control a Wizard as you cast this spell, you may choose two instead. / Target player
-- draws two cards. / Destroy target artifact. / Flame of Anor deals 5 damage to target creature.
INSERT INTO card_modes (card_id, choose_min, choose_max, more_if_controls) VALUES (1689, 1, 2, 'Wizard');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, mode) VALUES
    (1689, 1, 'cast', 'draw', 2, 'player', NULL, 1),
    (1689, 2, 'cast', 'destroy', 0, 'permanent', 'artifact', 2),
    (1689, 3, 'cast', 'damage', 5, 'creature', NULL, 3);

-- Soul-Scar Mage: Prowess / If a source you control would deal noncombat damage to a creature an opponent controls, put
-- that many -1/-1 counters on that creature instead.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1657, 1, 'noncombat_damage_as_counters');

-- Grindstone: {3}, {T}: Target player mills two cards. If two cards that share a color were milled this way, repeat this
-- process.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1700, 1, '{3}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (1700, 1, 'activated', 'mill_repeat', 2, 'player');

-- Jeweled Amulet: {1}, {T}: Put a charge counter on this artifact. Note the type of mana spent to pay this activation
-- cost. Activate only if there are no charge counters on this artifact. / {T}, Remove a charge counter from this
-- artifact: Add one mana of this artifact's last noted type.
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source, condition)
    VALUES (1701, 1, '{1}', 1, 'no_charge_counters');
INSERT INTO card_effects (card_id, position, event, action, amount, target, counter_kind) VALUES
    (1701, 1, 'activated', 'put_counters', 1, 'self', 'charge'),
    (1701, 2, 'activated', 'note_mana', 0, 'self', NULL);
INSERT INTO card_mana_abilities (card_id, ability_index, tap_source, remove_counter_kind, remove_counter_count, produces, variable)
    VALUES (1701, 1, 1, 'charge', 1, '{W}|{U}|{B}|{R}|{G}|{C}', 'noted_mana');

-- Den of the Bugbear: If you control two or more other lands, this land enters tapped. / {T}: Add {R}. / {3}{R}: Until
-- end of turn, this land becomes a 3/2 red Goblin creature with "Whenever this creature attacks, create a 1/1 red Goblin
-- creature token that's tapped and attacking." It's still a land.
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

-- Monstrous Rage: Target creature gets +2/+0 until end of turn. Create a Monster Role token attached to it.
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

-- Dark Depths: Dark Depths enters with ten ice counters on it. / {3}: Remove an ice counter from Dark Depths. / When Dark
-- Depths has no ice counters on it, sacrifice it. If you do, create Marit Lage, a legendary 20/20 black Avatar creature
-- token with flying and indestructible.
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

-- Thespian's Stage: {T}: Add {C}. / {2}, {T}: This land becomes a copy of target land, except it has this ability.
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (1709, 1, '{C}');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, tap_source) VALUES (1709, 1, '{2}', 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, copy_keeps_ability)
    VALUES (1709, 1, 'activated', 'become_copy', 0, 'permanent', 'land', 1);

-- MTGO cube, part 5: Nethergoyf to Delayed Blast Fireball.

-- Nethergoyf: Its power is equal to the number of card types among cards in your graveyard and its toughness is equal to
-- that number plus 1. / Escape—{2}{B}, Exile any number of other cards from your graveyard with four or more card types
-- among them.
INSERT INTO card_static_abilities (card_id, position, effect, affects, amount, player)
    VALUES (1636, 1, 'stats_equal_graveyard_types', 'self', 1, 'you');
INSERT INTO card_graveyard_casting (card_id, mana_cost, escape_types) VALUES (1636, '{2}{B}', 4);

-- Kinnan, Bonder Prodigy: Whenever you tap a nonland permanent for mana, add one mana of any type that permanent
-- produced. / {5}{G}{U}: Look at the top five cards of your library. You may put a non-Human creature card from among
-- them onto the battlefield. Put the rest on the bottom of your library in a random order.
INSERT INTO card_static_abilities (card_id, position, effect, object_filter)
    VALUES (1693, 1, 'extra_produced_mana_when_tapped', 'nonland');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost) VALUES (1693, 1, '{5}{G}{U}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, look_take, look_filter, look_optional, look_rest)
    VALUES (1693, 1, 'activated', 'look_take', 5, 'you', 1, 'creature non-Human', 1, 'random_battlefield');

-- Phyrexian Dragon Engine: Double strike / When this creature enters from your graveyard, you may discard your hand. If
-- you do, draw three cards. / Unearth {3}{R}{R} / (Melds with Mishra, Claimed by Gix, which isn't in the cube.)
INSERT INTO card_triggers (card_id, ability_index, event, subject, from_zone) VALUES (1651, 1, 'enters', 'self', 'graveyard');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_graveyard, stays_in_graveyard, sorcery_speed)
    VALUES (1651, 2, '{3}{R}{R}', 1, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, optional, condition, then_gains, then_delayed) VALUES
    (1651, 1, 'triggered', 'discard_hand', 0, 'you', 1, 1, NULL, NULL, NULL),
    (1651, 2, 'triggered', 'draw', 3, 'you', 1, NULL, 'if_you_did', NULL, NULL),
    (1651, 3, 'activated', 'unearth', 0, 'none', 2, NULL, NULL, 'haste', 1),
    (1651, 4, 'delayed', 'exile_it', 0, 'none', 2, NULL, NULL, NULL, NULL);

-- Overlord of the Balemurk: Impending 5—{1}{B} / Whenever this permanent enters or attacks, mill four cards, then you may
-- return a non-Avatar creature card or a planeswalker card from your graveyard to your hand.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, time_counters) VALUES (1637, 1, 'impending', '{1}{B}', 5);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES
    (1637, 1, 'enters', 'self'), (1637, 2, 'attacks', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, count_filter) VALUES
    (1637, 1, 'triggered', 'mill', 4, 'you', 1, NULL),
    (1637, 2, 'triggered', 'graveyard_choice_to_hand', 0, 'none', 1, 'creature non-Avatar|planeswalker'),
    (1637, 3, 'triggered', 'mill', 4, 'you', 2, NULL),
    (1637, 4, 'triggered', 'graveyard_choice_to_hand', 0, 'none', 2, 'creature non-Avatar|planeswalker');

-- Beseech the Mirror: Bargain / Search your library for a card, exile it face down, then shuffle. If this spell was
-- bargained, you may cast the exiled card without paying its mana cost if that spell's mana value is 4 or less. Put the
-- exiled card into your hand if it wasn't cast this way.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, sacrifice, sacrifice_filter)
    VALUES (1626, 1, 'kicker', '{0}', 1, 'artifact|enchantment|token');
INSERT INTO card_effects (card_id, position, event, action, amount, target, search_destination) VALUES
    (1626, 1, 'cast', 'search_library', 0, 'you', 'exile_face_down'),
    (1626, 2, 'cast', 'cast_or_take_searched', 4, 'none', NULL);

-- Delayed Blast Fireball: It deals 2 damage to each opponent and each creature they control. If this spell was cast from
-- exile, it deals 5 damage to each opponent and each creature they control instead. / Foretell {4}{R}{R}
INSERT INTO card_cost_options (card_id, position, kind, mana_cost) VALUES (1642, 1, 'foretell', '{4}{R}{R}');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter, condition) VALUES
    (1642, 1, 'cast', 'damage', 2, 'each_opponent', NULL, 'not_cast_from_exile'),
    (1642, 2, 'cast', 'damage', 2, 'each_creature', 'opponent_controls', 'not_cast_from_exile'),
    (1642, 3, 'cast', 'damage', 5, 'each_opponent', NULL, 'cast_from_exile'),
    (1642, 4, 'cast', 'damage', 5, 'each_creature', 'opponent_controls', 'cast_from_exile');

-- MTGO cube, part 6: Talon Gates of Madara to Graveyard Trespasser.

-- Talon Gates of Madara: When this land enters, up to one target creature phases out. / {T}: Add {C}. / {1}, {T}: Add
-- one mana of any color. / {4}: Put this card from your hand onto the battlefield.
INSERT INTO card_mana_abilities (card_id, ability_index, mana_cost, produces) VALUES
    (1695, 1, '{0}', '{C}'), (1695, 2, '{1}', '{W}|{U}|{B}|{R}|{G}');
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1695, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, mana_cost, from_hand, stays_in_graveyard)
    VALUES (1695, 2, '{4}', 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_optional) VALUES
    (1695, 1, 'triggered', 'phase_out', 0, 'creature', 1, 1),
    (1695, 2, 'activated', 'return_this_card', 0, 'none', 2, NULL);

-- Witch Enchanter: When this creature enters, destroy target artifact or enchantment an opponent controls.
-- // Witch-Blessed Meadow: As this land enters, you may pay 3 life. If you don't, it enters tapped. / {T}: Add {W}.
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1605, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1605, 1, 'triggered', 'destroy', 0, 'permanent', 'artifact opponent_controls|enchantment opponent_controls');
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (4605, 1, 'pay_life_or_enter_tapped', 3);
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (4605, 1, '{W}');

-- Sink into Stupor: Return target spell or nonland permanent an opponent controls to its owner's hand.
-- // Soporific Springs: As this land enters, you may pay 3 life. If you don't, it enters tapped. / {T}: Add {U}.
INSERT INTO card_effects (card_id, position, event, action, amount, target, target_filter) VALUES
    (1620, 1, 'cast', 'return_to_hand', 0, 'spell_or_permanent', 'nonland opponent_controls');
INSERT INTO card_zone_replacements (card_id, position, kind, life) VALUES (4620, 1, 'pay_life_or_enter_tapped', 3);
INSERT INTO card_mana_abilities (card_id, ability_index, produces) VALUES (4620, 1, '{U}');

-- Graveyard Trespasser: Ward—Discard a card. / Whenever this creature enters or attacks, exile up to one target card from
-- a graveyard. If a creature card was exiled this way, each opponent loses 1 life and you gain 1 life. / Daybound
-- // Graveyard Glutton: the same with up to two target cards and 1 life for each creature card. / Nightbound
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

-- Voq, Torchbearer: Menace / You may have Voq enter as a copy of a creature card in a graveyard, except he's a Klingon
-- Spy in addition to his other types and has menace.
INSERT INTO card_copy_entries (card_id, copy_from, filter, add_own_subtypes, add_own_keywords)
    VALUES (1639, 'graveyard', 'creature', 1, 1);

-- Dr. Leonard "Bones" McCoy: Flash / When Dr. McCoy enters, choose one — Return target non-Doctor permanent card from
-- your graveyard to your hand. / Choose up to one other target creature. When it dies this turn, return that card to the
-- battlefield under its owner's control with a +1/+1 counter on it at the beginning of the next end step.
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

-- Nog, Ambitious Cadet: Menace / {1}: If Nog is a Rogue, he becomes a Ferengi Scout with base power and toughness 3/4 and
-- gains "Whenever Nog becomes tapped, surveil 2." / {3}: If Nog is a Scout, he becomes a Ferengi Officer and gains "You
-- may play lands from your graveyard" and "You may play an additional land on each of your turns." (No duration.) As for
-- Figure of Destiny, the type change comes last.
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

-- Grist, the Hunger Tide: As long as Grist isn't on the battlefield, it's a 1/1 Insect creature in addition to its other
-- types. / +1: Create a 1/1 black and green Insect creature token, then mill a card. If an Insect card was milled this
-- way, put a loyalty counter on Grist and repeat this process. / -2: You may sacrifice a creature. When you do, destroy
-- target creature or planeswalker. / -5: Each opponent loses life equal to the number of creature cards in your graveyard.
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

-- Detective's Phoenix: Bestow—{R}, Collect evidence 6. / Flying, haste / Enchanted creature gets +2/+2 and has flying and
-- haste. / You may cast this card from your graveyard using its bestow ability.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, collect_evidence) VALUES (1644, 1, 'bestow', '{R}', 6);
INSERT INTO card_graveyard_casting (card_id, mana_cost, by_bestow) VALUES (1644, '{2}{R}', 1);
INSERT INTO card_static_abilities (card_id, position, effect, affects, continuous_operation, continuous_argument, continuous_power,
                                   continuous_toughness) VALUES
    (1644, 1, 'adjust_stats', 'attached', 'adjust_stats', NULL, 2, 2),
    (1644, 2, 'grant_keyword', 'attached', 'grant_keyword', 'flying', NULL, NULL),
    (1644, 3, 'grant_keyword', 'attached', 'grant_keyword', 'haste', NULL, NULL);

-- Astrologian's Planisphere: Job select (When this Equipment enters, create a 1/1 colorless Hero creature token, then
-- attach this to it.) / Equipped creature is a Wizard in addition to its other types and has "Whenever you cast a
-- noncreature spell and whenever you draw your third card each turn, put a +1/+1 counter on this creature." / Diana --
-- Equip {2}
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

-- Crabomination: Emerge from artifact {5}{B}{B} / When this creature enters, target opponent exiles the top card of their
-- library, a card at random from their graveyard, and a card at random from their hand. You may cast a spell from among
-- cards exiled this way without paying its mana cost.
INSERT INTO card_cost_options (card_id, position, kind, mana_cost, sacrifice, sacrifice_filter, emerge)
    VALUES (1629, 1, 'alternative', '{5}{B}{B}', 1, 'artifact', 1);
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1629, 1, 'enters', 'self');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index)
    VALUES (1629, 1, 'triggered', 'exile_three_cast_one', 0, 'target_opponent', 1);

-- Painter's Servant: As this creature enters, choose a color. / All cards that aren't on the battlefield, spells, and
-- permanents are the chosen color in addition to their other colors.
INSERT INTO card_entry_choices (card_id, kind) VALUES (1706, 'color');
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1706, 1, 'paint_everything');

-- Q, Stacking the Deck: When Q enters, shuffle your library, then exile cards from the top of your library until you exile
-- a nonland card. That nonland card gains "Exile a card from your hand: Create a copy of this card. You may cast the copy.
-- Activate only during your turn and only if this card is exiled."
INSERT INTO card_triggers (card_id, ability_index, event, subject) VALUES (1653, 1, 'enters', 'self');
INSERT INTO card_activated_abilities (card_id, ability_index, from_exile, exile_hand_cost, condition)
    VALUES (1653, 1, 1, 1, 'your_turn');
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index) VALUES
    (1653, 1, 'triggered', 'exile_copyable', 1, 'none', 1),
    (1653, 1, 'activated', 'cast_copy_of_this', 0, 'none', 1);

-- Agatha's Soul Cauldron: You may spend mana as though it were mana of any color to activate abilities of creatures you
-- control. / Creatures you control with +1/+1 counters on them have all activated abilities of all creature cards exiled
-- with Agatha's Soul Cauldron. / {T}: Exile target card from a graveyard. When a creature card is exiled this way, put a
-- +1/+1 counter on target creature you control.
INSERT INTO card_static_abilities (card_id, position, effect) VALUES (1696, 1, 'lend_exiled_abilities');
INSERT INTO card_activated_abilities (card_id, ability_index, tap_source) VALUES (1696, 1, 1);
INSERT INTO card_effects (card_id, position, event, action, amount, target, ability_index, target_filter, link, condition,
                          counter_kind) VALUES
    (1696, 1, 'activated', 'exile_graveyard_card', 0, 'graveyard_card', 1, NULL, 'exiled_with_source', NULL, NULL),
    (1696, 2, 'activated', 'reflexive_trigger', 2, 'none', 1, NULL, NULL, 'exiled_creature', NULL),
    (1696, 1, 'reflexive', 'put_counters', 1, 'creature', 2, 'you_control', NULL, NULL, '+1/+1');

COMMIT;
