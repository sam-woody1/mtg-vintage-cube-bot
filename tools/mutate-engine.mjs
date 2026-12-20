#!/usr/bin/env node
// Engine mutation testing: each mutant replaces one piece of engine source, then the engine is
// rebuilt and the test binary runs. A mutant is caught ("killed") when a test fails. One that
// leaves every test passing is a survivor and fails this script.
//
// It works on a snapshot: at the start it copies card-game's sources (not its build folders) into
// a scratch folder per worker and builds there, so the real sources can be edited and rebuilt
// while it runs.
//
// Usage: node tools/mutate-engine.mjs [--build card-game/build-cube] [--jobs N] tools/mutations/engine/*.txt
// --build names the build folder whose compiler settings are reused. Mutants run N at a time
// (default 3); each worker builds with its share of the CPUs. The test binary's DLLs and cmake
// must be on PATH.
//
// Mutant files hold blocks like this; blank lines between blocks and '#' lines outside them are
// skipped, as are '#' lines after a blank line at the end of a block (a comment before the next):
//   === label
//   @ file.cpp            (relative to card-game)
//   <<<
//   the exact text to replace (must occur once; may span lines)
//   >>>
//   the replacement (may be empty, to delete it)
import { spawn } from "node:child_process";
import { cpSync, mkdtempSync, readFileSync, rmSync, statSync, writeFileSync } from "node:fs";
import { availableParallelism, tmpdir } from "node:os";
import { basename, join, resolve } from "node:path";

const args = process.argv.slice(2);
let build = "card-game/build-cube";
let jobs = 3;
const files = [];
for (let i = 0; i < args.length; ++i) {
  if (args[i] === "--build") build = args[++i];
  else if (args[i] === "--jobs") jobs = Number(args[++i]);
  else files.push(args[i]);
}
if (files.length === 0 || !Number.isInteger(jobs) || jobs < 1) {
  console.error("usage: node tools/mutate-engine.mjs [--build dir] [--jobs N] mutant-file...");
  process.exit(2);
}

function parse(file) {
  const mutants = [];
  let current = null, section = null;
  const finish = () => {
    if (!current) return;
    const trim = (lines) => {
      for (;;) {
        while (lines.length && !lines.at(-1).trim()) lines.pop();
        // '#' comment lines after a blank line belong between blocks, not to the replacement.
        let start = lines.length;
        while (start > 0 && lines[start - 1].startsWith("#")) --start;
        if (start === lines.length || start === 0 || lines[start - 1].trim()) break;
        lines.length = start;
      }
      return lines.join("\n");
    };
    if (!current.file || current.from === undefined || current.to === undefined)
      throw new Error(`${file}: "${current.label}" needs "@ file", "<<<" and ">>>"`);
    mutants.push({ label: current.label, file: current.file, from: trim(current.from), to: trim(current.to) });
  };
  readFileSync(file, "utf8").split(/\r?\n/).forEach((line, index) => {
    if (line.startsWith("=== ")) {
      finish();
      current = { label: line.slice(4).trim() };
      section = null;
    } else if (!current) {
      if (line.trim() && !line.startsWith("#")) throw new Error(`${file}:${index + 1}: expected "=== label"`);
    } else if (section === null && line.startsWith("@ ")) {
      current.file = line.slice(2).trim();
    } else if (line === "<<<" && section === null) {
      section = "from";
      current.from = [];
    } else if (line === ">>>" && section === "from") {
      section = "to";
      current.to = [];
    } else if (section) {
      current[section].push(line);
    } else if (line.trim()) {
      throw new Error(`${file}:${index + 1}: unexpected line in "${current.label}"`);
    }
  });
  finish();
  return mutants;
}

const groups = files.map((file) => [basename(file), parse(file)]);
const source = resolve(build, "..");
const cache = readFileSync(resolve(build, "CMakeCache.txt"), "utf8");
const setting = (name) => cache.match(new RegExp(`^${name}:[A-Z]+=(.*)$`, "m"))?.[1];
const exeName = process.platform === "win32" ? "card_engine_tests.exe" : "card_engine_tests";
const threads = Math.max(1, Math.floor(availableParallelism() / jobs));

function run(command, commandArgs, cwd, env = process.env) {
  return new Promise((done) => {
    const child = spawn(command, commandArgs, { cwd, env });
    let output = "";
    child.stdout.setEncoding("utf8").on("data", (chunk) => { output += chunk; });
    child.stderr.setEncoding("utf8").on("data", (chunk) => { output += chunk; });
    child.on("error", (error) => done({ status: -1, output: error.message }));
    child.on("close", (status) => done({ status, output }));
  });
}

const work = mkdtempSync(join(tmpdir(), "engine-mutants-"));
const workers = [];
for (let i = 0; i < jobs; ++i) {
  const folder = join(work, `worker-${i}`);
  // The sources only: skip build folders and git metadata.
  cpSync(source, folder, { recursive: true, filter: (path) =>
    !(/[\\/](build[^\\/]*|\.git)$/.test(path) && statSync(path).isDirectory()) });
  workers.push({ folder, build: join(folder, "build") });
}

async function rebuild(worker) {
  return run("cmake", ["--build", worker.build, "--", `-j${threads}`], worker.folder);
}

// After the baseline, a mutant stops at its first failing check (it is caught either way).
let baselineDone = false;
async function runTests(worker) {
  const env = baselineDone ? { ...process.env, CARD_TESTS_FAIL_FAST: "1" } : process.env;
  const { output } = await run(join(worker.build, exeName), [], worker.build, env);
  const summary = output.match(/(\d+) passed, (\d+) failed/g)?.at(-1);
  // A mutated loader that refuses the real card data is caught before any test runs.
  if (!summary && /Could not load .*cards\.db/.test(output)) return { kind: "failed", detail: "loader rejected the card data" };
  if (!summary) return { kind: "crashed", detail: "no summary" };
  return { kind: / 0 failed/.test(summary) ? "passed" : "failed", detail: summary };
}

// Configure and build every snapshot, and check that the unmutated engine passes.
await Promise.all(workers.map(async (worker) => {
  const configure = await run("cmake", ["-S", worker.folder, "-B", worker.build, "-G", setting("CMAKE_GENERATOR") ?? "Ninja",
    `-DCMAKE_BUILD_TYPE=${setting("CMAKE_BUILD_TYPE") ?? "Release"}`,
    ...(setting("CMAKE_C_COMPILER") ? [`-DCMAKE_C_COMPILER=${setting("CMAKE_C_COMPILER")}`] : []),
    ...(setting("CMAKE_CXX_COMPILER") ? [`-DCMAKE_CXX_COMPILER=${setting("CMAKE_CXX_COMPILER")}`] : [])], worker.folder);
  const built = configure.status === 0 ? await rebuild(worker) : configure;
  if (built.status !== 0) {
    console.error(`Building the snapshot failed:\n${built.output.slice(-2000)}`);
    process.exit(1);
  }
}));
const baseline = await runTests(workers[0]);
baselineDone = true;
if (baseline.kind !== "passed") {
  console.error(`Baseline does not pass: ${baseline.detail}`);
  process.exit(1);
}

const queue = groups.flatMap(([, mutants], g) => mutants.map((mutant) => ({ g, ...mutant })));
const results = new Array(queue.length);
let survivors = 0, crashes = 0, broken = 0, printed = 0, lastGroup = -1;
function flush() {
  while (printed < queue.length && results[printed]) {
    const { g, label } = queue[printed];
    for (; lastGroup < g; ++lastGroup) console.log(`# ${groups[lastGroup + 1][0]}`);
    const result = results[printed++];
    if (result.kind === "broken") { ++broken; console.log(`  BROKEN   ${label}: ${result.detail}`); }
    else if (result.kind === "passed") { ++survivors; console.log(`  SURVIVED ${label}`); }
    else if (result.kind === "crashed") { ++crashes; console.log(`  CRASHED  ${label}: ${result.detail}`); }
    else console.log(`  killed   ${label} (${result.detail})`);
  }
}

async function attempt(worker, mutant) {
  const path = join(worker.folder, mutant.file);
  let original;
  try {
    original = readFileSync(path, "utf8");
  } catch {
    return { kind: "broken", detail: `no file ${mutant.file}` };
  }
  // Match whatever line endings the file uses.
  const eol = original.includes("\r\n") ? "\r\n" : "\n";
  const from = mutant.from.replaceAll("\n", eol), to = mutant.to.replaceAll("\n", eol);
  const count = original.split(from).length - 1;
  if (count !== 1) return { kind: "broken", detail: `text found ${count} times in ${mutant.file}` };
  writeFileSync(path, original.replace(from, () => to));
  try {
    let built = await rebuild(worker);
    // On Windows a freshly linked test binary can stay locked for a moment (virus scanning, a
    // test process still exiting), which fails the next link under load. Retry once before
    // calling the mutant broken.
    if (built.status !== 0) {
      await new Promise((done) => setTimeout(done, 2000));
      built = await rebuild(worker);
    }
    if (built.status !== 0) {
      const error = built.output.split(/\r?\n/).find((line) => /error|cannot|denied/i.test(line));
      return { kind: "broken", detail: `does not compile${error ? `: ${error.trim().slice(0, 200)}` : ""}` };
    }
    return await runTests(worker);
  } finally {
    writeFileSync(path, original);
  }
}

let next = 0;
await Promise.all(workers.map(async (worker) => {
  while (next < queue.length) {
    const index = next++;
    results[index] = await attempt(worker, queue[index]);
    flush();
  }
}));
for (; lastGroup < groups.length - 1; ++lastGroup) console.log(`# ${groups[lastGroup + 1][0]}`);
rmSync(work, { recursive: true, force: true });
const total = queue.length;
console.log(`${total} mutants: ${total - survivors - crashes - broken} killed cleanly, ${survivors} survived, ` +
            `${crashes} crashed, ${broken} broken`);
process.exit(survivors || crashes || broken ? 1 : 0);
