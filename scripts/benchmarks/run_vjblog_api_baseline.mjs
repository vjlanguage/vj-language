import { sqliteProfileRequest, sqliteProfileArguments, qualifySqliteProfile, prepareSqliteFixture } from "./sqlite_profile_contract.mjs";
import { execFileSync, spawn } from "node:child_process";
import { ClientLoadDiagnostics } from "./client_load_diagnostics.mjs";
import { accessSync, constants as fsConstants, mkdirSync, readFileSync, statSync } from "node:fs";
import { createHash } from "node:crypto";
import { access, mkdir, mkdtemp, readFile, rm, writeFile } from "node:fs/promises";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import http from "node:http";
import { DatabaseSync } from "node:sqlite";
import { prepareProcessResourceObserver, readProcessCpuTimeMs, readProcessResourceSnapshot, summarizeProcessCpu, validateProcessResourceSequence } from "./process_metrics.mjs";
import { qualifyHealthReadiness, seedResponseFixture, validateFixtureHeaders, validateFixtureResponse, validateFixtureStatus } from "./vjblog_response_contract.mjs";
import { mutationCredentials, mutationDataset, mutationRequest, postMutationRequest, resetMutationFixture, resetPostMutationFixture, validateMutationBody, validateMutationPersistence, validateMutationPublicRead, validateMutationResponse, validatePostMutationBody, validatePostMutationPersistence } from "./vjblog_mutation_contract.mjs";
import { adminReadCredentials, adminReadPaths, resetAdminReadFixture, validateAdminReadResponse } from "./vjblog_admin_read_contract.mjs";
import { summarizePairedRatio, summarizeSamples } from "./benchmark_statistics.mjs";
import {
  classifyRatioGate,
  groupPairsByVjExecutionPath,
  qualifyBenchmarkPairs,
  vjBenchmarkExecutionContract,
} from "./benchmark_qualification.mjs";

const scriptDir = dirname(fileURLToPath(import.meta.url));
const repoRoot = resolve(process.env.VJ_BENCHMARK_REPO_ROOT ?? resolve(scriptDir, "../.."));
const processObserver = process.env.BENCHMARK_PROCESS_METRICS_OBSERVER
  ? resolve(process.env.BENCHMARK_PROCESS_METRICS_OBSERVER) : null;
if (processObserver && process.platform !== "darwin") {
  throw new Error("Darwin process resource observer requires macOS");
}
const processObserverSha256 = processObserver
  ? createHash("sha256").update(readFileSync(processObserver)).digest("hex") : null;
const processObserverAdmission = processObserver
  ? prepareProcessResourceObserver(processObserver) : null;
// Keep benchmark child processes independent of the caller's shell PATH.
// VJ startup and Node-control measurements must not fail because a nested
// resolver cannot find basic tools such as bash, dirname, uname, or env.
const benchmarkToolPath = [
  "/opt/homebrew/bin",
  "/usr/local/bin",
  "/usr/bin",
  "/bin",
  "/usr/sbin",
  "/sbin",
  process.env.PATH ?? "",
].filter(Boolean).join(":");
const app = resolve(process.env.BENCHMARK_APP_PATH ?? resolve(repoRoot, "vjblog/api.vj"));
const migrateApp = resolve(repoRoot, "vjblog/migrate.vj");
// Schema setup must use the current product source by default. A previously
// emitted migrate binary can be produced by another compiler identity and
// then fail with an incompatible-producer error before the benchmark starts.
// Native migration remains an explicit override through
// BENCHMARK_SCHEMA_MIGRATOR.
const defaultSchemaMigrator = resolve(repoRoot, "vjblog/migrate.vj");
const schemaMigrator = resolve(repoRoot, process.env.BENCHMARK_SCHEMA_MIGRATOR ?? defaultSchemaMigrator);
const nodeEquivalentApp = resolve(repoRoot, "benchmarks/http/nodeVjblogExpressEquivalentServer.mjs");
const outputPath = resolve(process.env.BENCHMARK_OUTPUT ?? "/tmp/vjblog-api-baseline.json");
const rounds = Number(process.env.BENCHMARK_ROUNDS ?? 10);
const bootstrapSamples = Number(process.env.BENCHMARK_BOOTSTRAP_SAMPLES ?? 10_000);
const statisticsSeed = Number(process.env.BENCHMARK_STATISTICS_SEED ?? 20260927);
const requests = Number(process.env.BENCHMARK_REQUESTS ?? 30);
const concurrencies = String(
  process.env.BENCHMARK_CONCURRENCIES ?? process.env.BENCHMARK_CONCURRENCY ?? "1,4,16,64",
)
  .split(",")
  .map(value => Number(value.trim()))
  .filter(value => Number.isInteger(value) && value > 0);
const timeoutMs = Number(process.env.BENCHMARK_STARTUP_TIMEOUT_MS ?? 120_000);
// Startup trace writes many per-phase events and changes the measured process.
// Keep ordinary timing runs uninstrumented; request the trace explicitly for
// a separate artifact-selection/phase diagnostic.
const captureStartupTrace = process.env.BENCHMARK_STARTUP_TRACE === "1";
const captureClientDiagnostics = process.env.BENCHMARK_CLIENT_DIAGNOSTICS === "1";
const applicationObserverLibrary = process.env.BENCHMARK_APPLICATION_OBSERVER_LIBRARY;
const applicationObserverPrefix = process.env.BENCHMARK_APPLICATION_OBSERVER_PREFIX;
if (Boolean(applicationObserverLibrary) !== Boolean(applicationObserverPrefix) ||
    (applicationObserverLibrary && (!captureClientDiagnostics ||
     process.env.DYLD_INSERT_LIBRARIES || process.env.VJ_CPP_SQLITE_SYSCALL_PREFIX))) {
  throw new Error("Application observer requires both selectors, diagnostic mode and no inherited injection");
}
if ((process.env.BENCHMARK_CLIENT_REQUEST_SPANS === "1" ||
     process.env.VJ_CPP_DATABASE_TASK_TIMELINE_FILE ||
     process.env.VJ_CPP_COMPILATION_TIMELINE_FILE ||
     process.env.VJ_CPP_NATIVE_COMPILATION_PROFILE_FILE ||
     process.env.VJ_CPP_CONTINUATION_COMPILE_TIMELINE_FILE) && !captureClientDiagnostics) {
  throw new Error("Server/request timelines require client diagnostics and cannot score performance");
}
const readinessPollMs = Number(process.env.BENCHMARK_READINESS_POLL_MS ?? 5);
const shutdownSignal = process.env.BENCHMARK_SHUTDOWN_SIGNAL ?? "SIGTERM";
const shutdownWaitMs = Number(process.env.BENCHMARK_SHUTDOWN_WAIT_MS ?? 2_000);
const prewarmWaitTimeoutMs = Number(process.env.BENCHMARK_PREWARM_WAIT_TIMEOUT_MS ?? 60_000);
const requireGracefulShutdown = process.env.BENCHMARK_REQUIRE_GRACEFUL_SHUTDOWN === "1";
const inlineAb = process.env.BENCHMARK_INLINE_AB === "1";
const functionBridgeAb = process.env.BENCHMARK_FUNCTION_BRIDGE_AB === "1";
const nativeForwardingAb = process.env.BENCHMARK_NATIVE_FORWARDING_AB === "1";
const wideCallsAb = process.env.BENCHMARK_WIDE_CALLS_AB === "1";
const closuresAb = process.env.BENCHMARK_CLOSURES_AB === "1";
const arrayFastPathAb = process.env.BENCHMARK_ARRAY_FAST_PATH_AB === "1";
const midTierAb = process.env.BENCHMARK_MID_TIER_AB === "1";
const nodeDatabaseAb = process.env.BENCHMARK_NODE_DB_AB === "1";
const benchmarkLane = process.env.BENCHMARK_VJBLOG_LANE ?? "default";
const sqliteProfile = sqliteProfileRequest(process.env.BENCHMARK_SQLITE_PROFILE);
sqliteProfileArguments(sqliteProfile, benchmarkLane, app);
const expectedVjSqliteConnections = process.env.BENCHMARK_EXPECTED_VJ_SQLITE_CONNECTIONS === undefined
  ? null : Number(process.env.BENCHMARK_EXPECTED_VJ_SQLITE_CONNECTIONS);
if (expectedVjSqliteConnections !== null && (sqliteProfile === null ||
    !Number.isSafeInteger(expectedVjSqliteConnections) || expectedVjSqliteConnections < 1)) {
  throw new Error("Expected VJ SQLite connection count requires an explicit profile and a positive integer");
}
const compareNode = process.env.BENCHMARK_COMPARE_NODE === "1";
const nodeDatabaseMode = process.env.BENCHMARK_NODE_DB_MODE ?? "sync";
if (!["sync", "workers"].includes(nodeDatabaseMode)) {
  throw new Error("BENCHMARK_NODE_DB_MODE must be sync or workers");
}
// The normal source lane is deliberately cache-cold.  Keep that control, but
// expose an explicit source-cache lane so direct `vj run app.vj` behavior can
// be measured without silently selecting an adjacent linked image.
const sourceCacheEnabled = process.env.BENCHMARK_SOURCE_CACHE === "1";
const sourceLazyBytecodeOverride = process.env.BENCHMARK_SOURCE_LAZY_BYTECODE;
if (sourceLazyBytecodeOverride !== undefined &&
    sourceLazyBytecodeOverride !== "0" && sourceLazyBytecodeOverride !== "1") {
  throw new Error("BENCHMARK_SOURCE_LAZY_BYTECODE must be 0 or 1 when specified");
}
const workloadPaths = String(process.env.BENCHMARK_WORKLOAD_PATHS ?? "/health,/api/posts,/api/metadata")
  .split(",")
  .map(value => value.trim())
  .filter(Boolean);
const workloadPathsExplicit = process.env.BENCHMARK_WORKLOAD_PATHS !== undefined;
const workloadProfile = process.env.BENCHMARK_WORKLOAD_PROFILE ?? "public-read";
if (!["public-read", "category-edit", "post-edit", "admin-read"].includes(workloadProfile)) throw new Error("Unknown BENCHMARK_WORKLOAD_PROFILE");
const mutationWorkload = workloadProfile === "category-edit";
const postMutationWorkload = workloadProfile === "post-edit";
const adminReadWorkload = workloadProfile === "admin-read";
const authenticatedWorkload = mutationWorkload || postMutationWorkload || adminReadWorkload;
const keepAlive = process.env.BENCHMARK_HTTP_KEEP_ALIVE !== "0";
const distinctSyntheticClients = process.env.BENCHMARK_DISTINCT_SYNTHETIC_CLIENTS === "1";
const arrayFastPathClosures = process.env.BENCHMARK_ARRAY_FAST_PATH_CLOSURES ?? "0";
// Tier traces open and append a JSONL record at every dispatch boundary. Keep
// them opt-in so performance measurements do not include diagnostic file I/O;
// set BENCHMARK_TIER_TRACE=1 when collecting compiler evidence.
const captureTierTrace = process.env.BENCHMARK_TIER_TRACE === "1";
// Cost profiles are emitted once at process shutdown.  They retain tier
// publication counters without writing diagnostic events on the measured
// request path, so an opt-in profile can authenticate trace performance rows
// without turning the benchmark into an instrumented file-I/O run.
const tierCostProfileRoot = process.env.BENCHMARK_TIER_COST_PROFILE_ROOT
  ? resolve(process.env.BENCHMARK_TIER_COST_PROFILE_ROOT) : null;
// The ordinary comparison must validate the same deterministic application
// state, response bodies, and headers for both runtimes.
const populatedFixture = process.env.BENCHMARK_POPULATED_FIXTURE !== "0";
const keepRunRoot = process.env.BENCHMARK_KEEP_RUN_ROOT === "1";
const configuredRunRoot = process.env.BENCHMARK_RUN_ROOT
  ? resolve(process.env.BENCHMARK_RUN_ROOT)
  : null;
const runRootParent = resolve(process.env.BENCHMARK_RUN_ROOT_PARENT ?? "/tmp");
if (configuredRunRoot && process.env.BENCHMARK_RUN_ROOT_PARENT) {
  throw new Error("Select a configured run root or a fresh run-root parent");
}
const promotionDrainMs = Number(process.env.BENCHMARK_PROMOTION_DRAIN_MS ?? 0);
// Optional promotion settling window between route qualification and the
// measured load.  This keeps promoted steady-state separate from source cold
// and ordinary artifact-start measurements; the wait is excluded from load
// throughput, latency, CPU, and response timing.
const promotionPreloadMs = Number(process.env.BENCHMARK_PROMOTION_PRELOAD_MS ?? 0);
const tracePerformanceRequested = process.env.BENCHMARK_TRACE_PERFORMANCE === "1";
const diagnosticAdmission = Boolean(tierCostProfileRoot);
const validatedPromotionPreload = process.env.BENCHMARK_VALIDATED_PROMOTION_PRELOAD === "1";
if (tracePerformanceRequested && !tierCostProfileRoot) {
  throw new Error("BENCHMARK_TRACE_PERFORMANCE requires BENCHMARK_TIER_COST_PROFILE_ROOT");
}
if (tracePerformanceRequested && benchmarkLane === "node-equivalent") {
  throw new Error("BENCHMARK_TRACE_PERFORMANCE requires a VJ source, program, or aot lane");
}
const inlineAbSeed = Number(process.env.BENCHMARK_INLINE_AB_SEED ?? 20260828);
if ([compareNode, inlineAb, functionBridgeAb, nativeForwardingAb, wideCallsAb, closuresAb, arrayFastPathAb, midTierAb, nodeDatabaseAb].filter(Boolean).length > 1) {
  throw new Error("Select only one baseline A/B feature per benchmark run");
}
if (compareNode && !["default", "source", "program", "aot", "run-cache", "linked"].includes(benchmarkLane)) {
  throw new Error("BENCHMARK_COMPARE_NODE requires an ordinary vj run lane");
}
if (nodeDatabaseAb && benchmarkLane !== "node-equivalent") {
  throw new Error("BENCHMARK_NODE_DB_AB requires BENCHMARK_VJBLOG_LANE=node-equivalent");
}
if (!["default", "source", "program", "aot", "run-cache", "linked", "prepared", "node-equivalent"].includes(benchmarkLane)) {
  throw new Error("BENCHMARK_VJBLOG_LANE must be default, source, program, aot, run-cache, linked, prepared, or node-equivalent");
}
const vjBinary = process.env.VJ_ARTIFACT_ROOT
  ? resolve(process.env.VJ_ARTIFACT_ROOT, "bin/vj")
  : resolve(
      execFileSync(
        "/bin/bash",
        ["scripts/lib/artifacts/resolve_root.sh"],
        {
          cwd: repoRoot,
          // Performance comparisons must use the optimized product unless a
          // caller explicitly requests a diagnostic configuration. Mixing a
          // Debug VM with the Node control produces a false language gap.
          env: {
            ...process.env,
            PATH: benchmarkToolPath,
            VJ_ARTIFACT_CONFIGURATION: process.env.VJ_ARTIFACT_CONFIGURATION ?? "ReleaseFast",
          },
          encoding: "utf8",
        },
      ).trim(),
      "bin/vj",
    );

function inspectAotArtifact(path) {
  const bytes = readFileSync(path);
  if (bytes.length < 24 || bytes.subarray(0, 4).toString("ascii") !== "VJCP") {
    throw new Error(`AOT artifact has an invalid VJCP header: ${path}`);
  }
  const version = bytes.readUInt32LE(4);
  const flags = bytes.readUInt32LE(8);
  // Keep this admission check aligned with include/vj/checked_artifact_format.hpp.
  // Version 23 is the current complete-unit/root-initialization package; older
  // versions are historical formats and cannot establish current AOT evidence.
  if (version !== 23 || (flags & 1) !== 1) {
    throw new Error(`AOT artifact is not an authenticated AOT package: ${path}`);
  }
  return {
    path,
    sizeBytes: bytes.length,
    sha256: createHash("sha256").update(bytes).digest("hex"),
    formatVersion: version,
    flags,
    aotPackage: true,
  };
}
const vjBuildInfo = JSON.parse(execFileSync(vjBinary, ["build-info"], {
  encoding: "utf8",
  cwd: repoRoot,
  env: { ...process.env, PATH: benchmarkToolPath },
}));
// Checked-program artifacts are data packages, not host executables. Use the
// normal `vj run <artifact>` product path for schema provisioning when the
// configured migrator lacks execute permission; native migration binaries
// remain supported without a wrapper.
const schemaMigrationCommand = (() => {
  try {
    accessSync(schemaMigrator, fsConstants.X_OK);
    if ((statSync(schemaMigrator).mode & 0o111) === 0) throw new Error("schema migrator is not executable");
    return { executable: schemaMigrator, args: [] };
  } catch {
    return { executable: vjBinary, args: ["run", schemaMigrator] };
  }
})();
if (vjBuildInfo.schema !== "vj-build-info/v1" || typeof vjBuildInfo.executionSolution !== "string") {
  throw new Error(`invalid VJ build identity from ${vjBinary}`);
}
if (process.env.BENCHMARK_EXPECTED_VJ_SOLUTION &&
    vjBuildInfo.executionSolution !== process.env.BENCHMARK_EXPECTED_VJ_SOLUTION) {
  throw new Error(
    `expected VJ solution ${process.env.BENCHMARK_EXPECTED_VJ_SOLUTION}, ` +
    `but ${vjBinary} reports ${vjBuildInfo.executionSolution}`,
  );
}
const nativeApiBinary = resolve(
  process.env.VJBLOG_API_BINARY ?? resolve(repoRoot, "vjblog/.vjbuild/api"),
);
const linkedApiArtifact = resolve(
  process.env.VJBLOG_LINKED_ARTIFACT ?? resolve(repoRoot, "vjblog/api.vjbc"),
);
const preparedApiImageOverride = process.env.VJBLOG_PREPARED_IMAGE
  ? resolve(process.env.VJBLOG_PREPARED_IMAGE)
  : null;

async function requireNativeArtifact() {
  try {
    await access(nativeApiBinary);
  } catch {
    throw new Error(
      `native VJBlog artifact is missing: ${nativeApiBinary}; run npm --prefix vjblog run build:api before benchmarking`,
    );
  }
}

async function requireLinkedArtifact() {
  try {
    await access(linkedApiArtifact);
  } catch {
    throw new Error(
      `linked VJBlog artifact is missing: ${linkedApiArtifact}; run the compiler service or set VJBLOG_LINKED_ARTIFACT`,
    );
  }
}

async function requirePreparedImage(preparedImage) {
  try {
    await access(preparedImage);
  } catch {
    throw new Error(
      `prepared VJBlog image is missing: ${preparedImage}; build one with the startup-image preparation command or set VJBLOG_PREPARED_IMAGE`,
    );
  }
}

function nowNs() {
  return process.hrtime.bigint();
}

function elapsedMs(start, end = nowNs()) {
  return Number(end - start) / 1_000_000;
}

function rssBytes(pid) {
  try {
    return Number(execFileSync("ps", ["-o", "rss=", "-p", String(pid)], { encoding: "utf8" }).trim()) * 1024;
  } catch {
    return null;
  }
}

function requestOnce(port, path, agent, syntheticClientIp = null, options = {}) {
  return new Promise((resolveRequest, reject) => {
    const started = nowNs();
    const requestTimeoutMs = Number(process.env.BENCHMARK_REQUEST_TIMEOUT_MS ?? 10_000);
    let settled = false;
    let response = null;
    let body = "";
    let deadline;
    const settle = (error, value) => {
      if (settled) return;
      settled = true;
      clearTimeout(deadline);
      if (error) reject(error);
      else resolveRequest(value);
    };
    const request = http.request({
      hostname: "127.0.0.1",
      port,
      path,
      method: options.method ?? "GET",
      agent,
      headers: {
        ...(syntheticClientIp ? { "X-Forwarded-For": syntheticClientIp } : {}),
        ...options.headers,
      },
    }, incoming => {
      response = incoming;
      response.setEncoding("utf8");
      response.on("data", chunk => { body += chunk; });
      response.on("end", () => {
        const ended = nowNs();
        const latencyMs = elapsedMs(started, ended);
        // Capture completion in the HTTP callback, before promise continuation
        // and synchronous contract validation can delay window attribution.
        try { options.onComplete?.(latencyMs, started, ended); }
        catch (error) { settle(error); return; }
        settle(null, {
          statusCode: response.statusCode,
          rawHeaders: response.rawHeaders,
          body,
          latencyMs,
        });
      });
      response.on("aborted", () => settle(new Error("response aborted before completion")));
      response.on("error", settle);
      response.on("close", () => {
        if (!response.complete) settle(new Error("response closed before completion"));
      });
    });
    deadline = setTimeout(() => {
      request.destroy(new Error(`request exceeded absolute deadline of ${requestTimeoutMs}ms`));
    }, requestTimeoutMs);
    deadline.unref?.();
    request.on("error", error => settle(error));
    request.on("close", () => {
      if (!settled && (!response || !response.complete)) {
        settle(new Error("request closed before a complete response"));
      }
    });
    request.end(options.body);
  });
}

async function waitReady(port, child, started, agent) {
  const deadline = Date.now() + timeoutMs;
  let lastError = "";
  let attempts = 0;
  let firstAttempt = null;
  let lastAttempt = null;
  const attemptHistory = [];
  while (Date.now() < deadline) {
    if (child.exitCode !== null) throw new Error(`API exited before readiness: ${child.exitCode}`);
    attempts += 1;
    const attemptStarted = nowNs();
    let response;
    let responseCompletedElapsedMs;
    try {
      response = await requestOnce(port, "/health", agent, null, {
        onComplete: () => { responseCompletedElapsedMs = elapsedMs(started); },
      });
    } catch (error) {
      lastError = error.message;
      const attempt = {
        elapsedMs: elapsedMs(started),
        error: error.message,
        durationMs: elapsedMs(attemptStarted),
      };
      attemptHistory.push(attempt);
      firstAttempt ??= attempt;
      lastAttempt = attempt;
      await new Promise(resolveDelay => setTimeout(resolveDelay, readinessPollMs));
      continue;
    }
    // Transport failures are retryable. An invalid successful fixture response
    // must fail acquisition before another response can replace its evidence.
    const ready = qualifyHealthReadiness(response, populatedFixture);
    const attempt = {
      elapsedMs: responseCompletedElapsedMs,
      statusCode: response.statusCode,
      responseLatencyMs: response.latencyMs,
      ready,
    };
    attemptHistory.push(attempt);
    firstAttempt ??= attempt;
    lastAttempt = attempt;
    if (ready) {
      return {
        elapsedMs: responseCompletedElapsedMs,
        qualifiedElapsedMs: elapsedMs(started),
        attempts,
        firstAttempt,
        lastAttempt,
        attemptHistory,
        contract: populatedFixture ? "populated-health-fixture/v1" : "health-status-predicate/v1",
        response,
      };
    }
    lastError = `status=${response.statusCode}`;
    await new Promise(resolveDelay => setTimeout(resolveDelay, readinessPollMs));
  }
  throw new Error(`API readiness timeout after ${timeoutMs}ms: ${lastError}`);
}

async function stopChild(child) {
  // Exit establishes process status; close establishes that piped diagnostics
  // have finished. Handle an already closed child before installing a listener.
  const closed = new Promise(resolveClosed => {
    if ((!child.stdout || child.stdout.closed) && (!child.stderr || child.stderr.closed)) resolveClosed();
    else child.once("close", resolveClosed);
  });
  const exited = new Promise(resolveExited => child.once("exit", resolveExited));
  const hasExited = () => child.exitCode !== null || child.signalCode !== null;
  if (hasExited()) {
    await closed;
    return { forced: false, exitCode: child.exitCode, signal: child.signalCode };
  }
  child.kill(shutdownSignal);
  const deadline = Date.now() + shutdownWaitMs;
  while (!hasExited() && Date.now() < deadline) {
    await new Promise(resolveDelay => setTimeout(resolveDelay, 25));
  }
  let forced = false;
  if (!hasExited()) {
    forced = true;
    child.kill("SIGKILL");
  }
  await exited;
  await closed;
  return { forced, exitCode: child.exitCode, signal: child.signalCode };
}

async function waitForBackgroundPrewarm(stdout) {
  const match = stdout.match(
    /Entry\/module cache prewarm (?:spawned with posix_spawn|started in background) \(pid=\d+, log=([^\r\n)]+)\)/,
  );
  if (!match) return 0;

  const lockPath = resolve(dirname(match[1]), ".prewarm.lock");
  const started = nowNs();
  const deadline = Date.now() + prewarmWaitTimeoutMs;
  while (Date.now() < deadline) {
    try {
      await access(lockPath);
    } catch (error) {
      if (error.code === "ENOENT") return elapsedMs(started);
      throw new Error(`could not inspect background artifact producer lock: ${lockPath}`, {
        cause: error,
      });
    }
    await new Promise(resolveDelay => setTimeout(resolveDelay, 25));
  }

  throw new Error(
    `background VJ artifact producer did not release its lock within ${prewarmWaitTimeoutMs}ms: ${lockPath}`,
  );
}

function abOrder(pair) {
  let state = (inlineAbSeed ^ Math.imul(pair, 0x9e3779b1)) >>> 0;
  state ^= state << 13;
  state ^= state >>> 17;
  state ^= state << 5;
  const modes = midTierAb
    ? [
        { runtime: "vjblog-api-mid-tier-off", midTier: "0" },
        { runtime: "vjblog-api-mid-tier-on", midTier: "1" },
      ]
    : arrayFastPathAb
    ? [
        { runtime: "vjblog-api-array-fast-path-off", arrayFastPath: "0" },
        { runtime: "vjblog-api-array-fast-path-on", arrayFastPath: "1" },
      ]
    : closuresAb
    ? [
        { runtime: "vjblog-api-closures-off", closures: "0" },
        { runtime: "vjblog-api-closures-on", closures: "1" },
      ]
    : wideCallsAb
    ? [
        { runtime: "vjblog-api-wide-calls-off", wideCalls: "0" },
        { runtime: "vjblog-api-wide-calls-on", wideCalls: "1" },
      ]
    : nativeForwardingAb
    ? [
        { runtime: "vjblog-api-native-forwarding-off", nativeForwarding: "0" },
        { runtime: "vjblog-api-native-forwarding-on", nativeForwarding: "1" },
      ]
    : functionBridgeAb
    ? [
        { runtime: "vjblog-api-function-bridge-off", functionBridge: "0" },
        { runtime: "vjblog-api-function-bridge-on", functionBridge: "1" },
      ]
    : [
        { runtime: "vjblog-api-inline-off", inline: "0" },
        { runtime: "vjblog-api-inline-on", inline: "1" },
      ];
  return (state >>> 0) % 2 === 0 ? modes : modes.reverse();
}

async function readBaselineTrace(tracePath, expectedProcessId = null) {
  if (!tracePath) return null;
  try {
    const events = (await readFile(tracePath, "utf8"))
      .split("\n")
      .filter(Boolean)
      .map(line => JSON.parse(line));
    if (events.length === 0) return null;
    const eventCounts = {};
    let totalCompileMs = 0;
    let midTierCompileMs = 0;
    let deoptCount = 0;
    const tracePids = new Set();
    const traceGenerations = new Set();
    for (const event of events) {
      const eventName = event.event ?? (
        typeof event.phase === "string" && event.phase.startsWith("cpp.component-tier.")
          ? event.phase.slice("cpp.component-tier.".length)
          : typeof event.phase === "string" && event.phase.startsWith("cpp.component-baseline.compile.")
            ? "compiled"
          : null
      );
      if (!eventName) continue;
      eventCounts[eventName] = (eventCounts[eventName] ?? 0) + 1;
      if (event.trace_pid != null) tracePids.add(Number(event.trace_pid));
      if (event.trace_execution_generation != null) {
        traceGenerations.add(Number(event.trace_execution_generation));
      }
      const isMidTierCompile = event.event === "mid_tier_compiled"
        || event.event === "mid_tier_compiled_async"
        || event.event === "continuation_mid_tier_compiled";
      if (event.event === "compiled" || isMidTierCompile || eventName.endsWith("-published")) {
        totalCompileMs += Number(event.compile_ms ?? event.duration_ms ?? 0);
      }
      if (isMidTierCompile) {
        midTierCompileMs += Number(event.compile_ms ?? 0);
      }
      if (event.event === "deoptimized") deoptCount += 1;
    }
    if (expectedProcessId != null &&
        (tracePids.size === 0 || [...tracePids].some(pid => pid !== Number(expectedProcessId)) ||
         events.some(event => Number(event.trace_pid) !== Number(expectedProcessId)))) {
      return null;
    }
    return {
      eventCounts,
      totalCompileMs,
      midTierCompileMs,
      deoptCount,
      tracePids: [...tracePids],
      traceGenerations: [...traceGenerations],
      events,
    };
  } catch {
    return null;
  }
}

async function readTierCostProfile(profilePath, processId) {
  if (!profilePath) return null;
  try {
    const records = (await readFile(profilePath, "utf8"))
      .split("\n")
      .filter(Boolean)
      .map(line => JSON.parse(line));
    if (records.length !== 1) return null;
    const record = records[0];
    if (Number(record.processId) !== Number(processId) || record.schema !== "vj-component-cost/v5") return null;
    const execution = record.execution ?? {};
    const attempts = execution.rootedNativeEntryAttempts ?? {};
    return {
      path: profilePath,
      processId: Number(record.processId),
      schema: record.schema ?? null,
      performanceScoresExcluded: record.performanceScoresExcluded === true,
      measurementMode: record.measurementMode ?? null,
      clockReads: Number(record.clockReads ?? 0),
      nativeRuns: Number(execution.nativeRuns ?? 0),
      jitEntryAttempts: Number(attempts.jit ?? 0),
      traceInstructions: Number(execution.nativeTraceCompletedInstructions ?? 0),
      deoptCount: Object.prototype.hasOwnProperty.call(execution, "nativeDeoptCount")
        ? Number(execution.nativeDeoptCount) : null,
      recordCount: records.length,
    };
  } catch {
    return null;
  }
}

async function readStartupTrace(tracePath) {
  if (!tracePath) return null;
  try {
    const events = (await readFile(tracePath, "utf8"))
      .split("\n")
      .filter(Boolean)
      .map(line => JSON.parse(line));
    const timingEvents = events.filter(event => !String(event.phase ?? "").startsWith("metric."));
    const metricEvents = events.filter(event => String(event.phase ?? "").startsWith("metric."));
    return {
      events,
      phases: Object.fromEntries(timingEvents.map(event => [event.phase, {
        elapsedMs: event.elapsed_ms,
        durationMs: event.duration_ms,
      }])),
      metrics: Object.fromEntries(metricEvents.map(event => [event.phase, {
        elapsedMs: event.elapsed_ms,
        value: event.duration_ms,
      }])),
    };
  } catch {
    return null;
  }
}

function hasCurrentSchema(runRoot) {
  const databasePath = resolve(runRoot, "runtime/data/vjblog.db");
  try {
    accessSync(databasePath);
  } catch {
    return false;
  }
  let db;
  try {
    db = new DatabaseSync(databasePath, { readOnly: true });
    const row = db.prepare(`SELECT
      (SELECT COUNT(*) FROM users WHERE username='admin' AND role='admin') AS admin_count,
      (SELECT COUNT(*) FROM site_settings WHERE key='site_title' AND value <> '') AS title_count,
      (SELECT COUNT(*) FROM vjblog_schema_migrations WHERE id=1 AND version=1) AS version_count,
      (SELECT COUNT(*) FROM sqlite_master WHERE type='table' AND name IN
        ('users','posts','pages','site_settings','vjblog_schema_migrations')) AS table_count`).get();
    return row.admin_count > 0 && row.title_count > 0 && row.version_count > 0 &&
      row.table_count === 5;
  } catch {
    return false;
  } finally {
    db?.close();
  }
}

function provisionSchema(runRoot) {
  // The fixture owner prepares its filesystem before invoking the migrator.
  mkdirSync(resolve(runRoot, "runtime/data"), { recursive: true });
  // Provisioning belongs outside the measured API process and uses a fixed,
  // independently built migration executable. Do not route setup through the
  // backend under measurement: that would make benchmark eligibility depend
  // on whether a candidate can compile this legacy migration graph.
  // The API is deliberately data-plane-only and exits with its schema-not-ready
  // contract when provisioning has not happened.
  // The version-1 setup also backfills NULL post authors on each invocation.
  // Reuse a verified current schema so repeated benchmark runs preserve the
  // exact populated response fixture.
  if (hasCurrentSchema(runRoot)) return;
  const migrationEnvironment = { ...process.env };
  // Tier controls and diagnostics belong to the measured API child. Inheriting
  // them here changes the migration control lane (and diagnostic output can
  // perturb its short source run), making fixture provisioning nondeterministic
  // and obscuring a signal-terminated compiler as `exit=unknown`.
  for (const key of [
    "VJ_VM_BASELINE_TIER",
    "VJ_VM_MID_TIER",
    "VJ_VM_BASELINE_TIER_TRACE_FILE",
    "VJ_VM_MID_TIER_SIZE_TRACE",
    "VJ_NATIVE_ASYNC_TRACE",
    "VJ_NATIVE_PIPELINE_TRACE",
    "VJ_HTTP_PROFILE",
    "VJ_DB_TRACE",
    "VJ_STARTUP_TRACE_FILE",
    "VJ_VM_STATS_FILE",
  ]) {
    delete migrationEnvironment[key];
  }
  try {
    execFileSync(schemaMigrationCommand.executable, schemaMigrationCommand.args, {
      cwd: repoRoot,
      env: {
        ...migrationEnvironment,
        PATH: benchmarkToolPath,
        VJ_ENV: "development",
        VJBLOG_ROOT: resolve(runRoot, "runtime"),
        VJBLOG_PACKAGE_ROOT: resolve(repoRoot, "vjblog"),
        VJBLOG_CORS_ORIGIN: "",
      },
      stdio: "pipe",
    });
  } catch (error) {
    const stdout = Buffer.isBuffer(error.stdout) ? error.stdout.toString("utf8") : String(error.stdout ?? "");
    const stderr = Buffer.isBuffer(error.stderr) ? error.stderr.toString("utf8") : String(error.stderr ?? "");
    throw new Error(
      `schema provisioning with ${schemaMigrationCommand.executable} ${schemaMigrationCommand.args.join(" ")} failed (exit=${error.status ?? "unknown"}, signal=${error.signal ?? "none"}, code=${error.code ?? "none"})\nstdout:\n${stdout}\nstderr:\n${stderr}`,
      { cause: error },
    );
  }
}

function responseContractEntries(responseBodies, paths) {
  if (!responseBodies) return null;
  const applicationHeaders = new Set([
    "content-type", "cache-control", "x-content-type-options", "x-frame-options",
    "referrer-policy", "permissions-policy", "access-control-allow-origin",
  ]);
  const rows = responseBodies.map((entry, index) => {
    const path = entry.path ?? paths[index % paths.length];
    const headers = (entry.rawHeaders ?? []).reduce((pairs, value, offset, all) => {
      if (offset % 2 === 0) {
        const name = String(value).toLowerCase();
        // Compare application headers only. Connection reuse, entity tags,
        // server fingerprints and dates are transport/runtime details and are
        // deliberately outside the VJ/Node application contract.
        if (applicationHeaders.has(name)) {
          pairs.push([name, String(all[offset + 1])]);
        }
      }
      return pairs;
    }, []).sort((left, right) => left[0].localeCompare(right[0]) || left[1].localeCompare(right[1]));
    let contractBody = entry.body;
    if (path === "/health") {
      try {
        const health = JSON.parse(entry.body);
        const runtimeRoot = "<runtime-root>";
        if (health?.app && health?.database && typeof health.app.root_dir === "string" &&
            typeof health.database.url === "string") {
          health.app.root_dir = runtimeRoot;
          health.database.url = `sqlite:${runtimeRoot}/data/vjblog.db`;
          contractBody = JSON.stringify(health);
        }
      } catch {
        // Readiness validation already owns malformed health bodies.
      }
    }
    return {
      path,
      status: entry.status,
      bodySha256: createHash("sha256").update(contractBody).digest("hex"),
      headers,
    };
  }).sort((left, right) => JSON.stringify(left).localeCompare(JSON.stringify(right)));
  return rows;
}

function responseContractDigest(entries) {
  if (!entries) return null;
  return createHash("sha256").update(JSON.stringify(entries)).digest("hex");
}

function preparePreparedImage(runRoot) {
  const preparedImage = resolve(runRoot, "api.prepared.vjimg");
  const started = nowNs();
  const environment = {
    ...process.env,
    PATH: benchmarkToolPath,
    VJ_ENV: "development",
    VJBLOG_ROOT: resolve(runRoot, "runtime"),
    VJBLOG_PACKAGE_ROOT: resolve(repoRoot, "vjblog"),
    // Prepared images capture the application startup state, including the
    // listener port. Keep image generation and measured execution on the same
    // port; changing it after snapshot creation can print a successful
    // listener message while readiness probes target a different socket.
    VJBLOG_PORT: "3341",
    VJ_RUN_CACHE: "0",
    VJ_RUN_USE_ADJACENT_ARTIFACT: "0",
    VJ_STARTUP_PREPARE_INITIALIZERS: `${app}::__vj_prepare,*`,
    VJ_STARTUP_STATE_GLOBALS: `*,${app}::startupApplication`,
  };
  try {
    execFileSync(vjBinary, ["build", app, "--emit", "prepared-startup-image", "-o", preparedImage], {
      cwd: repoRoot,
      env: environment,
      encoding: "utf8",
      stdio: ["ignore", "pipe", "pipe"],
    });
  } catch (error) {
    const stdout = error.stdout?.toString() ?? "";
    const stderr = error.stderr?.toString() ?? "";
    throw new Error(
      `prepared VJBlog image generation failed\nstdout:\n${stdout}\nstderr:\n${stderr}`,
      { cause: error },
    );
  }
  return {
    path: preparedImage,
    preparationMs: elapsedMs(started),
  };
}

async function runRound(round, runRoot, options = {}) {
  const roundLane = options.lane ?? benchmarkLane;
  const ordinaryArguments = sqliteProfileArguments(sqliteProfile, roundLane, app);
  const cacheRoot = resolve(runRoot, "run-cache");
  const port = roundLane === "prepared"
    ? 3341
    : 3340 + (options.sequence ?? round);
  const concurrency = options.concurrency;
  const selectedNodeDatabaseMode = options.nodeDatabaseMode ?? nodeDatabaseMode;
  const runtimeLabel = options.runtime ??
    (roundLane === "program" ? "vjblog-api-program"
      : roundLane === "aot" ? "vjblog-api-aot"
      : roundLane === "linked" ? "vjblog-api-linked"
      : roundLane === "prepared" ? "vjblog-api-prepared"
      : roundLane === "node-equivalent"
        ? selectedNodeDatabaseMode === "workers" ? "node-vjblog-equivalent-async-workers" : "node-vjblog-equivalent"
      : roundLane === "run-cache" ? "vjblog-api-run-cache"
      : roundLane === "default" ? "vjblog-api-default" : "vjblog-api-source");
  const baselineTracePath = captureTierTrace
    ? resolve(runRoot, `${runtimeLabel}-${round}.baseline.jsonl`)
    : null;
  const tierCostProfilePath = tierCostProfileRoot && roundLane !== "node-equivalent"
    ? resolve(tierCostProfileRoot, `${runtimeLabel}-c${concurrency}-r${round}.jsonl`)
    : null;
  if (tierCostProfilePath) {
    await mkdir(dirname(tierCostProfilePath), { recursive: true });
    await writeFile(tierCostProfilePath, "");
  }
  const startupTracePath = captureStartupTrace
    ? resolve(runRoot, `${runtimeLabel}-${round}.startup.jsonl`)
    : null;
  const preparedImage = options.preparedImage ?? preparedApiImageOverride;
  const mutationDatabasePath = resolve(runRoot, "runtime/data/vjblog.db");
  if (mutationWorkload) resetMutationFixture(mutationDatabasePath, concurrency);
  else if (postMutationWorkload) resetPostMutationFixture(mutationDatabasePath, concurrency);
  else if (adminReadWorkload) resetAdminReadFixture(mutationDatabasePath);
  // Prepare identical file state before each child. WAL persists in the file;
  // PERSIST is connection-local and must be applied during measured startup.
  const sqliteFixture = prepareSqliteFixture(sqliteProfile, mutationDatabasePath);
  const started = nowNs();
  // Startup traces carry child wall-clock timestamps. Keep a parent wall-clock
  // anchor so the report can separate process creation from runtime elapsed
  // time without mixing monotonic clock domains.
  const parentStartedUnixUs = Date.now() * 1000;
  const programArtifact = options.programArtifact ?? null;
  const aotArtifact = options.aotArtifact ?? null;
  const artifactRunArguments = roundLane === "program" || roundLane === "aot"
    ? ["run", ...(sqliteProfile === null ? [] : [`--sqlite-profile=${sqliteProfile}`]), roundLane === "aot" ? aotArtifact : programArtifact]
    : null;
  const [command, arguments_] = artifactRunArguments
    ? [vjBinary, artifactRunArguments]
    : roundLane === "linked"
    ? [vjBinary, ["run", linkedApiArtifact]]
    : roundLane === "prepared"
    ? [vjBinary, ["run", preparedImage]]
    : roundLane === "node-equivalent"
    ? [process.execPath, [nodeEquivalentApp]]
    : [vjBinary, ordinaryArguments];
  let clientDiagnostics = null;
  const child = spawn(command, arguments_, {
    cwd: repoRoot,
    env: {
      ...process.env,
      ...(applicationObserverLibrary ? {
        DYLD_INSERT_LIBRARIES: resolve(applicationObserverLibrary),
        VJ_CPP_SQLITE_SYSCALL_PREFIX: resolve(applicationObserverPrefix),
      } : {}),
      PATH: benchmarkToolPath,
      VJ_ENV: "development",
      VJBLOG_ROOT: resolve(runRoot, "runtime"),
      // Keep migration and API processes on the same package-owned config and
      // schema contract. Without this, the source lane can resolve its
      // package boundary from the temporary runtime root while migration uses
      // the repository package root, producing a false schema-not-ready result.
      VJBLOG_PACKAGE_ROOT: resolve(repoRoot, "vjblog"),
      VJBLOG_PORT: String(port),
      VJBLOG_CORS_ORIGIN: "",
      ...(roundLane === "node-equivalent" ? {
        VJBLOG_NODE_DB_MODE: selectedNodeDatabaseMode,
        VJBLOG_SQLITE_PROFILE: sqliteProfile ?? "rollback-full",
      } : {
        // Source lanes receive the profile through the ordinary CLI option;
        // checked-program and AOT lanes receive no source CLI options, so the
        // same package-owned profile must cross their artifact environment
        // boundary explicitly. Without this, artifact provider comparisons
        // silently fall back to rollback-full.
        VJBLOG_SQLITE_PROFILE: sqliteProfile ?? "rollback-full",
      }),
      ...(roundLane !== "node-equivalent" ? {
        VJBLOG_SQLITE_DIAGNOSTIC: "1",
      } : {}),
      ...((tracePerformanceRequested || validatedPromotionPreload) && roundLane !== "node-equivalent" ? {
        VJ_VM_MID_TIER: "1",
      } : {}),
      ...(tierCostProfilePath ? {
        ...(tracePerformanceRequested && !captureTierTrace
          ? {
            VJ_COMPONENT_COST_PROFILE_FILE: tierCostProfilePath,
            VJ_COMPONENT_TIER_COUNTER_ONLY: "1",
          }
          : { VJ_COMPONENT_COST_PROFILE_FILE: tierCostProfilePath }),
      } : {}),
      ...(process.env.BENCHMARK_VALUE_FLOW_PROFILE_FILE ? {
        VJ_CPP_VALUE_FLOW_PROFILE_FILE: resolve(process.env.BENCHMARK_VALUE_FLOW_PROFILE_FILE),
      } : {}),
      VJBLOG_REQUEST_LOG: process.env.VJBLOG_REQUEST_LOG ?? "0",
      // Permit an explicit baseline-tier control run without changing the
      // runtime default or silently conflating interpreter and baseline data.
      VJ_VM_BASELINE_TIER: process.env.BENCHMARK_BASELINE_TIER ?? "1",
      ...(process.env.BENCHMARK_BASELINE_TIER_TRACE_FILE ? {
        VJ_VM_BASELINE_TIER_TRACE_FILE: process.env.BENCHMARK_BASELINE_TIER_TRACE_FILE,
      } : {}),
      // Give both equivalent servers the same per-IP ceiling so high-volume
      // throughput runs measure request execution instead of hitting the
      // product's 100-request default partway through the sample.
      VJBLOG_RATE_LIMIT_MAX_REQUESTS: process.env.BENCHMARK_RATE_LIMIT_MAX_REQUESTS
        ?? String(Math.max(requests * 2, 100)),
      VJ_RUN_CACHE_DIR: cacheRoot,
      ...(baselineTracePath ? {
        VJ_VM_BASELINE_TIER_TRACE_FILE: baselineTracePath,
        VJ_STARTUP_TRACE_FILE: baselineTracePath,
      } : {}),
      ...(roundLane === "linked" || roundLane === "prepared" || roundLane === "program" || roundLane === "aot" ? {
        VJ_RUN_CACHE: "0",
        VJ_RUN_USE_ADJACENT_ARTIFACT: "0",
        VJBLOG_PACKAGE_ROOT: resolve(repoRoot, "vjblog"),
      } : {}),
      ...(roundLane === "program" || roundLane === "aot" ? {
        VJ_NATIVE_INTEGRATED: "0",
      } : {}),
      // The source lane is an explicit source-to-runtime measurement. The VJ
      // CLI normally prefers an adjacent linked image before it reaches the
      // source compiler, so leaving that default enabled would mislabel a
      // linked-artifact run as source performance and invalidate the Node
      // comparison. Keep the per-round cache disabled as well: source startup
      // and prepared-artifact startup are separate products and must not share
      // an execution cache in one benchmark lane.
      ...(roundLane === "source" ? {
        VJ_RUN_USE_ADJACENT_ARTIFACT: "0",
        VJ_RUN_CACHE: sourceCacheEnabled ? "1" : "0",
        // Unset preserves the actual `vj run` product default. Supplying
        // BENCHMARK_SOURCE_LAZY_BYTECODE=0/1 explicitly selects the eager or
        // lazy diagnostic control; defaulting this to "0" silently measured
        // whole-graph eager hydration instead of ordinary direct source run.
        ...(process.env.BENCHMARK_SOURCE_LAZY_BYTECODE === undefined ? {} : {
          VJ_RUN_LAZY_BYTECODE: process.env.BENCHMARK_SOURCE_LAZY_BYTECODE,
        }),
        ...(process.env.BENCHMARK_SOURCE_DEPENDENCY_CACHE_ROOT ? {
          VJ_RUN_CACHE_DIR: process.env.BENCHMARK_SOURCE_DEPENDENCY_CACHE_ROOT,
        } : {}),
      } : {}),
      // This lane is the actual product command: `vj run app.vj` with the
      // normal adjacent-artifact resolver enabled. It is distinct from the
      // deliberately source-cold lane, which disables every source-free
      // artifact so that compiler cost can be measured in isolation.
      ...(roundLane === "run-cache" ? {
        VJ_RUN_CACHE: "1",
        ...(process.env.BENCHMARK_SOURCE_DEPENDENCY_CACHE_ROOT ? {
          VJ_RUN_CACHE_DIR: process.env.BENCHMARK_SOURCE_DEPENDENCY_CACHE_ROOT,
        } : {}),
      } : {}),
      ...(startupTracePath ? { VJ_STARTUP_TRACE_FILE: startupTracePath } : {}),
      ...(options.inline === undefined ? {} : {
        VJ_VM_BASELINE_TIER: "1",
        VJ_VM_BASELINE_INLINE: options.inline,
        ...(baselineTracePath ? { VJ_VM_BASELINE_TIER_TRACE_FILE: baselineTracePath } : {}),
      }),
      ...(options.functionBridge === undefined ? {} : {
        VJ_VM_BASELINE_TIER: "1",
        VJ_VM_BASELINE_FUNCTION_VALUE_BRIDGE: options.functionBridge,
        ...(baselineTracePath ? { VJ_VM_BASELINE_TIER_TRACE_FILE: baselineTracePath } : {}),
      }),
      ...(options.nativeForwarding === undefined ? {} : {
        VJ_VM_BASELINE_TIER: "1",
        VJ_VM_BASELINE_NATIVE_FORWARDING: options.nativeForwarding,
        ...(baselineTracePath ? { VJ_VM_BASELINE_TIER_TRACE_FILE: baselineTracePath } : {}),
      }),
      ...(options.wideCalls === undefined ? {} : {
        VJ_VM_BASELINE_TIER: "1",
        VJ_VM_BASELINE_WIDE_CALLS: options.wideCalls,
        ...(baselineTracePath ? { VJ_VM_BASELINE_TIER_TRACE_FILE: baselineTracePath } : {}),
      }),
      ...(options.closures === undefined ? {} : {
        VJ_VM_BASELINE_TIER: "1",
        VJ_VM_BASELINE_CLOSURES: options.closures,
        ...(baselineTracePath ? { VJ_VM_BASELINE_TIER_TRACE_FILE: baselineTracePath } : {}),
      }),
      ...(options.arrayFastPath === undefined ? {} : {
        VJ_VM_BASELINE_TIER: "1",
        VJ_VM_BASELINE_CLOSURES: arrayFastPathClosures,
        VJ_VM_BASELINE_ARRAY_FAST_PATH: options.arrayFastPath,
        ...(baselineTracePath ? { VJ_VM_BASELINE_TIER_TRACE_FILE: baselineTracePath } : {}),
      }),
      ...(options.midTier === undefined ? {} : {
        VJ_VM_BASELINE_TIER: "1",
        VJ_VM_MID_TIER: options.midTier,
        ...(baselineTracePath ? { VJ_VM_BASELINE_TIER_TRACE_FILE: baselineTracePath } : {}),
      }),
      ...(process.env.VJ_VM_MID_TIER_SIZE_TRACE === undefined ? {} : {
        VJ_VM_MID_TIER_SIZE_TRACE: process.env.VJ_VM_MID_TIER_SIZE_TRACE,
      }),
    },
    stdio: ["ignore", "pipe", "pipe"],
  });
  let stdout = "";
  let stderr = "";
  const agent = new http.Agent({ keepAlive, maxSockets: concurrency });
  // Readiness is control-plane traffic. Keep its connection lifecycle separate
  // from the measured data-plane agent so a server-side reply still draining
  // after the health response cannot consume one measured concurrency slot.
  const readinessAgent = new http.Agent({ keepAlive: false, maxSockets: 1 });
  child.stdout.on("data", chunk => { stdout += chunk; });
  child.stderr.on("data", chunk => { stderr += chunk; });
  const resourceSnapshots = {};
  const observeResources = (name, boundaryElapsedMs) => {
    if (!processObserver) return null;
    if (child.exitCode !== null || child.signalCode !== null) {
      throw new Error("process exited before resource observation");
    }
    const observationStartedMs = elapsedMs(started);
    const snapshot = readProcessResourceSnapshot(child.pid, processObserver);
    resourceSnapshots[name] = { ...snapshot, boundaryElapsedMs, observationStartedMs,
      observationCompletedMs: elapsedMs(started) };
    validateProcessResourceSequence(Object.values(resourceSnapshots));
    return resourceSnapshots[name];
  };

  try {
    let readiness;
    try {
      readiness = await waitReady(port, child, started, readinessAgent);
    } catch (error) {
      if (child.exitCode === null) await stopChild(child);
      throw new Error(`${error.message}\nstdout:\n${stdout}\nstderr:\n${stderr}`);
    }
    const readyResources = observeResources("firstValidHealth", readiness.elapsedMs);
    const paths = mutationWorkload || postMutationWorkload
      ? Array.from({ length: concurrency }, (_, client) => (mutationWorkload ? mutationRequest : postMutationRequest)(client, 0).path)
      : adminReadWorkload ? (workloadPathsExplicit ? workloadPaths : adminReadPaths)
      : workloadPaths;
    let authorization;
    let authPreparationRequests = 0;
    if (authenticatedWorkload) {
      const credentials = mutationWorkload || postMutationWorkload ? mutationCredentials : adminReadCredentials();
      const login = await requestOnce(port, "/api/auth/login", readinessAgent, null, {
        method: "POST", body: JSON.stringify(credentials), headers: { "content-type": "application/json" },
      });
      if (login.statusCode !== 200) throw new Error(`Fixture login failed with status ${login.statusCode}`);
      validateFixtureHeaders("/api/auth/login", login.rawHeaders);
      const session = JSON.parse(login.body);
      if (session.user?.username !== mutationCredentials.username || session.user?.role !== "admin" ||
          typeof session.access_token !== "string" || !session.access_token ||
          typeof session.refresh_token !== "string" || !session.refresh_token) {
        throw new Error("Fixture login did not establish an administrator session");
      }
      authorization = `Bearer ${session.access_token}`;
      authPreparationRequests = 1;
    }
    const mutationOptions = spec => ({ method: spec.method, body: spec.body,
      headers: { "content-type": "application/json", authorization } });
    const authenticatedReadOptions = { headers: { authorization } };
    // Route qualification precedes sustained timing in both workloads.
    for (let client = 0; client < paths.length; client++) {
      const path = paths[client];
      const spec = mutationWorkload || postMutationWorkload
        ? (mutationWorkload ? mutationRequest : postMutationRequest)(client, 0) : null;
      const response = await requestOnce(port, path, readinessAgent, null,
        spec ? mutationOptions(spec) : adminReadWorkload ? authenticatedReadOptions : {});
      if (spec) {
        validateMutationResponse(spec, response, false);
        if (postMutationWorkload) validatePostMutationBody(spec, response.body, response.statusCode);
      }
      else if (adminReadWorkload) validateAdminReadResponse(path, response.body, response.statusCode, response.rawHeaders);
      else if (populatedFixture) {
        validateFixtureStatus(path, response.statusCode);
        validateFixtureHeaders(path, response.rawHeaders);
        validateFixtureResponse(path, response.body, response.statusCode);
      } else if (response.statusCode < 200 || response.statusCode >= 300) {
        throw new Error(`unexpected warmup status ${response.statusCode} for ${path}`);
      }
    }
    const timeToAllPathsReadyMs = elapsedMs(started);
    const allPathsResources = observeResources("allPathsReady", timeToAllPathsReadyMs);
    // Promotion preload is real validated product traffic, not a passive sleep.
    // Both VJ and the Node control execute the same warmup sequence. A VJ-only
    // warmup would measure a different thermal state and cannot establish a
    // promoted-runtime comparison.
    // Mutation workloads use the same authenticated, persisted request
    // contract as the measured phase.  They must participate in promotion
    // warmup so a representative PATCH workload can be measured after the
    // runtime publishes native/JIT tiers.
    const promotionWarmupRequired = promotionPreloadMs > 0 &&
      (options.midTier === "1" || tracePerformanceRequested || validatedPromotionPreload);
    let promotionWarmupRequests = 0;
    if (promotionWarmupRequired) {
      const preloadStartedAt = Date.now();
      const warmupBatches = Math.max(1, Math.min(16, Math.ceil(concurrency / 4)));
      for (let batch = 0; batch < warmupBatches; batch += 1) {
        for (let client = 0; client < paths.length; client += 1) {
          const path = paths[client];
          const spec = mutationWorkload || postMutationWorkload
            ? (mutationWorkload ? mutationRequest : postMutationRequest)(client, 0) : null;
          const response = await requestOnce(port, path, agent, null,
            spec ? mutationOptions(spec) : adminReadWorkload ? authenticatedReadOptions : {});
          if (spec) {
            validateMutationResponse(spec, response, false);
            if (postMutationWorkload) validatePostMutationBody(spec, response.body, response.statusCode);
          } else if (adminReadWorkload) {
            validateAdminReadResponse(path, response.body, response.statusCode, response.rawHeaders);
          } else if (populatedFixture) {
            validateFixtureStatus(path, response.statusCode);
            validateFixtureHeaders(path, response.rawHeaders);
            validateFixtureResponse(path, response.body, response.statusCode);
          } else if (response.statusCode < 200 || response.statusCode >= 300) {
            throw new Error(`unexpected promotion warmup status ${response.statusCode} for ${path}`);
          }
          promotionWarmupRequests += 1;
        }
      }
      const remainingPreloadMs = promotionPreloadMs - (Date.now() - preloadStartedAt);
      if (remainingPreloadMs > 0) await new Promise(resolveDelay => setTimeout(resolveDelay, remainingPreloadMs));
    } else if (promotionPreloadMs > 0) {
      await new Promise(resolveDelay => setTimeout(resolveDelay, promotionPreloadMs));
    }
    const latencies = [];
    const statusCodes = {};
    const responseBodies = populatedFixture ? new Array(requests) : null;
    const finalMutationItems = mutationWorkload
      ? Array.from({ length: concurrency }, (_, client) => mutationRequest(client, 0).expected.item)
      : postMutationWorkload ? Array.from({ length: concurrency }, (_, client) => postMutationRequest(client, 0).expected.persistence) : null;
    let next = 0;
    let failure = null;
    let completed = 0;
    let timeToFirstValidResponseMs = null;
    async function worker(client) {
      const limit = mutationWorkload || postMutationWorkload ? Math.floor(requests / concurrency) + (client < requests % concurrency ? 1 : 0) : Infinity;
      for (let version = 1; version <= limit; version++) {
        // Fixed per-client work ensures identical inputs and final states across
        // runtimes even when their request completion orders differ.
        const index = mutationWorkload || postMutationWorkload ? client + (version - 1) * concurrency : next++;
        if (index >= requests || failure) return;
        const spec = mutationWorkload || postMutationWorkload
          ? (mutationWorkload ? mutationRequest : postMutationRequest)(client, version) : null;
        const path = spec?.path ?? paths[index % paths.length];
        let response = null;
        try {
          const syntheticClientIp = distinctSyntheticClients ? `198.51.100.${(index % 254) + 1}` : null;
          const options = spec ? mutationOptions(spec) : adminReadWorkload ? authenticatedReadOptions : {};
          if (clientDiagnostics) options.onComplete = (latencyMs, startNs, endNs) =>
            clientDiagnostics.record(latencyMs, { index, path, startNs, endNs });
          response = await requestOnce(port, path, agent, syntheticClientIp, options);
          if (spec) {
            validateMutationResponse(spec, response, false);
            if (postMutationWorkload) validatePostMutationBody(spec, response.body, response.statusCode);
          }
          else if (adminReadWorkload) validateAdminReadResponse(path, response.body, response.statusCode, response.rawHeaders);
          else if (populatedFixture) {
            validateFixtureStatus(path, response.statusCode);
            validateFixtureHeaders(path, response.rawHeaders);
          } else if (response.statusCode < 200 || response.statusCode >= 300) {
            throw new Error(`unexpected status ${response.statusCode}`);
          }
          if (timeToFirstValidResponseMs === null) timeToFirstValidResponseMs = elapsedMs(started);
          latencies.push(response.latencyMs);
          if (responseBodies) responseBodies[index] = {
            body: response.body, status: response.statusCode, rawHeaders: response.rawHeaders,
            path, spec,
          };
          if (spec) finalMutationItems[client] = postMutationWorkload ? spec.expected.persistence : spec.expected.item;
          statusCodes[response.statusCode] = (statusCodes[response.statusCode] ?? 0) + 1;
          completed++;
        } catch (error) {
          failure = new Error(`${error.message} (index=${index}, path=${path}, response=${JSON.stringify(response ?? null)})`, { cause: error });
        }
      }
    }
    const loadStartResources = observeResources("loadStart", elapsedMs(started));
    const cpuStartedMs = loadStartResources?.cpuTotalMs ?? readProcessCpuTimeMs(child.pid);
    if (captureClientDiagnostics) clientDiagnostics = new ClientLoadDiagnostics({
      captureRequestSpans: process.env.BENCHMARK_CLIENT_REQUEST_SPANS === "1",
    });
    const loadStarted = nowNs();
    await Promise.all(Array.from({ length: concurrency }, (_, client) => worker(client)));
    const loadDurationMs = elapsedMs(loadStarted);
    const loadEndResources = observeResources("loadEnd", elapsedMs(started));
    const clientLoadDiagnostics = clientDiagnostics?.stop() ?? null;
    const cpu = summarizeProcessCpu(
      cpuStartedMs,
      loadEndResources?.cpuTotalMs ?? readProcessCpuTimeMs(child.pid),
      loadDurationMs,
    );
    if (failure) {
      throw new Error(
        `${failure.message}\nchild stdout:\n${stdout.slice(-200_000)}\nchild stderr:\n${stderr.slice(-200_000)}`,
      );
    }
    if (completed !== requests) {
      throw new Error(
        `completed ${completed}/${requests} requests\nchild stdout:\n${stdout.slice(-20_000)}\nchild stderr:\n${stderr.slice(-20_000)}`,
      );
    }
    // Validate every body after the load timer; JSON parsing and deep equality
    // are not counted as server throughput. Headers are checked as each response
    // arrives so the client does not retain a large raw-header graph.
    if (responseBodies) {
      for (let index = 0; index < requests; index += 1) {
        const stored = responseBodies[index];
        if (stored.spec) {
          // Arrival qualified headers. Validate bodies outside load timing.
          if (postMutationWorkload) validatePostMutationBody(stored.spec, stored.body, stored.status);
          else validateMutationBody(stored.spec, stored.body, stored.status);
        } else if (adminReadWorkload) validateAdminReadResponse(paths[index % paths.length], stored.body, stored.status);
        else validateFixtureResponse(paths[index % paths.length], stored.body, stored.status);
      }
    }
    latencies.sort((a, b) => a - b);
    const residentSetBytes = rssBytes(child.pid);
    const percentile = p => latencies[Math.min(latencies.length - 1, Math.floor(latencies.length * p))];
    if (promotionDrainMs > 0) {
      // Keep the service alive after the measured workload so background
      // compilation can cross the owner-thread publication boundary. This is
      // lifecycle evidence, not part of request throughput or latency.
      await new Promise(resolveDelay => setTimeout(resolveDelay, promotionDrainMs));
    }
    let mutationPersistenceBeforeShutdown = null;
    let mutationPersistenceAfterShutdown = null;
    if (mutationWorkload || postMutationWorkload) {
      mutationPersistenceBeforeShutdown = postMutationWorkload
        ? validatePostMutationPersistence(mutationDatabasePath, finalMutationItems)
        : validateMutationPersistence(mutationDatabasePath, finalMutationItems);
      if (mutationWorkload) {
        const publicRead = await requestOnce(port, "/api/categories", readinessAgent);
        validateMutationPublicRead(publicRead, finalMutationItems);
      }
    }
    const preShutdownResources = observeResources("beforeShutdown", elapsedMs(started));
    const shutdownStarted = nowNs();
    const shutdown = await stopChild(child);
    const tierCostProfile = await readTierCostProfile(tierCostProfilePath, child.pid);
    const baselineTierTrace = await readBaselineTrace(baselineTracePath, child.pid);
    if (tierCostProfile) tierCostProfile.deoptCount = baselineTierTrace?.deoptCount ?? null;
    const comparativeAdmission = tracePerformanceRequested && !captureTierTrace;
    const traceCaptureAdmission = tracePerformanceRequested && captureTierTrace;
    const tierAdmissionCommon = tierCostProfile &&
      Number.isSafeInteger(tierCostProfile.processId) &&
      Number.isSafeInteger(tierCostProfile.nativeRuns) &&
      Number.isSafeInteger(tierCostProfile.jitEntryAttempts) &&
      Number.isSafeInteger(tierCostProfile.traceInstructions) &&
      tierCostProfile.nativeRuns > 0 &&
      tierCostProfile.jitEntryAttempts > 0 &&
      tierCostProfile.traceInstructions > 0 &&
      tierCostProfile.recordCount === 1 &&
      tierCostProfile.processId === child.pid;
    // Comparative runs must use the zero-clock counter-only profile. Trace
    // capture runs are diagnostic by definition and therefore use the
    // inclusive CPU profile; treating the two formats as interchangeable
    // previously rejected valid same-process trace evidence.
    const tierAdmissionMode = comparativeAdmission
      ? tierAdmissionCommon && tierCostProfile.performanceScoresExcluded === false &&
        tierCostProfile.measurementMode === "counter-only-admission" && tierCostProfile.clockReads === 0
      : traceCaptureAdmission
        ? tierAdmissionCommon && tierCostProfile.performanceScoresExcluded === true &&
          tierCostProfile.measurementMode === "inclusive-phases" && tierCostProfile.clockReads > 0
        : false;
    if (tracePerformanceRequested && roundLane !== "node-equivalent" && (!tierAdmissionMode ||
        (captureTierTrace && (!baselineTierTrace ||
          !Number.isSafeInteger(baselineTierTrace.deoptCount) || baselineTierTrace.deoptCount !== 0)))) {
      throw new Error(`Trace performance admission failed for ${runtimeLabel} c${concurrency} r${round}`);
    }
    if (mutationWorkload || postMutationWorkload) mutationPersistenceAfterShutdown = postMutationWorkload
      ? validatePostMutationPersistence(mutationDatabasePath, finalMutationItems)
      : validateMutationPersistence(mutationDatabasePath, finalMutationItems);
    const sqliteStorage = qualifySqliteProfile(sqliteProfile, stderr,
      roundLane === "node-equivalent"
        ? Number(process.env.VJBLOG_DB_READ_CONNECTIONS ?? 7) + 1
        : expectedVjSqliteConnections);
    // The server producer is deliberately detached and must outlive the
    // listener. Wait for its atomic publication boundary before starting the
    // next benchmark round or deleting this isolated run root; otherwise a
    // requested warm round races the producer and silently recompiles source.
    const publicationWaitMs = await waitForBackgroundPrewarm(stdout);
    const startupTrace = startupTracePath
      ? await readStartupTrace(startupTracePath)
      : null;
    const startupTraceFirstObservedUnixUs = startupTrace?.events?.find(event =>
      Number.isFinite(event.observed_unix_us) && event.observed_unix_us > 0
    )?.observed_unix_us ?? null;
    const startupTraceProcessEntryOffsetMs = startupTraceFirstObservedUnixUs === null
      ? null
      : (startupTraceFirstObservedUnixUs - parentStartedUnixUs) / 1000;
    const listenerReadyEvent = startupTrace?.events?.find(event =>
      event.phase === "listener.ready" || event.phase === "native.listener.ready"
    ) ?? null;
    // `startup.end` is emitted by the trace owner during process shutdown.
    // It is a lifecycle marker, not an application-startup boundary. Keep it
    // separate so shutdown/drain time cannot be reported as startup latency.
    const shutdownMarkerEvent = startupTrace?.events?.find(event => event.phase === "startup.end") ?? null;
    const acceptedArtifactPhase = startupTrace?.events?.find(event =>
      event.phase === "artifact.accepted.prepared-image" ||
      event.phase === "artifact.accepted.linked-image" ||
      event.phase === "artifact.accepted.linked-bytecode"
    )?.phase ?? null;
    // A prepared image can be mapped while the selector is validating a
    // candidate, then rejected before the application runner admits it. The
    // mmap event alone is therefore not proof of final artifact selection.
    // Require the runtime restore boundary emitted only for an admitted state.
    const traceRestoredPreparedImage = startupTrace?.events?.some(event =>
      event.phase === "startup.state.restore" ||
      event.phase === "startup.restore.application" ||
      event.phase === "artifact.accepted.prepared-image"
    ) ?? false;
    // Report the artifact the process demonstrably admitted, not what the
    // requested lane hoped it would select or the ordinal of this round.
    const runCacheSelection = stdout.includes("Run cache artifact:") ||
      (startupTrace?.events?.some(event => event.phase === "run-cache.load") ?? false);
    const completeLinkedCacheSelection = stderr.includes("[vj run] selected=complete-linked-cache");
    const linkedCacheSelection = /Using complete linked cache entry:|Cache hit \([^\n]*linked|Linked artifact:/i.test(
      `${stdout}\n${stderr}`,
    ) || (startupTrace?.events?.some(event =>
      event.phase === "cache.load" ||
      event.phase === "artifact.accepted.linked-image" ||
      event.phase === "artifact.accepted.linked-bytecode"
    ) ?? false);
    const selectedLinkedImage = acceptedArtifactPhase === "artifact.accepted.linked-image" ||
      stdout.includes("Linked image:") || stderr.includes("[vj run] selected=linked-image");
    const selectedLinkedBytecode = acceptedArtifactPhase === "artifact.accepted.linked-bytecode" ||
      stdout.includes("Linked artifact:") || stderr.includes("[vj run] selected=linked-bytecode");
    const selectedLinkedArtifact = selectedLinkedImage || selectedLinkedBytecode ||
      completeLinkedCacheSelection || roundLane === "linked" || linkedCacheSelection;
    const selectedPreparedImage = stdout.includes("Prepared artifact:") ||
      stdout.includes("Prepared startup image:");
    const actualPreparedImage = selectedPreparedImage || traceRestoredPreparedImage;
    const launcherAdmission =
      (selectedLinkedImage && stderr.includes("[vj run] selected=linked-image")) ||
      (selectedLinkedBytecode && stderr.includes("[vj run] selected=linked-bytecode")) ||
      completeLinkedCacheSelection;
    // Trace is intentionally disabled for uninstrumented latency runs. In
    // that case, the CLI's source-phase banner is positive evidence that the
    // frontend ran; absence of the banner is not evidence for any particular
    // artifact. Never silently classify an unobservable run as cold source.
    const checkedProgramArtifactSelected = roundLane === "program" || roundLane === "aot" ||
      stdout.includes(`  Checked artifact: ${app}\n`) ||
      // The ordinary `vj run app.vj` product path may admit a checked package
      // generated from the same source. Treat that banner as explicit artifact
      // evidence; otherwise a valid package run is incorrectly classified as
      // unverified and excluded from paired comparisons.
      stdout.includes("  Checked package:");
    const sourceFrontendExecuted = !checkedProgramArtifactSelected && ((startupTrace?.events?.some(event =>
      event.phase === "source.parse"
    ) ?? false) || stdout.includes("Phase 1: Parsing source file...") ||
      // The replacement CLI's source lane is a deterministic product path:
      // adjacent artifacts and the run cache are both disabled, and its cache
      // policy is covered by driver tests. This avoids adding trace I/O to
      // each timed process merely to prove a path selected by explicit flags.
      (roundLane === "source" && !sourceCacheEnabled));
    const artifactSelectionEvidence = startupTrace?.events?.some(event =>
      event.phase === "source.parse" ||
      event.phase === "run-cache.load" ||
      event.phase === "cache.load" ||
      event.phase === "startup.state.restore" ||
      event.phase === "startup.restore.application" ||
      event.phase === "artifact.accepted.prepared-image" ||
      event.phase === "artifact.accepted.linked-image" ||
      event.phase === "artifact.accepted.linked-bytecode"
    ) ? "startup-trace"
      : checkedProgramArtifactSelected ? "cli-output"
      : roundLane === "source" && !sourceCacheEnabled ? "explicit-product-source-policy"
      : launcherAdmission ? "launcher-admission"
      : sourceFrontendExecuted || runCacheSelection || completeLinkedCacheSelection ||
        linkedCacheSelection || selectedLinkedImage || selectedLinkedBytecode ||
        selectedPreparedImage ? "cli-output"
      : roundLane === "program" || roundLane === "aot" || roundLane === "node-equivalent" || roundLane === "linked" || roundLane === "prepared"
        ? "requested-explicit-lane"
        : "unverified";
    const sourceFreeArtifactSelected =
      !sourceFrontendExecuted && (actualPreparedImage || selectedLinkedArtifact || runCacheSelection);
    return {
      runtime: runtimeLabel,
      tierCostProfile,
      invocation: { command, arguments: arguments_ },
      sqliteStorage,
      sqliteFixture,
      lane: roundLane,
      nodeDatabaseMode: roundLane === "node-equivalent" ? selectedNodeDatabaseMode : null,
      executionMode: roundLane === "node-equivalent" ? "node-process"
        : roundLane === "program" ? "checked-program-artifact"
        : roundLane === "aot" ? "aot-program-artifact"
        : roundLane === "native" ? "native-executable"
        : checkedProgramArtifactSelected ? "checked-program-artifact"
        : sourceFrontendExecuted ? "source-compiled"
        : actualPreparedImage ? "prepared-image"
        : selectedLinkedImage ? "linked-image"
        : selectedLinkedBytecode ? "linked-bytecode"
        : completeLinkedCacheSelection ? "complete-linked-cache"
        : runCacheSelection ? "split-module-graph"
        : selectedLinkedArtifact ? "linked-artifact"
        : "unverified",
      round,
      pairPosition: options.pairPosition ?? null,
      pairOrder: options.pairOrder ?? null,
      // Cache temperature is an observed artifact hit, never a proxy for the
      // round number or requested lane. A cache built after source frontend
      // work in the same process is not a source-free warm startup.
      cacheMode: checkedProgramArtifactSelected ? "explicit-artifact"
        : sourceFreeArtifactSelected ? "warm-cache"
        : sourceFrontendExecuted ? "cold-cache"
        : "unverified",
      artifactSelectionEvidence,
      artifactSelection: roundLane === "aot" ? "aot-program-artifact"
        : checkedProgramArtifactSelected ? "explicit-checked-program"
        : sourceFrontendExecuted ? "source-compiler"
        : actualPreparedImage ? "prepared-image"
        : selectedLinkedImage ? "linked-image"
        : selectedLinkedBytecode ? "linked-bytecode"
        : completeLinkedCacheSelection ? "complete-linked-cache"
        : runCacheSelection ? "run-cache-module-graph"
        : selectedLinkedArtifact ? (roundLane === "linked" ? "explicit-linked-artifact" : "run-cache-linked-artifact")
        : roundLane === "node-equivalent" ? "node-process"
        : roundLane === "program" ? "checked-program-artifact"
        : roundLane === "aot" ? "aot-program-artifact"
        : roundLane === "native" ? "native-executable"
        : roundLane === "linked" ? "explicit-linked-artifact"
        : "unverified",
      requests,
      concurrency,
      keepAlive,
      timeToReadyMs: readiness.elapsedMs,
      readinessAttempts: readiness.attempts,
      readinessFirstAttempt: readiness.firstAttempt,
      readinessLastAttempt: readiness.lastAttempt,
      readinessAttemptHistory: readiness.attemptHistory,
      readinessQualifiedElapsedMs: readiness.qualifiedElapsedMs,
      readinessContract: readiness.contract,
      readinessResponse: readiness.response,
      timeToAllPathsReadyMs,
      timeToFirstValidResponseMs,
      warmupRequests: paths.length,
      authPreparationRequests,
      workloadProfile,
      mutationPersistenceValidated: mutationWorkload || postMutationWorkload ? true : null,
      mutationPersistenceEvidence: mutationWorkload || postMutationWorkload ? {
        expectedItems: finalMutationItems,
        beforeShutdown: mutationPersistenceBeforeShutdown,
        afterShutdown: mutationPersistenceAfterShutdown,
      } : null,
      // Keep runtime-internal readiness separate from the external health
      // response. This prevents process spawn, connect, and application
      // bootstrap from being misattributed to VM restore.
      timeToListenerReadyMs: listenerReadyEvent?.elapsed_ms ?? null,
      timeToStartupEndMs: null,
      timeToShutdownMarkerMs: shutdownMarkerEvent?.elapsed_ms ?? null,
      parentStartedUnixUs,
      startupTraceFirstObservedUnixUs,
      startupTraceProcessEntryOffsetMs,
      rssBytes: residentSetBytes,
      processResources: processObserver ? {
        source: "darwin-task-info/v1", observer: processObserver,
        observerSha256: processObserverSha256, processId: child.pid, snapshots: resourceSnapshots,
      } : null,
      cpuThroughFirstValidHealthMs: readyResources?.cpuTotalMs ?? null,
      cpuThroughAllPathsReadyMs: allPathsResources?.cpuTotalMs ?? null,
      peakRssBytesThroughLoad: loadEndResources?.peakResidentSetBytes ?? null,
      peakRssBytesBeforeShutdown: preShutdownResources?.peakResidentSetBytes ?? null,
      loadDurationMs,
      promotionDrainMs,
      promotionPreloadMs,
      promotionWarmupRequired,
      promotionWarmupRequests,
      promotionWarmupValidated: !promotionWarmupRequired || promotionWarmupRequests > 0,
      clientLoadDiagnostics,
      cpuProcessTimeMs: cpu.processTimeMs,
      cpuMsPerValidatedResponse: cpu.processTimeMs === null || !responseBodies
        ? null : cpu.processTimeMs / requests,
      cpuUtilizationPercent: cpu.utilizationPercent,
      throughputRequestsPerSecond: requests / (loadDurationMs / 1000),
      latencyMs: { p50: percentile(0.50), p95: percentile(0.95), p99: percentile(0.99), max: latencies.at(-1) },
      statusCodes,
      validatedResponseBodies: responseBodies ? requests : 0,
      validatedResponseHeaders: responseBodies ? requests : 0,
      equivalenceValidated: Boolean(responseBodies),
      responseContractEntries: responseContractEntries(responseBodies, paths),
      responseContractDigest: responseContractDigest(responseContractEntries(responseBodies, paths)),
      shutdownMs: elapsedMs(shutdownStarted),
      publicationWaitMs,
      shutdownForced: shutdown.forced,
      childExitCode: shutdown.exitCode,
      childSignalCode: shutdown.signal,
      baselineTierTrace,
      startupTrace,
      diagnosticOutput: { stdout: stdout.slice(-20_000), stderr: stderr.slice(-20_000) },
    };
  } catch (error) {
    // Include owning process diagnostics for readiness, auth and route failures,
    // after cleanup has flushed buffered output and established termination.
    const termination = await stopChild(child);
    throw new Error(`${error.message}\nchild termination: ${JSON.stringify(termination)}\nchild stdout:\n${stdout.slice(-20_000)}\nchild stderr:\n${stderr.slice(-20_000)}`, { cause: error });
  } finally {
    clientDiagnostics?.stop();
    if (process.env.BENCHMARK_CHILD_STDERR_FILE) {
      await writeFile(process.env.BENCHMARK_CHILD_STDERR_FILE, stderr);
    }
    if (child.exitCode === null) await stopChild(child);
    agent.destroy();
    readinessAgent.destroy();
  }
}

async function main() {
  // Expected path comes from the actual input before any measured process runs.
  // Observed banners and invocation must independently satisfy that contract.
  const executionContract = benchmarkLane === "source"
    ? vjBenchmarkExecutionContract(app, await readFile(app)) : null;
  if (concurrencies.length === 0) {
    throw new Error("BENCHMARK_CONCURRENCIES must contain at least one positive integer");
  }
  if (!Number.isInteger(requests) || requests <= 0 || !Number.isInteger(rounds) || rounds <= 0) {
    throw new Error("BENCHMARK_REQUESTS and BENCHMARK_ROUNDS must be positive integers");
  }
  if ((mutationWorkload || postMutationWorkload || adminReadWorkload) && (!populatedFixture || !configuredRunRoot ||
      !["source", "program", "aot", "node-equivalent"].includes(benchmarkLane) || !process.env.BENCHMARK_WORKLOAD_PATHS)) {
    throw new Error("Authenticated VJ Blog workloads require a populated, harness-owned run root, source/program/AOT/Node lane and contract-owned paths");
  }
  if (benchmarkLane === "native") {
    throw new Error("BENCHMARK_VJBLOG_LANE=native is retired; use source or program on the maintained component-runtime path");
  }
  if (benchmarkLane === "linked") {
    await requireLinkedArtifact();
  }
  const results = [];
  const runRoot = configuredRunRoot ?? await mkdtemp(resolve(runRootParent, "vjblog-benchmark-"));
  const ownsRunRoot = configuredRunRoot === null;
  let failure = null;
  let preparedImage = preparedApiImageOverride;
  let preparedImagePreparationMs = null;
  let programArtifact = null;
  let aotArtifact = null;
  let aotArtifactIdentity = null;
  try {
    provisionSchema(runRoot);
    if (populatedFixture) {
      await seedResponseFixture(resolve(runRoot, "runtime/data/vjblog.db"));
    }
    if (benchmarkLane === "program") {
      programArtifact = resolve(runRoot, "api.vjp");
      execFileSync(vjBinary, ["build", app, "--emit", "program", "-o", programArtifact], {
        cwd: repoRoot,
        env: {
          ...process.env,
          PATH: benchmarkToolPath,
          VJ_ENV: "development",
          VJBLOG_ROOT: resolve(runRoot, "runtime"),
          VJBLOG_PACKAGE_ROOT: resolve(repoRoot, "vjblog"),
          VJ_RUN_CACHE: "0",
          VJ_RUN_USE_ADJACENT_ARTIFACT: "0",
        },
        stdio: "pipe",
      });
      await access(programArtifact);
    }
    if (benchmarkLane === "aot") {
      aotArtifact = resolve(runRoot, "api-aot.vjp");
      execFileSync(vjBinary, ["build", "--aot", "--emit", "program", app, "-o", aotArtifact], {
        cwd: repoRoot,
        env: {
          ...process.env,
          PATH: benchmarkToolPath,
          VJ_ENV: "development",
          VJBLOG_ROOT: resolve(runRoot, "runtime"),
          VJBLOG_PACKAGE_ROOT: resolve(repoRoot, "vjblog"),
          VJ_RUN_CACHE: "0",
          VJ_RUN_USE_ADJACENT_ARTIFACT: "0",
        },
        stdio: "pipe",
      });
      await access(aotArtifact);
      aotArtifactIdentity = inspectAotArtifact(aotArtifact);
    }
    if (benchmarkLane === "prepared") {
      if (preparedImage) {
        await requirePreparedImage(preparedImage);
      } else {
        const prepared = preparePreparedImage(runRoot);
        preparedImage = prepared.path;
        preparedImagePreparationMs = prepared.preparationMs;
      }
    }
    if (compareNode || inlineAb || functionBridgeAb || nativeForwardingAb || wideCallsAb || closuresAb || arrayFastPathAb || midTierAb || nodeDatabaseAb) {
      let sequence = 0;
      for (const concurrency of concurrencies) {
        for (let pair = 1; pair <= rounds; pair += 1) {
          const order = compareNode
            ? (pair % 2 === 1
              ? [{ lane: benchmarkLane }, { lane: "node-equivalent" }]
              : [{ lane: "node-equivalent" }, { lane: benchmarkLane }])
            : nodeDatabaseAb
            ? (pair % 2 === 1 ? ["sync", "workers"] : ["workers", "sync"]).map(mode => ({
              runtime: mode === "workers"
                ? "node-vjblog-equivalent-async-workers"
                : "node-vjblog-equivalent",
              nodeDatabaseMode: mode,
            }))
            : abOrder(pair);
          for (let position = 0; position < order.length; position += 1) {
            sequence += 1;
            const mode = order[position];
            results.push(await runRound(pair, runRoot, {
              ...mode,
              concurrency,
              sequence,
              preparedImage,
              programArtifact,
              aotArtifact,
              pairPosition: position + 1,
              pairOrder: order.map(entry => entry.runtime ?? entry.lane),
            }));
          }
        }
      }
    } else {
      let sequence = 0;
      for (const concurrency of concurrencies) {
        for (let round = 1; round <= rounds; round += 1) {
          sequence += 1;
          results.push(await runRound(round, runRoot, { concurrency, sequence, preparedImage, programArtifact, aotArtifact }));
        }
      }
    }
  } catch (error) {
    failure = error;
  }
  const comparativeTraceRun = tracePerformanceRequested && !captureTierTrace;
  const pairedSummary = compareNode && !captureClientDiagnostics &&
    (!diagnosticAdmission || comparativeTraceRun) ? Object.fromEntries(concurrencies.flatMap(concurrency => {
    const pairedResults = results.filter(result => result.concurrency === concurrency);
    const byPair = new Map();
    for (const result of pairedResults) {
      const entry = byPair.get(result.round) ?? {};
      entry[result.lane === "node-equivalent" ? "node" : "vj"] = result;
      byPair.set(result.round, entry);
    }
    const pairsByPath = groupPairsByVjExecutionPath(
      [...byPair.entries()].map(([pairId, pair]) => ({ pairId, ...pair })),
    );
    return [...pairsByPath.entries()].map(([pathKey, pathPairs]) => {
      const evaluatedPairs = qualifyBenchmarkPairs(pathPairs, requests, executionContract);
      const qualifiedPairs = evaluatedPairs.filter(pair => pair.qualified);
      const rejectedPairs = evaluatedPairs.filter(pair => !pair.qualified);
      const summarizeMetric = (metric, vjValue, nodeValue) => {
        const vj = summarizeSamples(qualifiedPairs.map(pair => vjValue(pair.vj)), {
          seed: statisticsSeed, bootstrapSamples,
        });
        const node = summarizeSamples(qualifiedPairs.map(pair => nodeValue(pair.node)), {
          seed: statisticsSeed, bootstrapSamples,
        });
        const vjOverNode = summarizePairedRatio(
          qualifiedPairs.map(pair => vjValue(pair.vj)),
          qualifiedPairs.map(pair => nodeValue(pair.node)),
          { seed: statisticsSeed, bootstrapSamples },
        );
        return {
          unit: metric === "throughputRequestsPerSecond" ? "requests/second" : "ms or bytes as named",
          qualifiedPairCount: qualifiedPairs.length,
          metricPairCount: vjOverNode.n,
          status: classifyRatioGate(metric, vjOverNode),
          vj,
          node,
          vjOverNode,
          ratioNote: "non-finite or missing metric observations are omitted; every included round pair has passed response and execution-path qualification",
        };
      };
      return [`${concurrency}:${pathKey}`, {
        concurrency,
        executionPath: pathKey,
        attemptedPairs: evaluatedPairs.length,
        qualifiedPairs: qualifiedPairs.length,
        rejectedPairs: rejectedPairs.map(pair => ({
          pairId: pair.pairId,
          rejectionReasons: pair.rejectionReasons,
        })),
        sampleGate: qualifiedPairs.length >= 10 ? "minimum-pair-count-met" : "diagnostic-only-fewer-than-10-qualified-pairs",
        metrics: {
          timeToReadyMs: summarizeMetric("timeToReadyMs", row => row.timeToReadyMs, row => row.timeToReadyMs),
          timeToAllPathsReadyMs: summarizeMetric("timeToAllPathsReadyMs", row => row.timeToAllPathsReadyMs, row => row.timeToAllPathsReadyMs),
          // Keep the first response after readiness as an independently
          // scored startup metric.  This is recorded on every round after
          // status/body/header validation and must remain separate from
          // listener readiness and all-path warmup timing.
          timeToFirstValidResponseMs: summarizeMetric("timeToFirstValidResponseMs", row => row.timeToFirstValidResponseMs, row => row.timeToFirstValidResponseMs),
          throughputRequestsPerSecond: summarizeMetric("throughputRequestsPerSecond", row => row.throughputRequestsPerSecond, row => row.throughputRequestsPerSecond),
          latencyP95Ms: summarizeMetric("latencyP95Ms", row => row.latencyMs?.p95, row => row.latencyMs?.p95),
          cpuMsPerValidatedResponse: summarizeMetric("cpuMsPerValidatedResponse", row => row.cpuMsPerValidatedResponse, row => row.cpuMsPerValidatedResponse),
          rssBytesAtEnd: summarizeMetric("rssBytesAtEnd", row => row.rssBytes, row => row.rssBytes),
          ...(processObserver ? {
            cpuThroughFirstValidHealthMs: summarizeMetric("cpuThroughFirstValidHealthMs", row => row.cpuThroughFirstValidHealthMs, row => row.cpuThroughFirstValidHealthMs),
            cpuThroughAllPathsReadyMs: summarizeMetric("cpuThroughAllPathsReadyMs", row => row.cpuThroughAllPathsReadyMs, row => row.cpuThroughAllPathsReadyMs),
            peakRssBytesThroughLoad: summarizeMetric("peakRssBytesThroughLoad", row => row.peakRssBytesThroughLoad, row => row.peakRssBytesThroughLoad),
            peakRssBytesBeforeShutdown: summarizeMetric("peakRssBytesBeforeShutdown", row => row.peakRssBytesBeforeShutdown, row => row.peakRssBytesBeforeShutdown),
          } : {}),
        },
      }];
    });
  })) : null;
  const report = {
    processObserverAdmission,
    schema: "vjblog-api-baseline/v1",
    sqliteProfile,
    acquisitionKind: captureClientDiagnostics ? "instrumented-client-diagnostic"
      : tracePerformanceRequested && !captureTierTrace ? "trace-performance-comparative"
      : diagnosticAdmission ? "trace-admission-diagnostic"
      : "comparative-benchmark",
    performanceScoringEnabled: !captureClientDiagnostics &&
      (!diagnosticAdmission || (tracePerformanceRequested && !captureTierTrace)),
    applicationObserver: applicationObserverLibrary ? {
      library: resolve(applicationObserverLibrary),
      prefix: resolve(applicationObserverPrefix),
      boundary: "measured-application-child-environment",
      performanceScoringEnabled: false,
    } : null,
    generatedAt: new Date().toISOString(),
    nodeVersion: process.version,
    vjBinary,
    vjBuildInfo,
    expectedVjSolution: process.env.BENCHMARK_EXPECTED_VJ_SOLUTION ?? null,
    artifactConfiguration: process.env.VJ_ARTIFACT_ROOT
      ? "caller-supplied"
      : (process.env.VJ_ARTIFACT_CONFIGURATION ?? "ReleaseFast"),
    application: app,
    provisioning: {
      migration: schemaMigrator,
      migrationCommand: [schemaMigrationCommand.executable, ...schemaMigrationCommand.args],
      migrationSource: migrateApp,
      timing: "read-only current-schema check or independent schema-migrator execution before the sweep; excluded from timeToReady; processes share the isolated runtime database",
    },
    workload: {
      profile: workloadProfile,
      paths: mutationWorkload ? ["PATCH /api/v1/admin/categories/:id"] : postMutationWorkload ? ["PATCH /api/v1/admin/posts/:id"]
        : (adminReadWorkload
          ? (workloadPathsExplicit ? workloadPaths : adminReadPaths).map(path => `GET ${path}`)
          : workloadPaths.map(path => `GET ${path}`)),
      warmup: mutationWorkload || postMutationWorkload ? "normal login and one qualified PATCH per client after first /health; excluded from sustained timing"
        : adminReadWorkload ? "normal login and one qualified authenticated admin read per path after first /health; excluded from sustained timing"
        : "one validated ordinary request per path after first /health readiness; excluded from sustained throughput and CPU sampling",
      concurrencies,
      keepAlive,
      dataset: mutationWorkload ? mutationDataset : postMutationWorkload ? "authenticated-post-edit-v1" : adminReadWorkload ? "authenticated-admin-read-fixture-v1" : populatedFixture ? "populated-response-contract-v2" : "migration-only",
      persistenceValidation: mutationWorkload || postMutationWorkload ? "exact per-client DB state before and after graceful shutdown" : "read-only fixture",
      bodyValidation: populatedFixture ? "every response after load timing" : "none",
      headerValidation: populatedFixture
        ? "every response on arrival; security, request ID, cache, JSON content type, same-origin policy"
        : "none",
      statusValidation: mutationWorkload || postMutationWorkload || adminReadWorkload ? "every authenticated workload response is exactly 200"
        : populatedFixture ? "exact fixture status per path (including expected 404)" : "2xx only",
    },
    lane: benchmarkLane,
    compareNode,
    promotionControls: {
      baselineTier: process.env.VJ_VM_BASELINE_TIER ?? null,
      midTier: process.env.VJ_VM_MID_TIER ?? null,
      tracePerformanceRequested,
      validatedPromotionPreload,
      traceRequested: Boolean(process.env.BENCHMARK_TIER_TRACE === "1"),
    },
    sampling: {
      requestedPairsPerConcurrency: rounds,
      bootstrapSamples,
      confidenceInterval: "95% percentile bootstrap interval for the median; deterministic PRNG",
      seed: statisticsSeed,
      pairOrder: "alternating VJ-first and Node-first by pair index",
      fullApplicationEquivalence: "not established: Node handlers cover all registered routes, but complete cross-runtime differential parity is incomplete; sampled-route results are diagnostic only",
      crossRuntimeResponseContract: compareNode
        ? "each qualified pair must have identical status, body, and application-header digest for every requested path"
        : "not compared",
    },
    pairedSummary,
    performanceSummarySuppressed: diagnosticAdmission &&
      !(tracePerformanceRequested && !captureTierTrace),
    performanceSummarySuppressionReason: diagnosticAdmission &&
      !(tracePerformanceRequested && !captureTierTrace)
      ? "cost-profile instrumentation is admission-only unless trace performance runs keep tier trace I/O disabled"
      : null,
    nodeDatabaseMode: benchmarkLane !== "node-equivalent" ? null
      : nodeDatabaseAb ? "counterbalanced-sync-workers"
      : nodeDatabaseMode,
    sourceCacheEnabled,
    sourceLazyBytecodePolicy: benchmarkLane !== "source" ? null
      : sourceLazyBytecodeOverride === undefined ? "runtime-default"
      : sourceLazyBytecodeOverride === "1" ? "forced-lazy" : "forced-eager",
    nativeApiBinary: benchmarkLane === "native" ? nativeApiBinary : null,
    linkedApiArtifact: benchmarkLane === "linked" ? linkedApiArtifact : null,
    aotProgramArtifact: benchmarkLane === "aot" ? aotArtifact : null,
    aotArtifactIdentity,
    preparedApiImage: benchmarkLane === "prepared" ? preparedImage : null,
    preparedImageSource: benchmarkLane !== "prepared" ? null
      : preparedApiImageOverride ? "caller-supplied"
      : "built-from-current-source",
    preparedImagePreparationMs: benchmarkLane === "prepared" ? preparedImagePreparationMs : null,
    inlineAb: inlineAb ? {
      enabled: true,
      seed: inlineAbSeed,
      definition: "paired ReleaseFast source listeners with deterministic randomized inline-off/on order",
    } : { enabled: false },
    functionBridgeAb: functionBridgeAb ? {
      enabled: true,
      seed: inlineAbSeed,
      definition: "paired ReleaseFast source listeners with deterministic randomized function-value bridge off/on order",
    } : { enabled: false },
    nativeForwardingAb: nativeForwardingAb ? {
      enabled: true,
      seed: inlineAbSeed,
      definition: "paired ReleaseFast source listeners with deterministic randomized guarded native forwarding off/on order",
    } : { enabled: false },
    wideCallsAb: wideCallsAb ? {
      enabled: true,
      seed: inlineAbSeed,
      definition: "paired ReleaseFast source listeners with deterministic randomized wide-call baseline off/on order",
    } : { enabled: false },
    closuresAb: closuresAb ? {
      enabled: true,
      seed: inlineAbSeed,
      definition: "paired ReleaseFast source listeners with deterministic randomized closure baseline off/on order",
    } : { enabled: false },
    arrayFastPathAb: arrayFastPathAb ? {
      enabled: true,
      seed: inlineAbSeed,
      closureTier: arrayFastPathClosures,
      definition: "paired ReleaseFast source listeners with an explicit closure-tier state and deterministic randomized array-fast-path off/on order",
    } : { enabled: false },
    midTierAb: midTierAb ? {
      enabled: true,
      seed: inlineAbSeed,
      definition: "paired ReleaseFast ordinary default vj run listeners with deterministic randomized feedback SSA mid-tier off/on order",
    } : { enabled: false },
    definitions: {
      coldCache: "a new temporary runtime and empty VJ_RUN_CACHE_DIR",
      warmCache: "a new process using the same source and the same temporary run-cache directory",
      keepAlive: "BENCHMARK_HTTP_KEEP_ALIVE=0 disables the client agent's connection reuse; the default is true",
      timeToReady: "child spawn to first qualified GET /health response; populated workloads require exact fixture status, headers and body before the boundary; includes database/schema bootstrap",
      timeToListenerReady: "runtime startup trace elapsed time to listener.ready; null when the runtime does not emit a trace",
      timeToStartupEnd: "deprecated; startup.end is a shutdown marker and is never used as startup latency",
      timeToShutdownMarker: "runtime trace elapsed time to the process shutdown marker startup.end",
      processResources: processObserver
        ? "Darwin read-only task CPU ticks and kernel RSS high-water marks; queries outside load timing; raw identity/timebase/query brackets retained"
        : "disabled; load CPU uses rounded ps time and rssBytes samples end RSS",
      cpuThroughFirstValidHealth: "cumulative server user+system CPU queried after the exact first qualified health response; readinessContract and raw response retained; includes readiness traffic and observation lag",
      cpuThroughAllPathsReady: "cumulative server CPU queried after all routes qualify; includes auth/warmup traffic and observation lag",
      peakRssBytesThroughLoad: "kernel RSS high-water mark queried after measured load; includes startup; excludes later shutdown spikes",
      peakRssBytesBeforeShutdown: "kernel RSS high-water mark after body/persistence qualification and before shutdown; complete lifetime peak remains unmeasured",
      clientLoadDiagnostics: captureClientDiagnostics
        ? "instrumented client CPU, event-loop and GC windows; not a comparative score" : "disabled",
      tierTrace: captureTierTrace ? "enabled" : "disabled to avoid diagnostic file-I/O bias",
      startupTrace: captureStartupTrace
        ? "enabled; per-event JSONL flush can perturb short startup measurements"
        : "disabled; use a profiled rerun for phase breakdowns",
      publicationWaitMs: "time after listener shutdown waiting for the detached artifact producer to release its lock; excluded from timeToReadyMs",
    },
    failure: failure?.message ?? null,
    ...(keepRunRoot ? { runRoot } : {}),
    results,
  };
  await writeFile(outputPath, `${JSON.stringify(report, null, 2)}\n`);
  if (!keepRunRoot && ownsRunRoot) await rm(runRoot, { recursive: true, force: true });
  const consoleResults = compareNode
    ? { pairedSummary, results: results.map(result => ({
        round: result.round,
        lane: result.lane,
        pairPosition: result.pairPosition,
        timeToReadyMs: result.timeToReadyMs,
        throughputRequestsPerSecond: result.throughputRequestsPerSecond,
        latencyP95Ms: result.latencyMs.p95,
        cpuMsPerValidatedResponse: result.cpuMsPerValidatedResponse,
        rssBytes: result.rssBytes,
        equivalenceValidated: result.equivalenceValidated,
      })) }
    : inlineAb || functionBridgeAb || nativeForwardingAb || wideCallsAb || closuresAb || arrayFastPathAb || midTierAb
    ? results.map(result => ({
        round: result.round,
        runtime: result.runtime,
        pairPosition: result.pairPosition,
        timeToReadyMs: result.timeToReadyMs,
        throughputRequestsPerSecond: result.throughputRequestsPerSecond,
        latencyP50Ms: result.latencyMs.p50,
        latencyP95Ms: result.latencyMs.p95,
        baselineTierEvents: result.baselineTierTrace?.eventCounts ?? null,
        baselineTierCompileMs: result.baselineTierTrace?.totalCompileMs ?? null,
        midTierCompileMs: result.baselineTierTrace?.midTierCompileMs ?? null,
        tierDeoptCount: result.baselineTierTrace?.deoptCount ?? null,
        shutdownForced: result.shutdownForced,
        childExitCode: result.childExitCode,
        childSignalCode: result.childSignalCode,
      }))
    : results;
  console.log(JSON.stringify({ outputPath, results: consoleResults }, null, 2));
  if (failure) throw failure;
  if (requireGracefulShutdown && results.some(result =>
    result.shutdownForced || result.childExitCode !== 0 || result.childSignalCode !== null,
  )) {
    throw new Error("VJBlog graceful-shutdown gate failed");
  }
}

main().catch(error => {
  console.error(error.stack ?? error.message);
  process.exitCode = 1;
});
