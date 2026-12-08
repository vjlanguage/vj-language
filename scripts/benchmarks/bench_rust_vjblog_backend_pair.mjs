#!/usr/bin/env node
import assert from "node:assert/strict";
import { spawn } from "node:child_process";
import { createHash } from "node:crypto";
import { performance } from "node:perf_hooks";
import { createServer } from "node:net";
import { execFile as execFileCallback } from "node:child_process";
import { copyFile, mkdir, readFile, stat, writeFile } from "node:fs/promises";
import { dirname, isAbsolute, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { promisify } from "node:util";
import { validateFixtureHeaders, validateFixtureResponse } from "./vjblog_response_contract.mjs";

const execFile = promisify(execFileCallback);
const repository = resolve(dirname(fileURLToPath(import.meta.url)), "../..");
const targetTriple = "aarch64-apple-darwin";
const rustVersion = "1.98.1";
const seedSha256 = "3783e98c923a23ece01e924418c956eaec1c580ed6eaa1883c4a0c9b4e1ac218";
const baseDatabaseSha256 = "a4ffdc4ad4a4d48155fbfb312b316953f75cd66a6dc0213a1284e26d8781ff12";
const measuredRequests = 4096;
const warmupRequests = 2048;
const concurrency = 16;
const pairCount = 10;
const bootstrapCount = 10_000;
const bootstrapSeed = 20261126;
const routes = ["/health", "/api/posts", "/api/metadata"];

function parseArgs() {
  const values = new Map();
  for (let index = 2; index < process.argv.length; index += 2) {
    values.set(process.argv[index], process.argv[index + 1]);
  }
  const seed = resolve(values.get("--seed") ?? "");
  const output = resolve(values.get("--output") ?? "");
  assert.ok(seed && output, "--seed and --output are required");
  return { seed, output };
}

async function sha256(path) {
  return createHash("sha256").update(await readFile(path)).digest("hex");
}

async function commandOutput(command, args, cwd = repository) {
  const result = await execFile(command, args, { cwd, encoding: "utf8" });
  return result.stdout.trim();
}

async function writeSourceManifest(output) {
  const sourceRoots = [
    "engine/rust/src", "engine/vj", "engine/rust/build.rs", "engine/rust/Cargo.toml",
    "engine/rust/Cargo.lock", "third_party/vendor/hyper", "vjblog/api.vj",
    "vjblog/vj.json", "vjblog/src", "vjblog/migrate.vj", "scripts/benchmarks/bench_rust_vjblog_backend_pair.mjs",
    "scripts/benchmarks/vjblog_response_contract.mjs",
  ];
  const listed = await commandOutput("git", [
    "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", ...sourceRoots,
  ]);
  const files = [];
  for (const relativePath of listed.split("\0").filter(Boolean)) {
    const path = join(repository, relativePath);
    const metadata = await stat(path);
    if (!metadata.isFile()) continue;
    files.push({ path: relativePath, sizeBytes: metadata.size, sha256: await sha256(path) });
  }
  files.sort((a, b) => a.path.localeCompare(b.path));
  const dirtyPaths = await commandOutput("git", [
    "status", "--porcelain=v1", "--untracked-files=all", "--", ...sourceRoots,
  ]);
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

function buildSpec(name, feature) {
  const targetDirectory = `engine/target/solutions/rust/${targetTriple}-rust-${rustVersion}-release-${name}`;
  const args = [
    "scripts/lib/maintenance/with_vj_build_lock.py", "--", "env", "CARGO_INCREMENTAL=0",
    `CARGO_TARGET_DIR=${targetDirectory}`, "cargo", "--config", "engine/rust/.cargo/config.toml", "build", "--manifest-path",
    "engine/rust/Cargo.toml", "--target", targetTriple, "--release", "--bin", "vj",
    "--no-default-features", "--features", feature,
  ];
  return {
    name,
    feature,
    targetDirectory,
    binary: join(repository, targetDirectory, targetTriple, "release", "vj"),
    command: { program: "python3", args },
  };
}

async function runCaptured(command, args, options) {
  return new Promise((resolvePromise, rejectPromise) => {
    const started = performance.now();
    const child = spawn(command, args, { cwd: repository, env: options.env, stdio: ["ignore", "pipe", "pipe"] });
    let stdout = "";
    let stderr = "";
    child.stdout.setEncoding("utf8").on("data", text => { stdout += text; });
    child.stderr.setEncoding("utf8").on("data", text => { stderr += text; });
    child.once("error", rejectPromise);
    child.once("close", async code => {
      const durationSeconds = (performance.now() - started) / 1000;
      await writeFile(options.stdoutPath, stdout);
      await writeFile(options.stderrPath, stderr);
      if (code !== 0) {
        rejectPromise(new Error(`${command} exited ${code}; see ${options.stderrPath}`));
        return;
      }
      resolvePromise({ exitCode: code, durationSeconds, stdout, stderr });
    });
  });
}

async function buildCandidate(spec, output) {
  const buildDirectory = join(output, "build");
  await mkdir(buildDirectory, { recursive: true });
  const env = { ...process.env };
  for (const name of Object.keys(env)) {
    if (name.startsWith("CARGO_PROFILE_") || [
      "CARGO_TARGET_DIR", "CARGO_BUILD_TARGET", "RUSTFLAGS", "RUSTDOCFLAGS",
      "RUSTC_WRAPPER", "RUSTC_WORKSPACE_WRAPPER",
    ].includes(name)) delete env[name];
  }
  env.CARGO_INCREMENTAL = "0";
  const build = await runCaptured(spec.command.program, spec.command.args, {
    env,
    stdoutPath: join(buildDirectory, `${spec.name}.stdout.log`),
    stderrPath: join(buildDirectory, `${spec.name}.stderr.log`),
  });
  const info = await execFile(spec.binary, ["build-info"], { cwd: repository, encoding: "utf8" });
  const buildInfo = JSON.parse(info.stdout);
  const expectedSolution = spec.name === "interpreter" ? "specialized-interpreter" : "native-baseline";
  assert.equal(buildInfo.executionSolution, expectedSolution, `${spec.name} build feature identity`);
  return {
    ...spec,
    build,
    buildInfo,
    binarySha256: await sha256(spec.binary),
  };
}

function nearestRank(values, proportion) {
  const sorted = [...values].sort((left, right) => left - right);
  return sorted[Math.max(0, Math.ceil(proportion * sorted.length) - 1)];
}

function summarize(values) {
  const sorted = [...values].sort((left, right) => left - right);
  return {
    count: values.length,
    p50: nearestRank(sorted, 0.50),
    p95: nearestRank(sorted, 0.95),
    p99: nearestRank(sorted, 0.99),
    min: sorted[0],
    max: sorted.at(-1),
  };
}

async function getEphemeralPort() {
  const server = createServer();
  await new Promise((resolvePromise, rejectPromise) => {
    server.once("error", rejectPromise);
    server.listen(0, "127.0.0.1", resolvePromise);
  });
  const address = server.address();
  assert.ok(address && typeof address === "object");
  await new Promise((resolvePromise, rejectPromise) => server.close(error => error ? rejectPromise(error) : resolvePromise()));
  return address.port;
}

async function request(port, path) {
  const started = performance.now();
  const response = await fetch(`http://127.0.0.1:${port}${path}`);
  const headersReceived = performance.now();
  const body = await response.text();
  const bodyRead = performance.now();
  const rawHeaders = [];
  for (const [name, value] of response.headers) rawHeaders.push(name, value);
  validateFixtureHeaders(path, rawHeaders);
  validateFixtureResponse(path, body, response.status, "site-v2", "cms-v2");
  const validated = performance.now();
  return {
    path,
    totalMs: validated - started,
    headersWaitMs: headersReceived - started,
    bodyReadMs: bodyRead - headersReceived,
    validationMs: validated - bodyRead,
  };
}

function connectionRefused(error) {
  return ["ECONNREFUSED", "ECONNRESET", "UND_ERR_CONNECT_TIMEOUT"].includes(error?.cause?.code);
}

async function ready(port, child, stderr) {
  const deadline = Date.now() + 60_000;
  while (Date.now() < deadline) {
    if (child.exitCode !== null) {
      throw new Error(`VJ exited before readiness: ${child.exitCode}\n${stderr().slice(-4096)}`);
    }
    try {
      return await request(port, "/health");
    } catch (error) {
      if (!connectionRefused(error)) throw error;
      await new Promise(resolvePromise => setTimeout(resolvePromise, 25));
    }
  }
  throw new Error(`VJ readiness timeout on port ${port}\n${stderr().slice(-4096)}`);
}

async function findVjProcess(wrapperPid, binary) {
  const listing = await commandOutput("ps", ["-axo", "pid=,ppid=,command="]);
  const rows = listing.split("\n").flatMap(line => {
    const match = line.trim().match(/^(\d+)\s+(\d+)\s+(.+)$/);
    return match ? [{ pid: Number(match[1]), ppid: Number(match[2]), command: match[3] }] : [];
  });
  const byPid = new Map(rows.map(row => [row.pid, row]));
  const candidates = rows.filter(row => row.command.includes(binary) && !row.command.includes("/usr/bin/time"));
  const descendants = candidates.filter(candidate => {
    let current = candidate;
    const visited = new Set();
    while (current && current.pid !== wrapperPid && !visited.has(current.pid)) {
      visited.add(current.pid);
      current = byPid.get(current.ppid);
    }
    return current?.pid === wrapperPid;
  });
  descendants.sort((left, right) => right.pid - left.pid);
  assert.equal(descendants.length, 1, `expected one VJ service child below /usr/bin/time pid ${wrapperPid}`);
  return descendants[0].pid;
}

async function waitForExit(child, timeoutMs = 10_000) {
  if (child.exitCode !== null) return { code: child.exitCode, signal: child.signalCode };
  return new Promise((resolvePromise, rejectPromise) => {
    const timer = setTimeout(() => rejectPromise(new Error("timed VJ process did not exit after SIGTERM")), timeoutMs);
    child.once("close", (code, signal) => {
      clearTimeout(timer);
      resolvePromise({ code, signal });
    });
  });
}

function parseTime(stderr) {
  const times = stderr.match(/^\s*([\d.]+) real\s+([\d.]+) user\s+([\d.]+) sys\s*$/m);
  const rss = stderr.match(/^\s*(\d+)\s+maximum resident set size\s*$/m);
  return {
    userSeconds: times ? Number(times[2]) : null,
    systemSeconds: times ? Number(times[3]) : null,
    maxRssBytes: rss ? Number(rss[1]) : null,
  };
}

async function launchService(candidate, seed, output, label, measured) {
  const roundDirectory = join(output, "runs", candidate.name, label);
  const runtimeRoot = join(roundDirectory, "runtime");
  const database = join(runtimeRoot, "data", "vjblog.db");
  const cache = join(output, "cache", candidate.name);
  await mkdir(join(runtimeRoot, "data"), { recursive: true });
  await mkdir(join(runtimeRoot, "content"), { recursive: true });
  await mkdir(join(runtimeRoot, "media", "uploads"), { recursive: true });
  await mkdir(join(runtimeRoot, "media", "derived"), { recursive: true });
  await mkdir(cache, { recursive: true });
  await copyFile(seed, database);
  const databaseBefore = await sha256(database);
  assert.equal(databaseBefore, seedSha256, "each process receives the frozen immutable fixture");
  const port = await getEphemeralPort();
  const environment = { ...process.env };
  for (const name of Object.keys(environment)) {
    if (name.startsWith("VJ_") || name.startsWith("VJBLOG_")) delete environment[name];
  }
  Object.assign(environment, {
    VJ_ENV: "development",
    VJBLOG_ROOT: runtimeRoot,
    VJBLOG_PACKAGE_ROOT: join(repository, "vjblog"),
    VJBLOG_HOST: "127.0.0.1",
    VJBLOG_PORT: String(port),
    VJBLOG_CORS_ORIGIN: "",
    VJBLOG_REQUEST_LOG: "0",
    VJBLOG_RATE_LIMIT_ENABLED: "0",
    VJBLOG_RATE_LIMIT_MAX_REQUESTS: "0",
    VJBLOG_COMMENT_RATE_LIMIT_MAX_REQUESTS: "0",
    VJ_RUN_CACHE: cache,
    VJ_RUN_USE_ADJACENT_ARTIFACT: "0",
  });

  const started = performance.now();
  const child = spawn("/usr/bin/time", ["-l", candidate.binary, "run", join(repository, "vjblog/api.vj")], {
    cwd: repository,
    env: environment,
    detached: true,
    stdio: ["ignore", "pipe", "pipe"],
  });
  let stdout = "";
  let stderr = "";
  child.stdout.setEncoding("utf8").on("data", chunk => { stdout += chunk; });
  child.stderr.setEncoding("utf8").on("data", chunk => { stderr += chunk; });
  let closeResult;
  const closePromise = new Promise(resolvePromise => child.once("close", (code, signal) => {
    closeResult = { code, signal };
    resolvePromise(closeResult);
  }));
  let result;
  let failure;
  try {
    const firstHealth = await ready(port, child, () => stderr);
    const readyMs = performance.now() - started;
    const warmupCount = measured ? warmupRequests : 0;
    for (let index = 0; index < warmupCount; index++) {
      await request(port, routes[index % routes.length]);
    }
    const samples = [];
    let measuredElapsedMs = 0;
    if (measured) {
      let next = 0;
      const measurementStarted = performance.now();
      const worker = async () => {
        while (true) {
          const current = next++;
          if (current >= measuredRequests) return;
          samples.push(await request(port, routes[current % routes.length]));
        }
      };
      await Promise.all(Array.from({ length: concurrency }, worker));
      measuredElapsedMs = performance.now() - measurementStarted;
      assert.equal(samples.length, measuredRequests);
    }
    const servicePid = await findVjProcess(child.pid, candidate.binary);
    process.kill(servicePid, "SIGTERM");
    closeResult = await waitForExit(child);
    await closePromise;
    const databaseAfter = await sha256(database);
    assert.equal(databaseAfter, databaseBefore, "public read requests leave the runtime database unchanged");
    assert.equal(closeResult.code, 0, "service exits successfully after graceful SIGTERM");
    const resource = parseTime(stderr);
    assert.notEqual(resource.maxRssBytes, null, "/usr/bin/time -l must report max RSS");
    assert.notEqual(resource.userSeconds, null, "/usr/bin/time -l must report user CPU time");
    assert.notEqual(resource.systemSeconds, null, "/usr/bin/time -l must report system CPU time");
    const resultRecord = {
      schema: "vj.vjblog-rust-backend-round/v1",
      backend: candidate.name,
      label,
      measured,
      binarySha256: candidate.binarySha256,
      target: targetTriple,
      port,
      readyMs,
      readinessResponseValidated: true,
      warmupRequests: warmupCount,
      requestCount: samples.length,
      routeCounts: Object.fromEntries(routes.map(path => [path, samples.filter(sample => sample.path === path).length])),
      measuredElapsedMs: measured ? measuredElapsedMs : null,
      validatedRequestsPerSecond: measured ? measuredRequests / (measuredElapsedMs / 1000) : null,
      latencyMs: measured ? summarize(samples.map(sample => sample.totalMs)) : null,
      requestPhaseMs: measured ? {
        headersWait: summarize(samples.map(sample => sample.headersWaitMs)),
        bodyRead: summarize(samples.map(sample => sample.bodyReadMs)),
        responseValidation: summarize(samples.map(sample => sample.validationMs)),
      } : null,
      responseSamplesMs: measured ? samples.map(sample => sample.totalMs) : [],
      processCpuSeconds: resource.userSeconds + resource.systemSeconds,
      cpuSecondsPerMeasuredResponse: measured ? (resource.userSeconds + resource.systemSeconds) / measuredRequests : null,
      maxRssBytes: resource.maxRssBytes,
      databaseUnchanged: true,
      exitCode: closeResult.code,
      shutdownSignal: closeResult.signal,
      stderrSha256: createHash("sha256").update(stderr).digest("hex"),
    };
    result = { record: resultRecord, stdout, stderr };
    await writeFile(join(roundDirectory, "round.json"), `${JSON.stringify(resultRecord, null, 2)}\n`);
  } catch (error) {
    failure = error;
    if (child.exitCode === null) {
      try {
        const servicePid = await findVjProcess(child.pid, candidate.binary);
        process.kill(servicePid, "SIGTERM");
        closeResult = await waitForExit(child);
      } catch {
        try { process.kill(-child.pid, "SIGTERM"); } catch { /* already exited */ }
        closeResult = await Promise.race([
          closePromise,
          new Promise(resolvePromise => setTimeout(() => resolvePromise(null), 2_000)),
        ]);
      }
    }
  }
  await writeFile(join(roundDirectory, "stdout.log"), stdout);
  await writeFile(join(roundDirectory, "stderr.log"), stderr);
  if (failure) {
    await writeFile(join(roundDirectory, "failure.json"), `${JSON.stringify({
      backend: candidate.name, label, measured, message: String(failure),
      processExit: closeResult,
    }, null, 2)}\n`);
    throw failure;
  }
  return result.record;
}

function lcg(seed) {
  let state = seed >>> 0;
  return () => {
    state = (Math.imul(state, 1664525) + 1013904223) >>> 0;
    return state / 0x1_0000_0000;
  };
}

function bootstrapInterval(values) {
  const random = lcg(bootstrapSeed);
  const estimates = [];
  for (let iteration = 0; iteration < bootstrapCount; iteration++) {
    const sample = Array.from({ length: values.length }, () => values[Math.floor(random() * values.length)]);
    estimates.push(nearestRank(sample, 0.50));
  }
  return {
    estimate: nearestRank(values, 0.50),
    ci95: [nearestRank(estimates, 0.025), nearestRank(estimates, 0.975)],
    pairRatios: values,
  };
}

function decision(metrics) {
  const [throughputLower, throughputUpper] = metrics.throughputRatio.ci95;
  const [latencyLower, latencyUpper] = metrics.p95Ratio.ci95;
  const [rssLower, rssUpper] = metrics.maxRssRatio.ci95;
  if (latencyLower > 1.10 || rssLower > 1.20) return "regression";
  if (throughputLower >= 1.10 && latencyUpper <= 1.10 && rssUpper <= 1.20) return "qualified-faster";
  if (throughputUpper < 1.10 && latencyUpper <= 1.10 && rssUpper <= 1.20) return "no-material-gain";
  return "inconclusive";
}

async function main() {
  assert.equal(process.arch, "arm64", "performance qualification is restricted to native ARM64");
  assert.equal(await commandOutput("uname", ["-s"]), "Darwin");
  assert.match(await commandOutput("rustc", ["--version"]), /^rustc 1\.98\.1\b/);
  assert.match(await commandOutput("cargo", ["--version"]), /^cargo 1\.98\.1\b/);
  const { seed, output } = parseArgs();
  assert.equal(await sha256(seed), seedSha256, "seed hash matches the frozen module input");
  const baseSeedPath = join(repository, "vjblog/data/vjblog.db");
  assert.equal(await sha256(baseSeedPath), baseDatabaseSha256, "source seed hash matches the frozen input record");
  assert.ok(isAbsolute(seed) && isAbsolute(output));
  try {
    await stat(output);
    assert.fail(`refusing to reuse an existing acquisition output: ${output}`);
  } catch (error) {
    if (error.code !== "ENOENT") throw error;
  }
  await mkdir(output, { recursive: true });
  await writeSourceManifest(output);
  const buildSpecs = [
    buildSpec("interpreter", "solution-specialized-interpreter"),
    buildSpec("native-baseline", "solution-native-baseline"),
  ];
  const candidates = [];
  for (const spec of buildSpecs) candidates.push(await buildCandidate(spec, output));
  const environmentReceipt = {
    schema: "vj.vjblog-rust-backend-environment/v1",
    hostname: await commandOutput("hostname", []),
    uname: await commandOutput("uname", ["-a"]),
    rustc: await commandOutput("rustc", ["--version"]),
    cargo: await commandOutput("cargo", ["--version"]),
    node: process.version,
    target: targetTriple,
    candidates: candidates.map(candidate => ({
      name: candidate.name,
      feature: candidate.feature,
      buildInfo: candidate.buildInfo,
      binarySha256: candidate.binarySha256,
      buildDurationSeconds: candidate.build.durationSeconds,
      command: candidate.command,
    })),
    fixtureSha256: await sha256(seed),
  };
  await writeFile(join(output, "environment.json"), `${JSON.stringify(environmentReceipt, null, 2)}\n`);

  const byName = new Map(candidates.map(candidate => [candidate.name, candidate]));
  const cold = [];
  for (const candidate of candidates) {
    cold.push(await launchService(candidate, seed, output, "cold-cache", false));
  }
  const pairs = [];
  for (let index = 0; index < pairCount; index++) {
    const order = index % 2 === 0
      ? ["interpreter", "native-baseline"]
      : ["native-baseline", "interpreter"];
    const runs = {};
    for (const name of order) {
      const candidate = byName.get(name);
      const record = await launchService(candidate, seed, output, `pair-${String(index + 1).padStart(2, "0")}`, true);
      runs[name] = record;
    }
    pairs.push({ pair: index + 1, order, runs });
    await writeFile(join(output, `pair-${String(index + 1).padStart(2, "0")}.json`), `${JSON.stringify(pairs.at(-1), null, 2)}\n`);
  }

  const ratio = (numerator, denominator) => numerator / denominator;
  const metrics = {
    throughputRatio: bootstrapInterval(pairs.map(pair => ratio(
      pair.runs["native-baseline"].validatedRequestsPerSecond,
      pair.runs.interpreter.validatedRequestsPerSecond,
    ))),
    p95Ratio: bootstrapInterval(pairs.map(pair => ratio(
      pair.runs["native-baseline"].latencyMs.p95,
      pair.runs.interpreter.latencyMs.p95,
    ))),
    maxRssRatio: bootstrapInterval(pairs.map(pair => ratio(
      pair.runs["native-baseline"].maxRssBytes,
      pair.runs.interpreter.maxRssBytes,
    ))),
    cpuSecondsPerResponseRatio: bootstrapInterval(pairs.map(pair => ratio(
      pair.runs["native-baseline"].cpuSecondsPerMeasuredResponse,
      pair.runs.interpreter.cpuSecondsPerMeasuredResponse,
    ))),
  };
  const summary = {
    schema: "vj.vjblog-rust-backend-paired-summary/v1",
    status: "acquired",
    target: targetTriple,
    measurement: { pairCount, measuredRequests, warmupRequests, concurrency, routes },
    thresholds: { throughputGainLowerCi: 1.10, p95UpperCi: 1.10, maxRssUpperCi: 1.20 },
    coldStarts: cold.map(record => ({ backend: record.backend, readyMs: record.readyMs, maxRssBytes: record.maxRssBytes })),
    metrics,
    frozenRuleDecision: decision(metrics),
    pairs,
  };
  await writeFile(join(output, "summary.json"), `${JSON.stringify(summary, null, 2)}\n`);
  console.log(JSON.stringify({ status: summary.status, decision: summary.frozenRuleDecision, metrics }, null, 2));
}

const { output } = parseArgs();
try {
  await main();
} catch (error) {
  await mkdir(output, { recursive: true });
  await writeFile(join(output, "failure.json"), `${JSON.stringify({ schema: "vj.vjblog-rust-backend-acquisition-failure/v1", message: String(error) }, null, 2)}\n`);
  process.exitCode = 1;
  console.error(error);
}
