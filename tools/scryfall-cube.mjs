import { readFile, writeFile, mkdir } from "node:fs/promises";

const root = new URL("../", import.meta.url);
const paths = {
  registry: new URL("card-game/cube_catalog.sql", root),
  snapshot: new URL("data/scryfall-cube.json", root),
  manifest: new URL("card-game/cube_implemented.txt", root),
  output: new URL("card-game/cube_cards.sql", root),
};
const collectionUrl = "https://api.scryfall.com/cards/collection";
const idOffset = 1000;

const supportedTypes = ["Creature", "Instant", "Sorcery", "Land", "Artifact", "Enchantment", "Planeswalker", "Kindred"];
const supportedSupertypes = ["Basic", "Legendary", "Snow", "World", "Ongoing"];
const supportedKeywords = new Map(
  ["flying", "haste", "trample", "vigilance", "deathtouch", "reach", "defender", "menace", "lifelink",
   "indestructible", "hexproof", "shroud", "flash", "prowess", "exalted", "ravenous", "shadow"].map(name => [name, name])
    .concat([["first strike", "first_strike"], ["double strike", "double_strike"], ["battle cry", "battle_cry"]]),
);
const supportedMana = /^(?:\{(?:[WUBRGC]|\d+|X|[WUBRG]\/[WUBRGP])\})*$/u;
const handWrittenKeywords = new Set(["ward", "prepared", "transform", "equip", "crew", "evoke", "escalate", "kicker", "delirium", "surveil", "fading", "treasure", "forestcycling", "food", "investigate", "landfall", "double", "cycling", "flashback", "islandcycling", "landcycling", "metalcraft",
  "scry", "surveil", "threshold", "typecycling", "plainscycling", "mountaincycling", "magecraft", "revolt", "mill",
  "delve", "buyback", "swampcycling", "dash",
  "choose a background"]);
for (const name of ["converge", "sunburst", "explore", "fight", "terror from the deep"]) handWrittenKeywords.add(name);
const handWrittenStats = new Set(["Adeline, Resplendent Cathar"]);
supportedKeywords.set("storm", "storm");
handWrittenKeywords.add("replicate");
handWrittenKeywords.add("flurry");
for (const name of ["imprint", "exhaust"]) handWrittenKeywords.add(name);
const standaloneMeldCards = new Set(["The Mightstone and Weakstone"]);
for (const name of ["domain", "avoidance"]) handWrittenKeywords.add(name);
supportedKeywords.set("persist", "persist");
supportedKeywords.set("infect", "infect");
for (const name of ["escape", "annihilator", "protection"]) handWrittenKeywords.add(name);
for (const name of ["channel", "will of the council"]) handWrittenKeywords.add(name);
for (const name of ["Barrowgoyf", "Pyrogoyf"]) handWrittenStats.add(name);
for (const name of ["enchant", "for mirrodin!"]) handWrittenKeywords.add(name);
handWrittenKeywords.add("firebending");
handWrittenStats.add("Territorial Kavu");
for (const name of ["mobilize", "endure", "connive", "amass"]) handWrittenKeywords.add(name);
handWrittenKeywords.add("living weapon");
supportedKeywords.set("reconfigure", "reconfigure");
handWrittenKeywords.add("mind swap");
supportedKeywords.set("devoid", "devoid");
for (const name of ["backup", "offspring", "wasp's sting", "boast", "monstrosity", "saddle", "ferocious", "eternalize"]) handWrittenKeywords.add(name);
supportedKeywords.set("cascade", "cascade");
supportedKeywords.set("improvise", "improvise");
const laneUKeywords = ["multikicker", "squad", "benediction of the omnissiah", "companion", "level up", "warp", "plot", "miracle"];
for (const name of laneUKeywords) handWrittenKeywords.add(name);
for (const name of ["proliferate", "hideaway"]) handWrittenKeywords.add(name);
supportedKeywords.set("daybound", "daybound");
supportedKeywords.set("nightbound", "nightbound");
for (const name of ["heal", "adapt"]) handWrittenKeywords.add(name);
const laneXKeywords = ["battle cannon"];
for (const name of laneXKeywords) handWrittenKeywords.add(name);
handWrittenKeywords.add("splice");
handWrittenKeywords.add("ninjutsu");
handWrittenKeywords.add("incubate");
handWrittenKeywords.add("overload");
handWrittenKeywords.add("exert");
handWrittenKeywords.add("bestow");
for (const name of ["manifest dread", "manifest"]) handWrittenKeywords.add(name);
for (const name of ["mayhem", "goblin formula"]) handWrittenKeywords.add(name);
for (const name of ["trick arrows", "net", "explosive", "boomerang"]) handWrittenKeywords.add(name);
for (const name of ["earthbend", "waterbend", "airbend"]) handWrittenKeywords.add(name);
supportedKeywords.set("ascend", "ascend");
handWrittenKeywords.add("genius industrialist");
for (const name of ["obliterate the transwarp network", "alter the past", "diana", "job select", "affinity", "gift", "bargain",
  "protect", "darkness", "emerge", "impending", "foretell", "collect evidence", "rage", "role token", "venom blast",
  "unearth"]) handWrittenKeywords.add(name);
handWrittenStats.add("Nethergoyf");
standaloneMeldCards.add("Phyrexian Dragon Engine");

const [command, flag, ...extra] = process.argv.slice(2);
if (!["fetch", "generate"].includes(command) || extra.length ||
    (flag && !(command === "generate" && flag === "--check"))) {
  console.error("Usage: node tools/scryfall-cube.mjs fetch | generate [--check]");
  process.exit(2);
}

async function readRegistry() {
  const sql = await readFile(paths.registry, "utf8");
  const rows = [...sql.matchAll(/^\s*\((\d+), '((?:[^']|'')*)', '([0-9a-f-]{36})', '((?:[^']|'')*)'/gmu)]
    .map(([, line, list, oracle, canonical]) => ({
      source_line: Number(line),
      list_name: list.replaceAll("''", "'"),
      oracle_id: oracle,
      canonical_name: canonical.replaceAll("''", "'"),
    }));
  if (!rows.length) throw new Error("No entries found in cube_catalog.sql");
  return rows;
}

const pick = (object, keys) => Object.fromEntries(
  keys.filter(key => object[key] !== undefined).map(key => [key, object[key]]),
);
const cardKeys = ["oracle_id", "name", "layout", "mana_cost", "cmc", "type_line", "oracle_text", "power",
  "toughness", "loyalty", "defense", "colors", "color_identity", "keywords", "produced_mana", "games",
  "scryfall_uri"];
const faceKeys = ["name", "mana_cost", "type_line", "oracle_text", "power", "toughness", "loyalty",
  "defense", "colors"];

async function fetchSnapshot() {
  const registry = await readRegistry();
  const found = new Map();
  for (let start = 0; start < registry.length; start += 75) {
    const batch = registry.slice(start, start + 75);
    const response = await fetch(collectionUrl, {
      method: "POST",
      headers: {
        "Content-Type": "application/json",
        "Accept": "application/json",
        "User-Agent": "mtg-vintage-cube-bot/1.0",
      },
      body: JSON.stringify({ identifiers: batch.map(({ oracle_id }) => ({ oracle_id })) }),
    });
    if (!response.ok) throw new Error(`Scryfall returned ${response.status} for batch at ${start}`);
    const body = await response.json();
    if (body.not_found?.length) throw new Error("Scryfall could not find " + JSON.stringify(body.not_found));
    for (const card of body.data) found.set(card.oracle_id, card);
    await new Promise(resolve => setTimeout(resolve, 120));
  }
  const cards = registry.map(entry => {
    const card = found.get(entry.oracle_id);
    if (!card) throw new Error(`No Scryfall card for ${entry.list_name} (${entry.oracle_id})`);
    const trimmed = pick(card, cardKeys);
    trimmed.scryfall_uri = trimmed.scryfall_uri?.split("?")[0];
    if (card.card_faces) trimmed.card_faces = card.card_faces.map(face => pick(face, faceKeys));
    return { source_line: entry.source_line, list_name: entry.list_name, ...trimmed };
  });
  await mkdir(new URL("data/", root), { recursive: true });
  const snapshot = { source: collectionUrl, fetched_at: new Date().toISOString(), cards };
  await writeFile(paths.snapshot, JSON.stringify(snapshot, null, 1) + "\n");
  console.log(`Stored ${cards.length} cards in data/scryfall-cube.json`);
}

const literal = text => "'" + text.replaceAll("'", "''") + "'";
const optionalNumber = value => value === undefined ? "NULL" : String(value);

const faceLayouts = new Set(["adventure", "prepare", "transform", "modal_dfc", "split"]);
const faceKind = { adventure: "adventure", prepare: "prepare", transform: "transform", modal_dfc: "modal", split: "split" };
const faceOffset = 4000;

function printedRows(entry) {
  if (!faceLayouts.has(entry.layout)) {
    if (entry.layout !== "normal" && entry.layout !== "class" && entry.layout !== "saga" && entry.layout !== "leveler" &&
        !(entry.layout === "meld" && standaloneMeldCards.has(entry.name)))
      throw new Error(`${entry.name} is not supported: layout ${entry.layout}`);
    return printedFace(entry, idOffset + entry.source_line, entry.keywords ?? []);
  }
  const [front, face] = entry.card_faces ?? [];
  if (!front || !face || entry.card_faces.length !== 2)
    throw new Error(`${entry.name} is not supported: ${entry.layout} needs two faces`);
  const frontId = idOffset + entry.source_line;
  const faceId = faceOffset + entry.source_line;
  const kind = faceKind[entry.layout];
  const keywords = entry.keywords ?? [];
  const doubleFaced = kind === "transform" || kind === "modal";
  const names = text => keywords.filter(name =>
    new RegExp(`(^|[^a-z])${name.toLowerCase()}([^a-z]|$)`, "u").test((text ?? "").toLowerCase()));
  const frontKeywords = doubleFaced ? names(front.oracle_text) : keywords;
  const faceKeywords = doubleFaced ? names(face.oracle_text) : [];
  const colors = kind === "transform" ? `, ${literal((face.colors ?? []).join(""))}` : "";
  return [
    printedFace(front, frontId, frontKeywords),
    printedFace(face, faceId, faceKeywords, true),
    `INSERT INTO card_faces (card_id, face_card_id, kind${colors ? ", face_colors" : ""}) ` +
      `VALUES (${frontId}, ${faceId}, ${literal(kind)}${colors});`,
  ].join("\n");
}

function printedFace(entry, id, keywordNames, isFace = false) {
  const problems = [];
  const manaCost = entry.mana_cost ?? "";
  if (!supportedMana.test(manaCost) || /\{([WUBRG])\/\1\}/u.test(manaCost))
    problems.push(`mana cost ${manaCost}`);
  const [left, right = ""] = entry.type_line.split(" — ");
  const types = [];
  const supertypes = [];
  for (const word of left.split(" ")) {
    if (supportedTypes.includes(word)) types.push(word);
    else if (supportedSupertypes.includes(word)) supertypes.push(word);
    else problems.push(`type ${word}`);
  }
  const subtypes = right ? right.split(" ") : [];
  const stat = value => {
    if (value === undefined) return undefined;
    if (value === "*" && handWrittenStats.has(entry.name)) return 0;
    const plusStar = /^(\d+)\+\*$/u.exec(value);
    if (plusStar && handWrittenStats.has(entry.name)) return Number(plusStar[1]);
    if (!/^\d+$/u.test(value)) problems.push(`characteristic-defining stat ${value}`);
    return Number(value);
  };
  const power = stat(entry.power);
  const toughness = stat(entry.toughness);
  const hasStats = types.includes("Creature") || subtypes.includes("Vehicle");
  if (hasStats !== (power !== undefined && toughness !== undefined))
    problems.push("creature stats do not match its types");
  const loyalty = stat(entry.loyalty);
  if (types.includes("Planeswalker") !== (loyalty !== undefined)) problems.push("loyalty does not match its types");
  const keywords = [];
  for (const name of keywordNames) {
    const supported = supportedKeywords.get(name.toLowerCase());
    if (supported) keywords.push(supported);
    else if (!handWrittenKeywords.has(name.toLowerCase())) problems.push(`keyword ${name}`);
  }
  if (problems.length) throw new Error(`${entry.name} is not supported: ${problems.join(", ")}`);

  const loyaltyColumn = (loyalty === undefined ? "" : ", loyalty") + (isFace ? ", is_face" : "");
  const loyaltyValue = (loyalty === undefined ? "" : `, ${loyalty}`) + (isFace ? ", 1" : "");
  const lines = [
    `INSERT INTO cards (id, name, mana_cost, rules_text, power, toughness, produces${loyaltyColumn})`,
    `    VALUES (${id}, ${literal(entry.name)}, ${literal(manaCost)}, ${literal(entry.oracle_text ?? "")}, ` +
      `${optionalNumber(power)}, ${optionalNumber(toughness)}, NULL${loyaltyValue});`,
  ];
  const insert = (table, values) => {
    if (values.length) lines.push(`INSERT INTO ${table} VALUES ` +
      values.map(value => `(${id}, ${literal(value)})`).join(", ") + ";");
  };
  insert("card_types", types);
  insert("card_supertypes", supertypes);
  insert("card_subtypes", subtypes);
  insert("card_keywords", keywords);
  return lines.join("\n");
}

async function generate(check) {
  const snapshot = JSON.parse(await readFile(paths.snapshot, "utf8"));
  const byName = new Map();
  for (const entry of snapshot.cards) {
    byName.set(entry.name, entry);
    byName.set(entry.list_name, entry);
  }
  const manifest = (await readFile(paths.manifest, "utf8")).split(/\r?\n/u)
    .map(line => line.trim()).filter(line => line && !line.startsWith("#"));
  if (new Set(manifest).size !== manifest.length) throw new Error("cube_implemented.txt lists a card twice");
  const chosen = manifest.map(name => {
    const entry = byName.get(name);
    if (!entry) throw new Error(`cube_implemented.txt names ${name}, which is not in the cube snapshot`);
    return entry;
  }).sort((a, b) => a.source_line - b.source_line);

  const sql = `-- Generated by tools/scryfall-cube.mjs from data/scryfall-cube.json. Do not edit by hand.
BEGIN TRANSACTION;

${chosen.map(printedRows).join("\n\n")}

COMMIT;
`;
  if (check) {
    const current = (await readFile(paths.output, "utf8")).replaceAll("\r\n", "\n");
    if (current !== sql) throw new Error("cube_cards.sql is stale. Run: node tools/scryfall-cube.mjs generate");
    console.log(`cube_cards.sql is current (${chosen.length} cards)`);
    return;
  }
  await writeFile(paths.output, sql);
  console.log(`Wrote ${chosen.length} cards to card-game/cube_cards.sql`);
}

if (command === "fetch") await fetchSnapshot();
else await generate(flag === "--check");
