import assert from "node:assert/strict";
import { spawn, execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { closeSync, existsSync, openSync, readFileSync, readSync } from "node:fs";
import { copyFile, mkdir, mkdtemp, readFile, writeFile } from "node:fs/promises";
import http from "node:http";
import { basename, dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { gzip, gunzip } from "node:zlib";
import { promisify } from "node:util";
import { DatabaseSync } from "node:sqlite";
import { createRequire } from "node:module";
import os from "node:os";
import { nativeServerPortPlan, withServerPortLease } from "./server_port_plan.mjs";
import { prepareProcessResourceObserver, readProcessCpuTimeMs, readProcessResourceSnapshot, summarizeProcessCpu,
  validateProcessResourceSequence } from "./process_metrics.mjs";
import { requireCollectorExecution, requireNodeExecution } from "./node_execution_contract.mjs";
import { qualifyHealthReadiness, seedResponseFixture, validateFixtureHeaders, validateFixtureResponse } from "./vjblog_response_contract.mjs";
import { adminReadCredentials, adminReadPaths, resetAdminReadFixture, validateAdminReadResponse } from "./vjblog_admin_read_contract.mjs";
import { mutationCredentials, mutationRequest, postMutationRequest, resetMutationFixture, resetPostMutationFixture,
  validateMutationBody, validateMutationPersistence, validateMutationPublicRead, validatePostMutationBody, validatePostMutationPersistence } from "./vjblog_mutation_contract.mjs";
import { parseDatabaseAsyncProfile, prepareSqliteFixture, qualifySqliteProfile } from "./sqlite_profile_contract.mjs";

const compress = promisify(gzip);
const decompress = promisify(gunzip);
const dependency = createRequire(new URL("../../benchmarks/http/package.json", import.meta.url));
const scriptPath = fileURLToPath(import.meta.url);
const repoRoot = resolve(dirname(scriptPath), "../..");
const childWorkingDirectory = resolve(process.env.BENCHMARK_WORKING_DIRECTORY ?? repoRoot);
const nodeApplication = resolve(repoRoot, "benchmarks/http/nodeVjblogExpressEquivalentServer.mjs");
const lanes = ["source", "program", "aot", "node-equivalent"];
const profiles = ["public-read", "public-search", "admin-read", "category-edit", "post-edit"];
const maxResponseReplayBytes = 128 * 1024 * 1024;
const maxHostProcessRows = 256;
const acceptedSettings = new Set(["BENCHMARK_MODE", "BENCHMARK_WORKLOAD_PROFILE", "BENCHMARK_OUTPUT", "BENCHMARK_RUN_ROOT_PARENT", "BENCHMARK_ARTIFACT_ROOT", "BENCHMARK_SOURCE_ROOT",
  "BENCHMARK_WORKING_DIRECTORY",
  "BENCHMARK_EVIDENCE_REPOSITORY",
  "BENCHMARK_REQUESTS", "BENCHMARK_ROUNDS", "BENCHMARK_CONCURRENCIES", "BENCHMARK_PROMOTION_PRELOAD_MS", "BENCHMARK_LANES", "BENCHMARK_FIXTURE_MANIFEST",
  "BENCHMARK_STARTUP_TRACE_DIR", "BENCHMARK_STARTUP_TRACE_MAX_BYTES", "BENCHMARK_CPP_CODE_PROFILE_DIR", "BENCHMARK_COMPONENT_COST_PROFILE_DIR",
  "BENCHMARK_PROCESS_METRICS_OBSERVER", "BENCHMARK_SQLITE_DIAGNOSTICS", "BENCHMARK_CRANELIFT_CODE_PROFILE_DIR"]);
const now = () => process.hrtime.bigint();
const milliseconds = (start, end = now()) => Number(end - start) / 1e6;
const pause = duration => new Promise(done => setTimeout(done, duration));
const sha = bytes => createHash("sha256").update(bytes).digest("hex");
const persist = (path, value) => writeFile(path, `${JSON.stringify(value)}\n`, { flag: "wx" });

function hostSnapshot() {
  const cpuTimes = { user: 0, nice: 0, sys: 0, idle: 0, irq: 0 };
  for (const cpu of os.cpus()) for (const key of Object.keys(cpuTimes)) cpuTimes[key] += cpu.times[key];
  return { capturedAtUtc: new Date().toISOString(), loadAverage: os.loadavg(), freeMemoryBytes: os.freemem(),
    totalMemoryBytes: os.totalmem(), cpuTimesMs: cpuTimes };
}

function hostDelta(before, after) {
  const cpuDeltaMs = Object.fromEntries(Object.keys(before.cpuTimesMs).map(key =>
    [key, after.cpuTimesMs[key] - before.cpuTimesMs[key]]));
  const elapsedCpuMs = Object.values(cpuDeltaMs).reduce((sum, value) => sum + value, 0);
  const idlePercent = elapsedCpuMs > 0 ? cpuDeltaMs.idle / elapsedCpuMs * 100 : null;
  return { intervalStartUtc: before.capturedAtUtc, intervalEndUtc: after.capturedAtUtc,
    loadAverageStart: before.loadAverage, loadAverageEnd: after.loadAverage,
    freeMemoryStartBytes: before.freeMemoryBytes, freeMemoryEndBytes: after.freeMemoryBytes,
    cpuDeltaMs, aggregateBusyPercent: idlePercent === null ? null : 100 - idlePercent };
}

function parsePsCpuTime(value) {
  const fields = String(value).split(":");
  if (fields.length !== 2 && fields.length !== 3) return null;
  const seconds = Number(fields.at(-1));
  const minutes = Number(fields.at(-2));
  const hours = fields.length === 3 ? Number(fields[0]) : 0;
  if (![seconds, minutes, hours].every(Number.isFinite) || seconds < 0 || seconds >= 60 ||
      minutes < 0 || (fields.length === 3 && minutes >= 60) || hours < 0) return null;
  return hours * 3600 + minutes * 60 + seconds;
}

export function parseHostProcessSnapshot(text, capturedAtUtc = new Date().toISOString(), requiredPids = []) {
  const processes = [];
  for (const line of String(text).split("\n")) {
    const match = line.trim().match(/^(\d+)\s+(\d+)\s+([\d.]+)\s+(\d+)\s+(\S+)\s+(\S+)\s+(.+)$/);
    if (!match) continue;
    const [, rawPid, rawPpid, rawCpuPercent, rawRssKb, elapsed, rawCpuTime, command] = match;
    const pid = Number(rawPid), ppid = Number(rawPpid), lifetimeCpuPercent = Number(rawCpuPercent);
    const rssBytes = Number(rawRssKb) * 1024, cpuTimeSeconds = parsePsCpuTime(rawCpuTime);
    if (!Number.isSafeInteger(pid) || !Number.isSafeInteger(ppid) || !Number.isFinite(lifetimeCpuPercent) ||
        !Number.isSafeInteger(rssBytes) || pid <= 0 || ppid < 0 || lifetimeCpuPercent < 0 ||
        rssBytes < 0 || cpuTimeSeconds === null) continue;
    processes.push({ pid, ppid, lifetimeCpuPercent, rssBytes, elapsed, cpuTimeSeconds,
      command: command.trim().slice(0, 96) });
  }
  processes.sort((left, right) => right.lifetimeCpuPercent - left.lifetimeCpuPercent || left.pid - right.pid);
  const retained = new Map(processes.slice(0, maxHostProcessRows).map(process => [process.pid, process]));
  for (const pid of requiredPids) {
    const required = processes.find(process => process.pid === pid);
    if (required) retained.set(pid, required);
  }
  const retainedProcesses = [...retained.values()].sort((left, right) => right.lifetimeCpuPercent - left.lifetimeCpuPercent || left.pid - right.pid);
  return { capturedAtUtc, processCount: processes.length, retainedTopCount: Math.min(maxHostProcessRows, processes.length),
    requiredPids: requiredPids.filter(pid => processes.some(process => process.pid === pid)),
    omittedProcessCount: Math.max(0, processes.length - retainedProcesses.length), processes: retainedProcesses };
}

export function compareHostProcessSnapshots(before, after) {
  const previous = new Map(before.processes.map(process => [process.pid, process]));
  const requiredPids = new Set([...(before.requiredPids ?? []), ...(after.requiredPids ?? [])]);
  const cpuDeltas = [];
  for (const process of after.processes) {
    const prior = previous.get(process.pid);
    if (!prior || prior.command !== process.command || process.cpuTimeSeconds < prior.cpuTimeSeconds) continue;
    cpuDeltas.push({ pid: process.pid, ppid: process.ppid, command: process.command,
      cpuTimeDeltaSeconds: process.cpuTimeSeconds - prior.cpuTimeSeconds,
      rssBeforeBytes: prior.rssBytes, rssAfterBytes: process.rssBytes,
      lifetimeCpuPercentBefore: prior.lifetimeCpuPercent, lifetimeCpuPercentAfter: process.lifetimeCpuPercent });
  }
  cpuDeltas.sort((left, right) => right.cpuTimeDeltaSeconds - left.cpuTimeDeltaSeconds || left.pid - right.pid);
  const retained = new Map(cpuDeltas.slice(0, maxHostProcessRows).map(process => [process.pid, process]));
  for (const process of cpuDeltas) if (requiredPids.has(process.pid)) retained.set(process.pid, process);
  const retainedDeltas = [...retained.values()].sort((left, right) =>
    right.cpuTimeDeltaSeconds - left.cpuTimeDeltaSeconds || left.pid - right.pid);
  return { intervalStartUtc: before.capturedAtUtc, intervalEndUtc: after.capturedAtUtc,
    matchedProcessCount: cpuDeltas.length, retainedDeltaCount: retainedDeltas.length,
    omittedDeltaCount: Math.max(0, cpuDeltas.length - retainedDeltas.length),
    requiredPids: [...requiredPids].filter(pid => retained.has(pid)), topCpuTimeDeltas: retainedDeltas };
}

function hostProcessSnapshot(requiredPids) {
  const output = execFileSync("ps", ["-A", "-o", "pid=", "-o", "ppid=", "-o", "%cpu=", "-o", "rss=",
    "-o", "etime=", "-o", "time=", "-o", "comm="], { encoding: "utf8", timeout: 5000, maxBuffer: 4 * 1024 * 1024 });
  return parseHostProcessSnapshot(output, new Date().toISOString(), requiredPids);
}

export function configuration(environment) {
  for (const key of Object.keys(environment)) {
    assert.ok(!key.startsWith("BENCHMARK_") || acceptedSettings.has(key), `Unsupported acquisition setting: ${key}`);
    // Startup tracing is observational only: it cannot select a tier or alter
    // the workload, and is allowed for bounded root-cause acquisitions.
    assert.ok(!/^VJ_(?:VM_|NATIVE_|COMPONENT_|CPP_|RUN_)/.test(key), `Nonordinary runtime setting: ${key}`);
  }
  const mode = environment.BENCHMARK_MODE ?? "correctness";
  const profile = environment.BENCHMARK_WORKLOAD_PROFILE ?? "public-read";
  const selectedLanes = String(environment.BENCHMARK_LANES ?? lanes.join(",")).split(",");
  const sqliteDiagnostics = environment.BENCHMARK_SQLITE_DIAGNOSTICS ?? "required";
  assert.ok(selectedLanes.length > 0 && new Set(selectedLanes).size === selectedLanes.length &&
    selectedLanes.every(lane => lanes.includes(lane)), "Invalid promotion lane selection");
  assert.ok(["required", "optional"].includes(sqliteDiagnostics), "Invalid SQLite diagnostic policy");
  const count = (key, fallback) => {
    const value = Number(environment[key] ?? fallback);
    assert.ok(Number.isSafeInteger(value) && value > 0, `Invalid ${key}`);
    return value;
  };
  assert.ok(["correctness", "performance"].includes(mode), "Acquisition mode must be correctness or performance");
  assert.ok(profiles.includes(profile), "Unknown ordinary Blog workload");
  const concurrencies = String(environment.BENCHMARK_CONCURRENCIES ?? "1,16").split(",").map(Number);
  assert.ok(concurrencies.length > 0 && new Set(concurrencies).size === concurrencies.length && concurrencies.every(n => Number.isSafeInteger(n) && n > 0 && n <= 64), "Invalid concurrency matrix");
  const preloadMs = Number(environment.BENCHMARK_PROMOTION_PRELOAD_MS ?? 0);
  assert.ok([0, 2000].includes(preloadMs), "Only initial-load or explicit post-warmup acquisition is supported");
  assert.ok(environment.VJ_BINARY && environment.BENCHMARK_OUTPUT && environment.BENCHMARK_RUN_ROOT_PARENT && environment.BENCHMARK_FIXTURE_MANIFEST,
    "Explicit producer, fixed fixture and owned output roots are required");
  assert.ok(!environment.VJ_CRANELIFT_CODE_PROFILE_DIR,
    "Cranelift code-profile output must be injected only into the measured VJ child");
  const craneliftCodeProfileDir = environment.BENCHMARK_CRANELIFT_CODE_PROFILE_DIR
    ? resolve(environment.BENCHMARK_CRANELIFT_CODE_PROFILE_DIR) : null;
  assert.ok(!craneliftCodeProfileDir || selectedLanes.length === 1 && selectedLanes[0] === "source",
    "Cranelift code-profile collection is limited to the isolated source lane");
  assert.ok(!craneliftCodeProfileDir || existsSync(craneliftCodeProfileDir),
    "Cranelift code-profile output directory must already exist");
  assert.ok(count("BENCHMARK_REQUESTS", mode === "performance" ? 8192 : 32) >= Math.max(...concurrencies), "Every client must perform measured work");
  const expectedSqliteConnections = environment.VJBLOG_DB_CONNECTIONS === undefined
    ? null : count("VJBLOG_DB_CONNECTIONS");
  const processResourceObserver = environment.BENCHMARK_PROCESS_METRICS_OBSERVER
    ? resolve(environment.BENCHMARK_PROCESS_METRICS_OBSERVER) : null;
  const processResourceObserverSha256 = processResourceObserver
    ? sha(readFileSync(processResourceObserver)) : null;
  assert.ok(process.platform !== "darwin" || mode !== "performance" || processResourceObserver,
    "Darwin performance acquisition requires a pinned process resource observer");
  return { mode, profile, sqliteDiagnostics, rounds: count("BENCHMARK_ROUNDS", mode === "performance" ? 10 : 1),
    requests: count("BENCHMARK_REQUESTS", mode === "performance" ? 8192 : 32), concurrencies, lanes: selectedLanes, preloadMs,
    phase: preloadMs === 0 ? "initial-load" : "post-warmup", binary: resolve(environment.VJ_BINARY),
    sourceRoot: resolve(environment.BENCHMARK_SOURCE_ROOT ?? repoRoot),
    application: resolve(environment.BENCHMARK_SOURCE_ROOT ?? repoRoot, "vjblog/api.vj"),
    output: resolve(environment.BENCHMARK_OUTPUT), parent: resolve(environment.BENCHMARK_RUN_ROOT_PARENT),
    artifactRoot: resolve(environment.BENCHMARK_ARTIFACT_ROOT ?? environment.BENCHMARK_RUN_ROOT_PARENT),
    evidenceRepositoryRoot: resolve(environment.BENCHMARK_EVIDENCE_REPOSITORY ?? repoRoot),
    fixtureManifest: resolve(environment.BENCHMARK_FIXTURE_MANIFEST), expectedSqliteConnections,
    craneliftCodeProfileDir,
    startupTraceDir: environment.BENCHMARK_STARTUP_TRACE_DIR ? resolve(environment.BENCHMARK_STARTUP_TRACE_DIR) : null,
    cppCodeProfileDir: environment.BENCHMARK_CPP_CODE_PROFILE_DIR ? resolve(environment.BENCHMARK_CPP_CODE_PROFILE_DIR) : null,
    componentCostProfileDir: environment.BENCHMARK_COMPONENT_COST_PROFILE_DIR ? resolve(environment.BENCHMARK_COMPONENT_COST_PROFILE_DIR) : null,
    processResourceObserver, processResourceObserverSha256,
    startupTraceMaxBytes: count("BENCHMARK_STARTUP_TRACE_MAX_BYTES", 16777216) };
}

export function validateFixtureManifest(value, profile, seedBytes) {
  assert.equal(value.schema, "vj.fixed-blog-fixture/v1"); assert.equal(value.profile, profile);
  assert.equal(seedBytes.length, value.seed.bytes); assert.equal(sha(seedBytes), value.seed.sha256);
  assert.ok(value.metadataContract === undefined || value.metadataContract === "site-v2");
  assert.ok(value.publicResponseContract === undefined ||
    (profile === "public-read" && value.publicResponseContract === "cms-v2"));
  if (profile === "public-read" || profile === "public-search") assert.equal(value.authentication, null);
  else {
    const credentials = profile === "admin-read" ? adminReadCredentials() : mutationCredentials;
    assert.equal(value.authentication.username, credentials.username);
    assert.match(value.authentication.passwordHash, /^\$2[aby]\$10\$/);
    assert.ok(dependency("bcryptjs").compareSync(credentials.password, value.authentication.passwordHash), "Fixed hash must authenticate the existing public fixture credential");
  }
}

export function bindFixtureAuthentication(database, authentication) {
  if (!authentication) return;
  const db = new DatabaseSync(database);
  try {
    assert.equal(db.prepare("UPDATE users SET password_hash=? WHERE username=? AND role='admin'").run(authentication.passwordHash, authentication.username).changes, 1);
  } finally { db.close(); }
}

export function parseLinuxMemory(status) {
  const bytes = name => {
    const match = status.match(new RegExp(`^${name}:\\s+(\\d+)\\s+kB\\s*$`, "m"));
    const value = match ? Number(match[1]) * 1024 : null;
    return Number.isSafeInteger(value) && value > 0 ? value : null;
  };
  return { rssBytes: bytes("VmRSS"), peakRssBytes: bytes("VmHWM") };
}

function parseHttpProfile(text) {
  const match = String(text ?? "").match(/\[VJ_HTTP_PROFILE\] owner=component-http-transport count=(\d+) request_span_p50_ms=([0-9.]+) request_span_p95_ms=([0-9.]+) request_span_p99_ms=([0-9.]+) request_span_overflow_count=(\d+)/);
  if (!match) return null;
  return { count: Number(match[1]), p50Ms: Number(match[2]), p95Ms: Number(match[3]), p99Ms: Number(match[4]), overflowCount: Number(match[5]) };
}

export function httpProfileEnabled(value) {
  return typeof value === "string" && value.length > 0 && value[0] !== "0";
}

export function httpProfileSettings(requests) {
  assert.ok(Number.isSafeInteger(requests) && requests > 0, "HTTP profile window requires a positive request count");
  return { VJ_HTTP_PROFILE: "1", VJ_HTTP_PROFILE_WINDOW_REQUESTS: String(Math.min(requests, 65536)) };
}

function memory(pid, config, snapshots) {
  if (process.platform === "darwin") {
    if (config.processResourceObserver) {
      const snapshot = readProcessResourceSnapshot(pid, config.processResourceObserver);
      snapshots.push(snapshot);
      return { rssBytes: snapshot.residentSetBytes, peakRssBytes: snapshot.peakResidentSetBytes,
        cpuTimeMs: snapshot.cpuTotalMs };
    }
    try {
      const rss = Number(execFileSync("ps", ["-p", String(pid), "-o", "rss="], { encoding: "utf8" }).trim()) * 1024;
      return { rssBytes: Number.isSafeInteger(rss) && rss > 0 ? rss : null, peakRssBytes: null };
    } catch { return { rssBytes: null, peakRssBytes: null }; }
  }
  try { return parseLinuxMemory(readFileSync(`/proc/${pid}/status`, "utf8")); }
  catch { return { rssBytes: null, peakRssBytes: null }; }
}

export function commandLine(arguments_) {
  if (arguments_.length === 0) return { operation: "acquire" };
  assert.ok(arguments_.length === 2 && arguments_[0] === "--replay", "Usage: run_vjblog_api_baseline.mjs [--replay REPORT]");
  return { operation: "replay", path: resolve(arguments_[1]) };
}

export function descriptor(profile, index, client, version) {
  if (profile === "category-edit") return mutationRequest(client, version);
  if (profile === "post-edit") return postMutationRequest(client, version);
  if (profile === "public-search") return { path: "/api/search?q=Quoted", method: "GET", body: "" };
  const paths = profile === "admin-read" ? adminReadPaths : ["/health", "/api/posts", "/api/metadata"];
  return { path: paths[index % paths.length], method: "GET", body: "" };
}

export function validateResponse(profile, spec, response, metadataContract, publicResponseContract) {
  validateFixtureHeaders(spec.path, response.rawHeaders);
  if (profile === "category-edit") validateMutationBody(spec, response.body, response.statusCode);
  else if (profile === "post-edit") validatePostMutationBody(spec, response.body, response.statusCode, { requireEditVersion: true });
  else if (profile === "admin-read") validateAdminReadResponse(spec.path, response.body, response.statusCode);
  else validateFixtureResponse(spec.path, response.body, response.statusCode, metadataContract, publicResponseContract);
}

export async function replayResponses(report) {
  let count = 0; const committedStates = [];
  const manifestBytes = await readFile(report.configuration.fixtureManifest);
  const manifest = JSON.parse(manifestBytes);
  const manifestDigest = sha(manifestBytes);
  for (const row of report.results) {
    assert.equal(row.fixture.manifestSha256, manifestDigest, "Retained fixture manifest differs");
    assert.equal(row.profile, manifest.profile);
    assert.equal(row.fixture.sourceSeedSha256, manifest.seed.sha256);
    for (const key of ["metadataContract", "publicResponseContract"])
      assert.equal(row.fixture[key], manifest[key], `Retained fixture contract differs: ${key}`);
    assert.ok(profiles.includes(row.profile) && lanes.includes(row.lane) && ["correctness", "performance"].includes(row.mode));
    const raw = await readFile(row.responseEvidence.path);
    assert.equal(sha(raw), row.responseEvidence.sha256, "Retained response bytes differ");
    const payload = JSON.parse((await decompress(raw, { maxOutputLength: maxResponseReplayBytes })).toString("utf8"));
    assert.equal(payload.schema, "vj-blog-response-evidence/v1");
    for (const key of ["mode", "profile", "lane", "round", "concurrency", "requests"]) assert.equal(payload[key], row[key]);
    assert.equal(payload.samples.length, row.requests);
    const indices = new Set();
    const writes = ["category-edit", "post-edit"].includes(row.profile);
    const finalItems = Array.from({ length: row.concurrency }, () => null);
    const finalVersions = Array.from({ length: row.concurrency }, () => 0);
    for (const sample of payload.samples) {
      assert.ok(Number.isSafeInteger(sample.index) && sample.index >= 0 && sample.index < row.requests && !indices.has(sample.index));
      assert.ok(Number.isSafeInteger(sample.client) && sample.client >= 0 && sample.client < row.concurrency && Number.isSafeInteger(sample.version) && sample.version > 0);
      indices.add(sample.index);
      if (["category-edit", "post-edit"].includes(row.profile)) assert.equal(sample.index, sample.client + (sample.version - 1) * row.concurrency);
      const spec = descriptor(row.profile, sample.index, sample.client, sample.version);
      assert.equal(sample.path, spec.path); assert.equal(sample.method, spec.method); assert.equal(sample.requestBody, spec.body);
      validateResponse(row.profile, spec, sample, row.fixture.metadataContract, row.fixture.publicResponseContract); count++;
      if (writes && sample.version > finalVersions[sample.client]) {
        finalVersions[sample.client] = sample.version;
        finalItems[sample.client] = row.profile === "post-edit" ? spec.expected.persistence : spec.expected.item;
      }
    }
    if (writes) assert.ok(finalItems.every(item => item !== null), "Every writer must retain its final committed item");
    const expected = writes ? { schema: row.profile === "post-edit" ? "committed-post-state/v1" : "committed-category-state/v1", items: finalItems } : null;
    assert.deepEqual(row.fixture.afterShutdown.expected, expected, "Committed database expectation must follow the actual validated requests");
    committedStates.push({ profile: row.profile, lane: row.lane, round: row.round, concurrency: row.concurrency, expected });
  }
  return { schema: "vj-blog-response-replay/v2", validatedResponses: count, serverRounds: report.results.length, committedStates };
}

export function request(port, spec, agent, authorization, timeoutMs = 10000) {
  return new Promise((resolveRequest, reject) => {
    const start = now(); let settled = false; let timer;
    const finish = (error, value) => {
      if (settled) return;
      settled = true; clearTimeout(timer);
      if (error) reject(error); else resolveRequest(value);
    };
    const outgoing = http.request({ hostname: "127.0.0.1", port, path: spec.path, method: spec.method ?? "GET", agent,
      headers: { ...(spec.body ? { "content-type": "application/json" } : {}), ...(authorization ? { authorization } : {}) } }, incoming => {
      let body = ""; incoming.setEncoding("utf8");
      incoming.on("data", part => { body += part; });
      incoming.once("aborted", () => finish(new Error("HTTP response aborted")));
      incoming.once("error", finish);
      incoming.once("close", () => { if (!incoming.complete) finish(new Error("Incomplete HTTP response")); });
      incoming.once("end", () => {
        const completedAtNs = now();
        finish(null, { statusCode: incoming.statusCode, body, rawHeaders: incoming.rawHeaders,
          latencyMs: milliseconds(start, completedAtNs), completedAtNs, reusedSocket: outgoing.reusedSocket === true });
      });
    });
    outgoing.once("error", finish);
    timer = setTimeout(() => outgoing.destroy(new Error("HTTP request deadline exceeded")), timeoutMs);
    outgoing.end(spec.body);
  });
}

async function stop(child) {
  const closed = new Promise(done => {
    if (child.stdout.closed && child.stderr.closed) done(); else child.once("close", done);
  });
  const exited = () => child.exitCode !== null || child.signalCode !== null;
  if (!exited()) child.kill("SIGTERM");
  const deadline = Date.now() + 2000;
  while (!exited() && Date.now() < deadline) await pause(10);
  const forced = !exited(); if (forced) child.kill("SIGKILL");
  await closed;
  return { forced, exitCode: child.exitCode, signal: child.signalCode };
}

export function requireCleanShutdown(shutdown) {
  assert.deepEqual(shutdown, { forced: false, exitCode: 0, signal: null }, "Ordinary application shutdown must complete cleanly");
}

async function ready(port, child, started, agent, runtimeRoot) {
  const deadline = Date.now() + 120000; let attempts = 0;
  while (Date.now() < deadline) {
    assert.ok(child.exitCode === null && child.signalCode === null, "Application exited before readiness");
    let response;
    try { response = await request(port, { path: "/health" }, agent, null, 1000); }
    catch { attempts++; await pause(5); continue; }
    attempts++;
    if (qualifyHealthReadiness(response, true)) {
      assert.equal(JSON.parse(response.body).app.root_dir, runtimeRoot, "Health belongs to this unique runtime namespace");
      const firstValidMs = milliseconds(started, response.completedAtNs);
      const applicationReadyMs = milliseconds(started);
      const owner = execFileSync("lsof", ["-nP", "-a", "-p", String(child.pid), `-iTCP:${port}`, "-sTCP:LISTEN"], { encoding: "utf8" });
      assert.ok(owner.includes(`:${port}`), "Measured child must own the serving socket");
      return { response, attempts, firstValidMs, applicationReadyMs };
    }
    await pause(5);
  }
  throw new Error("Application readiness deadline exceeded");
}


export function packageIdentity(path, lane) {
  const bytes = readFileSync(path);
  assert.ok(bytes.length >= 12 && bytes.subarray(0, 4).toString("ascii") === "VJCP" && bytes.readUInt32LE(4) === 23 && Boolean(bytes.readUInt32LE(8) & 1) === (lane === "aot"), "Invalid ordinary checked package");
  return { path, sha256: sha(bytes), sizeBytes: bytes.length };
}

function databaseState(database, profile, finalItems) {
  let expected = null;
  if (profile === "category-edit") expected = validateMutationPersistence(database, finalItems);
  if (profile === "post-edit") expected = validatePostMutationPersistence(database, finalItems);
  const db = new DatabaseSync(database, { readOnly: true });
  try {
    assert.equal(Object.values(db.prepare("PRAGMA quick_check").get())[0], "ok", "Fixture database integrity");
    const count = table => Number(db.prepare(`SELECT COUNT(*) AS count FROM ${table}`).get().count);
    const state = { expected, counts: Object.fromEntries(["posts", "categories", "post_revisions", "refresh_tokens"].map(t => [t, count(t)])) };
    if (profile === "post-edit") {
      state.renderedPosts = finalItems.map(item => ({ ...db.prepare("SELECT CAST(id AS TEXT) AS id, body_source, body_html FROM posts WHERE id=?").get(Number(item.id)) }));
      for (const item of state.renderedPosts) assert.ok(item.body_source.length > 0 && item.body_html.length > 0, "Post edit must preserve Markdown source and render HTML");
      const revisions = db.prepare(`SELECT post_id,title,slug,excerpt,body_source,body_html,status,cover_media_id,
        seo_title,seo_description,published_at,category_ids_csv,tag_ids_csv,editor_user_id,editor_username,editor_display_name
        FROM post_revisions WHERE post_id>=30000 AND post_id<95536 ORDER BY post_id,title,slug,body_source`).all();
      state.revisionCount = revisions.length;
      state.revisionSemanticSha256 = sha(JSON.stringify(revisions));
    }
    return state;
  } finally { db.close(); }
}

async function round(config, workRoot, seed, fixedFixture, artifacts, lane, roundNumber, concurrency, portCandidates, reservedPorts) {
  const caseRoot = resolve(workRoot, `${lane}-c${concurrency}-r${roundNumber}`);
  const runtimeRoot = resolve(caseRoot, "runtime"); const database = resolve(runtimeRoot, "data/vjblog.db");
  await mkdir(dirname(database), { recursive: true }); await copyFile(seed, database);
  if (config.profile === "category-edit") resetMutationFixture(database, concurrency);
  if (config.profile === "post-edit") resetPostMutationFixture(database, concurrency);
  if (config.profile === "admin-read") resetAdminReadFixture(database);
  bindFixtureAuthentication(database, fixedFixture.authentication);
  prepareSqliteFixture("rollback-full", database);
  const seedSha256 = sha(await readFile(database));
  const command = lane === "node-equivalent" ? process.execPath : config.binary;
  const arguments_ = lane === "node-equivalent" ? [nodeApplication] : ["run", lane === "source" ? config.application : artifacts[lane].path];
  const diagnosticCostPath = config.componentCostProfileDir && lane !== "node-equivalent"
    ? resolve(config.componentCostProfileDir, `${lane}-c${concurrency}-r${roundNumber}.json`) : null;
  if (diagnosticCostPath) await mkdir(dirname(diagnosticCostPath), { recursive: true });
  const startupTracePath = config.startupTraceDir
    ? resolve(config.startupTraceDir, `${lane}-c${concurrency}-r${roundNumber}.jsonl`) : null;
  if (startupTracePath) await mkdir(dirname(startupTracePath), { recursive: true });
  const cppCodeProfilePath = config.cppCodeProfileDir && lane !== "node-equivalent"
    ? resolve(config.cppCodeProfileDir, `${lane}-c${concurrency}-r${roundNumber}.jsonl`) : null;
  if (cppCodeProfilePath) await mkdir(dirname(cppCodeProfilePath), { recursive: true });
  return withServerPortLease(portCandidates, { reserved: reservedPorts }, async portLease => {
    const port = portLease.port;
    let child;
    let agent;
    let runtimeSample = null;
    let runtimeSampleExit = null;
    let started;
    let retired = false;
    let termination = null;
    let stdout = ""; let stderr = ""; let logOverflow = false; let spawnError;
    const writeProfile = ["category-edit", "post-edit"].includes(config.profile);
    const authenticated = config.profile !== "public-read" && config.profile !== "public-search";
    const processResourceSnapshots = [];
    try {
      const codeProfileDirectory = config.craneliftCodeProfileDir;
      const environment = { ...process.env, VJ_ENV: "development", VJBLOG_ROOT: runtimeRoot, VJBLOG_PACKAGE_ROOT: resolve(config.sourceRoot, "vjblog"),
        VJBLOG_PORT: String(port), VJBLOG_CORS_ORIGIN: "", VJBLOG_REQUEST_LOG: "0", VJBLOG_SQLITE_PROFILE: "rollback-full",
        VJBLOG_SQLITE_DIAGNOSTIC: "1", VJBLOG_RATE_LIMIT_ENABLED: "0", VJBLOG_RATE_LIMIT_MAX_REQUESTS: "0",
        VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS: "0",
        ...(httpProfileEnabled(process.env.VJ_HTTP_PROFILE) && lane !== "node-equivalent" ? httpProfileSettings(config.requests) : {}),
        ...(diagnosticCostPath ? { VJ_COMPONENT_COST_PROFILE_FILE: diagnosticCostPath } : {}),
        ...(cppCodeProfilePath ? { VJ_CPP_CODE_PROFILE_FILE: cppCodeProfilePath } : {}),
        ...(codeProfileDirectory && lane === "source" ? { VJ_CRANELIFT_CODE_PROFILE_DIR: codeProfileDirectory } : {}),
        ...(startupTracePath ? { VJ_STARTUP_TRACE_FILE: startupTracePath,
          VJ_STARTUP_TRACE_MAX_BYTES: String(config.startupTraceMaxBytes), VJ_STARTUP_TRACE_MAX_EVENTS: "100000" } : {}),
        ...(lane === "source" ? { VJ_RUN_USE_ADJACENT_ARTIFACT: "0" } : {}) };
      delete environment.BENCHMARK_CRANELIFT_CODE_PROFILE_DIR;
      if (!(codeProfileDirectory && lane === "source")) delete environment.VJ_CRANELIFT_CODE_PROFILE_DIR;
      if (!startupTracePath) delete environment.VJ_STARTUP_TRACE_FILE;
      started = now();
      child = spawn(command, arguments_, { cwd: childWorkingDirectory, env: environment, stdio: ["ignore", "pipe", "pipe"] });
      child.once("error", error => { spawnError = error; });
      for (const [stream, capture] of [[child.stdout, true], [child.stderr, false]]) stream.on("data", bytes => {
        if (Buffer.byteLength(stdout) + Buffer.byteLength(stderr) + bytes.length > 1048576) { logOverflow = true; child.kill("SIGTERM"); return; }
        if (capture) stdout += bytes; else stderr += bytes;
      });
      if (process.env.VJ_RUNTIME_SAMPLE_DIR && process.env.VJ_RUNTIME_SAMPLE_PHASE === "startup") {
        await pause(Number(process.env.VJ_RUNTIME_SAMPLE_START_DELAY_MS ?? "100"));
        const sampleLabel = process.env.VJ_RUNTIME_SAMPLE_LABEL ?? lane;
        const samplePath = resolve(process.env.VJ_RUNTIME_SAMPLE_DIR,
          `${sampleLabel}-startup.sample.txt`);
        const sampleLogPath = `${samplePath}.stderr.log`;
        let sampleStderr = "";
        runtimeSample = spawn("/usr/bin/sample", [String(child.pid),
          String(process.env.VJ_RUNTIME_SAMPLE_SECONDS ?? "2"), "1", "-mayDie", "-fullPaths",
          "-file", samplePath], { stdio: ["ignore", "ignore", "pipe"] });
        runtimeSample.stderr.setEncoding("utf8").on("data", value => { sampleStderr += value; });
        runtimeSampleExit = new Promise((resolvePromise, rejectPromise) => {
          runtimeSample.once("error", rejectPromise);
          runtimeSample.once("close", async (code, signal) => {
            try {
              await writeFile(sampleLogPath, sampleStderr);
              resolvePromise({ code, signal, samplePath, sampleLogPath, phase: "startup" });
            } catch (error) {
              rejectPromise(error);
            }
          });
        });
      }
      agent = new http.Agent({ keepAlive: true, maxSockets: concurrency });
      const readiness = await ready(port, child, started, agent, runtimeRoot);
      const readyMemory = config.mode === "performance" ? memory(child.pid, config, processResourceSnapshots) : null;
      assert.ifError(spawnError);
      const nodeExecution = lane === "node-equivalent" ? { before: requireNodeExecution(child.pid, command, arguments_) } : null;
      let authorization;
      if (authenticated) {
        const credentials = config.profile === "admin-read" ? adminReadCredentials() : mutationCredentials;
        const login = await request(port, { path: "/api/auth/login", method: "POST", body: JSON.stringify(credentials) }, agent);
        validateFixtureHeaders("/api/auth/login", login.rawHeaders); assert.equal(login.statusCode, 200);
        const session = JSON.parse(login.body);
        assert.equal(session.user?.username, credentials.username); assert.equal(session.user?.role, "admin");
        assert.ok(typeof session.access_token === "string" && session.access_token.length > 0 && typeof session.refresh_token === "string" && session.refresh_token.length > 0);
        authorization = `Bearer ${session.access_token}`;
      }
      const qualificationCount = writeProfile ? concurrency : config.profile === "admin-read" ? adminReadPaths.length :
        config.profile === "public-search" ? 1 : 3;
      for (let index = 0; index < qualificationCount; index++) {
        const spec = descriptor(config.profile, index, index, 0);
        validateResponse(config.profile, spec, await request(port, spec, agent, authorization), fixedFixture.metadataContract, fixedFixture.publicResponseContract);
      }
      const allPathsReadyMs = milliseconds(started); let warmupRequests = 0;
      if (config.preloadMs > 0) {
        const warmupStarted = now();
        // A post-warmup acquisition must actually expose the same ordinary
        // workload volume that drives feedback.  The old fixed 48-request
        // probe left optimized publication mixed into the measured phase for
        // 8192-request workloads.  Keep warmup responses fully validated and
        // separate from measured samples; this is a measurement boundary, not
        // a runtime tier selector.
        const preloadRequests = Math.max(config.requests, qualificationCount);
        for (let index = 0; index < preloadRequests; index++) {
          const spec = descriptor(config.profile, index, index % concurrency, 0);
          validateResponse(config.profile, spec, await request(port, spec, agent, authorization), fixedFixture.metadataContract, fixedFixture.publicResponseContract); warmupRequests++;
        }
        const remaining = config.preloadMs - milliseconds(warmupStarted); if (remaining > 0) await pause(remaining);
      }
      const loadStartMemory = config.mode === "performance" ? memory(child.pid, config, processResourceSnapshots) : null;
      const cpuStart = config.mode === "performance"
        ? loadStartMemory.cpuTimeMs ?? readProcessCpuTimeMs(child.pid) : null;
      const samples = []; const finalItems = writeProfile ? Array(concurrency) : null;
      let next = 0; let failure; let firstLoadResponseMs = null;
      const hostProcessesBefore = config.mode === "performance" ? hostProcessSnapshot([child.pid, process.pid]) : null;
      const hostLoadBefore = config.mode === "performance" ? hostSnapshot() : null;
      const loadStartedAtUtc = config.mode === "performance" ? new Date().toISOString() : null;
      const loadStart = now();
      const clientCpuStart = config.mode === "performance" ? process.cpuUsage() : null;
      async function worker(client) {
        const limit = writeProfile ? Math.floor(config.requests / concurrency) + (client < config.requests % concurrency ? 1 : 0) : Infinity;
        for (let version = 1; version <= limit && !failure; version++) {
          const index = writeProfile ? client + (version - 1) * concurrency : next++;
          if (index >= config.requests) return;
          const spec = descriptor(config.profile, index, client, version);
          const requestStartedFromLoadMs = milliseconds(loadStart);
          try {
            const response = await request(port, spec, agent, authorization);
            samples.push({ index, client, version, path: spec.path, method: spec.method, requestBody: spec.body,
              statusCode: response.statusCode, body: response.body, rawHeaders: response.rawHeaders,
              ...(config.mode === "performance" ? { requestStartedFromLoadMs, latencyMs: response.latencyMs } : {}) });
            validateResponse(config.profile, spec, response, fixedFixture.metadataContract, fixedFixture.publicResponseContract);
            firstLoadResponseMs ??= milliseconds(started, response.completedAtNs);
            if (writeProfile) finalItems[client] = config.profile === "post-edit" ? spec.expected.persistence : spec.expected.item;
          } catch (error) { failure = error; }
        }
      }
      const loadTasks = Array.from({ length: concurrency }, (_, client) => worker(client));
      if (process.env.VJ_RUNTIME_SAMPLE_DIR && process.env.VJ_RUNTIME_SAMPLE_PHASE !== "startup") {
        // Start sampling only after validated measured requests are in flight.
        // Keep each producer's profile in its own path to prevent overwrites.
        await pause(Number(process.env.VJ_RUNTIME_SAMPLE_START_DELAY_MS ?? "150"));
        const sampleLabel = process.env.VJ_RUNTIME_SAMPLE_LABEL ?? lane;
        const samplePath = resolve(process.env.VJ_RUNTIME_SAMPLE_DIR,
          `${sampleLabel}-${lane}-c${concurrency}-r${roundNumber}.sample.txt`);
        const sampleLogPath = `${samplePath}.stderr.log`;
        let sampleStderr = "";
        runtimeSample = spawn("/usr/bin/sample", [String(child.pid),
          String(process.env.VJ_RUNTIME_SAMPLE_SECONDS ?? "5"), "1", "-mayDie", "-fullPaths",
          "-file", samplePath], { stdio: ["ignore", "ignore", "pipe"] });
        runtimeSample.stderr.setEncoding("utf8").on("data", value => { sampleStderr += value; });
        runtimeSampleExit = new Promise((resolvePromise, rejectPromise) => {
          runtimeSample.once("error", rejectPromise);
          runtimeSample.once("close", async (code, signal) => {
            try {
              await writeFile(sampleLogPath, sampleStderr);
              resolvePromise({ code, signal, samplePath, sampleLogPath });
            } catch (error) {
              rejectPromise(error);
            }
          });
        });
      }
      await Promise.all(loadTasks);
      const loadDurationMs = milliseconds(loadStart);
      const hostLoadAfter = config.mode === "performance" ? hostSnapshot() : null;
      const hostProcessesAfter = config.mode === "performance" ? hostProcessSnapshot([child.pid, process.pid]) : null;
      const loadEndedAtUtc = hostLoadAfter?.capturedAtUtc ?? null;
      const clientCpu = config.mode === "performance" ? process.cpuUsage(clientCpuStart) : null;
      const loadEndMemory = config.mode === "performance" ? memory(child.pid, config, processResourceSnapshots) : null;
      const cpuEnd = config.mode === "performance"
        ? loadEndMemory.cpuTimeMs ?? readProcessCpuTimeMs(child.pid) : null;
      const rawPath = resolve(caseRoot, "responses.json.gz");
      const raw = await compress(Buffer.from(`${JSON.stringify({ schema: "vj-blog-response-evidence/v1", mode: config.mode, profile: config.profile,
        lane, round: roundNumber, concurrency, requests: config.requests, samples })}\n`));
      await writeFile(rawPath, raw, { flag: "wx" });
      if (nodeExecution) {
        nodeExecution.after = requireNodeExecution(child.pid, command, arguments_);
        assert.equal(nodeExecution.before.startTicksBefore, nodeExecution.after.startTicksBefore);
      }
      assert.ifError(failure); assert.equal(samples.length, config.requests); assert.ok(!logOverflow, "Application diagnostics exceeded the declared bound");
      const beforeShutdown = databaseState(database, config.profile, finalItems);
      if (config.profile === "post-edit") assert.equal(beforeShutdown.revisionCount, qualificationCount + warmupRequests + config.requests, "Every successful post write retains its full revision effect");
      if (config.profile === "category-edit") validateMutationPublicRead(await request(port, { path: "/api/categories" }, agent), finalItems);
      const preShutdownMemory = config.mode === "performance" ? memory(child.pid, config, processResourceSnapshots) : null;
      let runtimeSampleEvidence = null;
      if (runtimeSampleExit) {
        runtimeSampleEvidence = await runtimeSampleExit;
        assert.equal(runtimeSampleEvidence.code, 0, "macOS runtime sampler must complete successfully");
      }
      if (config.processResourceObserver) {
        assert.equal(processResourceSnapshots.length, 4, "Expected readiness, load-start, load-end and pre-shutdown resource samples");
        validateProcessResourceSequence(processResourceSnapshots);
      }
      const shutdown = termination = await stop(child); retired = true; requireCleanShutdown(shutdown);
      assert.ok(!stderr.includes("[VJ_CRANELIFT_CODE_PROFILE_FAILED]"),
        "Cranelift code-profile owner failed to flush its complete map");
      let httpSpanEvidence = null;
      if (httpProfileEnabled(process.env.VJ_HTTP_PROFILE) && lane !== "node-equivalent") {
        const lines = stderr.split("\n").filter(line => line.startsWith("[VJ_HTTP_PROFILE]"));
        const bytes = Buffer.from(lines.join("\n") + "\n");
        const path = resolve(caseRoot, "http-profile.log");
        await writeFile(path, bytes, { flag: "wx" });
        httpSpanEvidence = { path, sha256: sha(bytes), bytes: bytes.length };
      }
      const afterShutdown = databaseState(database, config.profile, finalItems); assert.deepEqual(afterShutdown, beforeShutdown, "Committed business state survives shutdown");
      const sqlite = qualifySqliteProfile("rollback-full", stderr, config.expectedSqliteConnections,
        { requireDiagnostics: config.sqliteDiagnostics === "required" });
      let componentCostProfile = null;
      if (diagnosticCostPath) {
        try { const bytes = await readFile(diagnosticCostPath); componentCostProfile = { path: diagnosticCostPath, sha256: sha(bytes), bytes: bytes.length }; }
        catch { componentCostProfile = { path: diagnosticCostPath, missing: true }; }
      }
      let cppCodeProfile = null;
      if (cppCodeProfilePath) {
        try {
          const bytes = await readFile(cppCodeProfilePath);
          assert.ok(bytes.length <= 16777216, "C++ code profile exceeded the 16 MiB acquisition bound");
          cppCodeProfile = { path: cppCodeProfilePath, sha256: sha(bytes), bytes: bytes.length };
        } catch (error) {
          if (error.code !== "ENOENT") throw error;
          cppCodeProfile = { path: cppCodeProfilePath, missing: true };
        }
      }
      const databaseArchive = JSON.parse(execFileSync("python3", ["-B", resolve(config.evidenceRepositoryRoot, "scripts/maintenance/archive_owned_database.py"),
        "--repository", config.evidenceRepositoryRoot, "--owned-root", workRoot, "--database", database, "--output", resolve(caseRoot, "database.db.gz"),
        "--expected-sha256", sha(await readFile(database))], { encoding: "utf8", timeout: 60000 }));
      let startupTrace = null;
      if (startupTracePath) {
        try {
          const traceBytes = await readFile(startupTracePath);
          startupTrace = { path: startupTracePath, sha256: sha(traceBytes), bytes: traceBytes.length };
        } catch { startupTrace = { path: startupTracePath, missing: true }; }
      }
      const cpu = summarizeProcessCpu(cpuStart, cpuEnd, loadDurationMs);
      const sorted = samples.map(s => s.latencyMs).sort((a, b) => a - b);
      const databaseAsyncProfile = parseDatabaseAsyncProfile(stderr);
      const result = { schema: "vj-blog-server-round/v2", mode: config.mode, profile: config.profile, phase: config.phase,
        runtime: lane === "node-equivalent" ? "node-vjblog-equivalent" : `vjblog-api-${lane}`, lane, round: roundNumber, concurrency,
        ...(runtimeSampleEvidence ? { runtimeSample: runtimeSampleEvidence } : {}),
        invocation: { command, arguments: arguments_ }, childPid: child.pid, nodeExecution, nodeDatabaseImplementation: lane === "node-equivalent" ? "native-async-pool" : null,
        requests: config.requests, validatedResponseBodies: samples.length, validatedResponseHeaders: samples.length, equivalenceValidated: true,
        readiness: { response: { statusCode: readiness.response.statusCode, body: readiness.response.body, rawHeaders: readiness.response.rawHeaders }, attempts: readiness.attempts },
        warmupRequests, promotionPreloadMs: config.preloadMs, childPid: child.pid, port, shutdown, sqlite,
        fixture: { manifestSha256: sha(await readFile(config.fixtureManifest)), metadataContract: fixedFixture.metadataContract, publicResponseContract: fixedFixture.publicResponseContract, sourceSeedSha256: fixedFixture.seed.sha256, seedSha256, databaseArchive, beforeShutdown, afterShutdown },
        ...(parseHttpProfile(stderr) ? { httpTransportProfile: parseHttpProfile(stderr) } : {}),
        ...(httpSpanEvidence ? { httpSpanEvidence } : {}),
        ...(databaseAsyncProfile ? { databaseAsyncProfile } : {}),
        ...(componentCostProfile ? { componentCostProfile } : {}),
        ...(cppCodeProfile ? { cppCodeProfile } : {}),
        ...(startupTrace ? { startupTrace } : {}),
        ...(config.processResourceObserver ? { processResources: {
          schema: "darwin-task-info/v1", observer: config.processResourceObserver,
          observerSha256: config.processResourceObserverSha256, processId: child.pid,
          snapshots: processResourceSnapshots.map(snapshot => snapshot.raw),
        } } : {}),
        responseEvidence: { path: rawPath, sha256: sha(raw), codec: "gzip-json", records: samples.length },
        metrics: config.mode !== "performance" ? null : { timeToApplicationReadyMs: readiness.applicationReadyMs, timeToFirstValidResponseMs: readiness.firstValidMs,
          timeToAllPathsReadyMs: allPathsReadyMs, timeToFirstLoadResponseMs: firstLoadResponseMs, readinessRssBytes: readyMemory.rssBytes,
          loadStartRssBytes: loadStartMemory.rssBytes, rssEndBytes: loadEndMemory.rssBytes, peakRssBytesThroughLoad: loadEndMemory.peakRssBytes,
          peakRssBytesBeforeShutdown: preShutdownMemory.peakRssBytes, loadDurationMs,
          clientCpuMs: (clientCpu.user + clientCpu.system) / 1000, clientCpuUtilizationPercent: (clientCpu.user + clientCpu.system) / 1000 / loadDurationMs * 100,
          hostTelemetry: { scope: "host-wide CPU/load and bounded top-256 ps process snapshots plus exact VJ/collector PIDs bracketing the validated measured-request phase; process CPU deltas use per-PID cumulative ps time; not a thermal sensor and command arguments are not collected",
            measuredPhaseStartUtc: loadStartedAtUtc, measuredPhaseEndUtc: loadEndedAtUtc,
            start: hostLoadBefore, end: hostLoadAfter, delta: hostDelta(hostLoadBefore, hostLoadAfter),
            processStart: hostProcessesBefore, processEnd: hostProcessesAfter,
            processCpuDelta: compareHostProcessSnapshots(hostProcessesBefore, hostProcessesAfter) },
          cpuObservations: { startProcessMs: cpuStart, endProcessMs: cpuEnd }, cpuProcessTimeMs: cpu.processTimeMs,
          cpuMsPerValidatedResponse: cpu.processTimeMs === null ? null : cpu.processTimeMs / samples.length,
          throughputRequestsPerSecond: samples.length * 1000 / loadDurationMs,
          latencyMs: Object.fromEntries([["p50", .5], ["p95", .95], ["p99", .99], ["max", 1]].map(([name, p]) => [name, sorted[Math.min(sorted.length - 1, Math.floor(sorted.length * p))]])) } };
      await persist(resolve(caseRoot, "result.json"), result);
      await persist(resolve(caseRoot, "diagnostics.json"), { stdout, stderr });
      return result;
    } catch (error) {
      const shutdown = termination ?? (retired || !child ? null : await stop(child)); retired = true;
      await persist(resolve(caseRoot, "failure.json"), { message: error.message, port, shutdown, stdout, stderr, logOverflow });
      throw error;
    } finally {
      try { if (child && !retired) await stop(child); }
      finally { agent?.destroy(); }
    }
  });
}

export async function main(environment = process.env) {
  const config = configuration(environment);
  const processResourceObserverAdmission = config.processResourceObserver
    ? prepareProcessResourceObserver(config.processResourceObserver) : null;
  assert.ok(existsSync(config.application), `Source root has no VJBlog entry point: ${config.sourceRoot}`);
  assert.ok(existsSync(resolve(config.sourceRoot, "engine/vj/rust/std")),
    `Source root has no VJ standard library: ${config.sourceRoot}`);
  assert.ok(["linux", "darwin"].includes(process.platform), "Supported native qualification platform is required");
  const collectorExecution = requireCollectorExecution(import.meta.url);
  const producerHeader = Buffer.alloc(20);
  const producerFd = openSync(config.binary, "r"); let producerHeaderBytes;
  try { producerHeaderBytes = readSync(producerFd, producerHeader, 0, producerHeader.length, 0); }
  finally { closeSync(producerFd); }
  if (process.platform === "linux") {
    assert.ok(producerHeaderBytes === 20 && producerHeader.subarray(0, 6).equals(Buffer.from([127, 69, 76, 70, 2, 1])), "Native VJ ELF identity is required");
    assert.equal(producerHeader.readUInt16LE(18), collectorExecution.elfIdentity.machine, "VJ and Node must execute on the same native architecture");
  } else {
    assert.ok(producerHeaderBytes >= 8 && producerHeader.subarray(0, 4).equals(Buffer.from([0xcf, 0xfa, 0xed, 0xfe])), "Native VJ Mach-O identity is required");
    assert.equal(producerHeader.readUInt32LE(4), collectorExecution.elfIdentity.machine, "VJ and Node must execute on the same native architecture");
  }
  const networkPortPlan = { ...nativeServerPortPlan(config.rounds * config.concurrencies.length * config.lanes.length),
    leasePolicy: "cross-process exclusive lease; unique port per acquisition round" };
  execFileSync("lsof", ["-v"], { stdio: "pipe" });
  await mkdir(config.parent, { recursive: true }); await mkdir(dirname(config.output), { recursive: true });
  const workRoot = await mkdtemp(resolve(config.parent, `blog-${config.profile}-`));
  const artifactRunRoot = resolve(config.artifactRoot, basename(workRoot));
  await mkdir(artifactRunRoot, { recursive: true });
  const networkPortPlanPath = resolve(workRoot, "network-port-plan.json");
  await persist(networkPortPlanPath, networkPortPlan);
  const fixture = resolve(workRoot, "seed"); const seed = resolve(fixture, "data/vjblog.db"); await mkdir(fixture);
  const fixedFixture = JSON.parse(await readFile(config.fixtureManifest, "utf8"));
  const seedBytes = await readFile(fixedFixture.seed.path); validateFixtureManifest(fixedFixture, config.profile, seedBytes);
  await mkdir(dirname(seed), { recursive: true }); await writeFile(seed, seedBytes, { flag: "wx" });
  const fixtureEnvironment = { ...environment, VJ_ENV: "development", VJBLOG_ROOT: fixture, VJBLOG_PACKAGE_ROOT: resolve(config.sourceRoot, "vjblog"), VJBLOG_CORS_ORIGIN: "" };
  delete fixtureEnvironment.BENCHMARK_CRANELIFT_CODE_PROFILE_DIR;
  delete fixtureEnvironment.VJ_CRANELIFT_CODE_PROFILE_DIR;
  await seedResponseFixture(seed);
  assert.equal(sha(await readFile(seed)), fixedFixture.seed.sha256, "Validated fixed seed cannot change during preparation");
  const artifacts = {};
  for (const lane of config.lanes.filter(value => value === "program" || value === "aot")) {
    const path = resolve(artifactRunRoot, lane + ".vjp");
    execFileSync(config.binary, ["build", ...(lane === "aot" ? ["--aot"] : []), "--emit", "program", config.application, "-o", path],
      { cwd: childWorkingDirectory, env: fixtureEnvironment, stdio: "pipe", timeout: 120000 });
    artifacts[lane] = packageIdentity(path, lane);
  }
  const results = []; const reservedPorts = new Set();
  for (const concurrency of config.concurrencies) for (let roundNumber = 1; roundNumber <= config.rounds; roundNumber++) {
    for (const lane of roundNumber % 2 ? config.lanes : config.lanes.toReversed()) {
      results.push(await round(config, workRoot, seed, fixedFixture, artifacts, lane, roundNumber, concurrency, networkPortPlan.ports, reservedPorts));
    }
  }
  const report = { schema: "vjblog-api-baseline/v2", repoRoot, collectorPid: process.pid, collectorExecution, nodeVersion: process.version,
    vjBinary: config.binary, artifactIdentities: artifacts, configuration: config, networkPortPlan,
    processResourceObserverAdmission,
    networkPortPlanEvidence: { path: networkPortPlanPath, sha256: sha(await readFile(networkPortPlanPath)) }, workRoot, artifactRunRoot, results,
    performance: config.mode === "correctness" ? "not acquired" : "raw acquisition only; independent response replay and statistics required",
    isolatedPromotionAndSteadyState: "unknown", peakRss: "unknown" };
  await persist(config.output, report);
  console.log(JSON.stringify({ output: config.output, mode: config.mode, profile: config.profile, serverRounds: results.length, validatedResponses: results.length * config.requests }));
}

if (process.argv[1] && resolve(process.argv[1]) === scriptPath) {
  const command = commandLine(process.argv.slice(2));
  const operation = command.operation === "replay"
    ? replayResponses(JSON.parse(await readFile(command.path, "utf8"))).then(value => console.log(JSON.stringify(value))) : main();
  operation.catch(error => { console.error(error.stack ?? error); process.exitCode = 1; });
}
