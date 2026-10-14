import assert from "node:assert/strict";
import {
  parsePsCpuTime,
  summarizeProcessCpu,
} from "../../benchmarks/process_metrics.mjs";

assert.equal(parsePsCpuTime("00:01.25"), 1_250);
assert.equal(parsePsCpuTime("01:02:03.50"), 3_723_500);
assert.deepEqual(summarizeProcessCpu(100, 350, 500), {
  processTimeMs: 250,
  utilizationPercent: 50,
});

for (const invalid of ["", "1", "00:60", "-1:02", "not-a-time"] ) {
  assert.throws(() => parsePsCpuTime(invalid));
}
assert.deepEqual(summarizeProcessCpu(350, 100, 500), {
  processTimeMs: null,
  utilizationPercent: null,
});

console.log("VJ network B00 process metrics: positive and invalid-input cases PASS");
