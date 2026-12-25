#!/usr/bin/env node
// Automatic engine mutation testing. It finds every condition in the engine sources and makes one
// mutant for each part of it: an operand of && that is ignored (always true), an operand of ||
// that is ignored (always false), an "if" that always or never runs, and < <= > >= off by one.
//
// All mutants are compiled into one test binary, each behind a switch (CARD_MUTANT=<number>), so
// there is one build instead of one per mutant. A first run notes which switches the tests reach;
// a mutant nothing reaches is reported as NOT REACHED without running. The rest each run the
// rules audit suite (rules_audit_tests, a few seconds) and then the engine tests, until a check
// fails. A mutant that leaves every test passing SURVIVED: either a missing test or an equivalent mutant (the condition is redundant); review them.
//
// Usage: node tools/mutate-engine-auto.mjs [--build card-game/build] [--jobs N] [--sample K]
//        [--work DIR] [--only LIST] [--audit-only GROUPS] [file.cpp...]
// --build names a configured build folder whose compiler settings are reused; cmake and the compiler's
// DLLs must be on PATH. --sample K runs every K-th mutant. --only LIST runs only the mutants whose
// "file:line kind" lines are in LIST (a file of earlier SURVIVED lines). --audit-only GROUPS
// skips the engine tests and runs these groups of the rules audit suite (a,b,c or all). Without files
// it covers every engine source except the
// database loader (cards.cpp, which expect_rejected_rows tests cover) and the command line (main.cpp).
// The work folder (default: a new temporary folder) holds a snapshot, so sources can be edited meanwhile.
import { spawn } from "node:child_process";
import { copyFileSync, cpSync, existsSync, mkdirSync, mkdtempSync, readFileSync, readdirSync, rmSync, statSync, writeFileSync } from "node:fs";
import { availableParallelism, tmpdir } from "node:os";
import { join, resolve } from "node:path";

const args = process.argv.slice(2);
let build = "card-game/build", jobs = Math.max(1, availableParallelism() - 4), sample = 1, work = null, only = null, auditOnly = false, groups = [];
const named = [];
for (let i = 0; i < args.length; ++i) {
  if (args[i] === "--build") build = args[++i];
  else if (args[i] === "--jobs") jobs = Number(args[++i]);
  else if (args[i] === "--audit-only") { auditOnly = true; groups = args[++i].split(",").filter((name) => name !== "all"); }
  else if (args[i] === "--sample") sample = Number(args[++i]);
  else if (args[i] === "--work") work = args[++i];
  else if (args[i] === "--only") only = new Set(readFileSync(args[++i], "utf8").split(/\r?\n/)
    .map((line) => line.match(/([\w.]+:\d+ \S+ .*)$/)?.[1]).filter(Boolean));
  else named.push(args[i]);
}
if (!Number.isInteger(jobs) || jobs < 1 || !Number.isInteger(sample) || sample < 1) {
  console.error("--jobs and --sample need whole numbers of at least 1");
  process.exit(2);
}

const source = resolve(build, "..");
const skipped = new Set(["cards.cpp", "main.cpp"]);
const files = named.length ? named : readdirSync(source).filter((name) => name.endsWith(".cpp") && !skipped.has(name));

// A copy of the text with strings, characters and comments blanked out, so brackets and operators
// can be found by position.
function blank(text) {
  return text.replace(/\/\/[^\n]*|\/\*[\s\S]*?\*\/|"(?:\\.|[^"\\\n])*"|(?<![0-9a-fA-F])'(?:\\.|[^'\\\n])+'/g,
    (found) => found.replace(/[^\n]/g, "_"));
}
function closing(code, open) {
  let depth = 0;
  for (let i = open; i < code.length; ++i) {
    if ("([{".includes(code[i])) ++depth;
    else if (")]}".includes(code[i]) && --depth === 0) return i;
  }
  return -1;
}
// The positions where `operator` splits code[start, end) at its top level.
function split(code, start, end, operator) {
  const parts = [];
  let depth = 0, from = start;
  for (let i = start; i < end; ++i) {
    if ("([{".includes(code[i])) ++depth;
    else if (")]}".includes(code[i])) --depth;
    else if (depth === 0 && code.startsWith(operator, i)) {
      parts.push([from, i]);
      i += operator.length - 1;
      from = i + 1;
    }
  }
  parts.push([from, end]);
  return parts;
}
const trimmed = (code, [start, end]) => {
  while (start < end && /\s/.test(code[start])) ++start;
  while (end > start && /\s/.test(code[end - 1])) --end;
  return [start, end];
};

const mutants = [];
function instrument(file, text) {
  const code = blank(text);
  const before = new Map(), after = new Map(), replaced = [];
  const lineOf = (position) => text.slice(0, position).split("\n").length;
  const add = (kind, position, what) => {
    mutants.push({ file, line: lineOf(position), kind, what: what.replace(/\s+/g, " ").slice(0, 110) });
    return mutants.length;   // numbers start at 1; 0 is the unmutated engine
  };
  const wrap = (start, end, open) => {
    before.set(start, (before.get(start) ?? "") + open);
    after.set(end, ")" + (after.get(end) ?? ""));
  };
  // `neutral` is the value that makes this operand not matter, or null for a whole condition.
  function visit(range, neutral) {
    const [start, end] = trimmed(code, range);
    if (start >= end) return;
    const either = split(code, start, end, "||");
    if (split(code, start, end, "?").length > 1) return;
    const parts = either.length > 1 ? either : split(code, start, end, "&&");
    const operand = text.slice(start, end);
    if (neutral !== false) wrap(start, end, `(card_mutant::on(${add("true", start, operand)}) || `);
    if (neutral !== true) wrap(start, end, `(!card_mutant::on(${add("false", start, operand)}) && `);
    if (parts.length > 1) {
      for (const part of parts) visit(part, either.length === 1);
      return;
    }
    if (code[start] === "(" && closing(code, start) === end - 1) return visit([start + 1, end - 1], neutral);
    // One comparison and nothing nested that is edited itself.
    const found = [...code.slice(start, end).matchAll(/ (<=|>=|<|>) /g)];
    if (found.length !== 1 || /[{}]/.test(code.slice(start, end)) || code.slice(start, end).includes("&&") ||
        code.slice(start, end).includes("||")) return;
    const at = start + found[0].index + 1, operator = found[0][1];
    let depth = 0;
    for (let i = start; i < at; ++i) depth += "([".includes(code[i]) ? 1 : ")]".includes(code[i]) ? -1 : 0;
    if (depth !== 0) return;
    const other = { "<": "<=", "<=": "<", ">": ">=", ">=": ">" }[operator];
    const id = add("boundary", start, `${operand} -> ${other}`);
    replaced.push([start, end, `(card_mutant::on(${id}) ? (${text.slice(start, at)}${other}${text.slice(at + operator.length, end)}) : (${operand}))`]);
  }
  for (const match of code.matchAll(/\bif\s*(\()/g)) {
    const open = match.index + match[0].length - 1, close = closing(code, open);
    let inside = [open + 1, close];
    const statements = split(code, inside[0], inside[1], ";");
    if (statements.length > 1) inside = statements.at(-1);
    // A declaration ("if (const auto x = ...)") has a single = outside brackets.
    const flat = split(code, inside[0], inside[1], "=");
    if (flat.length > 1 && /^\s*(const\b|auto\b|int\b|[\w:]+[&*\s]+\w+\s*$)/.test(code.slice(...flat[0]))) continue;
    visit(inside, null);
  }
  for (const match of code.matchAll(/\breturn\b([^;{}]*);/g)) {
    const range = [match.index + 6, match.index + match[0].length - 1];
    if (split(code, ...range, "&&").length > 1 || split(code, ...range, "||").length > 1) {
      const either = split(code, ...range, "||");
      if (split(code, ...range, "?").length > 1) continue;
      for (const part of either.length > 1 ? either : split(code, ...range, "&&")) visit(part, either.length === 1);
    }
  }
  let result = "";
  replaced.sort((left, right) => left[0] - right[0]);
  let next = 0;
  for (let i = 0; i <= text.length; ++i) {
    // Something ending here closes before anything starting here opens.
    if (after.has(i)) result += after.get(i);
    if (before.has(i)) result += before.get(i);
    if (next < replaced.length && replaced[next][0] === i) {
      result += replaced[next][2];
      i = replaced[next++][1] - 1;
      continue;
    }
    if (i < text.length) result += text[i];
  }
  return `#include "card_mutant.h"\n#line 1 "${file}"\n${result}`;
}

function run(command, commandArgs, options, limit = 0) {
  return new Promise((done) => {
    const child = spawn(command, commandArgs, options);
    let output = "", late = false;
    const timer = limit ? setTimeout(() => { late = true; child.kill(); }, limit) : null;
    child.stdout.setEncoding("utf8").on("data", (chunk) => { output += chunk; });
    child.stderr.setEncoding("utf8").on("data", (chunk) => { output += chunk; });
    child.on("error", (error) => { clearTimeout(timer); done({ status: -1, output: error.message, late }); });
    child.on("close", (status) => { clearTimeout(timer); done({ status, output, late }); });
  });
}

const temporary = !work;
work = work ? resolve(work) : mkdtempSync(join(tmpdir(), "engine-auto-"));
const snapshot = join(work, "card-game");
cpSync(source, snapshot, { recursive: true, filter: (path) =>
  !(/[\\/](build[^\\/]*|\.git)$/.test(path) && statSync(path).isDirectory()) });
writeFileSync(join(snapshot, "card_mutant.h"), `#pragma once
// Written by tools/mutate-engine-auto.mjs: the switch for each mutant.
#include <cstdio>
#include <cstdlib>
#include <vector>
namespace card_mutant {
inline const int active = std::getenv("CARD_MUTANT") ? std::atoi(std::getenv("CARD_MUTANT")) : 0;
struct coverage {
    const char* path = std::getenv("CARD_MUTANT_COVERAGE");
    std::vector<char> reached = std::vector<char>(path ? 100000 : 0);
    ~coverage() {
        if (!path) return;
        if (FILE* out = std::fopen(path, "w")) {
            for (std::size_t i = 0; i < reached.size(); ++i) if (reached[i]) std::fprintf(out, "%zu\\n", i);
            std::fclose(out);
        }
    }
};
inline coverage seen;
inline bool on(int id) {
    if (seen.path) seen.reached[id] = 1;
    return id == active;
}
}
`);
for (const file of files) {
  const path = join(snapshot, file);
  writeFileSync(path, instrument(file, readFileSync(path, "utf8").replaceAll("\r\n", "\n")));
}
console.log(`${mutants.length} mutants in ${files.length} files; work folder ${work}`);

const cache = readFileSync(resolve(build, "CMakeCache.txt"), "utf8");
const setting = (name) => cache.match(new RegExp(`^${name}:[A-Z]+=(.*)$`, "m"))?.[1];
const out = join(snapshot, "build");
let step = await run("cmake", ["-S", snapshot, "-B", out, "-G", setting("CMAKE_GENERATOR") ?? "Ninja", "-DCMAKE_BUILD_TYPE=Release",
  ...["CMAKE_C_COMPILER", "CMAKE_CXX_COMPILER"].flatMap((name) => setting(name) ? [`-D${name}=${setting(name)}`] : [])], {});
if (step.status === 0) step = await run("cmake", ["--build", out, "--target", "card_engine_tests", "rules_audit_tests", "--", `-j${jobs}`], {});
if (step.status !== 0) {
  console.error(`The instrumented build failed:\n${step.output.split(/\r?\n/).filter((line) => /error/i.test(line)).slice(0, 20).join("\n") || step.output.slice(-3000)}`);
  process.exit(1);
}

const exeName = process.platform === "win32" ? "card_engine_tests.exe" : "card_engine_tests";
const auditName = exeName.replace("card_engine_tests", "rules_audit_tests");
const workers = Array.from({ length: jobs }, (_, i) => {
  const folder = join(work, `worker-${i}`);
  if (!existsSync(folder)) mkdirSync(folder);
  for (const name of [exeName, auditName, "cards.db"]) copyFileSync(join(out, name), join(folder, name));
  return folder;
});
const env = { ...process.env, CARD_TESTS_SKIP_REJECTIONS: "1" };
const started = Date.now();
const baseline = await run(join(workers[0], exeName), [], { cwd: workers[0], env: { ...env, CARD_MUTANT_COVERAGE: "reached.txt" } });
const limit = Math.max(60000, 6 * (Date.now() - started));
if (!/ passed, 0 failed\s*$/.test(baseline.output)) {
  console.error(`The instrumented engine fails its tests without a mutant:\n${baseline.output.slice(-1500)}`);
  process.exit(1);
}
const reachedIn = () => new Set(readFileSync(join(workers[0], "reached.txt"), "utf8").trim().split(/\s+/).map(Number));
const reachedByTests = reachedIn();
const auditRun = await run(join(workers[0], auditName), [], { cwd: workers[0], env: { ...env, CARD_MUTANT_COVERAGE: "reached.txt" } });
if (auditRun.status !== 0) {
  console.error(`The instrumented engine fails the rules audit without a mutant:\n${auditRun.output.slice(-1500)}`);
  process.exit(1);
}
const reachedByAudit = reachedIn();
const reached = new Set([...reachedByTests, ...reachedByAudit]);
console.log(`baseline ${baseline.output.match(/\d+ passed, \d+ failed/)[0]}; ${reached.size} mutants reached`);

const counts = { killed: 0, survived: 0, crashed: 0, "timed out": 0, "not reached": 0 };
const describe = ({ file, line, kind, what }) => `${file}:${line} ${kind} ${what}`;
const queue = mutants.map((mutant, index) => ({ ...mutant, id: index + 1 }))
  .filter((mutant, index) => index % sample === 0 && (!only || only.has(describe(mutant))));
let next = 0, finished = 0;
await Promise.all(workers.map(async (folder) => {
  while (next < queue.length) {
    const mutant = queue[next++];
    let kind;
    if (!reached.has(mutant.id)) kind = "not reached";
    else {
      const options = { cwd: folder, env: { ...env, CARD_MUTANT: String(mutant.id), CARD_TESTS_FAIL_FAST: "1" } };
      kind = "survived";
      if (reachedByAudit.has(mutant.id)) {
        const result = await run(join(folder, auditName), groups, options, limit);
        kind = result.late ? "timed out" : result.status === 0 ? "survived" : result.status === 1 ? "killed" : "crashed";
      }
      if (kind === "survived" && !auditOnly && reachedByTests.has(mutant.id)) {
        const result = await run(join(folder, exeName), [], options, limit);
        const summary = result.output.match(/(\d+) passed, (\d+) failed\s*$/);
        kind = result.late ? "timed out" : !summary ? "crashed" : Number(summary[2]) ? "killed" : "survived";
      }
    }
    ++counts[kind];
    if (kind === "survived" || kind === "not reached") console.log(`${kind.toUpperCase()} ${describe(mutant)}`);
    if (++finished % 200 === 0) console.log(`# ${finished}/${queue.length}: ${JSON.stringify(counts)}`);
  }
}));
if (temporary) rmSync(work, { recursive: true, force: true });
// A crash or a hang is a caught mutant too: the suite can't pass with it.
console.log(`${queue.length} mutants: ${Object.entries(counts).map(([kind, count]) => `${count} ${kind}`).join(", ")}`);
process.exit(counts.survived || counts["not reached"] ? 1 : 0);
