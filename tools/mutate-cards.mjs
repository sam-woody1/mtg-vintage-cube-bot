#!/usr/bin/env node
// Card-row mutation testing: each mutation edits a scratch copy of cards.db, then the engine test
// binary runs against it. A mutation is caught ("killed") when a test fails or the loader rejects
// the database. A mutation that leaves every test passing is a survivor and fails this script.
//
// Usage: node tools/mutate-cards.mjs [--build card-game/build-cube] [--auto] [tools/mutations/*.txt]
// Mutation files hold one mutation per line, "label | SQL"; blank lines and '#' comments are
// skipped. The SQL may hold several statements. --auto also derives mutations from every cube
// card (id >= 1000): each effect row deleted, each positive amount raised by one, each
// activated or mana ability made to cost {1} more or to flip its tap cost. Survivors of --auto
// can be equivalent mutants; review them. The test binary's DLLs must be on PATH.
import { DatabaseSync } from "node:sqlite";
import { spawnSync } from "node:child_process";
import { copyFileSync, mkdtempSync, readFileSync, rmSync } from "node:fs";
import { tmpdir } from "node:os";
import { basename, join, resolve } from "node:path";

const args = process.argv.slice(2);
let build = "card-game/build-cube";
const files = [];
let auto = false;
for (let i = 0; i < args.length; ++i) {
  if (args[i] === "--build") build = args[++i];
  else if (args[i] === "--auto") auto = true;
  else files.push(args[i]);
}
if (files.length === 0 && !auto) {
  console.error("usage: node tools/mutate-cards.mjs [--build dir] mutation-file...");
  process.exit(2);
}

const exeName = process.platform === "win32" ? "card_engine_tests.exe" : "card_engine_tests";
const work = mkdtempSync(join(tmpdir(), "card-mutants-"));
const pristine = join(work, "pristine.db");
copyFileSync(resolve(build, "cards.db"), pristine);
copyFileSync(resolve(build, exeName), join(work, exeName));

function runTests() {
  const run = spawnSync(join(work, exeName), [], { cwd: work, encoding: "utf8", maxBuffer: 64 << 20 });
  const output = `${run.stdout ?? ""}${run.stderr ?? ""}`;
  // The summary is the test binary's last stdout line; stderr (failure detail) may come after it.
  const summary = (run.stdout ?? "").match(/(\d+) passed, (\d+) failed\s*$/);
  if (summary) return { kind: Number(summary[2]) > 0 ? "failed" : "passed", detail: summary[0].trim() };
  if (/Could not load cards\.db/.test(output)) return { kind: "rejected", detail: "loader rejected the data" };
  return { kind: "crashed", detail: `no summary (exit ${run.status})` };
}

copyFileSync(pristine, join(work, "cards.db"));
const baseline = runTests();
if (baseline.kind !== "passed") {
  console.error(`Baseline does not pass: ${baseline.detail}`);
  process.exit(1);
}

function autoMutations() {
  const db = new DatabaseSync(pristine, { readOnly: true });
  const name = (id) => db.prepare("SELECT name FROM cards WHERE id = ?").get(id).name;
  const quote = (text) => `'${String(text).replaceAll("'", "''")}'`;
  const result = [];
  for (const row of db.prepare("SELECT card_id, event, ability_index, position, action, amount FROM card_effects " +
                               "WHERE card_id >= 1000 ORDER BY card_id, event, ability_index, position").all()) {
    const where = `card_id=${row.card_id} AND event=${quote(row.event)} AND ability_index=${row.ability_index} ` +
                  `AND position=${row.position}`;
    const tag = `${name(row.card_id)} ${row.event}#${row.ability_index}.${row.position} ${row.action}`;
    result.push([`${tag}: deleted`, `DELETE FROM card_effects WHERE ${where}`]);
    if (row.amount > 0) result.push([`${tag}: amount ${row.amount + 1}`, `UPDATE card_effects SET amount=amount+1 WHERE ${where}`]);
  }
  for (const table of ["card_activated_abilities", "card_mana_abilities"]) {
    for (const row of db.prepare(`SELECT card_id, ability_index, mana_cost, tap_source FROM ${table} WHERE card_id >= 1000`).all()) {
      const where = `card_id=${row.card_id} AND ability_index=${row.ability_index}`;
      const tag = `${name(row.card_id)} ${table === "card_mana_abilities" ? "mana" : "ability"} ${row.ability_index}`;
      result.push([`${tag}: costs {1} more`, `UPDATE ${table} SET mana_cost=${quote(row.mana_cost + "{1}")} WHERE ${where}`]);
      result.push([`${tag}: tap flipped`, `UPDATE ${table} SET tap_source=${1 - row.tap_source} WHERE ${where}`]);
    }
  }
  db.close();
  return result;
}

const groups = files.map((file) => [basename(file), readFileSync(file, "utf8").split(/\r?\n/).flatMap((line, index) => {
  if (!line.trim() || line.trim().startsWith("#")) return [];
  const bar = line.indexOf("|");
  if (bar < 0) throw new Error(`${file}:${index + 1}: expected "label | SQL"`);
  return [[line.slice(0, bar).trim(), line.slice(bar + 1).trim()]];
})]);
if (auto) groups.push(["auto (cube card rows)", autoMutations()]);

let survivors = 0, crashes = 0, broken = 0, total = 0;
for (const [group, mutations] of groups) {
  console.log(`# ${group}`);
  mutations.forEach(([label, sql]) => {
    ++total;
    copyFileSync(pristine, join(work, "cards.db"));
    const db = new DatabaseSync(join(work, "cards.db"));
    let changes = 0;
    try {
      db.exec("BEGIN");
      const before = db.prepare("SELECT total_changes() AS n").get().n;
      db.exec(sql);
      changes = db.prepare("SELECT total_changes() AS n").get().n - before;
      db.exec("COMMIT");
    } catch (error) {
      db.close();
      ++broken;
      console.log(`  BROKEN   ${label}: ${error.message}`);
      return;
    }
    db.close();
    if (changes === 0) {
      ++broken;
      console.log(`  BROKEN   ${label}: changed no rows`);
      return;
    }
    const result = runTests();
    if (result.kind === "passed") {
      ++survivors;
      console.log(`  SURVIVED ${label}`);
    } else if (result.kind === "crashed") {
      ++crashes;
      console.log(`  CRASHED  ${label}: ${result.detail}`);
    } else {
      console.log(`  killed   ${label} (${result.detail})`);
    }
  });
}
rmSync(work, { recursive: true, force: true });
console.log(`${total} mutations: ${total - survivors - crashes - broken} killed cleanly, ${survivors} survived, ` +
            `${crashes} crashed, ${broken} broken`);
process.exit(survivors || crashes || broken ? 1 : 0);
