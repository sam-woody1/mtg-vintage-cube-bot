import { createHash } from "node:crypto";
import { readFile, writeFile } from "node:fs/promises";
import { createInterface } from "node:readline";
import { Readable } from "node:stream";
import { createGunzip } from "node:zlib";
import { detectMechanics, mechanics } from "./cube-mechanics.mjs";
import { renderCubeCatalog } from "./cube-catalog.mjs";

const [snapshotPath, sourceUrl, command, ...extra] = process.argv.slice(2);
if (!snapshotPath || !sourceUrl || (command && command !== "--write-catalog") || extra.length) {
  console.error("Usage: node tools/audit-cube.mjs <oracle-cards.jsonl.gz> <snapshot URL> [--write-catalog]");
  process.exit(2);
}

const sha256 = data => createHash("sha256").update(data).digest("hex");
const nameKey = name => name.trim().normalize("NFC").toLowerCase();
const cubePath = new URL("../CubeList.txt", import.meta.url);
const additionsPath = new URL("../CubeAdditions.txt", import.meta.url);
const additionsOffset = 598;  // an added card's number: this plus its line
const catalogPath = new URL("../card-game/cards.sql", import.meta.url);
const cubeCardsPath = new URL("../card-game/cube_cards.sql", import.meta.url);
const registryPath = new URL("../card-game/cube_catalog.sql", import.meta.url);
const outputPath = new URL("../cube-coverage.json", import.meta.url);
const verifiedPrintNames = new Map([
  ["ademi of the silkchutes", {
    id: "eed5e0cc-8f88-4779-bf10-6a823c72df7f",
    reference: "https://scryfall.com/card/om1/1/spectacular-spider-man",
  }],
  ["kavaero, mind-bitten", {
    id: "636cc915-9d1b-4ffe-9e74-795b78663911",
    reference: "https://scryfall.com/card/om1/140/superior-spider-man",
  }],
  ["goben, gene-splice savant", {
    id: "aa5b06a4-90c3-45e7-ab83-cb5c96ded21d",
    reference: "https://scryfall.com/card/om1/30/norman-osborn-green-goblin",
  }],
]);
const [cube, additions, catalog, cubeCards, snapshotFile] = await Promise.all([
  readFile(cubePath),
  readFile(additionsPath),
  readFile(catalogPath),
  readFile(cubeCardsPath),
  readFile(snapshotPath),
]);

const named = (file, offset) => file.toString("utf8").split(/\r?\n/u)
  .map((line, index) => ({ line: offset + index + 1, name: line.trim() }))
  .filter(({ name }) => name && !name.startsWith("#"));
const entries = [...named(cube, 0), ...named(additions, additionsOffset)];
if (!entries.length) throw new Error("The cube has no named entries.");
const wanted = new Set(entries.map(entry => nameKey(entry.name)));
if (wanted.size !== entries.length) throw new Error("The cube has duplicate names.");

const sqlCardNames = sql => new Set(
  [...sql.toString("utf8").matchAll(/^\s*INSERT INTO cards\s*\([^)]*\)\s*VALUES\s*\(\d+,\s*'((?:[^']|'')+)'/gimu)]
    .map(match => nameKey(match[1].replaceAll("''", "'"))),
);
const catalogNames = sqlCardNames(catalog);
const implementedNames = sqlCardNames(cubeCards);
if (!catalogNames.size) throw new Error("No cards found in the SQL fixtures.");

function addMatch(index, name, record) {
  const key = nameKey(name);
  if (!wanted.has(key)) return;
  if (!index.has(key)) index.set(key, new Map());
  index.get(key).set(record.oracle_id, record);
}

const exact = new Map();
const aliases = new Map();
const printMatches = new Map();
const printIds = new Set([...verifiedPrintNames.values()].map(({ id }) => id));
const generatedLayouts = new Set(["art_series", "token", "double_faced_token", "emblem"]);
const decompressed = Readable.from([snapshotFile]).pipe(createGunzip());
const lines = createInterface({ input: decompressed, crlfDelay: Infinity });
for await (const line of lines) {
  if (!line.trim()) continue;
  const record = JSON.parse(line);
  if (record.object !== "card" || !record.oracle_id || !record.name) continue;
  if (generatedLayouts.has(record.layout)) continue;
  if (printIds.has(record.oracle_id)) printMatches.set(record.oracle_id, record);
  addMatch(exact, record.name, record);
  for (const face of record.card_faces ?? []) {
    if (face.name) addMatch(aliases, face.name, record);
  }
}

function auditCard(entry) {
  const key = nameKey(entry.name);
  const print = verifiedPrintNames.get(key);
  const printRecord = printMatches.get(print?.id);
  const candidates = exact.get(key) ?? aliases.get(key) ??
    (printRecord ? new Map([[printRecord.oracle_id, printRecord]]) : undefined);
  if (candidates?.size !== 1) {
    return {
      ...entry,
      match: candidates ? "ambiguous" : "unresolved",
      candidate_oracle_ids: candidates ? [...candidates.keys()].sort() : [],
    };
  }

  const [record] = candidates.values();
  const faces = record.card_faces?.length ? record.card_faces : [record];
  const tags = detectMechanics(record, faces);
  const hasFixture = catalogNames.has(key) || catalogNames.has(nameKey(record.name));
  // A split or modal card, "A // B", is A in cube_cards.sql.
  const implemented = implementedNames.has(key) || implementedNames.has(nameKey(record.name)) ||
    implementedNames.has(nameKey(faces[0].name));
  return {
    ...entry,
    match: exact.has(key) ? "exact" : aliases.has(key) ? "face_alias" : "verified_print_name",
    oracle_name: record.name,
    oracle_id: record.oracle_id,
    reference: record.scryfall_uri?.split("?")[0],
    print_name_reference: print?.reference,
    layout: record.layout,
    snapshot_printing_games: record.games,
    faces: faces.map(({ name, type_line, mana_cost }) => ({ name, type_line, mana_cost })),
    keywords: record.keywords ?? [],
    related_objects: record.all_parts
      ?.filter(part => part.id !== record.id)
      .map(({ id, component, name, uri }) => ({ id, component, name, reference: uri })),
    tags,
    missing_primitives: tags.filter(tag => mechanics[tag][0] === "missing"),
    implementation: implemented ? "implemented_with_behaviour_test" :
      hasFixture ? "fixture_requires_rules_verification" : "registered_without_gameplay",
  };
}

const cards = entries.map(auditCard);
const registry = renderCubeCatalog(cards);
if (command === "--write-catalog") await writeFile(registryPath, registry);
if ((await readFile(registryPath, "utf8")).replaceAll("\r\n", "\n") !== registry) {
  throw new Error("The SQL cube registry is stale. Run this command with --write-catalog.");
}
const tally = (items, getKey) => Object.fromEntries(
  [...items.reduce((counts, item) => {
    const key = getKey(item);
    counts.set(key, (counts.get(key) ?? 0) + 1);
    return counts;
  }, new Map())].sort(([left], [right]) => left.localeCompare(right, "en")),
);
const report = {
  schema_version: 2,
  methodology: "Names are matched by canonical name, unique face alias, or a verified printing-name to Oracle ID mapping. Tokens, emblems, and art cards do not qualify as cube entries. Mechanic tags are heuristic review signals. Each card still requires behavioral verification.",
  inputs: {
    cube: { file: "CubeList.txt", sha256: sha256(cube) },
    additions: { file: "CubeAdditions.txt", sha256: sha256(additions) },
    catalog: { file: "card-game/cards.sql", sha256: sha256(catalog), entries: catalogNames.size },
    cube_cards: { file: "card-game/cube_cards.sql", sha256: sha256(cubeCards), entries: implementedNames.size },
    registry: { file: "card-game/cube_catalog.sql", sha256: sha256(registry), entries: cards.length },
    oracle: { source: sourceUrl, sha256: sha256(snapshotFile) },
  },
  totals: {
    cube_entries: cards.length,
    matches: tally(cards, card => card.match),
    implementation: tally(cards, card => card.implementation ?? "metadata_unresolved"),
    tags: tally(cards.flatMap(card => card.tags ?? []), tag => tag),
  },
  mechanics: Object.fromEntries(
    Object.entries(mechanics).map(([id, [status, detail]]) => [id, { status, detail }]),
  ),
  cards,
};

await writeFile(outputPath, JSON.stringify(report, null, 2) + "\n");
console.log(JSON.stringify(report.totals, null, 2));
if (cards.some(card => !card.oracle_id)) process.exitCode = 1;
