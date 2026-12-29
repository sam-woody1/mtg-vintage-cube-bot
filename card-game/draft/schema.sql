-- Drafts, decks, matches and every decision made in them. Seats count from 0.
CREATE TABLE IF NOT EXISTS runs (
    id INTEGER PRIMARY KEY, started TEXT NOT NULL DEFAULT (datetime('now')), ended TEXT,
    status TEXT NOT NULL DEFAULT 'running',      -- running, paused, drafted (decks built, waiting to play), finished
    note TEXT NOT NULL DEFAULT '',               -- why it is paused
    seed INTEGER NOT NULL, rules TEXT NOT NULL, settings TEXT NOT NULL
);
CREATE TABLE IF NOT EXISTS seats (
    run_id INTEGER NOT NULL REFERENCES runs(id), seat INTEGER NOT NULL, agent TEXT NOT NULL, kind TEXT NOT NULL,
    settings TEXT NOT NULL, notebook TEXT NOT NULL DEFAULT '',   -- the whole notebook as it is now: draft log, deck, own notes; decisions.notes has every version of the notes
    PRIMARY KEY (run_id, seat)
);
CREATE TABLE IF NOT EXISTS picks (
    run_id INTEGER NOT NULL, seat INTEGER NOT NULL, pack INTEGER NOT NULL, pick INTEGER NOT NULL,
    card TEXT NOT NULL, cards TEXT NOT NULL,     -- everything in the pack, as JSON
    PRIMARY KEY (run_id, seat, pack, pick)
);
CREATE TABLE IF NOT EXISTS deck_cards (
    run_id INTEGER NOT NULL, seat INTEGER NOT NULL, card TEXT NOT NULL, main INTEGER NOT NULL, copies INTEGER NOT NULL,
    PRIMARY KEY (run_id, seat, card, main)
);
CREATE TABLE IF NOT EXISTS matches (
    id INTEGER PRIMARY KEY, run_id INTEGER NOT NULL, round INTEGER NOT NULL, number INTEGER NOT NULL,
    seat_a INTEGER NOT NULL, seat_b INTEGER NOT NULL,   -- seat_b -1: a bye
    wins_a INTEGER NOT NULL DEFAULT 0, wins_b INTEGER NOT NULL DEFAULT 0,
    winner INTEGER,                              -- a seat, -1 for a tie, NULL while it is being played
    UNIQUE (run_id, round, number)
);
CREATE TABLE IF NOT EXISTS games (
    id INTEGER PRIMARY KEY, match_id INTEGER NOT NULL REFERENCES matches(id), number INTEGER NOT NULL,
    seed INTEGER NOT NULL, first_seat INTEGER NOT NULL, winner INTEGER, turns INTEGER, ending TEXT, life_a INTEGER, life_b INTEGER,
    UNIQUE (match_id, number)
);
-- One row for each question an agent was asked.
CREATE TABLE IF NOT EXISTS decisions (
    id INTEGER PRIMARY KEY, run_id INTEGER NOT NULL, seat INTEGER NOT NULL, key TEXT NOT NULL,
    at TEXT NOT NULL DEFAULT (datetime('now')),
    phase TEXT NOT NULL,                         -- pick, deck, game, sideboard, play or draw
    game_id INTEGER, number INTEGER, turn INTEGER, step TEXT, kind TEXT,
    events TEXT,                                 -- what it saw happen since its last decision
    state TEXT,                                  -- the table exactly as it was shown
    hidden TEXT,                                 -- what it was NOT shown: the opponent's hand
    options TEXT,                                -- every choice it had, as JSON
    option_count INTEGER NOT NULL, answer TEXT NOT NULL, chosen TEXT NOT NULL,
    thoughts TEXT NOT NULL DEFAULT '',
    notes TEXT,                                  -- its new notebook, when it wrote one
    seconds REAL NOT NULL DEFAULT 0,
    UNIQUE (run_id, seat, key)
);
CREATE INDEX IF NOT EXISTS decisions_by_game ON decisions (game_id, number);
-- Every request to a model, failed ones too (decision_id is then NULL).
CREATE TABLE IF NOT EXISTS model_calls (
    id INTEGER PRIMARY KEY, run_id INTEGER NOT NULL, seat INTEGER NOT NULL, decision_id INTEGER, key TEXT NOT NULL,
    at TEXT NOT NULL DEFAULT (datetime('now')), model TEXT, prompt TEXT, reply TEXT, reasoning TEXT, error TEXT,
    input_tokens INTEGER, output_tokens INTEGER, cost REAL, seconds REAL
);
CREATE INDEX IF NOT EXISTS calls_by_decision ON model_calls (decision_id);
-- Every action of every game, automatic ones too: with the decks (changed ones: decisions, phase sideboard), the seed and first_seat, the whole game again.
CREATE TABLE IF NOT EXISTS moves (
    game_id INTEGER NOT NULL, number INTEGER NOT NULL, seat INTEGER NOT NULL, turn INTEGER NOT NULL, step TEXT NOT NULL,
    text TEXT NOT NULL, code TEXT NOT NULL, automatic INTEGER NOT NULL, PRIMARY KEY (game_id, number)
) WITHOUT ROWID;

CREATE VIEW IF NOT EXISTS standings AS
SELECT s.run_id, s.seat, s.agent,
    (SELECT count(*) FROM matches m WHERE m.run_id = s.run_id AND m.winner = s.seat) AS match_wins,
    (SELECT count(*) FROM matches m WHERE m.run_id = s.run_id AND s.seat IN (m.seat_a, m.seat_b) AND m.winner NOT IN (s.seat, -1)) AS match_losses,
    (SELECT count(*) FROM games g JOIN matches m ON m.id = g.match_id WHERE m.run_id = s.run_id AND g.winner = s.seat) AS game_wins,
    (SELECT count(*) FROM games g JOIN matches m ON m.id = g.match_id WHERE m.run_id = s.run_id AND s.seat IN (m.seat_a, m.seat_b) AND g.winner NOT IN (s.seat, -1)) AS game_losses,
    (SELECT count(*) FROM decisions d WHERE d.run_id = s.run_id AND d.seat = s.seat) AS decisions,
    (SELECT coalesce(sum(input_tokens + output_tokens), 0) FROM model_calls c WHERE c.run_id = s.run_id AND c.seat = s.seat) AS tokens,
    (SELECT coalesce(sum(cost), 0) FROM model_calls c WHERE c.run_id = s.run_id AND c.seat = s.seat) AS cost
FROM seats s;
-- How each agent does over all runs.
CREATE VIEW IF NOT EXISTS agent_results AS
SELECT agent, count(*) AS drafts, sum(match_wins) AS match_wins, sum(match_losses) AS match_losses, sum(game_wins) AS game_wins, sum(game_losses) AS game_losses,
    round(1.0 * sum(game_wins) / max(1, sum(game_wins) + sum(game_losses)), 3) AS game_win_rate, sum(tokens) AS tokens, sum(cost) AS cost
FROM standings GROUP BY agent;
-- How early each card goes, and how decks with it in the main deck do.
CREATE VIEW IF NOT EXISTS card_results AS
SELECT p.card, count(*) AS drafted, round(avg(p.pick), 1) AS average_pick,
    sum(d.main IS NOT NULL) AS played, sum(CASE WHEN d.main IS NOT NULL THEN s.game_wins END) AS game_wins,
    sum(CASE WHEN d.main IS NOT NULL THEN s.game_losses END) AS game_losses,
    round(1.0 * sum(CASE WHEN d.main IS NOT NULL THEN s.game_wins END) / max(1, sum(CASE WHEN d.main IS NOT NULL THEN s.game_wins + s.game_losses END)), 3) AS win_rate
FROM picks p JOIN standings s ON s.run_id = p.run_id AND s.seat = p.seat
LEFT JOIN deck_cards d ON d.run_id = p.run_id AND d.seat = p.seat AND d.card = p.card AND d.main = 1
GROUP BY p.card;
