#!/usr/bin/env node
// VJ-only ordinary-product steady-state diagnostic. This intentionally has no
// Node lane and no runtime selector: it validates the same HTTP contract while
// separating warmup/promotion from measured source-lane requests.
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { createHash } from "node:crypto";
import { monitorEventLoopDelay, performance } from "node:perf_hooks";
import { copyFile, mkdir, readFile, writeFile, mkdtemp } from "node:fs/promises";
import { dirname, join, resolve } from "node:path";
import { validateFixtureHeaders, validateFixtureResponse } from "./vjblog_response_contract.mjs";

const root = resolve(new URL("../..", import.meta.url).pathname);
const paths = ["/health", "/api/posts", "/api/metadata"];
const sha256 = async path => createHash("sha256").update(await readFile(path)).digest("hex");
const percentile = (values, p) => {
  const sorted = [...values].sort((a, b) => a - b);
  return sorted[Math.min(sorted.length - 1, Math.floor(sorted.length * p))];
};
const sleep = ms => new Promise(resolve_ => setTimeout(resolve_, ms));

async function request(port, path) {
  const started = performance.now();
  const response = await fetch(`http://127.0.0.1:${port}${path}`);
  const headersReceived = performance.now();
  const body = await response.text();
  const bodyRead = performance.now();
  const headers = [];
  for (const [name, value] of response.headers) headers.push(name, value);
  validateFixtureHeaders(path, headers);
  validateFixtureResponse(path, body, response.status);
  const validated = performance.now();
  return {
    totalMs: validated - started,
    headersWaitMs: headersReceived - started,
    bodyReadMs: bodyRead - headersReceived,
    validationMs: validated - bodyRead,
  };
}

function summarize(values) {
  const mean = values.reduce((sum, value) => sum + value, 0) / values.length;
  const variance = values.reduce((sum, value) => sum + (value - mean) ** 2, 0)
    / Math.max(1, values.length - 1);
  return {
    mean,
    sd: Math.sqrt(variance),
    p50: percentile(values, .5),
    p95: percentile(values, .95),
    p99: percentile(values, .99),
    max: Math.max(...values),
  };
}

function finiteMilliseconds(nanoseconds) {
  return Number.isFinite(nanoseconds) ? nanoseconds / 1e6 : null;
}

async function ready(port, child, stderr) {
  const deadline = Date.now() + 30_000;
  while (Date.now() < deadline) {
    if (child.exitCode !== null) {
      throw new Error(`VJ exited before readiness: ${child.exitCode}\n${stderr().slice(-4096)}`);
    }
    try {
      await request(port, "/health");
      return;
    } catch {
      await sleep(20);
    }
  }
  throw new Error("VJ readiness timeout");
}

async function round(config, index) {
  const directory = await mkdtemp(join(config.output, `round-${index}-`));
  const runtime = join(directory, "runtime");
  const database = join(runtime, "data", "vjblog.db");
  await mkdir(join(runtime, "data"), { recursive: true });
  await copyFile(config.seed, database);
  const before = await sha256(database);
  const port = config.portBase + index;
  const env = {
    ...process.env,
    VJ_ENV: "development",
    VJBLOG_ROOT: runtime,
    VJBLOG_PACKAGE_ROOT: config.packageRoot,
    VJBLOG_PORT: String(port),
    VJBLOG_CORS_ORIGIN: "",
    VJBLOG_REQUEST_LOG: "0",
    VJBLOG_RATE_LIMIT_ENABLED: "0",
    VJBLOG_RATE_LIMIT_MAX_REQUESTS: "0",
    VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS: "0",
    VJ_RUN_USE_ADJACENT_ARTIFACT: "0",
  };
  // This runner measures the ordinary product path. Do not inherit runtime
  // profiling switches from the caller's shell; startup tracing remains an
  // explicit opt-in through VJ_STARTUP_TRACE_DIR above.
  for (const name of [
    "VJBLOG_SQLITE_PROFILE",
    "VJ_HTTP_PROFILE",
    "VJ_HTTP_PROFILE_WINDOW_REQUESTS",
    "VJ_COMPONENT_COST_PROFILE_FILE",
    "VJ_CPP_AOT_PREPARATION_PROFILE_FILE",
    "VJ_CPP_CODE_PROFILE_FILE",
    "VJ_CPP_SQLITE_COST_PROFILE_FILE",
    "VJ_CPP_VALUE_FLOW_PROFILE_FILE",
    "VJ_STARTUP_TRACE_FILE",
    "VJ_STARTUP_TRACE_VERBOSE",
  ]) delete env[name];
  if (process.env.VJ_STARTUP_TRACE_DIR) {
    env.VJ_STARTUP_TRACE_FILE = join(process.env.VJ_STARTUP_TRACE_DIR, `round-${index}.jsonl`);
    env.VJ_STARTUP_TRACE_MAX_BYTES = process.env.VJ_STARTUP_TRACE_MAX_BYTES ?? "4194304";
    env.VJ_STARTUP_TRACE_MAX_EVENTS = process.env.VJ_STARTUP_TRACE_MAX_EVENTS ?? "32768";
  }
  if (config.httpProfile) {
    env.VJ_HTTP_PROFILE = "1";
    env.VJ_HTTP_PROFILE_WINDOW_REQUESTS = String(config.requests);
  }
  const child = spawn(config.binary, ["run", join(config.packageRoot, "api.vj")], {
    cwd: root, env, stdio: ["ignore", "pipe", "pipe"],
  });
  let stderr = "";
  child.stderr.on("data", bytes => { stderr += bytes.toString(); });
  const started = performance.now();
  await ready(port, child, () => stderr);
  const readyMs = performance.now() - started;
  for (let i = 0; i < config.warmup; i++) await request(port, paths[i % paths.length]);
  const samples = [];
  const observeClientEventLoop = process.env.VJ_CLIENT_EVENT_LOOP_PROFILE === "1";
  const eventLoopDelay = observeClientEventLoop
    ? monitorEventLoopDelay({ resolution: 1 }) : null;
  eventLoopDelay?.enable();
  const eventLoopUtilizationStart = observeClientEventLoop
    ? performance.eventLoopUtilization() : null;
  let next = 0;
  const worker = async () => {
    while (true) {
      const current = next++;
      if (current >= config.requests) return;
      samples.push(await request(port, paths[current % paths.length]));
    }
  };
  await Promise.all(Array.from({ length: config.concurrency }, worker));
  const eventLoopUtilization = eventLoopUtilizationStart
    ? performance.eventLoopUtilization(eventLoopUtilizationStart) : null;
  eventLoopDelay?.disable();
  child.kill("SIGTERM");
  await new Promise((resolve_, reject) => {
    const timer = setTimeout(() => reject(new Error("VJ shutdown timeout")), 10_000);
    child.once("exit", (code, signal) => {
      clearTimeout(timer);
      if (code === 0) resolve_(); else reject(new Error(`VJ shutdown ${code} ${signal}`));
    });
  });
  const after = await sha256(database);
  assert.equal(after, before, "ordinary read workload changed database");
  const allHttpProfileLines = stderr.split("\n")
    .filter(line => line.startsWith("[VJ_HTTP_PROFILE]"));
  const shutdownProfileLines = allHttpProfileLines.filter(line =>
    line.includes("owner=component-http-transport")
      || line.includes("owner_cpu_avg_ms=")
      || line.includes("owner_dispatch_cpu_avg_ms=")
      || line.includes("owner_checkpoint_cpu_avg_ms=")
      || line.includes("owner_materialization_cpu_avg_ms=")
      || line.includes("poll_start_to_submit_max_ms=")
      || line.includes("dequeue_to_commit_max_ms=")
      || line.includes("callback_to_commit_max_ms=")
      || line.includes("request_span_sample_count="));
  const httpProfileLines = [...new Set([
    ...allHttpProfileLines.slice(-128),
    ...shutdownProfileLines,
  ])].slice(-256);
  const totalMs = samples.map(sample => sample.totalMs);
  const result = {
    round: index,
    readyMs,
    requests: samples.length,
    concurrency: config.concurrency,
    warmupRequests: config.warmup,
    latencyMs: summarize(totalMs),
    clientPhaseMs: {
      headersWait: summarize(samples.map(sample => sample.headersWaitMs)),
      bodyRead: summarize(samples.map(sample => sample.bodyReadMs)),
      responseValidation: summarize(samples.map(sample => sample.validationMs)),
    },
    clientEventLoop: {
      instrumented: observeClientEventLoop,
      eventLoopUtilization: eventLoopUtilization?.utilization ?? null,
      activeMs: eventLoopUtilization?.active ?? null,
      idleMs: eventLoopUtilization?.idle ?? null,
      delaySamples: eventLoopDelay?.count ?? 0,
      delayMs: eventLoopDelay ? {
        mean: finiteMilliseconds(eventLoopDelay.mean),
        sd: finiteMilliseconds(eventLoopDelay.stddev),
        p50: finiteMilliseconds(eventLoopDelay.percentile(50)),
        p95: finiteMilliseconds(eventLoopDelay.percentile(95)),
        p99: finiteMilliseconds(eventLoopDelay.percentile(99)),
        max: finiteMilliseconds(eventLoopDelay.max),
      } : null,
    },
    databaseUnchanged: true,
    stderrSha256: createHash("sha256").update(stderr).digest("hex"),
    httpProfileLines,
  };
  await writeFile(join(directory, "round.json"), `${JSON.stringify(result, null, 2)}\n`);
  return result;
}

const args = new Map();
for (let i = 2; i < process.argv.length; i += 2) args.set(process.argv[i], process.argv[i + 1]);
const number = (name, fallback) => Number(args.get(name) ?? fallback);
const config = {
  binary: resolve(args.get("--binary")),
  packageRoot: resolve(process.env.VJBLOG_PACKAGE_ROOT ?? join(root, "vjblog")),
  seed: resolve(args.get("--seed")),
  output: resolve(args.get("--output")),
  rounds: number("--rounds", 10),
  requests: number("--requests", 4096),
  warmup: number("--warmup", 2048),
  concurrency: number("--concurrency", 16),
  portBase: number("--port-base", 43100),
  httpProfile: args.get("--http-profile") === "true",
};
assert.ok(config.binary && config.seed && config.output);
assert.ok(config.rounds > 0 && config.requests > 0 && config.warmup >= 0 && config.concurrency > 0);
const targetMatch = config.binary.match(/\/targets\/([^/]+)\//);
assert.ok(targetMatch, "benchmark binary is outside a target-isolated artifact root");
const binaryTarget = targetMatch[1];
const binaryArtifactRoot = resolve(dirname(config.binary), "..");
const buildReceiptPath = join(binaryArtifactRoot, "CPP-BUILD.json");
const buildReceipt = JSON.parse(await readFile(buildReceiptPath, "utf8"));
assert.equal(resolve(buildReceipt.contentRoot), binaryArtifactRoot,
  "artifact root was relocated from the producer's checked content root");
if (process.env.VJ_ARTIFACT_ROOT) {
  assert.equal(resolve(process.env.VJ_ARTIFACT_ROOT), binaryArtifactRoot,
    "VJ_ARTIFACT_ROOT does not match the benchmark binary's artifact root");
}
if (process.env.VJ_TARGET_TRIPLE) {
  assert.equal(process.env.VJ_TARGET_TRIPLE, binaryTarget,
    "explicit target triple does not match the benchmark binary artifact root");
}
await mkdir(config.output, { recursive: true });
const rounds = [];
for (let index = 1; index <= config.rounds; index++) rounds.push(await round(config, index));
const mean = values => values.reduce((sum, value) => sum + value, 0) / values.length;
const p95 = rounds.map(row => row.latencyMs.p95);
const p95Mean = mean(p95);
const p95Sd = Math.sqrt(p95.reduce((sum, value) => sum + (value - p95Mean) ** 2, 0) / (p95.length - 1));
const t95 = rounds.length >= 30 ? 2.045 : rounds.length >= 10 ? 2.262 : 4.303;
const clientPhaseP95 = Object.fromEntries(
  ["headersWait", "bodyRead", "responseValidation"].map(phase => {
    const values = rounds.map(row => row.clientPhaseMs[phase].p95);
    const phaseMean = mean(values);
    const phaseSd = Math.sqrt(values.reduce((sum, value) => sum + (value - phaseMean) ** 2, 0)
      / (values.length - 1));
    return [phase, {
      mean: phaseMean,
      sd: phaseSd,
      roundValues: values,
      ci95: [phaseMean - t95 * phaseSd / Math.sqrt(values.length),
        phaseMean + t95 * phaseSd / Math.sqrt(values.length)],
    }];
  }),
);
const report = {
  schema: "vj.arm64.vj-only-steady-state-p95-diagnostic.v1",
  recordedAt: new Date().toISOString(),
  status: "passed-exploratory-current-producer",
  target: binaryTarget,
  producerSha256: await sha256(config.binary),
  fixture: { path: config.seed, sha256: await sha256(config.seed) },
  lane: "source",
  phase: "post-warmup steady-state",
  runtimeDiagnostics: config.httpProfile ? "explicit HTTP transport profiling enabled" : "disabled",
  nodeComparison: "not run",
  command: process.argv.slice(1),
  rounds,
  summary: {
    p95Ms: { mean: p95Mean, roundValues: p95, ci95: [p95Mean - t95 * p95Sd / Math.sqrt(p95.length), p95Mean + t95 * p95Sd / Math.sqrt(p95.length)] },
    p99MsMean: mean(rounds.map(row => row.latencyMs.p99)),
    clientPhaseP95Ms: clientPhaseP95,
    clientEventLoopDelayP99MsByRound: rounds.map(row => row.clientEventLoop.delayMs?.p99 ?? null),
    clientEventLoopUtilizationByRound: rounds.map(row => row.clientEventLoop.eventLoopUtilization ?? null),
    requestsPerRound: config.requests,
    concurrency: config.concurrency,
    warmupRequests: config.warmup,
  },
  validation: { responses: "all bodies, headers and status validated", databaseEffects: "database unchanged", shutdown: "clean" },
  performanceCredit: "none until acceptance-sized matched cohort",
};
await writeFile(join(config.output, "report.json"), `${JSON.stringify(report, null, 2)}\n`);
console.log(JSON.stringify(report, null, 2));
