import assert from "node:assert/strict";
import test from "node:test";
import {
  compareHostProcessSnapshots,
  externalBusyCpuCapacityShare,
  hostDelta,
  parseHostProcessSnapshot,
} from "./host_metrics.mjs";

test("host CPU deltas and external capacity share use the measured host interval", () => {
  const before = {
    capturedAtUtc: "2026-11-22T00:00:00.000Z",
    logicalCpuCount: 2,
    loadAverage: [0, 0, 0],
    freeMemoryBytes: 100,
    totalMemoryBytes: 200,
    cpuTimesMs: { user: 1000, nice: 0, sys: 100, idle: 900, irq: 0 },
  };
  const after = {
    ...before,
    capturedAtUtc: "2026-11-22T00:00:05.000Z",
    cpuTimesMs: { user: 4000, nice: 0, sys: 1100, idle: 6900, irq: 0 },
  };
  const delta = hostDelta(before, after);
  assert.equal(delta.elapsedMs, 5000);
  assert.equal(delta.aggregateBusyPercent, 40);
  const external = externalBusyCpuCapacityShare(delta, 1000, 500);
  assert.equal(external.complete, true);
  assert.equal(external.busyCpuMs, 4000);
  assert.equal(external.externalBusyCpuMs, 2500);
  assert.equal(external.externalBusyCpuCapacityShare, 0.25);
});

test("host CPU accounting rejects clock regressions and incomplete process CPU", () => {
  const snapshot = {
    capturedAtUtc: "2026-11-22T00:00:00.000Z",
    logicalCpuCount: 1,
    loadAverage: [0, 0, 0],
    freeMemoryBytes: 100,
    totalMemoryBytes: 200,
    cpuTimesMs: { user: 10, nice: 0, sys: 2, idle: 5, irq: 0 },
  };
  assert.throws(() => hostDelta(snapshot, {
    ...snapshot,
    capturedAtUtc: "2026-11-22T00:00:01.000Z",
    cpuTimesMs: { ...snapshot.cpuTimesMs, user: 9 },
  }), /invalid host CPU delta: user/);
  assert.equal(externalBusyCpuCapacityShare({}, null, 10).complete, false);
});

test("process receipts retain required PIDs and compute matching CPU deltas", () => {
  const before = parseHostProcessSnapshot(
    "101 1 2.0 1000 00:10 00:01.00 app\n202 1 1.0 2000 00:10 00:00.50 collector",
    "2026-11-22T00:00:00.000Z",
    [101, 202],
  );
  const after = parseHostProcessSnapshot(
    "101 1 3.0 1100 00:11 00:01.25 app\n202 1 1.0 2100 00:11 00:00.70 collector",
    "2026-11-22T00:00:01.000Z",
    [101, 202],
  );
  const delta = compareHostProcessSnapshots(before, after);
  assert.equal(delta.requiredPids.length, 2);
  assert.deepEqual(delta.missingRequiredPids, []);
  const cpuDeltaByPid = new Map(delta.cpuTimeDeltas.map(row => [row.pid, row.cpuTimeDeltaSeconds]));
  assert.equal(cpuDeltaByPid.get(101), 0.25);
  assert.ok(Math.abs(cpuDeltaByPid.get(202) - 0.2) < 1e-12);
});
