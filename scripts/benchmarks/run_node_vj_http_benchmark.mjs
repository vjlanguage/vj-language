import { execFileSync, spawn } from "node:child_process";
import { access, mkdir, mkdtemp, readFile, rm, writeFile } from "node:fs/promises";
import { createHash } from "node:crypto";
import { existsSync, readdirSync, readFileSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { qualifiedHealth, validateJsonHeaders as validateRequiredHeaders, validateJsonResponse, encodeResponseEvidence, ResponseContractError, requestOnce, cpuPerValidatedResponse } from "./express_response_contract.mjs";
import { fileURLToPath } from "node:url";
import http from "node:http";
import { nativeServerPortPlan, withServerPortLease } from "./server_port_plan.mjs";
import { requireCollectorExecution, requireNodeExecution } from "./node_execution_contract.mjs";
import {
  compareHostProcessSnapshots,
  externalBusyCpuCapacityShare,
  hostDelta,
  hostProcessSnapshot,
  hostSnapshot,
} from "./host_metrics.mjs";
import {
  prepareProcessResourceObserver,
  readProcessCpuTimeMs,
  readProcessResourceSnapshot,
  summarizeProcessCpu,
  validateProcessResourceSequence,
} from "./process_metrics.mjs";

const scriptDir = dirname(fileURLToPath(import.meta.url));
const repoRoot = resolve(process.env.VJ_BENCHMARK_REPO_ROOT ?? resolve(scriptDir, "../.."));
const childWorkingDirectory = resolve(process.env.BENCHMARK_WORKING_DIRECTORY ?? repoRoot);
const collectorExecution = requireCollectorExecution(import.meta.url);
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

async function waitReady(port, child, started, agent) {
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
        const response = await requestOnce(port, "/health", { agent });
        phaseTimes.responseMs = milliseconds(started, response.completedAtNs);
        if (phaseTimes.attempts.length < 32) phaseTimes.attempts.push({ attempt: requestAttempts, elapsedMs: phaseTimes.responseMs, result: "response", statusCode: response.statusCode });
        phaseTimes.requestAttempts = requestAttempts;
        phaseTimes.failedRequestAttempts = failedRequestAttempts;
        assertAlive();
        if (qualifiedHealth(response)) {
          const readinessResponseMs = phaseTimes.responseMs;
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
            firstValidResponseMs: readinessResponseMs,
            response: { statusCode: response.statusCode, body: response.body, headers: response.headers },
            phaseTimes,
            listenOwnerPid: ownerPid,
          };
        }
        lastError = `status=${response.statusCode} body=${response.body}`;
      } catch (error) {
        if (error instanceof ResponseContractError) throw error;
        failedRequestAttempts += 1;
        if (phaseTimes.attempts.length < 32) {
          phaseTimes.attempts.push({
            attempt: requestAttempts,
            elapsedMs: milliseconds(started),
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

async function runRound(name, command, args, portCandidates, reservedPorts, round, concurrency, environment = {}, lane) {
  return withServerPortLease(portCandidates, { reserved: reservedPorts }, async portLease => {
    const port = portLease.port;
    let child;
    let agent;
    let shutdown = null;
    try {
      const started = nowNs();
      child = spawn(command, args, {
        cwd: childWorkingDirectory,
        env: { ...process.env, BENCHMARK_PORT: String(port), ...environment },
        stdio: ["ignore", "pipe", "pipe"],
      });
      let stdout = "";
      let stderr = "";
      child.stdout.on("data", chunk => { stdout += chunk; });
      child.stderr.on("data", chunk => { stderr += chunk; });
      child.spawnError = null;
      child.on("error", error => { child.spawnError = error; });

      agent = new http.Agent({ keepAlive: true, maxSockets: Math.max(1, concurrency) });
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
      const nodeExecution = lane === "node-equivalent"
        ? { before: requireNodeExecution(child.pid, command, args) } : null;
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
      const middlewareCountBeforeLoad = statefulMiddlewareWorkload
        ? await readMiddlewareCount(port, agent, "middleware count before measured load")
        : null;
      const latencies = [];
      const responseSamples = [];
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
            const requestStartedFromLoadMs = milliseconds(loadStarted);
            const response = await requestOnce(port, path, options);
            const expectedBody = workload === 0
              ? '{"status":"ok"}'
              : workload === 1
                ? '{"id":"42","status":"ok"}'
                : '{"echo":"vj","status":"ok"}';
            validateJsonResponse(response, expectedBody, `${options.method ?? "GET"} ${path}`);
            if (response.reusedSocket) reusedSocketCount += 1;
            latencies.push(response.latencyMs);
            responseSamples.push({ index, path, method: options.method ?? "GET", requestStartedFromLoadMs, latencyMs: response.latencyMs, statusCode: response.statusCode, body: response.body, contentType: response.headers["content-type"] });
            completed += 1;
          } catch (error) {
            failure = error;
          }
        }
      }
      const cpuStartedMs = processObserver ? null : readProcessCpuTimeMs(child.pid);
      const hostProcessesBefore = hostProcessSnapshot([child.pid, process.pid]);
      const hostBefore = hostSnapshot();
      const collectorCpuStarted = process.cpuUsage();
      const resourceStarted = observeResources("loadStart");
      const loadStarted = nowNs();
      await Promise.all(Array.from({ length: concurrency }, worker));
      const loadDurationMs = milliseconds(loadStarted);
      const cpuEndedMs = processObserver ? null : readProcessCpuTimeMs(child.pid);
      const resourceEnded = observeResources("loadEnd");
      const hostAfter = hostSnapshot();
      const collectorCpuDelta = process.cpuUsage(collectorCpuStarted);
      const hostCpuDelta = hostDelta(hostBefore, hostAfter);
      const hostProcessesAfter = hostProcessSnapshot([child.pid, process.pid]);
      if (nodeExecution) {
        nodeExecution.after = requireNodeExecution(child.pid, command, args);
        if (nodeExecution.before.startTicksBefore !== nodeExecution.after.startTicksBefore) {
          throw new Error("Node process identity changed during measured load");
        }
      }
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
      const cpu = resourceStarted && resourceEnded
        ? {
            processTimeMs: resourceEnded.cpuTotalMs - resourceStarted.cpuTotalMs,
            utilizationPercent: (resourceEnded.cpuTotalMs - resourceStarted.cpuTotalMs) /
              loadDurationMs * 100,
          }
        : summarizeProcessCpu(cpuStartedMs, cpuEndedMs, loadDurationMs);
      const hostProcessDelta = compareHostProcessSnapshots(hostProcessesBefore, hostProcessesAfter);
      const collectorCpuMs = (collectorCpuDelta.user + collectorCpuDelta.system) / 1000;
      const externalBusyCpu = externalBusyCpuCapacityShare(hostCpuDelta, cpu.processTimeMs, collectorCpuMs);
      const shutdownStarted = nowNs();
      shutdown = await stopChild(child);
      const shutdownDurationMs = milliseconds(shutdownStarted);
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
          // Current unified runtime records tier admission as the first
          // component-tier publication boundary. Older producers emitted the
          // capability marker; accept either authenticated marker so the
          // benchmark verifies the owner rather than a retired phase name.
          (phases.has("cpp.component-runtime.capabilities") ||
            phases.has("cpp.component-tier.promotion-enabled")) &&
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
      const evidenceDirectory = `${outputPath}.responses`;
      await mkdir(evidenceDirectory, { recursive: true });
      const evidencePath = resolve(evidenceDirectory, `${name}-c${concurrency}-r${round}.json.gz`);
      const evidenceBytes = await encodeResponseEvidence({ schema: "vj-express-response-evidence/v1", runtime: name, lane, round, concurrency, requests, samples: responseSamples });
      await writeFile(evidencePath, evidenceBytes, { flag: "wx" });
      latencies.sort((a, b) => a - b);
      const percentile = p => latencies[Math.min(latencies.length - 1, Math.floor(latencies.length * p))];
      const result = {
        runtime: name,
        lane,
        invocation: { command, arguments: args },
        nodeExecution,
        round,
        requests,
        concurrency,
        timeToPortReadyMs: portReadiness.portReadyMs,
        timeToApplicationReadyMs: readiness.applicationReadyMs,
        firstRequestMs: readiness.firstRequestMs,
        timeToFirstValidResponseMs: readiness.firstValidResponseMs,
        readinessResponse: readiness.response,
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
        hostTelemetry: {
          source: "node-os-cpus-and-ps/v1",
          hostCpu: hostCpuDelta,
          processCpu: hostProcessDelta,
          processIds: { application: child.pid, collector: process.pid },
          applicationCpuMs: cpu.processTimeMs,
          applicationCpuSource: processObserver ? "darwin-task-info/v1" : "ps-process-cpu-time",
          collectorCpuMs,
          externalBusyCpu,
          assessment: "diagnostic only; P3 has no frozen host-load threshold",
        },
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
        validatedResponseBodies: completed,
        validatedResponseHeaders: completed,
        equivalenceValidated: true,
        responseEvidence: { path: evidencePath, sha256: createHash("sha256").update(evidenceBytes).digest("hex"), records: responseSamples.length, codec: "gzip-json" },
        cpuObservations: { startProcessMs: resourceStarted?.cpuTotalMs ?? cpuStartedMs, endProcessMs: resourceEnded?.cpuTotalMs ?? cpuEndedMs },
        cpuProcessTimeMs: cpu.processTimeMs,
        cpuMsPerValidatedRequest: cpuPerValidatedResponse(cpu.processTimeMs, completed),
        cpuUtilizationPercent: cpu.utilizationPercent,
        keepAliveReuseCount: reusedSocketCount,
        throughputRequestsPerSecond: requests / (loadDurationMs / 1000),
        latencyMs: { p50: percentile(0.50), p95: percentile(0.95), p99: percentile(0.99), max: latencies.at(-1) },
        shutdownMs: shutdownDurationMs,
        shutdownForced: shutdown.forced,
        childExitCode: shutdown.exitCode,
        childSignalCode: shutdown.signalCode,
        childPid: child.pid,
        startupTrace,
        diagnosticOutput: { stdout, stderr },
      };
      await writeFile(`${evidencePath}.result.json`, `${JSON.stringify(result)}\n`, { flag: "wx" });
      return result;
    } finally {
      // Preserve the benchmark host for subsequent rounds even when readiness or
      // a request assertion fails before the normal shutdown measurement.
      try { if (child && shutdown === null) await stopChild(child); }
      finally { agent?.destroy(); }
    }
  });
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
  const networkPortPlan = { ...nativeServerPortPlan(rounds * concurrencies.length * 4),
    leasePolicy: "cross-process exclusive lease; unique port per acquisition round" };
  const networkPortPlanPath = `${outputPath}.ports.json`;
  await mkdir(dirname(networkPortPlanPath), { recursive: true });
  await writeFile(networkPortPlanPath, `${JSON.stringify(networkPortPlan)}\n`, { flag: "wx" });
  const reservedPorts = new Set();
  const results = [];
  const artifactParent = resolve(
    process.env.BENCHMARK_ARTIFACT_PARENT ?? resolve(repoRoot, ".benchmark-program"),
  );
  const keepArtifact = process.env.BENCHMARK_KEEP_ARTIFACT === "1";
  await mkdir(artifactParent, { recursive: true });
  const artifactRoot = await mkdtemp(resolve(artifactParent, "run-"));
  const programArtifact = resolve(artifactRoot, "vj-express.vjp");
  const aotArtifact = resolve(artifactRoot, "vj-express-aot.vjp");
  const artifactIdentities = {};
  try {
    // The current product has one checked-program artifact format. Build it
    // once for the explicit artifact-start cohort; do not invoke the retired
    // native executable or integrated transport lanes from this benchmark.
    if (laneEnabled("program")) {
      execFileSync(vjBinary, ["build", vjServer, "--emit", "program", "-o", programArtifact], {
        cwd: childWorkingDirectory,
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
        cwd: childWorkingDirectory,
        env: process.env,
        stdio: "pipe",
      });
      await access(aotArtifact);
    }
    for (const [lane, path] of [["program", programArtifact], ["aot", aotArtifact]]) {
      if (!laneEnabled(lane)) continue;
      const bytes = await readFile(path);
      if (bytes.subarray(0, 4).toString("ascii") !== "VJCP" || bytes.readUInt32LE(4) !== 23 ||
          Boolean(bytes.readUInt32LE(8) & 1) !== (lane === "aot")) {
        throw new Error(`invalid checked package for ${lane}`);
      }
      artifactIdentities[lane] = { path, sha256: createHash("sha256").update(bytes).digest("hex"), sizeBytes: bytes.length };
    }
    for (const concurrency of concurrencies) {
      for (let round = 1; round <= rounds; round += 1) {
        const jobs = [];
        if (laneEnabled("node")) jobs.push(() => runLane(`node-express${selectedWorkload.runtimeSuffix} c=${concurrency} round=${round}`, () => runRound(`node-express${selectedWorkload.runtimeSuffix}`, process.execPath, [nodeServer], networkPortPlan.ports, reservedPorts, round, concurrency, {}, "node-equivalent")));
        const sourceTracePath = captureStartupTrace
          ? resolve(artifactRoot, `vj-express-source-c${concurrency}-${round}.startup.jsonl`)
          : null;
        if (laneEnabled("source")) jobs.push(() => runLane(`vj-express-source${selectedWorkload.runtimeSuffix} c=${concurrency} round=${round}`, () => runRound(`vj-express-source${selectedWorkload.runtimeSuffix}`, vjBinary, ["run", vjServer], networkPortPlan.ports, reservedPorts, round, concurrency, {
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
        }, "source")));
        const programTracePath = captureStartupTrace
          ? resolve(artifactRoot, `vj-express-program-c${concurrency}-${round}.startup.jsonl`)
          : null;
        if (laneEnabled("program")) jobs.push(() => runLane(`vj-express-program${selectedWorkload.runtimeSuffix} c=${concurrency} round=${round}`, () => runRound(`vj-express-program${selectedWorkload.runtimeSuffix}`, vjBinary, ["run", programArtifact], networkPortPlan.ports, reservedPorts, round, concurrency, {
          ...(programTracePath ? { VJ_STARTUP_TRACE_FILE: programTracePath } : {}),
        }, "program")));
        const aotTracePath = captureStartupTrace
          ? resolve(artifactRoot, `vj-express-aot-c${concurrency}-${round}.startup.jsonl`)
          : null;
        if (laneEnabled("aot")) jobs.push(() => runLane(`vj-express-aot${selectedWorkload.runtimeSuffix} c=${concurrency} round=${round}`, () => runRound(`vj-express-aot${selectedWorkload.runtimeSuffix}`, vjBinary, ["run", aotArtifact], networkPortPlan.ports, reservedPorts, round, concurrency, {
          ...(aotTracePath ? { VJ_STARTUP_TRACE_FILE: aotTracePath } : {}),
          VJ_BENCHMARK_EXPECT_AOT: "1",
        }, "aot")));
        for (const job of round % 2 === 1 ? jobs : jobs.toReversed()) results.push(await job());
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
    schema: "vj-node-http-benchmark/v3",
    processObserverAdmission,
    generatedAt: new Date().toISOString(),
    repoRoot,
    nodeVersion: process.version,
    collectorExecution,
    networkPortPlan,
    networkPortPlanEvidence: { path: networkPortPlanPath, sha256: createHash("sha256").update(await readFile(networkPortPlanPath)).digest("hex") },
    vjBinary,
    artifactIdentities,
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
      timeToPortReady: "legacy field: first fully validated health response completion; no separate TCP probe",
      timeToFirstValidResponse: "child spawn to completion of the first fully validated health response",
      runtimeOrder: "alternating forward and reverse maintained lanes by round",
      responseEvidence: "gzip per-round lossless records written after timed load and server retirement",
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
  await writeFile(outputPath, `${JSON.stringify(report, null, 2)}\n`, { flag: "wx" });
  console.log(JSON.stringify({ outputPath, concurrencies, summary: report.summary }, null, 2));
}

main().catch(error => {
  console.error(error.stack ?? error.message);
  process.exitCode = 1;
});
