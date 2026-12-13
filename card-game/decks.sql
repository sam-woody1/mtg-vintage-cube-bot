-- Decks. Loaded after cards.sql, cube_cards.sql and cube_abilities.sql so a deck can use
-- fixture cards and cube cards.
BEGIN TRANSACTION;

-- ---------------------------------------------------------------------------
-- Decks
-- (SELECT id ...) looks the card up by name. A misspelled name gives NULL,
-- and card_id is NOT NULL, so the rebuild stops with an error instead of
-- silently leaving the card out.
-- ---------------------------------------------------------------------------
INSERT INTO decks VALUES (1, 'Red Green Starter');
INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Mountain'),       10);
INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Forest'),         10);
INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Grizzly Bear'),   12);
INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Lightning Bolt'),  8);

INSERT INTO decks VALUES (2, 'Search Demonstration');
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Mountain'),        8);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Forest'),          6);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Grizzly Bear'),   12);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Lightning Bolt'),  6);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Trailmark Crossing'), 4);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Mossline Survey'), 2);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Bellgrove Underpass'), 2);

INSERT INTO decks VALUES (3, 'Graveyard Demonstration');
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Mountain'), 9);
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Sablemere Hollow'), 9);
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Forest'), 4);
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Grizzly Bear'), 5);
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Ashen Hound'), 3);
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Cairnkeeper''s Call'), 3);
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Emberline Echo'), 3);
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Ashvault Seal'), 2);
INSERT INTO decks_cards VALUES (3, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Ruin Ledger'), 2);

INSERT INTO decks VALUES (4, 'Effects Demonstration');
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Mountain'), 10);
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Forest'), 10);
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Emberline Echo'), 4);
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Ashvault Seal'), 2);
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Cinder Archive Note'), 3);
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Vault Dispatch'), 2);
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Tinbody Weave'), 3);
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Quiet Mandate'), 3);
INSERT INTO decks_cards VALUES (4, (SELECT id FROM cards WHERE is_face = 0 AND name = 'Ruin Ledger'), 3);

-- The two sample decks share a singleton pool. Basics are supplied separately.
-- Card 1228 is the cube's Lightning Bolt (1000 + its CubeList.txt line).
INSERT INTO decks VALUES (5, 'Replay Green'), (6, 'Replay Red');
INSERT INTO decks_cards VALUES
    (5, 3, 29), (5, 1, 1), (5, 8, 1), (5, 9, 1), (5, 10, 1), (5, 18, 1), (5, 19, 1),
    (5, 27, 1), (5, 28, 1), (5, 29, 1), (5, 32, 1), (5, 34, 1),
    (6, 4, 29), (6, 1228, 1), (6, 11, 1), (6, 15, 1), (6, 16, 1), (6, 22, 1),
    (6, 24, 1), (6, 25, 1), (6, 30, 1), (6, 31, 1), (6, 33, 1), (6, 35, 1);
COMMIT;
