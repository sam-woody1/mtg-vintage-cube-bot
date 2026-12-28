const literal = text => "'" + text.replaceAll("'", "''") + "'";

export function renderCubeCatalog(cards) {
  const unmatched = cards.filter(card => !card.oracle_id);
  if (unmatched.length) {
    const names = unmatched.map(card => `line ${card.line} ${card.name} (${card.match})`);
    throw new Error("Cannot generate the SQL registry for " + names.join(", "));
  }
  const byLine = [...cards].sort((a, b) => a.line - b.line);
  const values = byLine.map(card =>
    [card.line, card.name, card.oracle_id, card.oracle_name, card.layout, card.reference]
      .map(value => typeof value === "number" ? value : literal(value)).join(", ")
  ).map(columns => "    (" + columns + ")").join(",\n");
  return `-- Generated from CubeList.txt and CubeAdditions.txt (numbered from 601) by tools/audit-cube.mjs --write-catalog.
-- Reference rows are linked to gameplay definitions by a separate SQL view.
BEGIN TRANSACTION;
DROP VIEW IF EXISTS cube_catalog;
DROP TABLE IF EXISTS cube_cards;
CREATE TABLE cube_cards (
    source_line INTEGER PRIMARY KEY CHECK (source_line > 0),
    list_name TEXT NOT NULL UNIQUE,
    oracle_id TEXT NOT NULL UNIQUE CHECK (length(oracle_id) = 36),
    canonical_name TEXT NOT NULL,
    layout TEXT NOT NULL,
    reference_url TEXT NOT NULL
);
INSERT INTO cube_cards (source_line, list_name, oracle_id, canonical_name, layout, reference_url) VALUES
${values};

CREATE VIEW cube_catalog AS
SELECT cube_cards.*, coalesce(list_card.id, canonical_card.id, split_card.id) AS gameplay_card_id
FROM cube_cards
LEFT JOIN cards AS list_card ON list_card.name = cube_cards.list_name
    AND list_card.id NOT IN (SELECT face_card_id FROM card_faces)
LEFT JOIN cards AS canonical_card ON canonical_card.name = cube_cards.canonical_name
    AND canonical_card.id NOT IN (SELECT face_card_id FROM card_faces)
-- Some cards are listed by both faces' names ("Life // Death"); the gameplay card has the first one's.
LEFT JOIN (SELECT left_half.id, left_half.name || ' // ' || right_half.name AS name
           FROM card_faces JOIN cards AS left_half ON left_half.id = card_faces.card_id
           JOIN cards AS right_half ON right_half.id = card_faces.face_card_id)
    AS split_card ON split_card.name = cube_cards.canonical_name;
COMMIT;
`;
}
