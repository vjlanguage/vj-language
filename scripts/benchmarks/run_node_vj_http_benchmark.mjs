import { execFileSync, spawn } from "node:child_process";
import { access, mkdir, mkdtemp, readFile, rm, writeFile } from "node:fs/promises";
import { createHash } from "node:crypto";
import { existsSync, readdirSync, readFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import http from "node:http";
import net from "node:net";
import {
  prepareProcessResourceObserver,
  readProcessCpuTimeMs,
  readProcessResourceSnapshot,
  summarizeProcessCpu,
  validateProcessResourceSequence,
} from "./process_metrics.mjs";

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
const benchmarkWorkload = String(process.env.BENCHMARK_WORKLOAD ?? "shape");
const workloadServers = {
  shape: {
    node: "nodeExpressBenchmarkServer.mjs",
    vj: "vjExpressBenchmarkServer.vj",
    runtimeSuffix: "",
  },
  middleware: {
    node: "nodeExpressMiddlewareBenchmarkServer.mjs",
    vj: "vjExpressMiddlewareBenchmarkServer.vj",
    runtimeSuffix: "-middleware",
  },
  "middleware-stateful": {
    node: "nodeExpressStatefulMiddlewareBenchmarkServer.mjs",
    vj: "vjExpressStatefulMiddlewareBenchmarkServer.vj",
    runtimeSuffix: "-middleware-stateful",
  },
};
const selectedWorkload = workloadServers[benchmarkWorkload];
if (!selectedWorkload) {
  throw new Error(`BENCHMARK_WORKLOAD must be one of: ${Object.keys(workloadServers).join(", ")}`);
}
const statefulMiddlewareWorkload = benchmarkWorkload === "middleware-stateful";
const nodeServer = resolve(repoRoot, "benchmarks/http", selectedWorkload.node);
const vjServer = resolve(repoRoot, "benchmarks/http", selectedWorkload.vj);
const nodeRawFrameServer = resolve(repoRoot, "benchmarks/http/nodeRawFrameBenchmarkServer.mjs");
const vjRawFrameServer = resolve(repoRoot, "tests/express/nativeFrameRouteServer.vj");
function discoverVjBinary() {
  if (process.env.VJ_BINARY) return resolve(process.env.VJ_BINARY);
  if (process.env.VJ_ARTIFACT_ROOT) {
    return resolve(process.env.VJ_ARTIFACT_ROOT, "bin/vj");
  }
  const conventional = resolve(repoRoot, "zig-out/bin/vj");
  if (existsSync(conventional)) return conventional;
  const targetRoot = resolve(repoRoot, "zig-out/targets");
  if (existsSync(targetRoot)) {
    const candidates = [];
    const visit = directory => {
      for (const entry of readdirSync(directory, { withFileTypes: true })) {
        const path = resolve(directory, entry.name);
        if (entry.isDirectory()) visit(path);
        else if (entry.isFile() && entry.name === "vj" && directory.endsWith("/bin")) {
          candidates.push(path);
        }
      }
    };
    visit(targetRoot);
    if (candidates.length === 1) return candidates[0];
    if (candidates.length > 1) {
      candidates.sort((left, right) => right.localeCompare(left));
      return candidates[0];
    }
  }
  return conventional;
}
const vjBinary = discoverVjBinary();
const outputPath = resolve(process.env.BENCHMARK_OUTPUT ?? "/tmp/vj-node-http-baseline.json");
const requests = Number(process.env.BENCHMARK_REQUESTS ?? 400);
const concurrencies = String(
  process.env.BENCHMARK_CONCURRENCIES ?? process.env.BENCHMARK_CONCURRENCY ?? "1,4,16,64",
)
  .split(",")
  .map(value => Number(value.trim()))
  .filter((value, index, values) => Number.isInteger(value) && value > 0 && values.indexOf(value) === index);
const rounds = Number(process.env.BENCHMARK_ROUNDS ?? 2);
// Keep a promotion-settling window separate from the measured load.  The
// same delay is applied to Node and VJ lanes so the comparison remains paired.
const promotionPreloadMs = Number(process.env.BENCHMARK_PROMOTION_PRELOAD_MS ?? 0);
// Startup traces are diagnostic evidence, not part of the ordinary product
// path. Keep the historical default for qualification runs, while allowing
// performance runs to exclude trace-file I/O from request latency.
const captureStartupTrace = String(process.env.BENCHMARK_CAPTURE_STARTUP_TRACE ?? "1") === "1";
const benchmarkOnly = new Set(
  String(process.env.BENCHMARK_ONLY ?? "all")
    .split(",")
    .map(value => value.trim())
    .filter(Boolean),
);
const laneEnabled = lane => benchmarkOnly.has("all") || benchmarkOnly.has(lane);
const retiredBenchmarkLanes = ["native", "vj-raw", "node-raw"];
const selectedRetiredLane = retiredBenchmarkLanes.find(lane => benchmarkOnly.has(lane));
if (selectedRetiredLane) {
  throw new Error(
    `benchmark lane '${selectedRetiredLane}' is retired; use node,source,program,aot on the maintained component-runtime path`,
  );
}

async function assertPortAvailable(port) {
  await new Promise((resolveAvailable, rejectUnavailable) => {
    const probe = net.createServer();
    probe.unref();
    probe.once("error", error => {
      rejectUnavailable(new Error(`benchmark port ${port} is unavailable before process start: ${error.message}`));
    });
    probe.listen({ host: "127.0.0.1", port }, () => {
      probe.close(closeError => closeError ? rejectUnavailable(closeError) : resolveAvailable());
    });
  });
}

function nowNs() {
  return process.hrtime.bigint();
}

function milliseconds(start, end = nowNs()) {
  return Number(end - start) / 1_000_000;
}

async function readStartupTrace(tracePath) {
  if (!tracePath) return null;
  try {
    const events = (await readFile(tracePath, "utf8"))
      .split("\n")
      .filter(Boolean)
      .map(line => JSON.parse(line));
    const listener = events.find(event =>
      event.phase === "native.listener.ready" || event.phase === "listener.ready",
    );
    const mainEntry = events.find(event => event.phase === "process.main.entry");
    return {
      runtimeTimeToListenerMs: typeof listener?.elapsed_ms === "number" ? listener.elapsed_ms : null,
      runtimeTimeToMainMs: typeof mainEntry?.elapsed_ms === "number" ? mainEntry.elapsed_ms : null,
      tracePid: listener?.trace_pid ?? mainEntry?.trace_pid ?? null,
      events,
    };
  } catch {
    return null;
  }
}

function readRssBytes(pid) {
  try {
    const output = execFileSync("ps", ["-o", "rss=", "-p", String(pid)], { encoding: "utf8" }).trim();
    return Number(output) * 1024;
  } catch {
    return null;
  }
}

function childOwnsListenPort(pid, port) {
  if (process.platform !== "darwin" && process.platform !== "linux") return null;
  try {
    const output = execFileSync(
      "lsof",
      ["-nP", "-a", "-p", String(pid), `-iTCP:${port}`, "-sTCP:LISTEN"],
      { encoding: "utf8", stdio: ["ignore", "pipe", "ignore"] },
    );
    return output.split("\n").some(line => line.includes(`:${port}`));
  } catch (error) {
    // Minimal comparison containers do not always ship lsof.  An unavailable
    // ownership oracle is unknown evidence, not a failed ownership check;
    // the readiness response and child liveness remain the authoritative
    // product boundary in that environment.
    if (error?.code === "ENOENT") return null;
    return false;
  }
}

function listenOwnerPid(port) {
  if (process.platform !== "darwin" && process.platform !== "linux") return null;
  try {
    const output = execFileSync(
      "lsof",
      ["-nP", "-a", `-iTCP:${port}`, "-sTCP:LISTEN", "-F", "p"],
      { encoding: "utf8", stdio: ["ignore", "pipe", "ignore"] },
    );
    const match = output.match(/(?:^|\n)p(\d+)\n?/);
    return match ? Number(match[1]) : null;
  } catch (error) {
    if (error?.code === "ENOENT") return null;
    return null;
  }
}

function requestOnce(port, path, options = {}) {
  const method = options.method ?? "GET";
  const body = options.body ?? "";
  const headers = options.headers ?? {};
  return new Promise((resolveRequest, reject) => {
    const started = nowNs();
    const request = http.request({ hostname: "127.0.0.1", port, path, method, headers, agent: options.agent }, response => {
      let body = "";
      response.setEncoding("utf8");
      response.on("data", chunk => { body += chunk; });
      response.on("end", () => resolveRequest({
        statusCode: response.statusCode,
        body,
        headers: Object.fromEntries(Object.entries(response.headers).map(([name, value]) => [
          name.toLowerCase(), Array.isArray(value) ? value.join(", ") : String(value ?? ""),
        ])),
        latencyMs: milliseconds(started),
        reusedSocket: request.reusedSocket === true,
      }));
    });
    request.setTimeout(Number(process.env.BENCHMARK_REQUEST_TIMEOUT_MS ?? 10_000), () => {
      request.destroy(new Error("request timeout"));
    });
    request.on("error", reject);
    request.end(body);
  });
}

function validateJsonResponse(response, expectedBody, context) {
  if (response.statusCode !== 200) {
    throw new Error(`unexpected status for ${context}: ${response.statusCode}`);
  }
  if (response.body !== expectedBody) {
    throw new Error(`unexpected body for ${context}: ${response.body}`);
  }
  validateRequiredHeaders(response, context);
}

// This fixture's application contract has one required response header. Keep
// it as an explicit manifest so a workload cannot silently pass by checking
// only status and body while omitting header validation.
const requiredHeaderManifest = Object.freeze({
  "content-type": value => /^application\/json(?:;|$)/i.test(value),
});

function validateRequiredHeaders(response, context) {
  for (const [name, predicate] of Object.entries(requiredHeaderManifest)) {
    const value = response.headers?.[name] ?? "";
    if (!predicate(value)) throw new Error(`missing required header ${name} for ${context}: ${value}`);
  }
}

async function readMiddlewareCount(port, agent, context) {
  const response = await requestOnce(port, "/middleware/count", { agent });
  if (response.statusCode !== 200) {
    throw new Error(`unexpected status for ${context}: ${response.statusCode}`);
  }
  validateRequiredHeaders(response, context);
  let decoded;
  try {
    decoded = JSON.parse(response.body);
  } catch (error) {
    throw new Error(`invalid counter JSON for ${context}: ${error.message}`);
  }
  if (!Number.isSafeInteger(decoded?.count) || decoded.count < 0) {
    throw new Error(`invalid middleware counter for ${context}: ${response.body}`);
  }
  return decoded.count;
}

async function waitReady(port, child, started, agent, readyPath = "/health", readyBody = '"status":"ok"') {
  const deadline = Date.now() + Number(process.env.BENCHMARK_STARTUP_TIMEOUT_MS ?? 120_000);
  let lastError = "";
  let exited = false;
  let exitCode = null;
  let signalCode = null;
  let requestAttempts = 0;
  let failedRequestAttempts = 0;
  const failedRequestErrors = [];
  const phaseTimes = {
    spawnedMs: milliseconds(started),
    tcpConnectMs: null,
    responseMs: null,
    ownershipCheckMs: null,
    requestAttempts: 0,
    failedRequestAttempts: 0,
    failedRequestErrors,
    attempts: [],
  };
  const onExit = (code, signal) => {
    exited = true;
    exitCode = code;
    signalCode = signal;
  };
  child.once("exit", onExit);
  const assertAlive = () => {
    if (child.spawnError) throw child.spawnError;
    if (exited || child.exitCode !== null || child.signalCode !== null) {
      throw new Error(`server exited before readiness with code ${exitCode ?? child.exitCode ?? "unknown"} signal ${signalCode ?? "none"}`);
    }
  };
  try {
    // The first complete HTTP response is the only readiness boundary. A
    // separate bare TCP probe is not an independent runtime fact: on the VJ
    // listener it creates an accepted-but-idle parser slot and can delay the
    // following HTTP request. Measuring that probe would therefore measure a
    // benchmark-induced side effect rather than process startup.
    while (Date.now() < deadline) {
      assertAlive();
      requestAttempts += 1;
      try {
        // Reuse the same direct Node HTTP client used by the load phase. It
        // never consults the process proxy environment and therefore keeps
        // localhost readiness independent of curl/proxy configuration.
        const response = await requestOnce(port, readyPath, { agent });
        phaseTimes.attempts.push({
          attempt: requestAttempts,
          elapsedMs: milliseconds(started),
          ownerPid: listenOwnerPid(port),
          result: "response",
        });
        phaseTimes.responseMs = milliseconds(started);
        phaseTimes.requestAttempts = requestAttempts;
        phaseTimes.failedRequestAttempts = failedRequestAttempts;
        assertAlive();
        const readyContentType = response.headers?.["content-type"] ?? "";
        if (response.statusCode === 200 && response.body.includes(readyBody) &&
            /^application\/json(?:;|$)/i.test(readyContentType)) {
          const readinessResponseMs = milliseconds(started);
          // Record runtime readiness before the optional ownership audit.
          // `lsof` can take hundreds of milliseconds on macOS for a freshly
          // linked native executable; that diagnostic must not become part of
          // the application's startup measurement.
          const applicationReadyMs = milliseconds(started);
          const ownsPort = childOwnsListenPort(child.pid, port);
          phaseTimes.ownershipCheckMs = milliseconds(started);
          const ownerPid = listenOwnerPid(port);
          if (ownsPort === false || (ownerPid !== null && ownerPid !== child.pid)) {
            throw new Error(
              `readiness response was not served by child pid ${child.pid} on port ${port} ` +
              `(listenOwnerPid=${ownerPid ?? "unknown"})`,
            );
          }
          return {
            // The readiness request itself is the first complete transport
            // probe. Do not open a separate bare TCP connection: libhv can
            // retain such an idle parser slot until its timeout, which makes
            // only the VJ lane appear to have a slow startup.
            portReadyMs: readinessResponseMs,
            applicationReadyMs,
            firstRequestMs: response.latencyMs,
            phaseTimes,
            listenOwnerPid: ownerPid,
          };
        }
        lastError = `status=${response.statusCode} body=${response.body}`;
      } catch (error) {
        failedRequestAttempts += 1;
        if (phaseTimes.attempts.length < 32) {
          phaseTimes.attempts.push({
            attempt: requestAttempts,
            elapsedMs: milliseconds(started),
            ownerPid: listenOwnerPid(port),
            result: String(error?.code ?? error?.message ?? error),
          });
        }
        if (failedRequestErrors.length < 8) {
          failedRequestErrors.push(String(error?.code ?? error?.message ?? error));
        }
        if (exited || child.exitCode !== null || child.signalCode !== null) throw error;
        lastError = error.message;
      }
      await new Promise(resolveDelay => setTimeout(resolveDelay, 25));
    }
    throw new Error(`server did not become ready: ${lastError}`);
  } finally {
    child.off("exit", onExit);
  }
}

async function waitPortReady(port, child, started) {
  const deadline = Date.now() + Number(process.env.BENCHMARK_STARTUP_TIMEOUT_MS ?? 120_000);
  let lastError = "";
  let exited = false;
  let exitCode = null;
  let signalCode = null;
  const onExit = (code, signal) => {
    exited = true;
    exitCode = code;
    signalCode = signal;
  };
  child.once("exit", onExit);
  const assertAlive = () => {
    if (exited || child.exitCode !== null || child.signalCode !== null) {
      throw new Error(`server exited before port readiness with code ${exitCode ?? child.exitCode ?? "unknown"} signal ${signalCode ?? "none"}`);
    }
  };
  try {
    while (Date.now() < deadline) {
      assertAlive();
      try {
        await new Promise((resolvePort, rejectPort) => {
          const socket = net.createConnection({ host: "127.0.0.1", port });
          // A refused or half-open localhost probe must not occupy the whole
          // readiness measurement until the OS TCP retry timer expires. The
          // curl control uses a bounded connect timeout; keep the Node probe
          // equivalent so one transient socket cannot manufacture hundreds of
          // milliseconds of startup cost.
          const finish = callback => {
            socket.removeListener("error", rejectPort);
            socket.removeListener("timeout", finishTimeout);
            socket.destroy();
            callback();
          };
          const finishTimeout = () => {
            finish(() => rejectPort(new Error("TCP connect timeout")));
          };
          socket.setTimeout(Number(process.env.BENCHMARK_CONNECT_TIMEOUT_MS ?? 50));
          socket.once("timeout", finishTimeout);
          socket.once("connect", () => finish(resolvePort));
          socket.once("error", error => finish(() => rejectPort(error)));
        });
        assertAlive();
        return { portReadyMs: milliseconds(started) };
      } catch (error) {
        if (exited || child.exitCode !== null || child.signalCode !== null) throw error;
        lastError = error.message;
      }
      await new Promise(resolveDelay => setTimeout(resolveDelay, 5));
    }
    throw new Error(`server did not become port-ready: ${lastError}`);
  } finally {
    child.off("exit", onExit);
  }
}

async function stopChild(child) {
  if (child.exitCode !== null || child.signalCode !== null) {
    return { forced: false, exitCode: child.exitCode, signalCode: child.signalCode };
  }
  const closed = new Promise(resolveChild => child.once("close", (exitCode, signalCode) => {
    resolveChild({ exitCode, signalCode });
  }));
  child.kill("SIGTERM");
  let forced = false;
  const deadline = Date.now() + 2_000;
  while (child.exitCode === null && Date.now() < deadline) {
    await new Promise(resolveDelay => setTimeout(resolveDelay, 25));
  }
  if (child.exitCode === null) {
    forced = true;
    child.kill("SIGKILL");
  }
  const result = await closed;
  return { forced, ...result };
}

async function runRound(name, command, args, port, round, concurrency, environment = {}) {
  await assertPortAvailable(port);
  const started = nowNs();
  const child = spawn(command, args, {
    cwd: repoRoot,
    env: { ...process.env, BENCHMARK_PORT: String(port), ...environment },
    stdio: ["ignore", "pipe", "pipe"],
  });
  let stdout = "";
  let stderr = "";
  child.stdout.on("data", chunk => { stdout += chunk; });
  child.stderr.on("data", chunk => { stderr += chunk; });
  child.spawnError = null;
  child.on("error", error => { child.spawnError = error; });

  let shutdown = null;
  const agent = new http.Agent({ keepAlive: true, maxSockets: Math.max(1, concurrency) });
  try {
    let portReadiness;
    let readiness;
    try {
      readiness = await waitReady(port, child, started, agent);
      portReadiness = { portReadyMs: readiness.portReadyMs };
    } catch (error) {
      shutdown = await stopChild(child);
      throw new Error(
        `${error.message} (childExitCode=${shutdown.exitCode ?? "unknown"}, ` +
        `childSignal=${shutdown.signalCode ?? "unknown"})\n` +
        `child stdout:\n${stdout.slice(-20_000)}\n` +
        `child stderr:\n${stderr.slice(-20_000)}`,
      );
    }
    const rssBytes = readRssBytes(child.pid);
    const resourceSnapshots = {};
    const observeResources = (label) => {
      if (!processObserver) return null;
      if (child.exitCode !== null || child.signalCode !== null) {
        throw new Error("process exited before resource observation");
      }
      const snapshot = readProcessResourceSnapshot(child.pid, processObserver);
      resourceSnapshots[label] = snapshot;
      validateProcessResourceSequence(Object.values(resourceSnapshots));
      return snapshot;
    };
    // A promotion window must execute ordinary validated product requests. A
    // passive sleep leaves JIT/trace compilation to the measured load, which
    // makes the promoted lane include compiler contention instead of a
    // settled promoted runtime.
    if (promotionPreloadMs > 0) {
      const preloadStartedAt = Date.now();
      // A bounded number of ordinary requests crosses the feedback thresholds;
      // the rest of the window lets background compilation settle without
      // producing unbounded startup-trace volume.
      // Exercise every ordinary route enough times to cross the native
      // promotion threshold.  Derive the route from the global warmup index;
      // using only the client index starves two routes at concurrency=1 and
      // makes the measured promoted phase include their first compilation.
      const warmupBatches = Math.max(1, Math.ceil(48 / Math.max(1, concurrency)));
      for (let batch = 0; batch < warmupBatches; batch += 1) {
        const warmup = Array.from({ length: Math.max(1, concurrency) }, async (_, client) => {
          const workload = (batch * Math.max(1, concurrency) + client) % 3;
          const path = workload === 0 ? "/health" : workload === 1 ? "/api/items/42" : "/api/echo";
          const options = workload === 2
            ? { method: "POST", body: JSON.stringify({ name: "vj" }), headers: { "content-type": "application/json" }, agent }
            : { agent };
          const response = await requestOnce(port, path, options);
          const expectedBody = workload === 0
            ? '{"status":"ok"}'
            : workload === 1
              ? '{"id":"42","status":"ok"}'
              : '{"echo":"vj","status":"ok"}';
          validateJsonResponse(response, expectedBody, `promotion warmup ${options.method ?? "GET"} ${path}`);
        });
        await Promise.all(warmup);
      }
      const remainingPreloadMs = promotionPreloadMs - (Date.now() - preloadStartedAt);
      if (remainingPreloadMs > 0) await new Promise(resolveDelay => setTimeout(resolveDelay, remainingPreloadMs));
    }
    const resourceStarted = observeResources("loadStart");
    const middlewareCountBeforeLoad = statefulMiddlewareWorkload
      ? await readMiddlewareCount(port, agent, "middleware count before measured load")
      : null;
    const latencies = [];
    let completed = 0;
    let reusedSocketCount = 0;
    let next = 0;
    let failure = null;
    async function worker() {
      while (true) {
        const index = next++;
        if (index >= requests || failure) return;
        try {
          const workload = index % 3;
          const path = workload === 0 ? "/health" : workload === 1 ? "/api/items/42" : "/api/echo";
          const options = workload === 2
            ? { method: "POST", body: JSON.stringify({ name: "vj" }), headers: { "content-type": "application/json" }, agent }
            : { agent };
          const response = await requestOnce(port, path, options);
          const expectedBody = workload === 0
            ? '{"status":"ok"}'
            : workload === 1
              ? '{"id":"42","status":"ok"}'
              : '{"echo":"vj","status":"ok"}';
          validateJsonResponse(response, expectedBody, `${options.method ?? "GET"} ${path}`);
          if (response.reusedSocket) reusedSocketCount += 1;
          latencies.push(response.latencyMs);
          completed += 1;
        } catch (error) {
          failure = error;
        }
      }
    }
    const cpuStartedMs = readProcessCpuTimeMs(child.pid);
    const loadStarted = nowNs();
    await Promise.all(Array.from({ length: concurrency }, worker));
    const loadDurationMs = milliseconds(loadStarted);
    const middlewareCountAfterLoad = statefulMiddlewareWorkload
      ? await readMiddlewareCount(port, agent, "middleware count after measured load")
      : null;
    if (statefulMiddlewareWorkload && middlewareCountAfterLoad - middlewareCountBeforeLoad !== completed) {
      throw new Error(
        `middleware side-effect count mismatch: before=${middlewareCountBeforeLoad} ` +
        `after=${middlewareCountAfterLoad} validated=${completed}`,
      );
    }
    const rssEndBytes = readRssBytes(child.pid);
    const resourceEnded = observeResources("loadEnd");
    const cpu = resourceStarted && resourceEnded
      ? {
          processTimeMs: resourceEnded.cpuTotalMs - resourceStarted.cpuTotalMs,
          utilizationPercent: (resourceEnded.cpuTotalMs - resourceStarted.cpuTotalMs) /
            loadDurationMs * 100,
        }
      : summarizeProcessCpu(cpuStartedMs, readProcessCpuTimeMs(child.pid), loadDurationMs);
    const shutdownStarted = nowNs();
    shutdown = await stopChild(child);
    const startupTrace = captureStartupTrace
      ? await readStartupTrace(environment.VJ_STARTUP_TRACE_FILE)
      : null;
    if (captureStartupTrace && environment.VJ_BENCHMARK_EXPECT_SOURCE === "1") {
      const phases = new Set(startupTrace?.events?.map(event => event.phase) ?? []);
      if (phases.has("run.select.prepared-image") || phases.has("run.select.linked-image") ||
          phases.has("run-cache.load")) {
        throw new Error("source lane selected a source-free artifact");
      }
      const componentSourceCompilation = phases.has("semantic.analysis") &&
        phases.has("cpp.checked-program-lowering") &&
        phases.has("cpp.component-runtime.capabilities") &&
        // Ordinary `vj run` publishes and re-admits its checked package
        // before creating the component session. The artifact-backed path
        // therefore records component runtime admission rather than the
        // source-session constructor timer.
        (phases.has("cpp.component-session-admission") || phases.has("artifact.file-read") ||
          // The current source owner records component admission through the
          // runtime capability/storage/scheduler phases rather than emitting
          // the legacy session-admission marker.
          phases.has("cpp.component-runtime.scheduler"));
      if (!componentSourceCompilation) {
        throw new Error(
          `source lane did not use the maintained component runtime; phases=${Array.from(phases).join(",")}`,
        );
      }
    }
    if (captureStartupTrace && environment.VJ_BENCHMARK_EXPECT_AOT === "1") {
      const phases = new Set(startupTrace?.events?.map(event => event.phase) ?? []);
      if (!phases.has("cpp.component-runtime.aot")) {
        throw new Error(
          `AOT lane did not enter authenticated AOT admission; phases=${Array.from(phases).join(",")}`,
        );
      }
      if (!phases.has("cpp.component-tier.native-optimized-published")) {
        throw new Error(
          `AOT lane did not publish the optimized tier; phases=${Array.from(phases).join(",")}`,
        );
      }
    }
    if (failure) {
      throw new Error(
        `${failure.message} (childExitCode=${shutdown?.exitCode ?? "unknown"}, childSignal=${shutdown?.signalCode ?? "unknown"})\nchild stdout:\n${stdout.slice(-20_000)}\nchild stderr:\n${stderr.slice(-20_000)}`,
      );
    }
    if (completed !== requests) {
      throw new Error(
        `completed ${completed}/${requests} requests (childExitCode=${shutdown?.exitCode ?? "unknown"}, childSignal=${shutdown?.signalCode ?? "unknown"})\nchild stdout:\n${stdout.slice(-20_000)}\nchild stderr:\n${stderr.slice(-20_000)}`,
      );
    }
    if (requests > 1 && reusedSocketCount === 0) {
      throw new Error("keep-alive agent did not reuse a client socket");
    }
    latencies.sort((a, b) => a - b);
    const percentile = p => latencies[Math.min(latencies.length - 1, Math.floor(latencies.length * p))];
    return {
      runtime: name,
      round,
      requests,
      concurrency,
      timeToPortReadyMs: portReadiness.portReadyMs,
      timeToApplicationReadyMs: readiness.applicationReadyMs,
      firstRequestMs: readiness.firstRequestMs,
      readinessPhases: readiness.phaseTimes,
      listenOwnerPid: readiness.listenOwnerPid,
      rssBytes,
      rssEndBytes,
      rssDeltaBytes: Number.isFinite(rssBytes) && Number.isFinite(rssEndBytes)
        ? rssEndBytes - rssBytes
        : null,
      processResources: processObserver ? {
        source: "darwin-task-info/v1",
        observer: processObserver,
        observerSha256: processObserverSha256,
        processId: child.pid,
        snapshots: resourceSnapshots,
      } : null,
      loadDurationMs,
      promotionPreloadMs,
      middlewareSideEffect: statefulMiddlewareWorkload ? {
        counterPath: "/middleware/count",
        beforeLoad: middlewareCountBeforeLoad,
        afterLoad: middlewareCountAfterLoad,
        validatedRequests: completed,
        delta: middlewareCountAfterLoad - middlewareCountBeforeLoad,
        equivalent: true,
      } : null,
      requiredHeadersValidated: completed,
      cpuProcessTimeMs: cpu.processTimeMs,
      cpuMsPerValidatedRequest: completed > 0 ? cpu.processTimeMs / completed : null,
      cpuUtilizationPercent: cpu.utilizationPercent,
      keepAliveReuseCount: reusedSocketCount,
      throughputRequestsPerSecond: requests / (loadDurationMs / 1000),
      latencyMs: { p50: percentile(0.50), p95: percentile(0.95), p99: percentile(0.99), max: latencies.at(-1) },
      shutdownMs: milliseconds(shutdownStarted),
      shutdownForced: shutdown.forced,
      childExitCode: shutdown.exitCode,
      childPid: child.pid,
      startupTrace,
      diagnosticOutput: { stdout, stderr },
    };
  } finally {
    // Preserve the benchmark host for subsequent rounds even when readiness or
    // a request assertion fails before the normal shutdown measurement.
    if (shutdown === null) await stopChild(child);
    agent.destroy();
  }
}

async function runRawFrameRound(name, command, args, port, round, concurrency, environment = {}) {
  await assertPortAvailable(port);
  const started = nowNs();
  const child = spawn(command, args, {
    cwd: repoRoot,
    env: { ...process.env, BENCHMARK_PORT: String(port), ...environment },
    stdio: ["ignore", "pipe", "pipe"],
  });
  let stdout = "";
  let stderr = "";
  child.stdout.on("data", chunk => { stdout += chunk; });
  child.stderr.on("data", chunk => { stderr += chunk; });
  child.spawnError = null;
  child.on("error", error => { child.spawnError = error; });
  const agent = new http.Agent({ keepAlive: true, maxSockets: Math.max(1, concurrency) });
  let shutdown = null;
  try {
    let readiness;
    try {
      readiness = await waitReady(port, child, started, agent, "/native", "/native");
    } catch (error) {
      shutdown = await stopChild(child);
      throw new Error(
        `${error.message} (childExitCode=${shutdown.exitCode ?? "unknown"}, ` +
        `childSignal=${shutdown.signalCode ?? "unknown"})\n` +
        `child stdout:\n${stdout.slice(-20_000)}\n` +
        `child stderr:\n${stderr.slice(-20_000)}`,
      );
    }
    const portReadiness = { portReadyMs: readiness.portReadyMs };
    const rssBytes = readRssBytes(child.pid);
    const resourceSnapshots = {};
    const observeResources = (label) => {
      if (!processObserver) return null;
      if (child.exitCode !== null || child.signalCode !== null) {
        throw new Error("process exited before resource observation");
      }
      const snapshot = readProcessResourceSnapshot(child.pid, processObserver);
      resourceSnapshots[label] = snapshot;
      validateProcessResourceSequence(Object.values(resourceSnapshots));
      return snapshot;
    };
    if (promotionPreloadMs > 0) await new Promise(resolveDelay => setTimeout(resolveDelay, promotionPreloadMs));
    const resourceStarted = observeResources("loadStart");
    const latencies = [];
    let completed = 0;
    let reusedSocketCount = 0;
    let next = 0;
    let failure = null;
    async function worker() {
      while (true) {
        const index = next++;
        if (index >= requests || failure) return;
        const isPost = index % 2 === 1;
        const method = isPost ? "POST" : "GET";
        const body = isPost ? "hello-vj" : "";
        try {
          const response = await requestOnce(port, "/native", {
            method,
            body,
            headers: isPost ? { "content-type": "text/plain", "content-length": String(body.length) } : {},
            agent,
          });
          const expected = `${method} /native host=127.0.0.1:${port} body=${body}`;
          if (response.statusCode !== 200 || response.body !== expected) {
            throw new Error(`unexpected raw-frame response: ${response.statusCode} ${response.body}`);
          }
          if (response.reusedSocket) reusedSocketCount += 1;
          latencies.push(response.latencyMs);
          completed += 1;
        } catch (error) {
          failure = error;
        }
      }
    }
    const cpuStartedMs = readProcessCpuTimeMs(child.pid);
    const loadStarted = nowNs();
    await Promise.all(Array.from({ length: concurrency }, worker));
    const loadDurationMs = milliseconds(loadStarted);
    const rssEndBytes = readRssBytes(child.pid);
    const resourceEnded = observeResources("loadEnd");
    const cpu = resourceStarted && resourceEnded
      ? {
          processTimeMs: resourceEnded.cpuTotalMs - resourceStarted.cpuTotalMs,
          utilizationPercent: (resourceEnded.cpuTotalMs - resourceStarted.cpuTotalMs) /
            loadDurationMs * 100,
        }
      : summarizeProcessCpu(cpuStartedMs, readProcessCpuTimeMs(child.pid), loadDurationMs);
    const shutdownStarted = nowNs();
    shutdown = await stopChild(child);
    if (failure) throw failure;
    if (completed !== requests) throw new Error(`completed ${completed}/${requests} raw-frame requests`);
    if (requests > 1 && reusedSocketCount === 0) throw new Error("raw-frame keep-alive was not reused");
    latencies.sort((a, b) => a - b);
    const percentile = p => latencies[Math.min(latencies.length - 1, Math.floor(latencies.length * p))];
    return {
      runtime: name,
      round,
      requests,
      concurrency,
      timeToPortReadyMs: portReadiness.portReadyMs,
      timeToApplicationReadyMs: readiness.applicationReadyMs,
      rssBytes,
      rssEndBytes,
      rssDeltaBytes: Number.isFinite(rssBytes) && Number.isFinite(rssEndBytes)
        ? rssEndBytes - rssBytes
        : null,
      processResources: processObserver ? {
        source: "darwin-task-info/v1",
        observer: processObserver,
        observerSha256: processObserverSha256,
        processId: child.pid,
        snapshots: resourceSnapshots,
      } : null,
      loadDurationMs,
      promotionPreloadMs,
      cpuProcessTimeMs: cpu.processTimeMs,
      cpuMsPerValidatedRequest: completed > 0 ? cpu.processTimeMs / completed : null,
      cpuUtilizationPercent: cpu.utilizationPercent,
      keepAliveReuseCount: reusedSocketCount,
      throughputRequestsPerSecond: requests / (loadDurationMs / 1000),
      latencyMs: { p50: percentile(0.50), p95: percentile(0.95), p99: percentile(0.99), max: latencies.at(-1) },
      shutdownMs: milliseconds(shutdownStarted),
      shutdownForced: shutdown.forced,
      childExitCode: shutdown.exitCode,
      diagnosticOutput: { stdout, stderr },
    };
  } finally {
    if (shutdown === null) await stopChild(child);
    agent.destroy();
  }
}

async function runLane(label, operation) {
  try {
    return await operation();
  } catch (error) {
    error.message = `${label}: ${error.message}`;
    throw error;
  }
}

function summarize(results) {
  const groups = new Map();
  for (const result of results) {
    const key = `${result.runtime}\0${result.concurrency}`;
    const group = groups.get(key) ?? [];
    group.push(result);
    groups.set(key, group);
  }
  const mean = values => values.reduce((total, value) => total + value, 0) / values.length;
  return Array.from(groups.values(), group => {
    const throughput = group.map(result => result.throughputRequestsPerSecond);
    const runtimeListener = group
      .map(result => result.startupTrace?.runtimeTimeToListenerMs)
      .filter(value => typeof value === "number");
    const runtimeMain = group
      .map(result => result.startupTrace?.runtimeTimeToMainMs)
      .filter(value => typeof value === "number");
    const cpuUtilization = group
      .map(result => result.cpuUtilizationPercent)
      .filter(value => typeof value === "number");
    const cpuPerValidatedRequest = group
      .map(result => result.cpuMsPerValidatedRequest)
      .filter(value => typeof value === "number");
    return {
      runtime: group[0].runtime,
      concurrency: group[0].concurrency,
      rounds: group.length,
      throughputRequestsPerSecond: {
        mean: mean(throughput),
        min: Math.min(...throughput),
        max: Math.max(...throughput),
      },
      latencyMs: {
        p50Mean: mean(group.map(result => result.latencyMs.p50)),
        p95Mean: mean(group.map(result => result.latencyMs.p95)),
        p99Mean: mean(group.map(result => result.latencyMs.p99)),
      },
      cpuUtilizationPercentMean: cpuUtilization.length > 0 ? mean(cpuUtilization) : null,
      cpuMsPerValidatedRequestMean: cpuPerValidatedRequest.length > 0
        ? mean(cpuPerValidatedRequest) : null,
      timeToPortReadyMsMean: mean(group.map(result => result.timeToPortReadyMs)),
      timeToApplicationReadyMsMean: mean(group.map(result => result.timeToApplicationReadyMs)),
      runtimeTimeToMainMsMean: runtimeMain.length > 0 ? mean(runtimeMain) : null,
      runtimeTimeToListenerMsMean: runtimeListener.length > 0 ? mean(runtimeListener) : null,
    };
  });
}

async function main() {
  if (concurrencies.length === 0) {
    throw new Error("BENCHMARK_CONCURRENCIES must contain at least one positive integer");
  }
  if (!Number.isInteger(requests) || requests <= 0 || !Number.isInteger(rounds) || rounds <= 0) {
    throw new Error("BENCHMARK_REQUESTS and BENCHMARK_ROUNDS must be positive integers");
  }
  const results = [];
  const artifactParent = resolve(
    process.env.BENCHMARK_ARTIFACT_PARENT ?? resolve(repoRoot, ".benchmark-program"),
  );
  const keepArtifact = process.env.BENCHMARK_KEEP_ARTIFACT === "1";
  await mkdir(artifactParent, { recursive: true });
  const artifactRoot = await mkdtemp(resolve(artifactParent, "run-"));
  const programArtifact = resolve(artifactRoot, "vj-express.vjp");
  const aotArtifact = resolve(artifactRoot, "vj-express-aot.vjp");
  try {
    // The current product has one checked-program artifact format. Build it
    // once for the explicit artifact-start cohort; do not invoke the retired
    // native executable or integrated transport lanes from this benchmark.
    if (laneEnabled("program")) {
      execFileSync(vjBinary, ["build", vjServer, "--emit", "program", "-o", programArtifact], {
        cwd: repoRoot,
        env: process.env,
        stdio: "pipe",
      });
      await access(programArtifact);
    }
    if (laneEnabled("aot")) {
      // AOT is a normal product artifact: compile once with the public CLI,
      // then start each round with ordinary `vj run <artifact>`. The HTTP
      // load below does not call a benchmark-only runtime entry point.
      execFileSync(vjBinary, ["build", "--aot", "--emit", "program", "-o", aotArtifact, vjServer], {
        cwd: repoRoot,
        env: process.env,
        stdio: "pipe",
      });
      await access(aotArtifact);
    }
    for (const concurrency of concurrencies) {
      for (let round = 1; round <= rounds; round += 1) {
        // Keep every lane on an independent port. Reusing one port across
        // sequential child processes lets macOS socket teardown/TIME_WAIT and
        // stale ownership probes contaminate the next lane's readiness time.
        const lanePortBase = 39000 + round * 100 + concurrency * 10;
        const nodePort = lanePortBase + 1;
        const sourcePort = lanePortBase + 2;
        const programPort = lanePortBase + 3;
        const aotPort = lanePortBase + 4;
        if (laneEnabled("node")) results.push(await runLane(`node-express${selectedWorkload.runtimeSuffix} c=${concurrency} round=${round}`, () => runRound(`node-express${selectedWorkload.runtimeSuffix}`, process.execPath, [nodeServer], nodePort, round, concurrency)));
        const sourceTracePath = captureStartupTrace
          ? resolve(artifactRoot, `vj-express-source-c${concurrency}-${round}.startup.jsonl`)
          : null;
        if (laneEnabled("source")) results.push(await runLane(`vj-express-source${selectedWorkload.runtimeSuffix} c=${concurrency} round=${round}`, () => runRound(`vj-express-source${selectedWorkload.runtimeSuffix}`, vjBinary, ["run", vjServer], sourcePort, round, concurrency, {
          // Keep the benchmark on the maintained component product owner.
          // The legacy native transport is explicitly disabled; component
          // HTTP coordination is provided by ComponentProductSession.
          VJ_NATIVE_INTEGRATED: "0",
          VJ_VM_BASELINE_TIER: "1",
          // This lane is the source-loader control.  Do not let the normal
          // `vj run` adjacent-image selector silently turn it into an image
          // startup measurement; linked and prepared artifacts have their
          // own explicit lanes.
          VJ_RUN_USE_ADJACENT_ARTIFACT: "0",
          // A source lane must remain source-only even when an earlier round
          // or an unrelated local run populated the ordinary run cache.  The
          // auto-image publisher is independent of VJ_RUN_CACHE and must be
          // disabled as well, otherwise this process can manufacture the
          // artifact that a later round would accidentally consume.
          VJ_RUN_CACHE: "0",
          VJ_RUN_AUTO_IMAGE: "0",
          VJ_RUN_CACHE_DIR: resolve(artifactRoot, `source-cache-c${concurrency}-${round}`),
          ...(sourceTracePath ? { VJ_STARTUP_TRACE_FILE: sourceTracePath } : {}),
          VJ_BENCHMARK_EXPECT_SOURCE: "1",
        })));
        const programTracePath = captureStartupTrace
          ? resolve(artifactRoot, `vj-express-program-c${concurrency}-${round}.startup.jsonl`)
          : null;
        if (laneEnabled("program")) results.push(await runLane(`vj-express-program${selectedWorkload.runtimeSuffix} c=${concurrency} round=${round}`, () => runRound(`vj-express-program${selectedWorkload.runtimeSuffix}`, vjBinary, ["run", programArtifact], programPort, round, concurrency, {
          VJ_NATIVE_INTEGRATED: "0",
          VJ_VM_BASELINE_TIER: "1",
          ...(programTracePath ? { VJ_STARTUP_TRACE_FILE: programTracePath } : {}),
        })));
        const aotTracePath = captureStartupTrace
          ? resolve(artifactRoot, `vj-express-aot-c${concurrency}-${round}.startup.jsonl`)
          : null;
        if (laneEnabled("aot")) results.push(await runLane(`vj-express-aot${selectedWorkload.runtimeSuffix} c=${concurrency} round=${round}`, () => runRound(`vj-express-aot${selectedWorkload.runtimeSuffix}`, vjBinary, ["run", aotArtifact], aotPort, round, concurrency, {
          VJ_NATIVE_INTEGRATED: "0",
          VJ_VM_BASELINE_TIER: "1",
          ...(aotTracePath ? { VJ_STARTUP_TRACE_FILE: aotTracePath } : {}),
          VJ_BENCHMARK_EXPECT_AOT: "1",
        })));
      }
    }
  } finally {
    if (keepArtifact) {
      console.error(`BENCHMARK_PROGRAM_ARTIFACT_ROOT=${artifactRoot}`);
    } else {
      await rm(artifactRoot, { recursive: true, force: true });
    }
  }
  const report = {
    schema: "vj-node-http-benchmark/v2",
    processObserverAdmission,
    generatedAt: new Date().toISOString(),
    repoRoot,
    nodeVersion: process.version,
    vjBinary,
    checkedProgramBuild: "build once before rounds with --emit program; artifact removed after the report",
    aotProgramBuild: "build once before rounds with --aot --emit program; artifact removed after the report",
    comparisonLane: "ordinary-source-checked-program-and-aot-program",
    baselineTier: "component-runtime",
    benchmarkWorkload,
    concurrencies,
    workload: {
      health: "GET /health",
      routedJson: "GET /api/items/42",
      jsonBody: "POST /api/echo with {name:vj}; response body is asserted",
      ...(statefulMiddlewareWorkload ? {
        middlewareSideEffect: "GET /middleware/count snapshots a process-owned request counter; counter delta must equal validated measured requests",
      } : {}),
      keepAlive: "one keep-alive agent per server round",
      cpuMsPerValidatedRequest: "server cumulative user+system CPU during the measured load divided by validated responses",
      requiredHeaderManifest: { "content-type": "application/json prefix" },
      captureStartupTrace,
      processResources: processObserver
        ? "Darwin task-info snapshots taken immediately before and after the measured load; CPU is their cumulative user+system delta"
        : "null unless BENCHMARK_PROCESS_METRICS_OBSERVER provides the admitted Darwin task-info observer",
    },
    definitions: {
      coldProcess: "a new server child process for each round; compiler/module cache state is not cleared",
      checkedProgramArtifact: "the VJ server is compiled once with `vj build --emit program` and each artifact round starts it with ordinary `vj run <artifact>`",
      aotProgramArtifact: "the VJ server is compiled once with `vj build --aot --emit program` and each AOT round starts it with ordinary `vj run <artifact>`",
      timeToPortReady: "child spawn to the first successful TCP connect to the benchmark port",
      timeToApplicationReady: "child spawn to the first successful application readiness response",
      throughput: "completed requests divided by the wall-clock duration of the fixed-concurrency client phase",
      rssBytes: "process RSS sampled immediately after readiness, before the fixed-concurrency client phase",
      rssEndBytes: "process RSS sampled after the fixed-concurrency client phase, before shutdown",
      rssDeltaBytes: "workload-end RSS minus readiness RSS; null when either sample is unavailable",
    },
    results,
    summary: summarize(results),
  };
  await mkdir(dirname(outputPath), { recursive: true });
  await writeFile(outputPath, `${JSON.stringify(report, null, 2)}\n`);
  console.log(JSON.stringify({ outputPath, concurrencies, summary: report.summary }, null, 2));
}

main().catch(error => {
  console.error(error.stack ?? error.message);
  process.exitCode = 1;
});
