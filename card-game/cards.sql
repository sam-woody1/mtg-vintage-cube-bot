

BEGIN TRANSACTION;

DROP TABLE IF EXISTS decks_cards;
DROP TABLE IF EXISTS decks;
DROP TABLE IF EXISTS card_keywords;
DROP TABLE IF EXISTS card_effects;
DROP TABLE IF EXISTS card_activated_abilities;
DROP TABLE IF EXISTS card_types;
DROP TABLE IF EXISTS cards;

-- ---------------------------------------------------------------------------
-- Schema
-- ---------------------------------------------------------------------------

-- One row per card.
--   mana_cost : "{1}{G}"-style; '' for free (lands). Symbols: W U B R G C, or a number.
--   rules_text: just for duspaly
--   power/toughness: creatures only, NULL otherwise.
--   produces  : mana made when tapped, e.g. '{G}'; NULL if it makes none.
CREATE TABLE cards (
    id         INTEGER PRIMARY KEY,
    name       TEXT NOT NULL UNIQUE,
    mana_cost  TEXT NOT NULL DEFAULT '',
    rules_text TEXT NOT NULL DEFAULT '',
    power      INTEGER,
    toughness  INTEGER,
    produces   TEXT
);

-- One row per type a card has.
--   type: Creature, Instant, Sorcery, Land, Artifact, Enchantment
CREATE TABLE card_types (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    type    TEXT    NOT NULL,
    PRIMARY KEY (card_id, type)
);

-- Activation costs. The ability's instructions are in card_effects with event = 'activated'.
CREATE TABLE card_activated_abilities (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    ability_index INTEGER NOT NULL CHECK (ability_index > 0),
    mana_cost TEXT NOT NULL DEFAULT '',
    tap_source INTEGER NOT NULL DEFAULT 0 CHECK (tap_source IN (0, 1)),
    sacrifice TEXT NOT NULL DEFAULT 'none'
        CHECK (sacrifice IN ('none', 'source', 'creature', 'another_creature')),
    PRIMARY KEY (card_id, ability_index)
);

-- Each ability is identified by (card_id, event, ability_index).
-- Its effect rows are executed in position order.
--   event : cast, enters, dies, upkeep, attacks, activated
--   action: damage, draw, gain_life, destroy, adjust_stats, counter, search_library
--   amount: how much (damage, cards, life); must be > 0 for those three
--           adjust_stats applies a signed amount to both stats until cleanup
--   target: chosen by the player -> any (player or creature), creature, player, spell
--           worked out by the game -> you, opponent, each_creature, each_opponent
--   search_type: required card type for search_library (choose zero or one, then shuffle)
CREATE TABLE card_effects (
    card_id  INTEGER NOT NULL REFERENCES cards(id),
    position INTEGER NOT NULL,
    event    TEXT    NOT NULL,
    action   TEXT    NOT NULL,
    amount   INTEGER NOT NULL DEFAULT 0,
    target   TEXT    NOT NULL DEFAULT 'none',
    ability_index INTEGER NOT NULL DEFAULT 1 CHECK (ability_index > 0),
    search_type TEXT,
    PRIMARY KEY (card_id, event, ability_index, position)
);

-- Keywords: flying, haste, trample, vigilance, deathtouch
CREATE TABLE card_keywords (
    card_id INTEGER NOT NULL REFERENCES cards(id),
    keyword TEXT    NOT NULL,
    PRIMARY KEY (card_id, keyword)
);

CREATE TABLE decks (
    id INTEGER PRIMARY KEY,
    name TEXT NOT NULL UNIQUE
);

--One row per card per deck + how many copies
CREATE TABLE decks_cards (
    deck_id INTEGER NOT NULL REFERENCES decks(id),
    card_id INTEGER NOT NULL REFERENCES cards(id),
    count INTEGER NOT NULL CHECK (count > 0),
    PRIMARY KEY (deck_id, card_id)
);
-- ---------------------------------------------------------------------------
-- Cards: keep each card's rows together.
-- ---------------------------------------------------------------------------

-- Grizzly Bear: {1}{G} Creature 2/2
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (1, 'Grizzly Bear', '{1}{G}', '', 2, 2, NULL);
INSERT INTO card_types VALUES (1, 'Creature');

-- Lightning Bolt: {R} Instant, 3 damage to any target
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (2, 'Lightning Bolt', '{R}', 'Deal 3 damage to a target.', NULL, NULL, NULL);
INSERT INTO card_types VALUES (2, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (2, 1, 'cast', 'damage', 3, 'any');

-- Forest: Land, taps for {G}
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (3, 'Forest', '', '', NULL, NULL, '{G}');
INSERT INTO card_types VALUES (3, 'Land');

-- Mountain: Land, taps for {R}
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces)
    VALUES (4, 'Mountain', '', '', NULL, NULL, '{R}');
INSERT INTO card_types VALUES (4, 'Land');

-- Healing Salve: {W} Instant, gain 3 life
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (5, 'Healing Salve', '{W}', 'You gain 3 life.');
INSERT INTO card_types VALUES (5, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (5, 1, 'cast', 'gain_life', 3, 'you');

-- Divination: {2}{U} Sorcery, draw 2 cards
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (6, 'Divination', '{2}{U}', 'Draw two cards.');
INSERT INTO card_types VALUES (6, 'Sorcery');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (6, 1, 'cast', 'draw', 2, 'you');

-- Infernal Grasp: {1}{B} Instant, destroy target creature, you lose 2 life
-- (no lose_life action yet: 2 damage to 'you' does the same thing for now)
INSERT INTO cards (id, name, mana_cost, rules_text) VALUES (7, 'Infernal Grasp', '{1}{B}', 'Destroy target creature. You lose 2 life.');
INSERT INTO card_types VALUES (7, 'Instant');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (7, 1, 'cast', 'destroy', 0, 'creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target) VALUES (7, 2, 'cast', 'damage', 2, 'you');

-- Tusked Charger: {3}{G}{G} Creature 5/4, trample
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (8, 'Tusked Charger', '{3}{G}{G}', 'Trample', 5, 4);
INSERT INTO card_types VALUES (8, 'Creature');
INSERT INTO card_keywords VALUES (8, 'trample');

-- Mire Adder: {1}{G} Creature 1/1, deathtouch
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (9, 'Mire Adder', '{1}{G}', 'Deathtouch', 1, 1);
INSERT INTO card_types VALUES (9, 'Creature');
INSERT INTO card_keywords VALUES (9, 'deathtouch');

-- Venomhide Brute: {2}{G}{G} Creature 3/3, trample and deathtouch
-- (with both, 1 damage is enough for each blocker, so the rest tramples over)
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (10, 'Venomhide Brute', '{2}{G}{G}', 'Trample, deathtouch', 3, 3);
INSERT INTO card_types VALUES (10, 'Creature');
INSERT INTO card_keywords VALUES (10, 'trample');
INSERT INTO card_keywords VALUES (10, 'deathtouch');

-- ---------------------------------------------------------------------------
-- 'enters' cards: their effects fire when they enter the battlefield.
-- A targeted 'enters' effect asks for its target when the card is cast.
-- ---------------------------------------------------------------------------

-- Ember Whelp: {2}{R} Creature 2/1. When it enters, 2 damage to any target.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (11, 'Ember Whelp', '{2}{R}', 'When this enters, it deals 2 damage to any target.', 2, 1);
INSERT INTO card_types VALUES (11, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (11, 1, 'enters', 'damage', 2, 'any');

-- Curious Sprite: {1}{U} Creature 1/1. When it enters, draw a card.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (12, 'Curious Sprite', '{1}{U}', 'When this enters, draw a card.', 1, 1);
INSERT INTO card_types VALUES (12, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (12, 1, 'enters', 'draw', 1, 'you');

-- Hearth Warden: {2}{W} Creature 2/3. When it enters, gain 3 life.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (13, 'Hearth Warden', '{2}{W}', 'When this enters, you gain 3 life.', 2, 3);
INSERT INTO card_types VALUES (13, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (13, 1, 'enters', 'gain_life', 3, 'you');

-- ---------------------------------------------------------------------------
-- Other triggers: no chosen targets yet (nobody is asked during these), so use
-- you / opponent / each_creature / each_opponent.
-- ---------------------------------------------------------------------------

-- Scholar Owl: {1}{U} Creature 1/1. At the beginning of your upkeep, draw a card.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (14, 'Scholar Owl', '{1}{U}', 'At the beginning of your upkeep, draw a card.', 1, 1);
INSERT INTO card_types VALUES (14, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (14, 1, 'upkeep', 'draw', 1, 'you');

-- Ashen Hound: {1}{R} Creature 2/1. When it dies, 1 damage to each opponent.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (15, 'Ashen Hound', '{1}{R}', 'When this dies, it deals 1 damage to each opponent.', 2, 1);
INSERT INTO card_types VALUES (15, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (15, 1, 'dies', 'damage', 1, 'opponent');

-- Raging Boar: {2}{R} Creature 3/2. Whenever it attacks, 1 damage to each opponent.
INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness)
    VALUES (16, 'Raging Boar', '{2}{R}', 'Whenever this attacks, it deals 1 damage to each opponent.', 3, 2);
INSERT INTO card_types VALUES (16, 'Creature');
INSERT INTO card_effects (card_id, position, event, action, amount, target)
    VALUES (16, 1, 'attacks', 'damage', 1, 'opponent');

-- Original fixture for cost payment, priority, and choices during resolution.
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

-- ---------------------------------------------------------------------------
-- Decks
-- (SELECT id ...) looks the card up by name. A misspelled name gives NULL,
-- and card_id is NOT NULL, so the rebuild stops with an error instead of
-- silently leaving the card out.
-- ---------------------------------------------------------------------------
INSERT INTO decks VALUES (1, 'Red Green Starter');
INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE name = 'Mountain'),       10);
INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE name = 'Forest'),         10);
INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE name = 'Grizzly Bear'),   12);
INSERT INTO decks_cards VALUES (1, (SELECT id FROM cards WHERE name = 'Lightning Bolt'),  8);

INSERT INTO decks VALUES (2, 'Search Demonstration');
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE name = 'Mountain'),       10);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE name = 'Forest'),          6);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE name = 'Grizzly Bear'),   12);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE name = 'Lightning Bolt'),  8);
INSERT INTO decks_cards VALUES (2, (SELECT id FROM cards WHERE name = 'Trailmark Crossing'), 4);
COMMIT;
