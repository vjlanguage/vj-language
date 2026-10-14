import assert from "node:assert/strict";
import { execFileSync, spawn } from "node:child_process";
import { createHash } from "node:crypto";
import { readFileSync, readdirSync, statSync, writeFileSync, mkdirSync, renameSync } from "node:fs";
import { gzipSync, gunzipSync } from "node:zlib";
import { mkdtemp, rm } from "node:fs/promises";
import http from "node:http";
import net from "node:net";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { prepareProcessResourceObserver, readProcessResourceSnapshot, validateProcessResourceSequence } from "./process_metrics.mjs";
import { telemetryBatch, telemetryCases, telemetryExpected, validateTelemetryResponse } from "./telemetry_contract.mjs";

const stage = resolve(process.env.TELEMETRY_STAGE);
const repo = process.cwd();
const product = JSON.parse(readFileSync(join(stage, "product-identity.json")));
const buildResult = JSON.parse(readFileSync(join(stage, "build-result.json")));
assert.equal(buildResult.exitCode, 0, "Unqualified product build");
const productRoot = resolve(product.binary, "../..");
assert.ok(productRoot.startsWith(resolve(buildResult.prefix) + "/"), "Product outside qualified build prefix");
assert.equal(digest(product.binary), product.sha256, "Qualified binary changed");
const builds = [{ policy: product.buildInfo.executionSolution, productRoot,
  productSha256: Object.fromEntries(inventory(productRoot).map(path => [path, digest(join(productRoot, path))])) }];
const policies = builds.map(build => build.policy);
assert.deepStrictEqual(process.execArgv, [], "Diagnostic driver requires an ordinary Node process");
for (const key of Object.keys(process.env)) {
  assert.ok(!["NODE_OPTIONS", "NODE_PATH", "NODE_COMPILE_CACHE", "NODE_DISABLE_COMPILE_CACHE", "LD_PRELOAD", "LD_LIBRARY_PATH"].includes(key)
    && !key.startsWith("DYLD_"), `Inherited runtime override: ${key}`);
}
const custody = JSON.parse(readFileSync(join(stage, "source-identities-compression.json")));
assert.equal(digest(join(stage, "source-identities.json.gz")), custody.archiveSha256);
const restored = gunzipSync(readFileSync(join(stage, "source-identities.json.gz")));
assert.equal(createHash("sha256").update(restored).digest("hex"), custody.originalSha256);
const inputs = JSON.parse(restored);
const collectorInputs = {};
for (const path of ["scripts/benchmarks/run_telemetry_diagnostic.mjs", "scripts/benchmarks/telemetry_contract.mjs",
  "scripts/benchmarks/process_metrics.mjs", "benchmarks/http/vjTelemetryAggregateServer.vj",
  "benchmarks/http/nodeTelemetryAggregateServer.mjs"]) {
  collectorInputs[path] = digest(resolve(repo, path));
  inputs[path] = collectorInputs[path];
}
const nodeSha256 = digest(process.execPath);
const observer = resolve(process.env.BENCHMARK_PROCESS_METRICS_OBSERVER);
const observerSha256 = digest(observer);
const observerAdmission = prepareProcessResourceObserver(observer);
const count = Number(process.env.TELEMETRY_REQUESTS ?? 256);
const concurrency = Number(process.env.TELEMETRY_CONCURRENCY ?? 16);
assert.ok(Number.isInteger(count) && count > 0 && count <= 10000);
assert.ok(Number.isInteger(concurrency) && concurrency > 0 && concurrency <= 64);
const outputRoot = join(stage, `telemetry-diagnostic-${Date.now()}`);
mkdirSync(outputRoot);
const output = join(outputRoot, "diagnostic.json.gz");
function publish(report) {
  const encoded = Buffer.from(JSON.stringify(report));
  const compressed = gzipSync(encoded);
  assert.ok(gunzipSync(compressed).equals(encoded), "Lossless diagnostic compression failed");
  writeFileSync(output + ".pending", compressed, { flag: "wx" });
  renameSync(output + ".pending", output);
}
let activeChild = null;
function digest(path) { return createHash("sha256").update(readFileSync(path)).digest("hex"); }
function inventory(root, prefix = "") {
  const files = [];
  for (const entry of readdirSync(resolve(root, prefix), { withFileTypes: true })) {
    const path = join(prefix, entry.name);
    if (entry.isDirectory()) files.push(...inventory(root, path));
    else if (statSync(resolve(root, path)).isFile()) files.push(path);
  }
  return files.sort();
}
function verifyGeneration() {
  for (const [path, hash] of Object.entries(inputs)) assert.equal(digest(resolve(repo, path)), hash, `Changed input: ${path}`);
  for (const build of builds) {
    assert.deepStrictEqual(inventory(build.productRoot), Object.keys(build.productSha256).sort(), "Product inventory changed");
    for (const [path, hash] of Object.entries(build.productSha256)) {
      assert.equal(digest(resolve(build.productRoot, path)), hash, `Changed product: ${path}`);
    }
  }
  assert.equal(digest(observer), observerSha256);
  assert.equal(digest(process.execPath), nodeSha256);
}
const now = () => process.hrtime.bigint();
const elapsed = (start, end = now()) => Number(end - start) / 1e6;
const delay = ms => new Promise(resolveDelay => setTimeout(resolveDelay, ms));
async function availablePort() {
  const socket = net.createServer();
  await new Promise((resolveListen, reject) => { socket.once("error", reject); socket.listen(0, "127.0.0.1", resolveListen); });
  const port = socket.address().port;
  await new Promise((resolveClose, reject) => socket.close(error => error ? reject(error) : resolveClose()));
  return port;
}
function request(port, spec, agent, started) {
  return new Promise((resolveRequest, reject) => {
    const requestStarted = now();
    let settled = false;
    let incoming = null;
    let timer;
    const finish = (error, response) => {
      if (settled) return;
      settled = true; clearTimeout(timer);
      if (error) reject(error); else resolveRequest(response);
    };
    const body = spec.body ?? "";
    const outgoing = http.request({ hostname: "127.0.0.1", port,
      method: spec.method ?? "POST", path: spec.path ?? "/v1/aggregate", agent,
      headers: { "content-type": spec.contentType ?? "application/json; charset=utf-8", "content-length": Buffer.byteLength(body) },
    }, response => {
      incoming = response;
      let text = "";
      response.setEncoding("utf8");
      response.on("data", chunk => { text += chunk; });
      response.once("end", () => finish(null, { statusCode: response.statusCode, rawHeaders: response.rawHeaders,
        body: text, latencyMs: elapsed(requestStarted), completedElapsedMs: elapsed(started) }));
      response.once("aborted", () => finish(new Error("Incomplete telemetry response")));
      response.once("error", finish);
      response.once("close", () => { if (!response.complete) finish(new Error("Telemetry response closed early")); });
    });
    timer = setTimeout(() => outgoing.destroy(new Error("Telemetry request exceeded absolute 10000ms deadline")), 10000);
    outgoing.once("error", finish);
    outgoing.once("close", () => { if (!settled && (!incoming || !incoming.complete)) finish(new Error("Telemetry request closed early")); });
    outgoing.end(body);
  });
}

async function run(build, lane, order) {
  verifyGeneration();
  const port = await availablePort();
  const root = await mkdtemp(join(tmpdir(), "vj-telemetry-"));
  const command = lane === "source" ? join(build.productRoot, "bin/vj") : process.execPath;
  const args = lane === "source" ? ["run", resolve(repo, "benchmarks/http/vjTelemetryAggregateServer.vj")]
    : [resolve(repo, "benchmarks/http/nodeTelemetryAggregateServer.mjs")];
  const environment = {
    PATH: "/opt/homebrew/bin:/usr/local/bin:/usr/bin:/bin:/usr/sbin:/sbin",
    HOME: process.env.HOME, TMPDIR: tmpdir(), LANG: "C", LC_ALL: "C",
    BENCHMARK_PORT: String(port), VJ_ARTIFACT_ROOT: build.productRoot,
    VJ_RUN_CACHE: "0", VJ_RUN_USE_ADJACENT_ARTIFACT: "0", VJ_RUN_CACHE_DIR: join(root, "cache"),
  };
  if (lane === "source" && process.env.TELEMETRY_CENSUS === "1") {
    environment.VJ_CPP_EXECUTION_CENSUS_FILE = join(outputRoot, "execution-census.jsonl");
  }
  const started = now();
  const child = spawn(command, args, { cwd: repo, env: environment, stdio: ["ignore", "pipe", "pipe"] });
  activeChild = child;
  let stdout = "", stderr = "", spawnError = null, forced = false;
  child.stdout.on("data", chunk => { stdout += chunk; });
  child.stderr.on("data", chunk => { stderr += chunk; });
  child.once("error", error => { spawnError = error; });
  const closed = new Promise(resolveClose => child.once("close", (code, signal) => resolveClose({ code, signal })));
  const readinessAgent = new http.Agent({ keepAlive: false });
  const loadAgent = new http.Agent({ keepAlive: true, maxSockets: concurrency });
  const snapshots = {};
  const observe = (name, boundary) => {
    const observationStartedMs = elapsed(started);
    const snapshot = readProcessResourceSnapshot(child.pid, observer);
    snapshots[name] = { ...snapshot, boundaryElapsedMs: boundary, observationStartedMs, observationCompletedMs: elapsed(started) };
    validateProcessResourceSequence(Object.values(snapshots));
    return snapshots[name];
  };
  try {
    let ready;
    let lastError = "";
    const deadline = Date.now() + 30000;
    while (Date.now() < deadline) {
      if (spawnError) throw spawnError;
      if (child.exitCode !== null) throw new Error(`Telemetry child exited before ready (${child.exitCode}): ${stdout}\n${stderr}`);
      let response;
      try { response = await request(port, telemetryCases[0], readinessAgent, started); }
      catch (error) { lastError = error.message; await delay(5); continue; }
      validateTelemetryResponse(response, telemetryCases[0].expected, 200);
      ready = response; break;
    }
    if (!ready) throw new Error(`Telemetry readiness timeout: ${lastError}`);
    const startup = observe("firstValidHealth", ready.completedElapsedMs);
    const cases = [];
    for (const spec of telemetryCases) {
      const response = await request(port, spec, readinessAgent, started);
      validateTelemetryResponse(response, spec.expected, spec.status);
      cases.push({ name: spec.name, response });
    }
    const allCasesReady = elapsed(started);
    const qualified = observe("allPathsReady", allCasesReady);
    const beginResources = observe("loadStart", elapsed(started));
    let next = 0, workerError = null;
    const responses = [];
    const loadStart = now();
    await Promise.all(Array.from({ length: concurrency }, async () => {
      try {
        while (!workerError) {
          const index = next++;
          if (index >= count) return;
          const batchId = `load_${String(index).padStart(10, "0")}`;
          const response = await request(port, { body: telemetryBatch(batchId) }, loadAgent, started);
          validateTelemetryResponse(response, telemetryExpected(batchId), 200);
          responses.push({ index, batchId, response });
        }
      } catch (error) { workerError ??= error; }
    }));
    if (workerError) throw workerError;
    const loadDurationMs = elapsed(loadStart);
    const endResources = observe("loadEnd", elapsed(started));
    const preShutdown = observe("beforeShutdown", elapsed(started));
    assert.equal(responses.length, count);
    const cpu = endResources.cpuTotalMs - beginResources.cpuTotalMs;
    const latencies = responses.map(row => row.response.latencyMs).sort((a, b) => a - b);
    loadAgent.destroy(); readinessAgent.destroy();
    child.kill("SIGTERM");
    let timer;
    const lifecycle = await Promise.race([closed, new Promise(resolveTimeout => {
      timer = setTimeout(() => { forced = true; child.kill("SIGKILL"); resolveTimeout(null); }, 5000);
    })]);
    clearTimeout(timer);
    assert.ok(lifecycle && lifecycle.code === 0 && lifecycle.signal === null && !forced, `Non-normal telemetry shutdown: ${JSON.stringify(lifecycle)}`);
    if (lane === "source") assert.ok(
      stdout.includes(`- C++ execution backend: ${build.policy}`) ||
      stdout.includes(`C++ component engine (build strategy: ${build.policy})`),
      "Missing normal C++ backend evidence");
    verifyGeneration();
    return { policy: build.policy, lane, pairOrder: order, command: [command, ...args], environment: environment, requests: count, concurrency, validatedResponseBodies: count, validatedResponseHeaders: count,
      timeToReadyMs: ready.completedElapsedMs, timeToAllPathsReadyMs: allCasesReady,
      readinessResponse: ready, qualifiedCases: cases, loadResponses: responses,
      processResources: { source: "darwin-task-info/v1", observer, observerSha256, processId: child.pid, snapshots },
      cpuThroughFirstValidHealthMs: startup.cpuTotalMs, cpuThroughAllPathsReadyMs: qualified.cpuTotalMs,
      cpuProcessTimeMs: cpu, cpuMsPerValidatedResponse: cpu / count,
      peakRssBytesThroughLoad: endResources.peakResidentSetBytes, peakRssBytesBeforeShutdown: preShutdown.peakResidentSetBytes,
      loadDurationMs, throughputRequestsPerSecond: count / (loadDurationMs / 1000),
      latencyP95Ms: latencies[Math.ceil(latencies.length * 0.95) - 1],
      childExitCode: lifecycle.code, childSignalCode: lifecycle.signal, shutdownForced: forced, stdout, stderr };
  } catch (error) {
    throw new Error(`${error.stack}\nTelemetry command: ${JSON.stringify([command, ...args])}\nstdout:\n${stdout}\nstderr:\n${stderr}`, { cause: error });
  } finally {
    readinessAgent.destroy(); loadAgent.destroy();
    if (child.exitCode === null && child.signalCode === null) child.kill("SIGKILL");
    await closed;
    activeChild = null;
    await rm(root, { recursive: true, force: true });
  }
}

const report = { schema: "vj-telemetry-diagnostic/v1", performanceScoringEnabled: false,
  scope: "short-load correctness/cost diagnostic only; not sustained benchmark acceptance", nodeVersion: process.version,
  count, concurrency, observerAdmission, nodeSha256, collectorInputs,
  sourceIdentityArchive: { path: join(stage, "source-identities.json.gz"), ...custody }, builds,
  executionCensusEnabled: process.env.TELEMETRY_CENSUS === "1", rows: [], failure: null };
try {
  for (const [index, build] of builds.entries()) {
    const info = JSON.parse(execFileSync(join(build.productRoot, "bin/vj"), ["build-info"], { encoding: "utf8" }));
    assert.equal(info.executionSolution, build.policy); assert.equal(info.schema, "vj-build-info/v1");
    const order = index % 2 ? ["node-equivalent", "source"] : ["source", "node-equivalent"];
    for (const lane of order) {
      console.log(`Qualifying ${build.policy} ${lane}`);
      report.rows.push(await run(build, lane, order));
      publish(report);
    }
  }
  assert.equal(report.rows.length, policies.length * 2, "Missing policy/lane rows");
  assert.equal(new Set(report.rows.map(row => `${row.policy}:${row.lane}`)).size, policies.length * 2, "Duplicate policy/lane rows");
  assert.ok(policies.every(policy => ["source", "node-equivalent"].every(lane => report.rows.some(row => row.policy === policy && row.lane === lane))));
} catch (error) { report.failure = error.stack; process.exitCode = 1; }
finally {
  if (activeChild) activeChild.kill("SIGKILL");
  publish(report);
}
if (report.failure) console.error(report.failure);
