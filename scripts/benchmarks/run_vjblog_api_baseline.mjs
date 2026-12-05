import assert from "node:assert/strict";
import { spawn, execFileSync } from "node:child_process";
import { createHash } from "node:crypto";
import { closeSync, openSync, readFileSync, readSync } from "node:fs";
import { copyFile, mkdir, mkdtemp, readFile, writeFile } from "node:fs/promises";
import http from "node:http";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { gzip, gunzip } from "node:zlib";
import { promisify } from "node:util";
import { DatabaseSync } from "node:sqlite";
import { createRequire } from "node:module";
import { nativeServerPortPlan, withServerPortLease } from "./server_port_plan.mjs";
import { readProcessCpuTimeMs, summarizeProcessCpu } from "./process_metrics.mjs";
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
const nodeApplication = resolve(repoRoot, "benchmarks/http/nodeVjblogExpressEquivalentServer.mjs");
const lanes = ["node-equivalent", "source", "program", "aot"];
const profiles = ["public-read", "admin-read", "category-edit", "post-edit"];
const acceptedSettings = new Set(["BENCHMARK_MODE", "BENCHMARK_WORKLOAD_PROFILE", "BENCHMARK_OUTPUT", "BENCHMARK_RUN_ROOT_PARENT",
  "BENCHMARK_REQUESTS", "BENCHMARK_ROUNDS", "BENCHMARK_CONCURRENCIES", "BENCHMARK_PROMOTION_PRELOAD_MS", "BENCHMARK_FIXTURE_MANIFEST",
  "BENCHMARK_BLOG_PACKAGE_ROOT", "BENCHMARK_LANE", "BENCHMARK_SQLITE_DIAGNOSTICS"]);
const now = () => process.hrtime.bigint();
const milliseconds = (start, end = now()) => Number(end - start) / 1e6;
const pause = duration => new Promise(done => setTimeout(done, duration));
const sha = bytes => createHash("sha256").update(bytes).digest("hex");
const persist = (path, value) => writeFile(path, `${JSON.stringify(value)}\n`, { flag: "wx" });

export function failureReceipt({ error, port, shutdown, stdout, stderr, logOverflow,
  failingRequest, responseEvidence }) {
  const request = failingRequest && Object.fromEntries(
    ["index", "client", "version", "path", "method", "statusCode"]
      .filter(key => failingRequest[key] !== undefined)
      .map(key => [key, failingRequest[key]]));
  return {
    message: error?.message ?? String(error), port, shutdown, stdout, stderr, logOverflow,
    ...(request ? { failingRequest: request } : {}),
    ...(responseEvidence ? { responseEvidence } : {})
  };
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
  const selectedLane = environment.BENCHMARK_LANE;
  const sqliteDiagnostics = environment.BENCHMARK_SQLITE_DIAGNOSTICS ?? "required";
  const count = (key, fallback) => {
    const value = Number(environment[key] ?? fallback);
    assert.ok(Number.isSafeInteger(value) && value > 0, `Invalid ${key}`);
    return value;
  };
  assert.ok(["correctness", "performance"].includes(mode), "Acquisition mode must be correctness or performance");
  assert.ok(profiles.includes(profile), "Unknown ordinary Blog workload");
  assert.ok(selectedLane === undefined || lanes.includes(selectedLane), "Unknown benchmark lane");
  assert.ok(["required", "optional"].includes(sqliteDiagnostics), "Invalid SQLite diagnostic policy");
  const concurrencies = String(environment.BENCHMARK_CONCURRENCIES ?? "1,16").split(",").map(Number);
  assert.ok(concurrencies.length > 0 && new Set(concurrencies).size === concurrencies.length && concurrencies.every(n => Number.isSafeInteger(n) && n > 0 && n <= 64), "Invalid concurrency matrix");
  const preloadMs = Number(environment.BENCHMARK_PROMOTION_PRELOAD_MS ?? 0);
  assert.ok([0, 2000].includes(preloadMs), "Only initial-load or explicit post-warmup acquisition is supported");
  assert.ok(environment.VJ_BINARY && environment.BENCHMARK_OUTPUT && environment.BENCHMARK_RUN_ROOT_PARENT && environment.BENCHMARK_FIXTURE_MANIFEST, "Explicit producer,fixed fixture and owned output roots are required");
  assert.ok(count("BENCHMARK_REQUESTS", mode === "performance" ? 8192 : 32) >= Math.max(...concurrencies), "Every client must perform measured work");
  return { mode, profile, lanes: selectedLane ? [selectedLane] : lanes,
    rounds: count("BENCHMARK_ROUNDS", mode === "performance" ? 10 : 1), sqliteDiagnostics,
    requests: count("BENCHMARK_REQUESTS", mode === "performance" ? 8192 : 32), concurrencies, preloadMs,
    phase: preloadMs === 0 ? "initial-load" : "post-warmup", binary: resolve(environment.VJ_BINARY),
    output: resolve(environment.BENCHMARK_OUTPUT), parent: resolve(environment.BENCHMARK_RUN_ROOT_PARENT), fixtureManifest: resolve(environment.BENCHMARK_FIXTURE_MANIFEST),
    packageRoot: resolve(environment.BENCHMARK_BLOG_PACKAGE_ROOT ?? resolve(repoRoot, "vjblog")) };
}

export function validateFixtureManifest(value, profile, seedBytes) {
  assert.equal(value.schema, "vj.fixed-blog-fixture/v1"); assert.equal(value.profile, profile);
  assert.equal(seedBytes.length, value.seed.bytes); assert.equal(sha(seedBytes), value.seed.sha256);
  if (profile === "public-read") assert.equal(value.authentication, null);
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

function memory(pid) {
  if (process.platform === "darwin") {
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
  const paths = profile === "admin-read" ? adminReadPaths : ["/health", "/api/posts", "/api/metadata"];
  return { path: paths[index % paths.length], method: "GET", body: "" };
}

export function validateResponse(profile, spec, response, contract = {}) {
  validateFixtureHeaders(spec.path, response.rawHeaders);
  if (profile === "category-edit") validateMutationBody(spec, response.body, response.statusCode);
  else if (profile === "post-edit") validatePostMutationBody(spec, response.body, response.statusCode);
  else if (profile === "admin-read") validateAdminReadResponse(spec.path, response.body, response.statusCode);
  else validateFixtureResponse(spec.path, response.body, response.statusCode,
    contract.metadataContract, contract.publicResponseContract);
}

export async function replayResponses(report) {
  let count = 0; const committedStates = [];
  for (const row of report.results) {
    assert.ok(profiles.includes(row.profile) && lanes.includes(row.lane) && ["correctness", "performance"].includes(row.mode));
    const raw = await readFile(row.responseEvidence.path);
    assert.equal(sha(raw), row.responseEvidence.sha256, "Retained response bytes differ");
    // A valid multi-round cohort may retain more than 16 MiB of response
    // samples for one server round. Keep replay bounded while accepting those
    // larger evidence records.
    const payload = JSON.parse((await decompress(raw, { maxOutputLength: 64 * 1024 * 1024 })).toString("utf8"));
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
      validateResponse(row.profile, spec, sample, payload.contract ?? {}); count++;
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
        seo_title,seo_description,published_at,category_ids_csv,tag_ids_csv,editor_user_id,editor_username,editor_display_name,previous_status
        FROM post_revisions WHERE post_id>=30000 AND post_id<95536 ORDER BY post_id,title,slug,body_source,id`).all();
      state.revisionCount = revisions.length;
      state.revisionSemanticSha256 = sha(JSON.stringify(revisions));
    }
    return state;
  } finally { db.close(); }
}

async function round(config, workRoot, seed, fixedFixture, artifacts, lane, roundNumber, concurrency, portCandidates, reservedPorts) {
  const caseRoot = resolve(workRoot, `${lane}-c${concurrency}-r${roundNumber}`);
  let failingRequest = null;
  let responseEvidence = null;
  const runtimeRoot = resolve(caseRoot, "runtime"); const database = resolve(runtimeRoot, "data/vjblog.db");
  await mkdir(dirname(database), { recursive: true }); await copyFile(seed, database);
  if (config.profile === "category-edit") resetMutationFixture(database, concurrency);
  if (config.profile === "post-edit") resetPostMutationFixture(database, concurrency);
  if (config.profile === "admin-read") resetAdminReadFixture(database);
  bindFixtureAuthentication(database, fixedFixture.authentication);
  prepareSqliteFixture("rollback-full", database);
  const seedSha256 = sha(await readFile(database));
  const command = lane === "node-equivalent" ? process.execPath : config.binary;
  const arguments_ = lane === "node-equivalent" ? [nodeApplication] : ["run", lane === "source" ? resolve(config.packageRoot, "api.vj") : artifacts[lane].path];
  const diagnosticCostPath = process.env.VJ_HTTP_PROFILE && lane !== "node-equivalent"
    ? resolve(caseRoot, "component-cost.json") : null;
  return withServerPortLease(portCandidates, { reserved: reservedPorts }, async portLease => {
    const port = portLease.port;
    let child;
    let agent;
    let started;
    let retired = false;
    let termination = null;
    let stdout = ""; let stderr = ""; let logOverflow = false; let spawnError;
    const writeProfile = ["category-edit", "post-edit"].includes(config.profile);
    const authenticated = config.profile !== "public-read";
    try {
      const environment = { ...process.env, VJ_ENV: "development", VJBLOG_ROOT: runtimeRoot, VJBLOG_PACKAGE_ROOT: config.packageRoot,
        VJBLOG_PORT: String(port), VJBLOG_CORS_ORIGIN: "", VJBLOG_REQUEST_LOG: "0", VJBLOG_SQLITE_PROFILE: "rollback-full",
        VJBLOG_SQLITE_DIAGNOSTIC: "1", VJBLOG_RATE_LIMIT_ENABLED: "0", VJBLOG_RATE_LIMIT_MAX_REQUESTS: "0",
        VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS: "0",
        ...(diagnosticCostPath ? { VJ_COMPONENT_COST_PROFILE_FILE: diagnosticCostPath } : {}),
        ...(lane === "source" ? { VJ_RUN_USE_ADJACENT_ARTIFACT: "0" } : {}) };
      delete environment.VJ_STARTUP_TRACE_FILE;
      started = now();
      child = spawn(command, arguments_, { cwd: repoRoot, env: environment, stdio: ["ignore", "pipe", "pipe"] });
      child.once("error", error => { spawnError = error; });
      for (const [stream, capture] of [[child.stdout, true], [child.stderr, false]]) stream.on("data", bytes => {
        if (Buffer.byteLength(stdout) + Buffer.byteLength(stderr) + bytes.length > 1048576) { logOverflow = true; child.kill("SIGTERM"); return; }
        if (capture) stdout += bytes; else stderr += bytes;
      });
      agent = new http.Agent({ keepAlive: true, maxSockets: concurrency });
      const readiness = await ready(port, child, started, agent, runtimeRoot);
      const readyMemory = config.mode === "performance" ? memory(child.pid) : null;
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
      const qualificationCount = writeProfile ? concurrency : config.profile === "admin-read" ? adminReadPaths.length : 3;
      for (let index = 0; index < qualificationCount; index++) {
        const spec = descriptor(config.profile, index, index, 0);
        validateResponse(config.profile, spec, await request(port, spec, agent, authorization), fixedFixture);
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
          validateResponse(config.profile, spec, await request(port, spec, agent, authorization), fixedFixture); warmupRequests++;
        }
        const remaining = config.preloadMs - milliseconds(warmupStarted); if (remaining > 0) await pause(remaining);
      }
      const loadStartMemory = config.mode === "performance" ? memory(child.pid) : null;
      const cpuStart = config.mode === "performance" ? readProcessCpuTimeMs(child.pid) : null;
      const samples = []; const finalItems = writeProfile ? Array(concurrency) : null;
      let next = 0; let failure; let firstLoadResponseMs = null;
      const loadStart = now();
      const clientCpuStart = config.mode === "performance" ? process.cpuUsage() : null;
      async function worker(client) {
        const limit = writeProfile ? Math.floor(config.requests / concurrency) + (client < config.requests % concurrency ? 1 : 0) : Infinity;
        for (let version = 1; version <= limit && !failure; version++) {
          const index = writeProfile ? client + (version - 1) * concurrency : next++;
          if (index >= config.requests) return;
          const spec = descriptor(config.profile, index, client, version);
          const requestStartedFromLoadMs = milliseconds(loadStart);
          let statusCode = null;
          try {
            const response = await request(port, spec, agent, authorization);
            statusCode = response.statusCode;
            samples.push({ index, client, version, path: spec.path, method: spec.method, requestBody: spec.body,
              statusCode: response.statusCode, body: response.body, rawHeaders: response.rawHeaders,
              ...(config.mode === "performance" ? { requestStartedFromLoadMs, latencyMs: response.latencyMs } : {}) });
            validateResponse(config.profile, spec, response, fixedFixture);
            firstLoadResponseMs ??= milliseconds(started, response.completedAtNs);
            if (writeProfile) finalItems[client] = config.profile === "post-edit" ? spec.expected.persistence : spec.expected.item;
          } catch (error) {
            if (!failure) {
              failure = error;
              failingRequest = { index, client, version, path: spec.path, method: spec.method, statusCode };
            }
          }
        }
      }
      await Promise.all(Array.from({ length: concurrency }, (_, client) => worker(client)));
      const loadDurationMs = milliseconds(loadStart);
      const clientCpu = config.mode === "performance" ? process.cpuUsage(clientCpuStart) : null;
      const cpuEnd = config.mode === "performance" ? readProcessCpuTimeMs(child.pid) : null;
      const loadEndMemory = config.mode === "performance" ? memory(child.pid) : null;
      const rawPath = resolve(caseRoot, "responses.json.gz");
      const raw = await compress(Buffer.from(`${JSON.stringify({ schema: "vj-blog-response-evidence/v1", mode: config.mode, profile: config.profile,
        contract: { metadataContract: fixedFixture.metadataContract, publicResponseContract: fixedFixture.publicResponseContract },
        lane, round: roundNumber, concurrency, requests: config.requests, samples })}\n`));
      await writeFile(rawPath, raw, { flag: "wx" });
      responseEvidence = { path: rawPath, sha256: sha(raw), codec: "gzip-json", records: samples.length };
      if (nodeExecution) {
        nodeExecution.after = requireNodeExecution(child.pid, command, arguments_);
        assert.equal(nodeExecution.before.startTicksBefore, nodeExecution.after.startTicksBefore);
      }
      assert.ifError(failure); assert.equal(samples.length, config.requests); assert.ok(!logOverflow, "Application diagnostics exceeded the declared bound");
      const beforeShutdown = databaseState(database, config.profile, finalItems);
      if (config.profile === "post-edit") assert.equal(beforeShutdown.revisionCount, qualificationCount + warmupRequests + config.requests, "Every successful post write retains its full revision effect");
      if (config.profile === "category-edit") validateMutationPublicRead(await request(port, { path: "/api/categories" }, agent), finalItems);
      const preShutdownMemory = config.mode === "performance" ? memory(child.pid) : null;
      const shutdown = termination = await stop(child); retired = true; requireCleanShutdown(shutdown);
      const afterShutdown = databaseState(database, config.profile, finalItems); assert.deepEqual(afterShutdown, beforeShutdown, "Committed business state survives shutdown");
      const sqlite = qualifySqliteProfile("rollback-full", stderr, null,
        { requireDiagnostics: config.sqliteDiagnostics === "required" });
      let componentCostProfile = null;
      if (diagnosticCostPath) {
        try { const bytes = await readFile(diagnosticCostPath); componentCostProfile = { path: diagnosticCostPath, sha256: sha(bytes), bytes: bytes.length }; }
        catch { componentCostProfile = { path: diagnosticCostPath, missing: true }; }
      }
      const databaseArchive = JSON.parse(execFileSync("python3", ["-B", resolve(repoRoot, "scripts/maintenance/archive_owned_database.py"),
        "--repository", repoRoot, "--owned-root", workRoot, "--database", database, "--output", resolve(caseRoot, "database.db.gz"),
        "--expected-sha256", sha(await readFile(database))], { encoding: "utf8", timeout: 60000 }));
      const cpu = summarizeProcessCpu(cpuStart, cpuEnd, loadDurationMs);
      const sorted = samples.map(s => s.latencyMs).sort((a, b) => a - b);
      const databaseAsyncProfile = parseDatabaseAsyncProfile(stderr);
      const result = { schema: "vj-blog-server-round/v2", mode: config.mode, profile: config.profile, phase: config.phase,
        runtime: lane === "node-equivalent" ? "node-vjblog-equivalent" : `vjblog-api-${lane}`, lane, round: roundNumber, concurrency,
        invocation: { command, arguments: arguments_ }, childPid: child.pid, nodeExecution, nodeDatabaseImplementation: lane === "node-equivalent" ? "native-async-pool" : null,
        requests: config.requests, validatedResponseBodies: samples.length, validatedResponseHeaders: samples.length, equivalenceValidated: true,
        readiness: { response: { statusCode: readiness.response.statusCode, body: readiness.response.body, rawHeaders: readiness.response.rawHeaders }, attempts: readiness.attempts },
        warmupRequests, promotionPreloadMs: config.preloadMs, childPid: child.pid, port, shutdown, sqlite,
        fixture: { manifestSha256: sha(await readFile(config.fixtureManifest)), sourceSeedSha256: fixedFixture.seed.sha256,
          metadataContract: fixedFixture.metadataContract ?? null, publicResponseContract: fixedFixture.publicResponseContract ?? null,
          seedSha256, databaseArchive, beforeShutdown, afterShutdown },
        ...(parseHttpProfile(stderr) ? { httpTransportProfile: parseHttpProfile(stderr) } : {}),
        ...(databaseAsyncProfile ? { databaseAsyncProfile } : {}),
        ...(componentCostProfile ? { componentCostProfile } : {}),
        responseEvidence,
        metrics: config.mode !== "performance" ? null : { timeToApplicationReadyMs: readiness.applicationReadyMs, timeToFirstValidResponseMs: readiness.firstValidMs,
          timeToAllPathsReadyMs: allPathsReadyMs, timeToFirstLoadResponseMs: firstLoadResponseMs, readinessRssBytes: readyMemory.rssBytes,
          loadStartRssBytes: loadStartMemory.rssBytes, rssEndBytes: loadEndMemory.rssBytes, peakRssBytesThroughLoad: loadEndMemory.peakRssBytes,
          peakRssBytesBeforeShutdown: preShutdownMemory.peakRssBytes, loadDurationMs,
          clientCpuMs: (clientCpu.user + clientCpu.system) / 1000, clientCpuUtilizationPercent: (clientCpu.user + clientCpu.system) / 1000 / loadDurationMs * 100,
          cpuObservations: { startProcessMs: cpuStart, endProcessMs: cpuEnd }, cpuProcessTimeMs: cpu.processTimeMs,
          cpuMsPerValidatedResponse: cpu.processTimeMs === null ? null : cpu.processTimeMs / samples.length,
          throughputRequestsPerSecond: samples.length * 1000 / loadDurationMs,
          latencyMs: Object.fromEntries([["p50", .5], ["p95", .95], ["p99", .99], ["max", 1]].map(([name, p]) => [name, sorted[Math.min(sorted.length - 1, Math.floor(sorted.length * p))]])) } };
      await persist(resolve(caseRoot, "result.json"), result);
      await persist(resolve(caseRoot, "diagnostics.json"), { stdout, stderr });
      return result;
    } catch (error) {
      const shutdown = termination ?? (retired || !child ? null : await stop(child)); retired = true;
      await persist(resolve(caseRoot, "failure.json"), failureReceipt({ error, port, shutdown, stdout, stderr,
        logOverflow, failingRequest, responseEvidence }));
      throw error;
    } finally {
      try { if (child && !retired) await stop(child); }
      finally { agent?.destroy(); }
    }
  });
}

export async function main(environment = process.env) {
  const config = configuration(environment);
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
  const networkPortPlanPath = resolve(workRoot, "network-port-plan.json");
  await persist(networkPortPlanPath, networkPortPlan);
  const fixture = resolve(workRoot, "seed"); const seed = resolve(fixture, "data/vjblog.db"); await mkdir(fixture);
  const fixedFixture = JSON.parse(await readFile(config.fixtureManifest, "utf8"));
  const seedBytes = await readFile(fixedFixture.seed.path); validateFixtureManifest(fixedFixture, config.profile, seedBytes);
  await mkdir(dirname(seed), { recursive: true }); await writeFile(seed, seedBytes, { flag: "wx" });
  const fixtureEnvironment = { ...environment, VJ_ENV: "development", VJBLOG_ROOT: fixture, VJBLOG_PACKAGE_ROOT: config.packageRoot, VJBLOG_CORS_ORIGIN: "" };
  await seedResponseFixture(seed);
  assert.equal(sha(await readFile(seed)), fixedFixture.seed.sha256, "Validated fixed seed cannot change during preparation");
  const artifacts = {};
  for (const lane of config.lanes.filter(lane => lane === "program" || lane === "aot")) {
    const path = resolve(workRoot, lane + ".vjp");
    execFileSync(config.binary, ["build", ...(lane === "aot" ? ["--aot"] : []), "--emit", "program", resolve(config.packageRoot, "api.vj"), "-o", path],
      { cwd: repoRoot, env: fixtureEnvironment, stdio: "pipe", timeout: 120000 });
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
    networkPortPlanEvidence: { path: networkPortPlanPath, sha256: sha(await readFile(networkPortPlanPath)) }, workRoot, results,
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
