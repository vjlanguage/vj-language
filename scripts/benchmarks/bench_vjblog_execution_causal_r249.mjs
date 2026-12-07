#!/usr/bin/env node
import assert from "node:assert/strict";
import { spawn, execFile as execFileCallback, execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { lstat, mkdir, readFile, readlink, stat, writeFile } from "node:fs/promises";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { promisify } from "node:util";
import { replayResponses } from "./run_vjblog_api_promotion_lanes_vj_only_current.mjs";

const repository = resolve(dirname(fileURLToPath(import.meta.url)), "../..");
const collector = join(repository, "scripts/benchmarks/run_vjblog_api_promotion_lanes_vj_only_current.mjs");
const target = "aarch64-apple-darwin";
const seedSha256 = "3783e98c923a23ece01e924418c956eaec1c580ed6eaa1883c4a0c9b4e1ac218";
const measuredRequests = 4096;
const concurrency = 16;
const pairCount = 2;
const timeoutMs = 300_000;
const execFile = promisify(execFileCallback);
const candidateDefinitions = [
  {
    name: "cpp-component",
    binary: "zig-out/targets/aarch64-macos.27.2.1...27.2.1-none/ReleaseFast-llvm-static-none-macos-compiler-9ed78112344009d0/bin/vj",
    executionSolution: "component-runtime",
    sha256: "b93f98c5fa7615a7f23d11b4ce3e94e86f2b41905358e21c66a4a4942e8aa2c2",
  },
  {
    name: "rust-interpreter",
    binary: "engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-interpreter-diagnostics/aarch64-apple-darwin/release/vj",
    executionSolution: "specialized-interpreter",
    sha256: "afa4c69203636ca4835419b9f15ed49cf3fa023b2902c743a5c6f896d8e09a75",
  },
  {
    name: "rust-cranelift",
    binary: "engine/target/solutions/rust/aarch64-apple-darwin-rust-1.98.1-release-native-baseline-diagnostics-r69/aarch64-apple-darwin/release/vj",
    executionSolution: "native-baseline",
    sha256: "81032cba47d7c38625cd3b1d85e9c602c10e81887cc7cd9c4ee6149a7c742651",
  },
];
const sourceRoots = [
  "build.zig", "build.zig.zon", "src", "include/vj", "engine/cpp", "engine/rust/src", "engine/vj",
  "engine/rust/build.rs", "engine/rust/Cargo.toml", "engine/rust/Cargo.lock", "vjblog/api.vj", "vjblog/vj.json",
  "vjblog/src", "vjblog/migrate.vj", "scripts/benchmarks/bench_vjblog_execution_causal_r249.mjs",
  "docs/plan/evidence/runtime-backend-validation/vjblog-rust-execution-causal-arm64-20261129-r249/acquisition-plan.md",
  "docs/plan/evidence/runtime-backend-validation/vjblog-rust-execution-causal-arm64-20261129-r248/acquisition-plan.md",
  "docs/plan/evidence/runtime-backend-validation/vjblog-rust-execution-causal-arm64-20261129-r248/acquisition/pair-01-revalidation.json",
  "scripts/benchmarks/run_vjblog_api_promotion_lanes_vj_only_current.mjs",
  "scripts/benchmarks/vjblog_response_contract.mjs", "scripts/benchmarks/sqlite_profile_contract.mjs",
  "scripts/benchmarks/process_metrics.mjs", "scripts/benchmarks/process_metrics_darwin.cpp",
];

function argumentsMap(argv) {
  assert.equal((argv.length - 2) % 2, 0, "Arguments must be flag/value pairs");
  const values = new Map();
  for (let index = 2; index < argv.length; index += 2) {
    assert.ok(argv[index].startsWith("--") && !values.has(argv[index]), "Invalid or duplicate argument");
    values.set(argv[index], argv[index + 1]);
  }
  assert.deepEqual([...values.keys()].sort(), ["--observer", "--output", "--seed"]);
  return Object.fromEntries([...values].map(([key, value]) => [key.slice(2), resolve(value)]));
}

async function sha256(path) {
  return createHash("sha256").update(await readFile(path)).digest("hex");
}

async function commandOutput(program, args) {
  const result = await execFile(program, args, { cwd: repository, encoding: "utf8", maxBuffer: 4 * 1024 * 1024 });
  return result.stdout.trim();
}

async function writeSourceManifest(output) {
  const listed = await commandOutput("git", [
    "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", ...sourceRoots,
  ]);
  const files = [];
  for (const relativePath of listed.split("\0").filter(Boolean)) {
    const path = join(repository, relativePath);
    const metadata = await lstat(path);
    if (metadata.isFile()) {
      files.push({ path: relativePath, type: "file", sizeBytes: metadata.size, sha256: await sha256(path) });
    } else if (metadata.isSymbolicLink()) {
      const linkTarget = await readlink(path);
      files.push({ path: relativePath, type: "symlink", sizeBytes: Buffer.byteLength(linkTarget), linkTarget,
        sha256: createHash("sha256").update(linkTarget).digest("hex") });
    }
  }
  files.sort((left, right) => left.path.localeCompare(right.path));
  const dirtyPaths = await commandOutput("git", ["status", "--porcelain=v1", "--untracked-files=all", "--", ...sourceRoots]);
  const manifest = {
    schema: "vj.runtime-backend-performance-source-manifest/v1",
    gitHead: await commandOutput("git", ["rev-parse", "HEAD"]),
    dirtyPaths: dirtyPaths.split("\n").filter(Boolean),
    sourceRoots,
    files,
  };
  manifest.manifestSha256 = createHash("sha256").update(JSON.stringify(manifest)).digest("hex");
  await writeFile(join(output, "source-manifest.json"), `${JSON.stringify(manifest, null, 2)}\n`);
  return manifest.manifestSha256;
}

export function parseBuildInfo(output) {
  const info = JSON.parse(output);
  assert.equal(info.schema, "vj-build-info/v1");
  return info;
}

function buildInfo(binary) {
  return parseBuildInfo(execFileSync(binary, ["build-info"], { cwd: repository, encoding: "utf8" }));
}

function orderForPair(index) {
  const orders = [
    ["cpp-component", "rust-interpreter", "rust-cranelift"],
    ["rust-cranelift", "rust-interpreter", "cpp-component"],
    ["rust-interpreter", "cpp-component", "rust-cranelift"],
  ];
  return orders[index % orders.length];
}

function orderCandidateRows(candidates, order) {
  const byName = new Map(candidates.map(candidate => [candidate.name, candidate]));
  return order.map(name => byName.get(name));
}

async function runCollector({ candidate, pairNumber, observer, output, sharedInput, observerSha256 }) {
  const label = `pair-${String(pairNumber).padStart(2, "0")}/${candidate.name}`;
  const moduleRoot = join(output, "runs", label);
  const runRoot = join(moduleRoot, "work");
  const artifactRoot = join(moduleRoot, "artifacts");
  const cacheRoot = join(moduleRoot, "cache");
  const fixturePath = join(moduleRoot, "fixture.json");
  const reportPath = join(moduleRoot, "report.json");
  const stdoutPath = join(moduleRoot, "collector.stdout.log");
  const stderrPath = join(moduleRoot, "collector.stderr.log");
  const componentCostProfileDir = join(moduleRoot, "component-cost");
  await mkdir(runRoot, { recursive: true });
  await mkdir(artifactRoot, { recursive: true });
  await mkdir(cacheRoot, { recursive: true });
  const fixture = {
    schema: "vj.fixed-blog-fixture/v1",
    profile: "public-read",
    metadataContract: "site-v2",
    publicResponseContract: "cms-v2",
    seed: { path: sharedInput.path, bytes: sharedInput.bytes, sha256: seedSha256 },
    authentication: null,
  };
  await writeFile(fixturePath, `${JSON.stringify(fixture, null, 2)}\n`, { flag: "wx" });
  const childEnvironment = Object.fromEntries(Object.entries(process.env)
    .filter(([name]) => !name.startsWith("VJ_") && !name.startsWith("VJBLOG_") && !name.startsWith("BENCHMARK_")));
  Object.assign(childEnvironment, {
    VJ_BINARY: candidate.binary,
    XDG_CACHE_HOME: cacheRoot,
    BENCHMARK_MODE: "performance",
    BENCHMARK_WORKLOAD_PROFILE: "public-read",
    BENCHMARK_LANES: "source",
    BENCHMARK_SQLITE_DIAGNOSTICS: "optional",
    BENCHMARK_ROUNDS: "1",
    BENCHMARK_REQUESTS: String(measuredRequests),
    BENCHMARK_CONCURRENCIES: String(concurrency),
    BENCHMARK_PROMOTION_PRELOAD_MS: "2000",
    BENCHMARK_OUTPUT: reportPath,
    BENCHMARK_RUN_ROOT_PARENT: runRoot,
    BENCHMARK_ARTIFACT_ROOT: artifactRoot,
    BENCHMARK_FIXTURE_MANIFEST: fixturePath,
    BENCHMARK_SOURCE_ROOT: repository,
    BENCHMARK_EVIDENCE_REPOSITORY: repository,
    BENCHMARK_PROCESS_METRICS_OBSERVER: observer,
  });
  if (candidate.name === "cpp-component") {
    childEnvironment.BENCHMARK_COMPONENT_COST_PROFILE_DIR = componentCostProfileDir;
    childEnvironment.BENCHMARK_COMPONENT_COST_SAMPLE_PERIOD = "256";
  }
  const command = { program: process.execPath, arguments: [collector] };
  const startedAt = new Date().toISOString();
  const result = await new Promise((resolvePromise, rejectPromise) => {
    const child = spawn(command.program, command.arguments, {
      cwd: repository,
      env: childEnvironment,
      detached: true,
      stdio: ["ignore", "pipe", "pipe"],
    });
    let stdout = "";
    let stderr = "";
    let timedOut = false;
    let forceTimer;
    const timer = setTimeout(() => {
      timedOut = true;
      try { process.kill(-child.pid, "SIGTERM"); } catch {}
      forceTimer = setTimeout(() => {
        try { process.kill(-child.pid, "SIGKILL"); } catch {}
      }, 5000);
    }, timeoutMs);
    child.stdout.setEncoding("utf8").on("data", value => { stdout += value; });
    child.stderr.setEncoding("utf8").on("data", value => { stderr += value; });
    child.once("error", rejectPromise);
    child.once("close", async (code, signal) => {
      clearTimeout(timer);
      clearTimeout(forceTimer);
      try {
        await writeFile(stdoutPath, stdout);
        await writeFile(stderrPath, stderr);
        resolvePromise({ code, signal, stdout, stderr, timedOut });
      } catch (error) {
        rejectPromise(error);
      }
    });
  });
  const invocation = {
    candidate: candidate.name,
    pair: pairNumber,
    startedAt,
    command,
    environment: {
      BENCHMARK_MODE: "performance",
      BENCHMARK_WORKLOAD_PROFILE: "public-read",
      BENCHMARK_LANES: "source",
      BENCHMARK_REQUESTS: measuredRequests,
      BENCHMARK_CONCURRENCIES: concurrency,
      BENCHMARK_PROMOTION_PRELOAD_MS: 2000,
      cacheRoot,
      runRoot,
      artifactRoot,
      fixturePath,
      processResourceObserver: observer,
    },
    exitCode: result.code,
    signal: result.signal,
    timedOut: result.timedOut,
    reportPath,
    stdoutPath,
    stderrPath,
  };
  if (result.timedOut) return { invocation, failure: `collector exceeded ${timeoutMs} ms timeout` };
  if (result.code !== 0) return { invocation, failure: result.stderr || `collector exit ${result.code}` };
  const report = JSON.parse(await readFile(reportPath, "utf8"));
  assert.equal(report.processResourceObserverAdmission?.scope,
    "Measurement helper admission before application launch", "Darwin observer must be admitted before measured children");
  assert.equal(report.configuration.processResourceObserverSha256, observerSha256,
    "Collector must use the pinned process observer");
  assert.equal(report.results.length, 1, "Exactly one isolated server round is required per candidate invocation");
  const replay = await replayResponses(report);
  assert.equal(replay.validatedResponses, measuredRequests, "Every retained response replays against the fixed contract");
  const record = report.results[0];
  assert.equal(record.warmupRequests, measuredRequests, "Each isolated process must receive the fixed validated warmup volume");
  assert.equal(record.validatedResponseBodies, measuredRequests);
  assert.equal(record.validatedResponseHeaders, measuredRequests);
  assert.equal(record.equivalenceValidated, true);
  assert.deepEqual(record.shutdown, { forced: false, exitCode: 0, signal: null });
  assert.deepEqual(record.fixture.beforeShutdown, record.fixture.afterShutdown,
    "Public-read database state remains unchanged through shutdown");
  const measured = {
    startupMs: record.metrics.timeToApplicationReadyMs,
    throughputRequestsPerSecond: record.metrics.throughputRequestsPerSecond,
    p95Ms: record.metrics.latencyMs.p95,
    cpuMsPerResponse: record.metrics.cpuMsPerValidatedResponse,
    peakRssBytes: record.metrics.peakRssBytesThroughLoad,
  };
  assert.ok(Object.values(measured).every(value => Number.isFinite(value) && value > 0),
    "All five performance measurements must be available and positive");
  const caseRoot = join(report.workRoot, `source-c${concurrency}-r1`);
  assert.ok(resolve(caseRoot).startsWith(`${resolve(runRoot)}/`),
    "Each candidate's report and diagnostics must remain under its private run root");
  let diagnostic;
  if (candidate.name === "cpp-component") {
    const profilePath = join(componentCostProfileDir, `source-c${concurrency}-r1.json`);
    const profile = JSON.parse(await readFile(profilePath, "utf8"));
    assert.equal(profile.performanceScoresExcluded, true);
    assert.equal(profile.measurementMode, "sampled-inclusive-phases");
    diagnostic = {
      profilePath,
      schema: profile.schema,
      phases: profile.phases,
      nativeCallByFunction: profile.nativeCallByFunction,
      nativeCallChildByFunction: profile.nativeCallChildByFunction,
      execution: profile.execution,
    };
  } else {
    const diagnosticsPath = join(caseRoot, "diagnostics.json");
    const logs = JSON.parse(await readFile(diagnosticsPath, "utf8"));
    const lines = logs.stderr.split("\n");
    const finalLine = lines.find(line => line.startsWith("[VJ_EXECUTION_DIAGNOSTICS_FINAL]"));
    assert.ok(finalLine, `${candidate.name} must emit final execution counters`);
    const fields = Object.fromEntries([...finalLine.matchAll(/([A-Za-z0-9_]+)=([0-9]+)/g)]
      .map(([, key, value]) => [key, Number(value)]));
    const edges = lines.filter(line => line.startsWith("[VJ_NATIVE_ASYNC_CALL_EDGE_FINAL]") ||
      line.startsWith("[VJ_INTERPRETED_ASYNC_CALL_EDGE_FINAL]"));
    diagnostic = { diagnosticsPath, fields, edges };
  }
  return { invocation, measured, collectorReport: reportPath, responseReplay: replay, diagnostic };
}

async function main() {
  assert.equal(process.arch, "arm64", "Performance comparison is restricted to native ARM64");
  assert.equal(await commandOutput("uname", ["-s"]), "Darwin");
  const { seed, output, observer } = argumentsMap(process.argv);
  assert.equal(await sha256(seed), seedSha256, "The immutable VJBlog seed has the frozen identity");
  assert.ok(await sha256(observer), "The process resource observer must be readable");
  try {
    await stat(output);
    assert.fail(`Refusing to reuse an existing comparison output: ${output}`);
  } catch (error) {
    if (error.code !== "ENOENT") throw error;
  }
  await mkdir(output, { recursive: true });
  const inputPath = join(output, "inputs", "vjblog.db");
  await mkdir(dirname(inputPath), { recursive: true });
  await writeFile(inputPath, await readFile(seed), { flag: "wx" });
  const sharedInput = { path: inputPath, bytes: (await stat(inputPath)).size };
  const sourceManifestSha256 = await writeSourceManifest(output);

  const candidates = [];
  for (const definition of candidateDefinitions) {
    const binary = resolve(repository, definition.binary);
    const identity = await sha256(binary);
    assert.equal(identity, definition.sha256, `${definition.name} producer identity changed`);
    const info = buildInfo(binary);
    assert.equal(info.executionSolution, definition.executionSolution, `${definition.name} execution owner`);
    if (definition.name === "cpp-component") {
      assert.equal(info.buildConfiguration.target, "macos-aarch64");
      assert.equal(info.buildConfiguration.optimization, "ReleaseFast");
    }
    candidates.push({ ...definition, binary, buildInfo: info, binarySha256: identity });
  }
  const observerSha256 = await sha256(observer);
  const environment = {
    schema: "vj.vjblog-rust-execution-causal-continuation-environment/v1",
    hostname: await commandOutput("hostname", []),
    uname: await commandOutput("uname", ["-a"]),
    architecture: process.arch,
    rustc: await commandOutput("rustc", ["--version"]),
    node: process.version,
    target,
    seedSha256: await sha256(inputPath),
    observer: { path: observer, sha256: observerSha256 },
    candidates: candidates.map(({ name, binary, buildInfo: info, binarySha256: hash }) => ({
      name, binary, buildInfo: info, binarySha256: hash,
    })),
  };
  await writeFile(join(output, "environment.json"), `${JSON.stringify(environment, null, 2)}\n`);
  const collectorPath = fileURLToPath(import.meta.url);
  const command = { program: process.execPath, arguments: process.argv.slice(1) };
  const preflight = {
    schema: "vj.vjblog-rust-execution-causal-continuation-preflight/v1",
    score: null,
    target: { os: await commandOutput("uname", ["-s"]), architecture: process.arch, triple: target },
    seed: { path: seed, sha256: seedSha256 },
    observer: { path: observer, sha256: observerSha256 },
    collector: { path: collectorPath, sha256: await sha256(collectorPath) },
    sourceManifestSha256,
    carryForwardPair01: {
      path: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-execution-causal-arm64-20261129-r248/acquisition/pair-01-revalidation.json",
      sha256: await sha256(join(repository, "docs/plan/evidence/runtime-backend-validation/vjblog-rust-execution-causal-arm64-20261129-r248/acquisition/pair-01-revalidation.json")),
    },
    command,
    candidates: candidates.map(({ name, binary, buildInfo: info, binarySha256: hash }) => ({
      name, binary, buildInfo: info, binarySha256: hash,
    })),
    stopRule: "Run only pairs 02 and 03; stop after pair 03 or the first invalid pair, without retry or replacement.",
  };
  await writeFile(join(output, "preflight-receipt.json"), `${JSON.stringify(preflight, null, 2)}\n`, { flag: "wx" });

  const pairs = [];
  let failedPair = null;
  for (let index = 0; index < pairCount; index++) {
    const pairNumber = index + 2;
    const order = orderForPair(pairNumber - 1);
    const runs = {};
    for (const candidate of orderCandidateRows(candidates, order)) {
      try {
        runs[candidate.name] = await runCollector({ candidate, pairNumber, observer, output, sharedInput, observerSha256 });
      } catch (error) {
        runs[candidate.name] = { failure: String(error) };
      }
      if (runs[candidate.name].failure) failedPair = pairNumber;
    }
    const pair = { pair: pairNumber, order, runs };
    pairs.push(pair);
    await writeFile(join(output, `pair-${String(pairNumber).padStart(2, "0")}.json`), `${JSON.stringify(pair, null, 2)}\n`);
    if (failedPair !== null) break;
  }

  const completePairs = pairs.filter(pair => candidates.every(candidate => pair.runs[candidate.name]?.measured));
  const summary = {
    schema: "vj.vjblog-rust-execution-causal-continuation-summary/v1",
    status: completePairs.length === pairCount ? "diagnostics-acquired" : "incomplete",
    target,
    workload: { source: "vjblog/api.vj", routes: ["/health", "/api/posts", "/api/metadata"],
      profile: "public-read", seedSha256, requests: measuredRequests, warmupRequests: measuredRequests,
      warmupSettleMs: 2000, concurrency, carriedForwardValidatedPair: 1,
      pairNumbers: [2, 3], pairsPlanned: pairCount, pairsComplete: completePairs.length },
    score: null,
    interpretation: "Diagnostic-only continuation. Pair 01 is validated and retained in R248; this file contains only pairs 02-03. Instrumented performance values are not compared with parity limits and do not change V3-05.",
    pairs,
  };
  await writeFile(join(output, "summary.json"), `${JSON.stringify(summary, null, 2)}\n`);
  console.log(JSON.stringify({ status: summary.status, pairsComplete: completePairs.length, score: null }, null, 2));
}

if (process.argv[1] && resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main().catch(async error => {
    const args = new Map();
    for (let index = 2; index + 1 < process.argv.length; index += 2) args.set(process.argv[index], process.argv[index + 1]);
    const output = args.get("--output");
    if (output) {
      await mkdir(resolve(output), { recursive: true });
      await writeFile(join(resolve(output), "fatal.json"), `${JSON.stringify({ message: String(error) }, null, 2)}\n`);
    }
    console.error(error.stack ?? error);
    process.exitCode = 1;
  });
}
