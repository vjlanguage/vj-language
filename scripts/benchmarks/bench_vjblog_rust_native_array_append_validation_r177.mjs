#!/usr/bin/env node
import assert from "node:assert/strict";
import { spawn, execFile as execFileCallback, execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { lstat, mkdir, readFile, readlink, readdir, stat, writeFile } from "node:fs/promises";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { promisify } from "node:util";
import { replayResponses } from "./run_vjblog_api_promotion_lanes_vj_only_current.mjs";

const repository = resolve(dirname(fileURLToPath(import.meta.url)), "../..");
const collector = join(repository, "scripts/benchmarks/run_vjblog_api_promotion_lanes_vj_only_current.mjs");
const target = "aarch64-apple-darwin";
const evidenceRoot = join(repository, "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-array-append-validation-arm64-20261128-r177");
const seedSha256 = "3783e98c923a23ece01e924418c956eaec1c580ed6eaa1883c4a0c9b4e1ac218";
const measuredRequests = 4096;
const concurrency = 16;
const pairCount = 5;
const bootstrapCount = 10_000;
const bootstrapSeed = 20261128;
const timeoutMs = 300_000;
const evidenceBudgetBytes = 512 * 1024 * 1024;
const evidenceMetadataReserveBytes = 8 * 1024 * 1024;
const maxCapturedLogBytes = 16 * 1024 * 1024;
const execFile = promisify(execFileCallback);
const candidateDefinitions = [
  {
    name: "rust-cranelift-r177-append-control",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-array-append-validation-arm64-20261128-r177/producer/control/vj",
    executionSolution: "native-baseline",
    sha256: "fe00a8042ba9fe0d40b38258961831713f3ef96e3252eaca3a4784ca8f48cbdf",
  },
  {
    name: "rust-cranelift-r177-append-candidate",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-array-append-validation-arm64-20261128-r177/producer/candidate/vj",
    executionSolution: "native-baseline",
    sha256: "a7a41fe10aab066c429135b0f8b171e4e08a3f6d246d9215ee659ffd329d17f3",
  },
];
const sourceRoots = [
  "build.zig", "build.zig.zon", "src", "include/vj", "engine/cpp", "engine/rust/src", "engine/vj",
  "engine/rust/build.rs", "engine/rust/Cargo.toml", "engine/rust/Cargo.lock", "vjblog/api.vj", "vjblog/vj.json",
  "vjblog/src", "vjblog/migrate.vj", "scripts/benchmarks/bench_vjblog_rust_cpp_parity.mjs",
  "scripts/benchmarks/bench_vjblog_rust_cpp_parity.test.mjs", "scripts/benchmarks/bench_vjblog_rust_cpp_cranelift_speed_r52.mjs",
  "scripts/benchmarks/bench_vjblog_rust_cpp_type_fact_tables_r54.mjs", "scripts/benchmarks/bench_vjblog_rust_cpp_borrowed_native_literals_r55.mjs", "scripts/benchmarks/bench_vjblog_rust_cpp_struct_field_validation_r56.mjs", "scripts/benchmarks/bench_vjblog_rust_native_value_gc_slot_mark_epochs_r168.mjs", "engine/rust/src/native_baseline.rs", "engine/rust/src/native_values.rs",
  "scripts/benchmarks/bench_vjblog_rust_native_array_append_validation_r177.mjs",
  "third_party/vendor/sqlx-sqlite",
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

export async function writeSourceManifest(output) {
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

async function directoryBytes(directory) {
  let total = 0;
  for (const entry of await readdir(directory, { withFileTypes: true })) {
    const path = join(directory, entry.name);
    if (entry.isDirectory()) total += await directoryBytes(path);
    else total += (await lstat(path)).size;
    if (total > evidenceBudgetBytes) return total;
  }
  return total;
}

async function producerSourceManifest(role) {
  const path = join(evidenceRoot, "producer", role, "source-manifest.json");
  const manifest = JSON.parse(await readFile(path, "utf8"));
  assert.equal(manifest.schema, "vj.runtime-backend-performance-source-manifest/v1");
  return manifest;
}

function validateManifestDigest(manifest, label) {
  const { manifestSha256, ...body } = manifest;
  assert.match(manifestSha256, /^[0-9a-f]{64}$/, `${label} manifest digest format`);
  assert.equal(createHash("sha256").update(JSON.stringify(body)).digest("hex"), manifestSha256,
    `${label} source manifest content identity`);
}

async function verifyProducerProvenance(candidates, currentManifest) {
  const [control, candidate] = await Promise.all([
    producerSourceManifest("control"),
    producerSourceManifest("candidate"),
  ]);
  validateManifestDigest(control, "Control producer");
  validateManifestDigest(candidate, "Candidate producer");
  validateManifestDigest(currentManifest, "Acquisition");
  assert.equal(control.gitHead, candidate.gitHead, "Control and candidate must share the same Git revision");
  assert.deepEqual(control.sourceRoots, candidate.sourceRoots, "Control and candidate source scopes must match");
  assert.deepEqual(control.dirtyPaths, candidate.dirtyPaths, "Control and candidate dirty source identities must match");
  assert.equal(candidate.gitHead, currentManifest.gitHead, "Acquisition and candidate must share the same Git revision");
  assert.deepEqual(candidate.sourceRoots, currentManifest.sourceRoots,
    "Acquisition and candidate source scopes must match");
  assert.deepEqual(candidate.dirtyPaths, currentManifest.dirtyPaths,
    "Acquisition and candidate dirty source identities must match");
  const controlFiles = new Map(control.files.map(file => [file.path, file.sha256]));
  const candidateFiles = new Map(candidate.files.map(file => [file.path, file.sha256]));
  assert.deepEqual([...controlFiles.keys()].sort(), [...candidateFiles.keys()].sort(),
    "Control and candidate source manifests must contain the same files");
  const changedPaths = [...controlFiles.keys()].filter(path => controlFiles.get(path) !== candidateFiles.get(path)).sort();
  assert.deepEqual(changedPaths, ["engine/rust/src/native_baseline.rs"],
    "The only source change may be the native array append owner");
  const acquisitionHarness = "scripts/benchmarks/bench_vjblog_rust_native_array_append_validation_r177.mjs";
  const currentFiles = new Map(currentManifest.files.map(file => [file.path, file.sha256]));
  assert.deepEqual([...candidateFiles.keys()].sort(), [...currentFiles.keys()].sort(),
    "Acquisition and candidate source manifests must cover the same paths");
  const currentChangedPaths = [...candidateFiles.keys()]
    .filter(path => path !== acquisitionHarness && candidateFiles.get(path) !== currentFiles.get(path))
    .sort();
  assert.deepEqual(currentChangedPaths, [],
    "Acquisition runtime and workload inputs must match the candidate producer; only this runner may evolve after build");
  assert.ok(currentFiles.has(acquisitionHarness), "The acquired benchmark runner must be in its source manifest");
  const provenance = {};
  for (const item of candidates) {
    const recordPath = join(evidenceRoot, "producer", item.role, "producer.json");
    const record = JSON.parse(await readFile(recordPath, "utf8"));
    assert.equal(record.schema, "vj.runtime-backend-producer/v1");
    assert.equal(record.role, item.role);
    assert.equal(record.target, target);
    assert.equal(record.sourceManifestSha256, item.role === "control"
      ? control.manifestSha256
      : candidate.manifestSha256);
    assert.equal(record.binarySha256, item.sha256);
    assert.equal(await sha256(item.binary), item.sha256, `${item.name} binary identity`);
    provenance[item.role] = record;
  }
  return { control, candidate, changedPaths, provenance };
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
    ["rust-cranelift-r177-append-control", "rust-cranelift-r177-append-candidate"],
    ["rust-cranelift-r177-append-candidate", "rust-cranelift-r177-append-control"],
    ["rust-cranelift-r177-append-control", "rust-cranelift-r177-append-candidate"],
    ["rust-cranelift-r177-append-candidate", "rust-cranelift-r177-append-control"],
    ["rust-cranelift-r177-append-control", "rust-cranelift-r177-append-candidate"],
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

async function runCollector({ candidate, pairNumber, observer, output, sharedInput, observerSha256,
  evidenceBytesBeforeRun }) {
  const label = `pair-${String(pairNumber).padStart(2, "0")}/${candidate.name}`;
  const moduleRoot = join(output, "runs", label);
  const runRoot = join(moduleRoot, "work");
  const artifactRoot = join(moduleRoot, "artifacts");
  const cacheRoot = join(moduleRoot, "cache");
  const homeRoot = join(moduleRoot, "home");
  const tempRoot = join(moduleRoot, "tmp");
  const fixturePath = join(moduleRoot, "fixture.json");
  const reportPath = join(moduleRoot, "report.json");
  const stdoutPath = join(moduleRoot, "collector.stdout.log");
  const stderrPath = join(moduleRoot, "collector.stderr.log");
  await mkdir(runRoot, { recursive: true });
  await mkdir(artifactRoot, { recursive: true });
  await mkdir(cacheRoot, { recursive: true });
  await mkdir(homeRoot, { recursive: true });
  await mkdir(tempRoot, { recursive: true });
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
    HOME: homeRoot,
    TMPDIR: tempRoot,
    TMP: tempRoot,
    TEMP: tempRoot,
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
    let evidenceBudgetExceeded = false;
    let logCaptureLimitExceeded = false;
    let evidenceMonitorFailure = null;
    let forceTimer;
    let budgetCheckInFlight = false;
    const budgetMonitor = setInterval(async () => {
      if (budgetCheckInFlight || evidenceBudgetExceeded || evidenceMonitorFailure) return;
      budgetCheckInFlight = true;
      try {
        const runBytes = await directoryBytes(moduleRoot);
        const capturedLogBytes = Buffer.byteLength(stdout) + Buffer.byteLength(stderr);
        if (evidenceBytesBeforeRun + runBytes + capturedLogBytes
          > evidenceBudgetBytes - evidenceMetadataReserveBytes) {
          evidenceBudgetExceeded = true;
          try { process.kill(-child.pid, "SIGTERM"); } catch {}
          forceTimer = setTimeout(() => {
            try { process.kill(-child.pid, "SIGKILL"); } catch {}
          }, 1000);
        }
      } catch (error) {
        evidenceMonitorFailure = String(error);
        try { process.kill(-child.pid, "SIGTERM"); } catch {}
        forceTimer = setTimeout(() => {
          try { process.kill(-child.pid, "SIGKILL"); } catch {}
        }, 1000);
      } finally {
        budgetCheckInFlight = false;
      }
    }, 250);
    const timer = setTimeout(() => {
      timedOut = true;
      try { process.kill(-child.pid, "SIGTERM"); } catch {}
      forceTimer = setTimeout(() => {
        try { process.kill(-child.pid, "SIGKILL"); } catch {}
      }, 5000);
    }, timeoutMs);
    const stopForLimit = () => {
      try { process.kill(-child.pid, "SIGTERM"); } catch {}
      forceTimer = setTimeout(() => {
        try { process.kill(-child.pid, "SIGKILL"); } catch {}
      }, 1000);
    };
    const collectLog = (stream, value) => {
      stream.value += value;
      if (Buffer.byteLength(stdoutLog.value) + Buffer.byteLength(stderrLog.value) > maxCapturedLogBytes
        && !logCaptureLimitExceeded) {
        logCaptureLimitExceeded = true;
        stopForLimit();
      }
    };
    const stdoutLog = { value: "" };
    const stderrLog = { value: "" };
    child.stdout.setEncoding("utf8").on("data", value => collectLog(stdoutLog, value));
    child.stderr.setEncoding("utf8").on("data", value => collectLog(stderrLog, value));
    child.once("error", rejectPromise);
    child.once("close", async (code, signal) => {
      clearTimeout(timer);
      clearInterval(budgetMonitor);
      clearTimeout(forceTimer);
      try {
        stdout = stdoutLog.value;
        stderr = stderrLog.value;
        const retainedBeforeLogs = await directoryBytes(evidenceRoot);
        const logBudget = Math.max(0, evidenceBudgetBytes - evidenceMetadataReserveBytes - retainedBeforeLogs);
        const stdoutBytes = Buffer.from(stdout);
        const stderrBytes = Buffer.from(stderr);
        const clippedStdout = stdoutBytes.subarray(0, Math.min(stdoutBytes.length, logBudget));
        const clippedStderr = stderrBytes.subarray(0, Math.max(0, logBudget - clippedStdout.length));
        if (clippedStdout.length !== stdoutBytes.length || clippedStderr.length !== stderrBytes.length) {
          evidenceBudgetExceeded = true;
        }
        await writeFile(stdoutPath, clippedStdout);
        await writeFile(stderrPath, clippedStderr);
        resolvePromise({ code, signal, stdout, stderr, timedOut, evidenceBudgetExceeded,
          evidenceMonitorFailure, logCaptureLimitExceeded });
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
      homeRoot,
      tempRoot,
      runRoot,
      artifactRoot,
      fixturePath,
      processResourceObserver: observer,
    },
    exitCode: result.code,
    signal: result.signal,
    timedOut: result.timedOut,
    evidenceBudgetExceeded: result.evidenceBudgetExceeded,
    logCaptureLimitExceeded: result.logCaptureLimitExceeded,
    evidenceMonitorFailure: result.evidenceMonitorFailure,
    reportPath,
    stdoutPath,
    stderrPath,
  };
  if (result.timedOut) return { invocation, failure: `collector exceeded ${timeoutMs} ms timeout` };
  if (result.evidenceBudgetExceeded) return { invocation, failure: `evidence exceeded ${evidenceBudgetBytes} bytes during acquisition` };
  if (result.logCaptureLimitExceeded) return { invocation, failure: `collector logs exceeded ${maxCapturedLogBytes} bytes` };
  if (result.evidenceMonitorFailure) return { invocation, failure: `evidence monitor failed: ${result.evidenceMonitorFailure}` };
  if (result.code !== 0) {
    const diagnostic = result.stderr.slice(0, 4096);
    return { invocation, failure: diagnostic || `collector exit ${result.code}` };
  }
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

function pairedMetrics(pairs, candidateName) {
  const referenceName = "rust-cranelift-r177-append-control";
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

function causalDecision(metrics) {
  const median = Object.fromEntries(Object.entries(metrics)
    .map(([name, value]) => [name, value.median]));
  const cpuImprovement = median.cpuPerResponse <= 0.95 && metrics.cpuPerResponse.ci95[1] < 1;
  const noMaterialRegression = metrics.throughput.ci95[0] >= 0.95 &&
    [metrics.startup, metrics.p95, metrics.peakRss].every(metric => metric.ci95[1] <= 1.05);
  return {
    decision: cpuImprovement && noMaterialRegression
      ? "cpu-improvement"
      : median.cpuPerResponse < 1 && noMaterialRegression
        ? "suggestive-cpu-improvement"
        : "no-demonstrated-cpu-improvement",
    thresholds: {
      cpuPerResponseMedianAtMost: 0.95,
      cpuPerResponseCi95UpperBelow: 1,
      throughputCi95LowerAtLeast: 0.95,
      startupP95AndPeakRssCi95UpperAtMost: 1.05,
    },
    noMaterialRegression,
  };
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
  const currentSourceManifest = JSON.parse(await readFile(join(output, "source-manifest.json"), "utf8"));

  const candidates = [];
  for (const definition of candidateDefinitions) {
    const binary = resolve(repository, definition.binary);
    const identity = await sha256(binary);
    assert.equal(identity, definition.sha256, `${definition.name} producer identity changed`);
    const info = buildInfo(binary);
    assert.equal(info.executionSolution, definition.executionSolution, `${definition.name} execution owner`);
    const role = definition.name.endsWith("-control") ? "control" : "candidate";
    candidates.push({ ...definition, role, binary, buildInfo: info, binarySha256: identity });
  }
  const sourceProvenance = await verifyProducerProvenance(candidates, currentSourceManifest);
  const observerSha256 = await sha256(observer);
  const environment = {
    schema: "vj.vjblog-rust-cranelift-causal-environment/v1",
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
  await writeFile(join(output, "producer-provenance.json"), `${JSON.stringify({
    schema: "vj.runtime-backend-producer-provenance/v1",
    changedSourcePaths: sourceProvenance.changedPaths,
    controlSourceManifestSha256: sourceProvenance.control.manifestSha256,
    candidateSourceManifestSha256: sourceProvenance.candidate.manifestSha256,
    producers: sourceProvenance.provenance,
  }, null, 2)}\n`);

  const pairs = [];
  let failedPair = null;
  for (let index = 0; index < pairCount; index++) {
    const pairNumber = index + 1;
    const order = orderForPair(index);
    const runs = {};
    for (const candidate of orderCandidateRows(candidates, order)) {
      const bytesBeforeRun = await directoryBytes(evidenceRoot);
      if (bytesBeforeRun >= 448 * 1024 * 1024) {
        throw new Error(`R177 evidence reached the pre-run stop threshold (${bytesBeforeRun} bytes)`);
      }
      try {
        runs[candidate.name] = await runCollector({ candidate, pairNumber, observer, output, sharedInput,
          observerSha256, evidenceBytesBeforeRun: bytesBeforeRun });
      } catch (error) {
        runs[candidate.name] = { failure: String(error) };
      }
      const retainedBytes = await directoryBytes(evidenceRoot);
      if (retainedBytes > evidenceBudgetBytes) {
        runs[candidate.name].failure ??= `R177 retained evidence exceeded its ${evidenceBudgetBytes}-byte budget`;
      }
      if (runs[candidate.name].failure) {
        failedPair = pairNumber;
        break;
      }
    }
    const pair = { pair: pairNumber, order, runs };
    pairs.push(pair);
    await writeFile(join(output, `pair-${String(pairNumber).padStart(2, "0")}.json`), `${JSON.stringify(pair, null, 2)}\n`);
    assert.ok(await directoryBytes(evidenceRoot) <= evidenceBudgetBytes,
      `R177 evidence plus pair metadata exceeded its ${evidenceBudgetBytes}-byte budget`);
    if (failedPair !== null) break;
  }

  const completePairs = pairs.filter(pair => candidates.every(candidate => pair.runs[candidate.name]?.measured));
  const metrics = completePairs.length === pairCount
    ? pairedMetrics(completePairs, "rust-cranelift-r177-append-candidate")
    : null;
  const effect = metrics ? causalDecision(metrics) : null;
  const summary = {
    schema: "vj.vjblog-rust-cranelift-causal-summary/v1",
    status: completePairs.length === pairCount ? "acquired" : "incomplete",
    target,
    workload: { source: "vjblog/api.vj", routes: ["/health", "/api/posts", "/api/metadata"],
      profile: "public-read", seedSha256, requests: measuredRequests, warmupRequests: measuredRequests,
      warmupSettleMs: 2000, concurrency, pairsPlanned: pairCount, pairsComplete: completePairs.length },
    statistics: { unit: "paired R177 candidate/control ratios", bootstrapResamples: bootstrapCount,
      seed: bootstrapSeed, interval: "percentile 95%, nearest-rank endpoints at 2.5% and 97.5%, bootstrap median" },
    metricDefinitions: {
      throughput: "4096 fully validated responses divided by measured wall time",
      startup: "ordinary source process spawn to valid application readiness",
      p95: "client-observed end-to-end response p95 across the measured requests",
      cpuPerResponse: "server process CPU milliseconds divided by fully validated measured responses",
      peakRss: "server process peak resident-set bytes through the measured phase",
    },
    effect,
    metrics,
    pairs,
  };
  await writeFile(join(output, "summary.json"), `${JSON.stringify(summary, null, 2)}\n`);
  assert.ok(await directoryBytes(evidenceRoot) <= evidenceBudgetBytes,
    `R177 final evidence exceeded its ${evidenceBudgetBytes}-byte budget`);
  console.log(JSON.stringify({ status: summary.status, effect, metrics }, null, 2));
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
