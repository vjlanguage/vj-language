#!/usr/bin/env node
import assert from "node:assert/strict";
import { spawn, execFile as execFileCallback, execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { lstat, mkdir, readFile, readdir, readlink, stat, writeFile } from "node:fs/promises";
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
const bootstrapSeed = 20261203;
const timeoutMs = 300_000;
const perRunEvidenceBudgetBytes = 64 * 1024 * 1024;
const acquisitionEvidenceBudgetBytes = 512 * 1024 * 1024;
const moduleEvidenceRoot = join(repository,
  "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257");
const execFile = promisify(execFileCallback);
const candidateDefinitions = [
  {
    name: "cpp-component",
    identityKey: "cpp-component-baseline",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/inputs/producers/cpp-component-baseline-vj",
    executionSolution: "component-runtime",
  },
  {
    name: "rust-interpreter",
    identityKey: "rust-interpreter-baseline",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/inputs/producers/rust-interpreter-baseline-vj",
    executionSolution: "specialized-interpreter",
  },
  {
    name: "rust-cranelift-baseline",
    identityKey: "rust-cranelift-baseline",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/inputs/producers/rust-cranelift-baseline-vj",
    executionSolution: "native-baseline",
  },
  {
    name: "rust-cranelift-candidate",
    identityKey: "rust-cranelift-candidate",
    binary: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/inputs/producers/rust-cranelift-candidate-vj",
    executionSolution: "native-baseline",
  },
];
const sourceRoots = [
  "build.zig", "build.zig.zon", "src", "include/vj", "engine/cpp", "engine/rust/src", "engine/vj",
  "engine/rust/build.rs", "engine/rust/Cargo.toml", "engine/rust/Cargo.lock", "vjblog/api.vj", "vjblog/vj.json",
  "vjblog/src", "vjblog/migrate.vj", "scripts/benchmarks/profile_vjblog_rust_native_value_collection_cadence_r257.mjs",
  "scripts/benchmarks/run_vjblog_api_promotion_lanes_vj_only_profile.mjs",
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
  assert.deepEqual([...values.keys()].sort(), ["--identities", "--observer", "--output", "--seed"]);
  return Object.fromEntries([...values].map(([key, value]) => [key.slice(2), resolve(value)]));
}

async function sha256(path) {
  return createHash("sha256").update(await readFile(path)).digest("hex");
}

async function directoryBytes(path) {
  let total = 0;
  for (const entry of await readdir(path, { withFileTypes: true })) {
    const child = join(path, entry.name);
    if (entry.isDirectory()) total += await directoryBytes(child);
    else if (entry.isFile()) total += (await stat(child)).size;
  }
  return total;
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
    ["cpp-component", "rust-interpreter", "rust-cranelift-baseline", "rust-cranelift-candidate"],
    ["rust-interpreter", "rust-cranelift-baseline", "rust-cranelift-candidate", "cpp-component"],
    ["rust-cranelift-baseline", "rust-cranelift-candidate", "cpp-component", "rust-interpreter"],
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

export function retentionDecision(metrics) {
  if (!metrics || Object.keys(metrics).length !== 5 ||
      Object.values(metrics).some(metric => !metric?.ci95 || metric.ci95.length !== 2 ||
        !metric.ci95.every(value => Number.isFinite(value) && value > 0) ||
        metric.ci95[0] > metric.ci95[1])) return "inconclusive";
  if (metrics.cpuPerResponse.median > 0.95 || metrics.cpuPerResponse.ci95[1] >= 1.0 ||
      metrics.throughput.median < 0.95 ||
      [metrics.startup, metrics.p95, metrics.peakRss].some(metric => metric.ci95[1] > 1.05)) return "reject";
  return "retain-for-formal-gate";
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
  invocation.evidenceBytes = await directoryBytes(moduleRoot);
  if (invocation.evidenceBytes > perRunEvidenceBudgetBytes) {
    return { invocation, failure: `run evidence exceeded ${perRunEvidenceBudgetBytes} bytes` };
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
  const { identities, seed, output, observer } = argumentsMap(process.argv);
  assert.equal(await sha256(seed), seedSha256, "The immutable VJBlog seed has the frozen identity");
  assert.ok(await sha256(observer), "The process resource observer must be readable");
  const bytesBeforeAcquisition = await directoryBytes(moduleEvidenceRoot);
  assert.ok(bytesBeforeAcquisition < acquisitionEvidenceBudgetBytes,
    "Pinned inputs and correctness evidence must fit inside the complete R257 evidence budget");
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
  const pinnedIdentities = JSON.parse(await readFile(identities, "utf8"));
  for (const definition of candidateDefinitions) {
    const binary = resolve(repository, definition.binary);
    const identity = await sha256(binary);
    assert.equal(identity, pinnedIdentities.producers?.[definition.identityKey]?.sha256,
      `${definition.name} producer identity changed`);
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
    schema: "vj.vjblog-rust-native-value-collection-cadence-r257-environment/v1",
    hostname: await commandOutput("hostname", []),
    uname: await commandOutput("uname", ["-a"]),
    architecture: process.arch,
    rustc: await commandOutput("rustc", ["--version"]),
    node: process.version,
    target,
    seedSha256: await sha256(inputPath),
    observer: { path: observer, sha256: observerSha256 },
    architecturePlan: {
      path: "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/architecture-plan.md",
      sha256: await sha256(join(repository,
        "docs/plan/evidence/runtime-backend-validation/vjblog-rust-native-value-collection-cadence-arm64-20261129-r257/architecture-plan.md")),
    },
    producerIdentityManifest: { path: identities, sha256: await sha256(identities) },
    storage: { bytesBeforeAcquisition, completeModuleBudgetBytes: acquisitionEvidenceBudgetBytes },
    candidates: candidates.map(({ name, binary, buildInfo: info, binarySha256: hash }) => ({
      name, binary, buildInfo: info, binarySha256: hash,
    })),
  };
  await writeFile(join(output, "environment.json"), `${JSON.stringify(environment, null, 2)}\n`);
  const preparedEvidenceBytes = await directoryBytes(moduleEvidenceRoot);
  assert.ok(preparedEvidenceBytes <= acquisitionEvidenceBudgetBytes,
    "Pinned inputs and acquisition metadata must fit before the first measured producer");

  const pairs = [];
  let failedPair = null;
  let evidenceBudgetExceeded = false;
  let projectedBudgetStop = false;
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
      const totalEvidenceBytes = await directoryBytes(moduleEvidenceRoot);
      if (totalEvidenceBytes > acquisitionEvidenceBudgetBytes) {
        runs[candidate.name].failure = `complete R257 evidence exceeded ${acquisitionEvidenceBudgetBytes} bytes`;
        evidenceBudgetExceeded = true;
        failedPair = pairNumber;
        break;
      }
      if (runs[candidate.name].invocation?.evidenceBytes > perRunEvidenceBudgetBytes) {
        evidenceBudgetExceeded = true;
        failedPair = pairNumber;
        break;
      }
    }
    const pair = { pair: pairNumber, order, runs };
    if (failedPair === null && pairNumber < pairCount) {
      const observedRunBytes = pairs
        .concat(pair)
        .flatMap(completed => Object.values(completed.runs)
          .map(run => run.invocation?.evidenceBytes)
          .filter(Number.isFinite));
      const averageRunBytes = observedRunBytes.reduce((sum, bytes) => sum + bytes, 0) /
        observedRunBytes.length;
      const remainingRuns = (pairCount - pairNumber) * candidateDefinitions.length;
      const moduleBytes = await directoryBytes(moduleEvidenceRoot);
      pair.storageProjection = {
        currentModuleBytes: moduleBytes,
        remainingRuns,
        meanObservedRunBytes: averageRunBytes,
        projectedCompleteModuleBytes: Math.ceil(moduleBytes + averageRunBytes * remainingRuns),
      };
      projectedBudgetStop = pair.storageProjection.projectedCompleteModuleBytes > acquisitionEvidenceBudgetBytes;
    }
    pairs.push(pair);
    await writeFile(join(output, `pair-${String(pairNumber).padStart(2, "0")}.json`), `${JSON.stringify(pair, null, 2)}\n`);
    if (failedPair !== null || evidenceBudgetExceeded || projectedBudgetStop) break;
  }

  const completePairs = pairs.filter(pair => candidates.every(candidate => pair.runs[candidate.name]?.measured));
  const contextMetricsVsCpp = completePairs.length === pairCount
    ? Object.fromEntries(["rust-interpreter", "rust-cranelift-baseline", "rust-cranelift-candidate"]
      .map(name => [name, pairedMetrics(completePairs, name)]))
    : null;
  const causalMetrics = completePairs.length === pairCount
    ? pairedMetrics(completePairs, "rust-cranelift-candidate", "rust-cranelift-baseline")
    : null;
  const summary = {
    schema: "vj.native-value-collection-cadence-screen/v1",
    status: completePairs.length === pairCount ? "acquired" : "incomplete",
    evidenceBudget: { perRunBytes: perRunEvidenceBudgetBytes,
      totalModuleEvidenceBytes: acquisitionEvidenceBudgetBytes,
      bytesBeforeAcquisition,
      retainedBytesBeforeSummary: await directoryBytes(moduleEvidenceRoot),
      exceeded: evidenceBudgetExceeded },
    storageProjectionStop: projectedBudgetStop,
    target,
    workload: { source: "vjblog/api.vj", routes: ["/health", "/api/posts", "/api/metadata"],
      profile: "public-read", seedSha256, requests: measuredRequests, warmupRequests: measuredRequests,
      warmupSettleMs: 2000, concurrency, pairsPlanned: pairCount, pairsComplete: completePairs.length },
    thresholds: {
      causalCpuPerResponseMedianMaximum: 0.95,
      causalCpuPerResponseUpper95ExclusiveMaximum: 1.0,
      causalThroughputMedianMinimum: 0.95,
      causalStartupP95PeakRssUpper95Maximum: 1.05,
    },
    statistics: { unit: "paired candidate/reference ratios", bootstrapResamples: bootstrapCount,
      seed: bootstrapSeed, interval: "percentile 95%, nearest-rank endpoints at 2.5% and 97.5%, bootstrap median" },
    metricDefinitions: {
      throughput: "65,536 fully validated responses divided by measured wall time",
      startup: "ordinary source process spawn to valid application readiness",
      p95: "client-observed end-to-end response p95 across the measured requests",
      cpuPerResponse: "server process CPU milliseconds divided by fully validated measured responses",
      peakRss: "server process peak resident-set bytes through the measured phase",
    },
    descriptiveMetricsVsCpp: contextMetricsVsCpp,
    causalComparison: { candidate: "rust-cranelift-candidate", control: "rust-cranelift-baseline",
      metrics: causalMetrics, decision: retentionDecision(causalMetrics) },
    pairs,
  };
  await writeFile(join(output, "summary.json"), `${JSON.stringify(summary, null, 2)}\n`);
  summary.evidenceBudget.retainedBytesAfterSummary = await directoryBytes(moduleEvidenceRoot);
  summary.evidenceBudget.exceeded ||= summary.evidenceBudget.retainedBytesAfterSummary > acquisitionEvidenceBudgetBytes;
  if (summary.evidenceBudget.exceeded) summary.status = "incomplete";
  await writeFile(join(output, "summary.json"), `${JSON.stringify(summary, null, 2)}\n`);
  console.log(JSON.stringify({ status: summary.status, causalComparison: summary.causalComparison }, null, 2));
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
