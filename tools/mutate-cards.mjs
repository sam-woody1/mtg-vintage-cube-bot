#!/usr/bin/env node
// Card-row mutation testing: each mutation edits a scratch copy of cards.db, then the engine test
// binary runs against it. A mutation is caught ("killed") when a test fails or the loader rejects
// the database. A mutation that leaves every test passing is a survivor and fails this script.
//
// Usage: node tools/mutate-cards.mjs [--build card-game/build-cube] [--jobs N] [--auto] [tools/mutations/*.txt]
// Mutations run N at a time (default: the number of logical CPUs), each worker in its own folder
// with its own copy of the test binary and cards.db. Results print in list order.
// Mutation files hold one mutation per line, "label | SQL"; blank lines and '#' comments are
// skipped. The SQL may hold several statements. --auto also derives mutations from every cube
// card (id >= 1000): each effect row deleted, each positive amount raised by one, each
// activated or mana ability made to cost {1} more or to flip its tap cost. Survivors of --auto
// can be equivalent mutants; review them. The test binary's DLLs must be on PATH.
// --only LIST runs only the mutations whose labels are in LIST (a file of earlier SURVIVED lines).
// A mutation the engine tests miss is tried on the rules audit suite too (rules_audit_tests).
import { DatabaseSync } from "node:sqlite";
import { spawn } from "node:child_process";
import { copyFileSync, existsSync, mkdirSync, mkdtempSync, readFileSync, rmSync } from "node:fs";
import { availableParallelism, tmpdir } from "node:os";
import { basename, join, resolve } from "node:path";

const args = process.argv.slice(2);
let build = "card-game/build-cube";
const files = [];
let auto = false;
let only = null;
let jobs = availableParallelism();
for (let i = 0; i < args.length; ++i) {
  if (args[i] === "--build") build = args[++i];
  else if (args[i] === "--jobs") jobs = Number(args[++i]);
  else if (args[i] === "--auto") auto = true;
  else if (args[i] === "--only") only = new Set(readFileSync(args[++i], "utf8").split(/\r?\n/)
    .map((line) => line.replace(/^\s*SURVIVED\s+/, "").trim()).filter(Boolean));
  else files.push(args[i]);
}
if (files.length === 0 && !auto) {
  console.error("usage: node tools/mutate-cards.mjs [--build dir] [--jobs N] [--auto] mutation-file...");
  process.exit(2);
}
if (!Number.isInteger(jobs) || jobs < 1) {
  console.error("--jobs needs a whole number of at least 1");
  process.exit(2);
}

const exeName = process.platform === "win32" ? "card_engine_tests.exe" : "card_engine_tests";
const auditName = exeName.replace("card_engine_tests", "rules_audit_tests");
const audit = existsSync(resolve(build, auditName));
const work = mkdtempSync(join(tmpdir(), "card-mutants-"));
const pristine = join(work, "pristine.db");
copyFileSync(resolve(build, "cards.db"), pristine);
// One folder per worker: the tests write scratch databases beside cards.db.
const workers = Array.from({ length: jobs }, (_, i) => {
  const folder = join(work, `worker-${i}`);
  mkdirSync(folder);
  copyFileSync(resolve(build, exeName), join(folder, exeName));
  if (audit) copyFileSync(resolve(build, auditName), join(folder, auditName));
  return folder;
});

let baselineDone = false;   // the baseline runs every test, in full
// A mutant that names only cube cards (id 1000 and up) can only be seen by the cube card
// tests; one that touches a fixture card, or names no card, needs the engine tests too.
function cubeOnly(sql) {
  const ids = [...sql.matchAll(/\b(?:card_)?id\s*(?:=|IN\s*\()\s*(\d+)/gi)].map((m) => Number(m[1]));
  return ids.length > 0 && ids.every((id) => id >= 1000);
}
function runTests(folder, sql = "") {
  return new Promise((done) => {
    // Stop at the first failure; skip the engine tests when only cube rows changed.
    const env = !baselineDone ? process.env
      : { ...process.env, CARD_TESTS_FAIL_FAST: "1", ...(cubeOnly(sql) ? { CARD_TESTS_ONLY: "cube" } : {}) };
    const child = spawn(join(folder, exeName), [], { cwd: folder, env });
    let stdout = "", stderr = "";
    child.stdout.setEncoding("utf8").on("data", (chunk) => { stdout += chunk; });
    child.stderr.setEncoding("utf8").on("data", (chunk) => { stderr += chunk; });
    child.on("error", (error) => done({ kind: "crashed", detail: error.message }));
    child.on("close", (status) => {
      // The summary is the test binary's last stdout line; stderr (failure detail) may come after it.
      const summary = stdout.match(/(\d+) passed, (\d+) failed\s*$/);
      if (summary) return done({ kind: Number(summary[2]) > 0 ? "failed" : "passed", detail: summary[0].trim() });
      if (/Could not load cards\.db/.test(stdout + stderr)) return done({ kind: "rejected", detail: "loader rejected the data" });
      done({ kind: "crashed", detail: `no summary (exit ${status})` });
    });
  });
}

// The rules audit suite: exit 0 means every check passed, 1 that one failed.
function runAudit(folder) {
  return new Promise((done) => {
    const child = spawn(join(folder, auditName), [], { cwd: folder, stdio: "ignore",
      env: { ...process.env, CARD_TESTS_FAIL_FAST: "1" } });
    child.on("error", (error) => done({ kind: "crashed", detail: error.message }));
    child.on("close", (status) => done(status === 0 ? { kind: "passed", detail: "audit" }
      : status === 1 ? { kind: "failed", detail: "rules audit" } : { kind: "crashed", detail: `rules audit exit ${status}` }));
  });
}
async function runBoth(folder, sql) {
  const result = await runTests(folder, sql);
  return result.kind === "passed" && audit ? runAudit(folder) : result;
}

copyFileSync(pristine, join(workers[0], "cards.db"));
const baseline = await runTests(workers[0]);
baselineDone = true;
if (baseline.kind !== "passed") {
  console.error(`Baseline does not pass: ${baseline.detail}`);
  process.exit(1);
}
if (audit && (await runAudit(workers[0])).kind !== "passed") {
  console.error("The rules audit suite does not pass");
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
if (only) for (const group of groups) group[1] = group[1].filter(([label]) => only.has(label));

// Applies one mutation to the worker's own cards.db. Returns why it is broken, or null.
function prepare(folder, sql) {
  const path = join(folder, "cards.db");
  copyFileSync(pristine, path);
  const db = new DatabaseSync(path);
  try {
    db.exec("BEGIN");
    const before = db.prepare("SELECT total_changes() AS n").get().n;
    db.exec(sql);
    const changes = db.prepare("SELECT total_changes() AS n").get().n - before;
    db.exec("COMMIT");
    return changes === 0 ? "changed no rows" : null;
  } catch (error) {
    return error.message;
  } finally {
    db.close();
  }
}

const queue = groups.flatMap(([group, mutations], g) => mutations.map(([label, sql]) => ({ g, label, sql })));
const results = new Array(queue.length);
let survivors = 0, crashes = 0, broken = 0;
let printed = 0, lastGroup = -1;
// Prints finished results in list order, as soon as everything before them has finished.
function flush() {
  while (printed < queue.length && results[printed]) {
    const { g, label } = queue[printed];
    if (g !== lastGroup) {
      for (let skipped = lastGroup + 1; skipped <= g; ++skipped) console.log(`# ${groups[skipped][0]}`);
      lastGroup = g;
    }
    const result = results[printed++];
    if (result.kind === "broken") {
      ++broken;
      console.log(`  BROKEN   ${label}: ${result.detail}`);
    } else if (result.kind === "passed") {
      ++survivors;
      console.log(`  SURVIVED ${label}`);
    } else if (result.kind === "crashed") {
      ++crashes;
      console.log(`  CRASHED  ${label}: ${result.detail}`);
    } else {
      console.log(`  killed   ${label} (${result.detail})`);
    }
  }
}

let next = 0;
await Promise.all(workers.map(async (folder) => {
  while (next < queue.length) {
    const index = next++;
    const why = prepare(folder, queue[index].sql);
    results[index] = why ? { kind: "broken", detail: why } : await runBoth(folder, queue[index].sql);
    flush();
  }
}));
for (let skipped = lastGroup + 1; skipped < groups.length; ++skipped) console.log(`# ${groups[skipped][0]}`);
const total = queue.length;
rmSync(work, { recursive: true, force: true });
console.log(`${total} mutations: ${total - survivors - crashes - broken} killed cleanly, ${survivors} survived, ` +
            `${crashes} crashed, ${broken} broken`);
process.exit(survivors || crashes || broken ? 1 : 0);
