import assert from "node:assert/strict";
import { spawn, spawnSync } from "node:child_process";
import { once } from "node:events";
import { createInterface } from "node:readline";
import { test } from "node:test";
import { compareHostProcessSnapshots, parseHostProcessSnapshot } from "./run_vjblog_api_promotion_lanes_vj_only_current.mjs";
import { parseProcessResourceSnapshot, prepareProcessResourceObserver, readProcessResourceSnapshot, validateProcessResourceSequence } from "./process_metrics.mjs";

const raw = overrides => ({
  schema: "darwin-task-info/v1", pid: 123,
  processStartTicks: "1", snapshotBeginTicks: "100", snapshotEndTicks: "160",
  userTicks: "24000", systemTicks: "24000", timebaseNumer: 125, timebaseDenom: 3,
  residentSetBytes: "4096", peakResidentSetBytes: "8192", ...overrides,
});
const decode = overrides => parseProcessResourceSnapshot(JSON.stringify(raw(overrides)), 123);

test("Mach tick conversion uses the supplied timebase and preserves raw identity", () => {
  const sample = decode();
  assert.equal(sample.cpuUserMs, 1);
  assert.equal(sample.cpuSystemMs, 1);
  assert.equal(sample.cpuTotalMs, 2);
  assert.equal(sample.queryDurationMs, 0.0025);
  assert.equal(sample.peakResidentSetBytes, 8192);
  assert.equal(sample.raw.processStartTicks, "1");
});

test("resource snapshots reject malformed schema, PID, integers, bounds and timebase", () => {
  for (const overrides of [
    { schema: "other" }, { pid: 124 }, { userTicks: -1 }, { userTicks: "-1" },
    { userTicks: "18446744073709551616" }, { systemTicks: "01" },
    { timebaseNumer: 0 }, { timebaseDenom: 0 }, { timebaseNumer: 0x1_0000_0000 },
    { processStartTicks: "0" }, { snapshotEndTicks: "99" }, { snapshotEndTicks: "100" },
    { snapshotEndTicks: "101", timebaseNumer: 1, timebaseDenom: 0xffff_ffff },
    { residentSetBytes: "0" }, { peakResidentSetBytes: "4095" },
    { peakResidentSetBytes: "9007199254740992" },
  ]) assert.throws(() => decode(overrides));
  assert.throws(() => parseProcessResourceSnapshot("{}", 123));
  assert.throws(() => parseProcessResourceSnapshot("null", 123));
});

test("resource arithmetic rejects unsafe nanosecond conversion", () => {
  assert.throws(() => decode({ userTicks: "9007199254740991" }), /unsafe/);
});

test("host process snapshots retain bounded names and compute only same-PID cumulative CPU deltas", () => {
  const before = parseHostProcessSnapshot([
    " 501 1 12.5 4096 00:01 00:00.10 vj",
    " 502 1 8.0 2048 00:02 00:00.40 background worker",
    " 504 1 7.0 2048 00:03 86:34.05 long-lived worker",
    " invalid row",
  ].join("\n"), "2026-11-05T00:00:00.000Z");
  const after = parseHostProcessSnapshot([
    " 501 1 13.0 5120 00:02 00:00.35 vj",
    " 502 1 9.0 3072 00:03 00:00.90 background worker",
    " 504 1 8.0 2048 00:04 86:34.55 long-lived worker",
    " 503 1 100.0 1024 00:01 00:01.00 replaced process",
  ].join("\n"), "2026-11-05T00:00:01.000Z");
  const delta = compareHostProcessSnapshots(before, after);
  assert.equal(before.processCount, 3);
  assert.equal(before.processes.find(row => row.pid === 502).command, "background worker");
  assert.equal(delta.matchedProcessCount, 3);
  assert.deepEqual(delta.topCpuTimeDeltas.map(row => row.pid), [502, 504, 501]);
  assert.ok(Math.abs(delta.topCpuTimeDeltas[0].cpuTimeDeltaSeconds - 0.5) < 1e-9);
  assert.ok(Math.abs(delta.topCpuTimeDeltas[1].cpuTimeDeltaSeconds - 0.5) < 1e-9);
  assert.ok(Math.abs(delta.topCpuTimeDeltas[2].cpuTimeDeltaSeconds - 0.25) < 1e-9);
  assert.equal(delta.topCpuTimeDeltas[0].rssAfterBytes, 3072 * 1024);
});

test("host process snapshots sort and cap rows and ignore reused PID counters", () => {
  const rows = Array.from({ length: 300 }, (_, index) =>
    `${1000 + index} 1 ${index}.5 1024 00:01 00:00.50 process-${index}`).join("\n");
  const snapshot = parseHostProcessSnapshot(rows, "t0");
  assert.equal(snapshot.processCount, 300);
  assert.equal(snapshot.retainedTopCount, 256);
  assert.equal(snapshot.omittedProcessCount, 44);
  assert.equal(snapshot.processes[0].pid, 1299);
  const pinned = parseHostProcessSnapshot(rows, "t0", [1000]);
  assert.ok(pinned.processes.some(row => row.pid === 1000));
  assert.deepEqual(pinned.requiredPids, [1000]);
  assert.equal(pinned.omittedProcessCount, 43);
  const changed = parseHostProcessSnapshot("1299 1 299.5 1024 00:01 00:00.01 changed-process", "t1");
  assert.equal(compareHostProcessSnapshots(snapshot, changed).matchedProcessCount, 0);
});

test("host process deltas retain exact required PIDs beyond the ranked-process cap", () => {
  const beforeRows = Array.from({ length: 300 }, (_, index) =>
    `${2000 + index} 1 ${index}.5 1024 00:01 00:00.50 process-${index}`).join("\n");
  const afterRows = Array.from({ length: 300 }, (_, index) =>
    `${2000 + index} 1 ${index}.5 2048 00:02 ${index < 2 ? "00:00.51" : "00:01.00"} process-${index}`).join("\n");
  const before = parseHostProcessSnapshot(beforeRows, "t0", [2000, 2001]);
  const after = parseHostProcessSnapshot(afterRows, "t1", [2000, 2001]);
  const delta = compareHostProcessSnapshots(before, after);
  assert.equal(delta.matchedProcessCount, 258);
  assert.equal(delta.retainedDeltaCount, 258);
  assert.equal(delta.omittedDeltaCount, 0);
  assert.ok(delta.topCpuTimeDeltas.some(row => row.pid === 2000));
  assert.ok(delta.topCpuTimeDeltas.some(row => row.pid === 2001));
  assert.deepEqual(delta.requiredPids, [2000, 2001]);
  assert.ok(delta.topCpuTimeDeltas.find(row => row.pid === 2000).cpuTimeDeltaSeconds < 0.02);
  assert.ok(delta.topCpuTimeDeltas.find(row => row.pid === 2001).cpuTimeDeltaSeconds < 0.02);
});

test("sequences reject PID reuse, changed timebase, reordered queries and accounting regression", () => {
  const first = decode();
  const next = overrides => decode({ snapshotBeginTicks: "200", snapshotEndTicks: "300", ...overrides });
  validateProcessResourceSequence([first, next()]);
  assert.throws(() => validateProcessResourceSequence([]));
  for (const second of [
    next({ processStartTicks: "2" }), next({ timebaseNumer: 1 }),
    next({ snapshotBeginTicks: "159" }), next({ userTicks: "23999" }),
    next({ systemTicks: "23999" }), next({ peakResidentSetBytes: "8191" }),
    { ...next(), raw: { ...next().raw, pid: 124 } },
  ]) assert.throws(() => validateProcessResourceSequence([first, second]));
});

const observer = process.env.BENCHMARK_PROCESS_METRICS_OBSERVER;
const fixture = process.env.BENCHMARK_PROCESS_RESOURCE_FIXTURE;
test("observer admission validates its own process before application measurement", {
  skip: !observer || process.platform !== "darwin",
}, () => {
  const admission = prepareProcessResourceObserver(observer);
  assert.deepEqual(admission.command, [observer, String(process.pid)]);
  assert.equal(admission.snapshot.raw.pid, process.pid);
  assert.ok(Number.isFinite(admission.durationMs) && admission.durationMs > 0);
  assert.ok(admission.snapshot.raw.processStartTicks !== "0");
});

test("observer admission propagates missing-helper failure", () => {
  assert.throws(() => prepareProcessResourceObserver(new URL("./missing-process-observer", import.meta.url).pathname));
});
test("real Darwin task accounting matches self CPU and retains released-memory RSS peak", {
  skip: !observer || !fixture || process.platform !== "darwin", timeout: 15_000,
}, async t => {
  const child = spawn(fixture, [], { stdio: ["pipe", "pipe", "pipe"] });
  const exited = once(child, "exit");
  const lines = createInterface({ input: child.stdout });
  const iterator = lines[Symbol.asyncIterator]();
  let stderr = "";
  child.stderr.on("data", chunk => { stderr += chunk; });
  const sample = async phase => {
    child.stdin.write(phase + "\n");
    const response = await iterator.next();
    assert.equal(response.done, false, stderr);
    const own = JSON.parse(response.value);
    assert.equal(own.phase, phase);
    const observed = readProcessResourceSnapshot(child.pid, observer);
    t.diagnostic(JSON.stringify({ own, observed }));
    assert.ok(Math.abs(observed.cpuTotalMs - own.cpuMs) < 15,
      `CPU mismatch ${observed.cpuTotalMs} versus ${own.cpuMs}`);
    assert.ok(Math.abs(observed.peakResidentSetBytes - own.selfPeakBytes) < 2 * 1024 * 1024,
      `RSS high-water mismatch ${observed.peakResidentSetBytes} versus ${own.selfPeakBytes}`);
    return observed;
  };
  try {
    const initial = await sample("initial");
    const allocated = await sample("allocate");
    const released = await sample("release");
    const spun = await sample("spin");
    const liveThread = await sample("thread");
    const terminatedThread = await sample("join");
    const secondThread = await sample("thread");
    const secondJoin = await sample("join");
    validateProcessResourceSequence([initial, allocated, released, spun, liveThread, terminatedThread, secondThread, secondJoin]);
    assert.ok(allocated.residentSetBytes > initial.residentSetBytes + 48 * 1024 * 1024);
    assert.ok(released.residentSetBytes < allocated.residentSetBytes - 32 * 1024 * 1024);
    assert.ok(released.peakResidentSetBytes >= allocated.peakResidentSetBytes);
    assert.ok(spun.cpuTotalMs - released.cpuTotalMs > 100);
    assert.ok(liveThread.cpuTotalMs - spun.cpuTotalMs > 100);
    assert.ok(terminatedThread.cpuTotalMs >= liveThread.cpuTotalMs);
    assert.ok(secondThread.cpuTotalMs - terminatedThread.cpuTotalMs > 100);
    assert.ok(secondJoin.cpuTotalMs >= secondThread.cpuTotalMs);
    child.stdin.write("exit\n");
    const [code, signal] = await exited;
    assert.equal(code, 0, stderr);
    assert.equal(signal, null);
    assert.throws(() => readProcessResourceSnapshot(child.pid, observer));
  } finally {
    lines.close();
    if (child.exitCode === null && child.signalCode === null) child.kill("SIGKILL");
    await exited;
  }
});

test("Darwin observer also agrees with Node self CPU accounting", {
  skip: !observer || process.platform !== "darwin",
}, t => {
  const before = process.cpuUsage();
  const observed = readProcessResourceSnapshot(process.pid, observer);
  const after = process.cpuUsage();
  t.diagnostic(JSON.stringify({ before, observed, after }));
  assert.ok(observed.cpuTotalMs >= (before.user + before.system) / 1000 - 1);
  assert.ok(observed.cpuTotalMs <= (after.user + after.system) / 1000 + 1);
});

test("Darwin observer rejects invalid process IDs with nonzero status", { skip: !observer }, () => {
  for (const args of [[], ["0"], ["-1"], ["12x"], ["2147483648"], ["1", "2"]]) {
    const result = spawnSync(observer, args, { encoding: "utf8", timeout: 5000 });
    assert.equal(result.status, 2);
    assert.equal(result.stdout, "");
  }
});
