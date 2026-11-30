import assert from "node:assert/strict";
import test from "node:test";
import { externalBusyCpuCapacityShare } from "./host_metrics.mjs";

test("host CPU attribution rejects missing counters instead of treating them as zero", () => {
  const result = externalBusyCpuCapacityShare({
    logicalCpuCount: 8,
    elapsedMs: 1_000,
    cpuDeltaMs: { user: 10 },
  }, 5, 2);

  assert.equal(result.complete, false);
  assert.equal(result.reason, "host CPU counters are missing or invalid");
});
