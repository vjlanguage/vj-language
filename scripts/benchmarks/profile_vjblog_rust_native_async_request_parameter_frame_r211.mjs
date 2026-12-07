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
const collector = join(repository, "scripts/benchmarks/run_vjblog_api_promotion_lanes_vj_only_profile.mjs");
const target = "aarch64-apple-darwin";
const seedSha256 = "3783e98c923a23ece01e924418c956eaec1c580ed6eaa1883c4a0c9b4e1ac218";
const measuredRequests = 65_536;
const concurrency = 16;
const pairCount = 3;
const bootstrapCount = 10_000;
const bootstrapSeed = 20261202;
const timeoutMs = 300_000;
const execFile = promisify(execFileCallback);
const candidateDefinitions = [
  {
    name: "cpp-component",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-batched-record-fields-arm64-20261129-r196/inputs/cpp-component-r186",
    executionSolution: "component-runtime",
    sha256: "b93f98c5fa7615a7f23d11b4ce3e94e86f2b41905358e21c66a4a4942e8aa2c2",
  },
  {
    name: "rust-interpreter",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-batched-record-fields-arm64-20261129-r196/inputs/rust-interpreter-r191",
    executionSolution: "specialized-interpreter",
    sha256: "4dca504027215ead1049eb4941406640aa38ec3e9f200dc10f26ae1e4bcdb0b7",
  },
  {
    name: "rust-cranelift-r207-control",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-optional-tag-centralized-arm64-20261129-r207/inputs/rust-cranelift-r207-candidate",
    executionSolution: "native-baseline",
    sha256: "f52e97eeadb65f888108a709eacda04ea29fe5ceb09ea67c611de3627cb66eaa",
  },
  {
    name: "rust-cranelift-r211-candidate",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-async-request-parameter-frame-arm64-20261129-r211/inputs/rust-cranelift-r211-candidate",
    executionSolution: "native-baseline",
    sha256: "92bd110fea450ad28a6ab269b28b0a9dd262f2bfc800d30b07eb469fdc3d373d",
  },
];
const sourceRoots = [
  "build.zig", "build.zig.zon", "src", "include/vj", "engine/cpp", "engine/rust/src", "engine/vj",
  "engine/rust/build.rs", "engine/rust/Cargo.toml", "engine/rust/Cargo.lock", "vjblog/api.vj", "vjblog/vj.json",
  "vjblog/src", "vjblog/migrate.vj", "scripts/benchmarks/bench_vjblog_rust_cpp_parity.mjs",
  "scripts/benchmarks/bench_vjblog_rust_cpp_parity.test.mjs", "scripts/benchmarks/bench_vjblog_rust_cpp_parity_r23.mjs",
  "scripts/benchmarks/profile_vjblog_rust_cpp_speed_hotpath_r53.mjs",
  "scripts/benchmarks/profile_vjblog_rust_cpp_hotpath_r61.mjs",
  "scripts/benchmarks/bench_vjblog_rust_cpp_stable_authorizer_r46.mjs",
  "scripts/benchmarks/bench_vjblog_rust_cpp_cached_sqlite_statement_r44.mjs",
  "scripts/benchmarks/summarize_vjblog_rust_cpp_cached_sqlite_statement_r44.mjs",
  "scripts/benchmarks/profile_vjblog_rust_cpp_batched_record_fields_r196.mjs",
  "scripts/benchmarks/profile_vjblog_rust_native_typed_request_frame_r210.mjs",
  "scripts/benchmarks/profile_vjblog_rust_native_async_request_parameter_frame_r211.mjs",
  "scripts/benchmarks/run_vjblog_api_promotion_lanes_vj_only_profile.mjs",
  "scripts/benchmarks/run_vjblog_api_promotion_lanes_vj_only_current.mjs",
  "scripts/benchmarks/vjblog_response_contract.mjs", "scripts/benchmarks/sqlite_profile_contract.mjs",
  "scripts/benchmarks/process_metrics.mjs", "scripts/benchmarks/process_metrics_darwin.cpp",
  "third_party/vendor/sqlx-sqlite",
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
    ["cpp-component", "rust-interpreter", "rust-cranelift-r207-control", "rust-cranelift-r211-candidate"],
    ["rust-cranelift-r211-candidate", "rust-cranelift-r207-control", "rust-interpreter", "cpp-component"],
    ["rust-interpreter", "cpp-component", "rust-cranelift-r211-candidate", "rust-cranelift-r207-control"],
  ];
  return orders[index % orders.length];
}

function lcg(seed) {
  let state = seed >>> 0;
  return () => {
    state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
    return state / 0x1_0000_0000;
  };
}

function nearestRank(values, proportion) {
  const sorted = [...values].sort((left, right) => left - right);
  return sorted[Math.max(0, Math.ceil(proportion * sorted.length) - 1)];
}

export function bootstrapInterval(values) {
  assert.equal(values.length, pairCount, "All planned paired observations are required");
  assert.ok(values.every(value => Number.isFinite(value) && value > 0), "All ratios must be finite and positive");
  const random = lcg(bootstrapSeed);
  const estimates = [];
  for (let iteration = 0; iteration < bootstrapCount; iteration++) {
    const sample = Array.from({ length: values.length }, () => values[Math.floor(random() * values.length)]);
    estimates.push(nearestRank(sample, 0.50));
  }
  return {
    median: nearestRank(values, 0.50),
    ci95: [nearestRank(estimates, 0.025), nearestRank(estimates, 0.975)],
    pairedRatios: values,
  };
}

export function parityDecision(metrics) {
  const expected = ["throughput", "startup", "p95", "cpuPerResponse", "peakRss"];
  if (!metrics || Object.keys(metrics).length !== expected.length ||
      expected.some(name => !metrics[name]?.ci95 || metrics[name].ci95.length !== 2 ||
        !metrics[name].ci95.every(value => Number.isFinite(value) && value > 0) ||
        metrics[name].ci95[0] > metrics[name].ci95[1])) return "inconclusive";
  const throughput = metrics.throughput;
  if (throughput.ci95[1] < 1 || [metrics.startup, metrics.p95, metrics.cpuPerResponse, metrics.peakRss]
    .some(metric => metric.ci95[0] > 1)) return "below-cpp";
  if (throughput.ci95[0] >= 1 && [metrics.startup, metrics.p95, metrics.cpuPerResponse, metrics.peakRss]
    .every(metric => metric.ci95[1] <= 1)) return "at-least-cpp";
  return "inconclusive";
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
  await mkdir(runRoot, { recursive: true });
  await mkdir(artifactRoot, { recursive: true });
  await mkdir(cacheRoot, { recursive: true });
  await mkdir(join(moduleRoot, "samples"), { recursive: true });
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
    VJ_RUNTIME_SAMPLE_DIR: join(moduleRoot, "samples"),
    VJ_RUNTIME_SAMPLE_SECONDS: "5",
    VJ_RUNTIME_SAMPLE_LABEL: candidate.name,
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
  return { invocation, measured, collectorReport: reportPath, responseReplay: replay };
}

function pairedMetrics(pairs, candidateName, referenceName = "cpp-component") {
  const fields = [
    ["throughput", "throughputRequestsPerSecond"],
    ["startup", "startupMs"],
    ["p95", "p95Ms"],
    ["cpuPerResponse", "cpuMsPerResponse"],
    ["peakRss", "peakRssBytes"],
  ];
  return Object.fromEntries(fields.map(([name, field]) => [name,
    bootstrapInterval(pairs.map(pair => {
      const candidateValue = pair.runs[candidateName].measured[field];
      const referenceValue = pair.runs[referenceName].measured[field];
      return candidateValue / referenceValue;
    }))]));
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
  await writeSourceManifest(output);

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
    schema: "vj.vjblog-rust-cpp-parity-environment/v1",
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

  const pairs = [];
  let failedPair = null;
  for (let index = 0; index < pairCount; index++) {
    const pairNumber = index + 1;
    const order = orderForPair(index);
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
  const metrics = completePairs.length === pairCount
    ? Object.fromEntries(["rust-interpreter", "rust-cranelift-r207-control", "rust-cranelift-r211-candidate"]
      .map(name => [name, pairedMetrics(completePairs, name)]))
    : null;
  const decisions = metrics
    ? Object.fromEntries(Object.entries(metrics).map(([name, value]) => [name, parityDecision(value)]))
    : null;
  const causalMetrics = completePairs.length === pairCount
    ? pairedMetrics(completePairs, "rust-cranelift-r211-candidate", "rust-cranelift-r207-control")
    : null;
  const cpuScreen = causalMetrics?.cpuPerResponse;
  const screenPassed = Boolean(completePairs.length === pairCount && metrics &&
    Object.values(metrics).every(value => parityDecision(value) !== "inconclusive") &&
    cpuScreen.median <= 0.95 && cpuScreen.ci95[1] < 1.0 &&
    causalMetrics.throughput.median >= 0.95 &&
    [causalMetrics.startup, causalMetrics.p95, causalMetrics.peakRss]
      .every(metric => metric.ci95[1] <= 1.05));
  const summary = {
    schema: "vj.vjblog-rust-cpp-parity-summary/v1",
    status: completePairs.length === pairCount ? "acquired" : "incomplete",
    target,
    workload: { source: "vjblog/api.vj", routes: ["/health", "/api/posts", "/api/metadata"],
      profile: "public-read", seedSha256, requests: measuredRequests, warmupRequests: measuredRequests,
      warmupSettleMs: 2000, concurrency, pairsPlanned: pairCount, pairsComplete: completePairs.length },
    thresholds: {
      throughputRatioLower95: 1.0,
      startupRatioUpper95: 1.0,
      p95RatioUpper95: 1.0,
      cpuMsPerResponseRatioUpper95: 1.0,
      peakRssRatioUpper95: 1.0,
    },
    statistics: { unit: "paired candidate/C++ ratios", bootstrapResamples: bootstrapCount,
      seed: bootstrapSeed, interval: "percentile 95%, nearest-rank endpoints at 2.5% and 97.5%, bootstrap median" },
    metricDefinitions: {
      throughput: "65,536 fully validated responses divided by measured wall time",
      startup: "ordinary source process spawn to valid application readiness",
      p95: "client-observed end-to-end response p95 across the measured requests",
      cpuPerResponse: "server process CPU milliseconds divided by fully validated measured responses",
      peakRss: "server process peak resident-set bytes through the measured phase",
    },
    decisions,
    metrics,
    causalComparison: { candidate: "rust-cranelift-r211-candidate", control: "rust-cranelift-r207-control",
      metrics: causalMetrics },
    diagnosticScreen: {
      status: completePairs.length === pairCount ? (screenPassed ? "passed" : "failed") : "incomplete",
      rule: "3 complete paired sets; CPU/response median <= 0.95 and 95% upper < 1.00; throughput median >= 0.95; startup, p95, and peak-RSS 95% upper <= 1.05; all producer correctness and cleanup checks pass",
    },
    pairs,
  };
  await writeFile(join(output, "summary.json"), `${JSON.stringify(summary, null, 2)}\n`);
  console.log(JSON.stringify({ status: summary.status, decisions, metrics }, null, 2));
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
