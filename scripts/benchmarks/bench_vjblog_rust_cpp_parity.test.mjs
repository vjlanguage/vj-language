import assert from "node:assert/strict";
import test from "node:test";
import { bootstrapInterval, parityDecision, parseBuildInfo } from "./bench_vjblog_rust_cpp_parity.mjs";

const metric = (lower, upper = lower) => ({ ci95: [lower, upper] });
const atParity = () => ({
  throughput: metric(1, 1),
  startup: metric(1, 1),
  p95: metric(1, 1),
  cpuPerResponse: metric(1, 1),
  peakRss: metric(1, 1),
});

test("paired Rust/C++ parity requires throughput and every resource/latency upper bound", () => {
  assert.equal(parityDecision(atParity()), "at-least-cpp");

  const slowerThroughput = atParity();
  slowerThroughput.throughput = metric(0.9, 0.99);
  assert.equal(parityDecision(slowerThroughput), "below-cpp");

  const slowerTailLatency = atParity();
  slowerTailLatency.p95 = metric(1, 1.01);
  assert.equal(parityDecision(slowerTailLatency), "inconclusive");

  const confirmedLatencyRegression = atParity();
  confirmedLatencyRegression.p95 = metric(1.01, 1.1);
  assert.equal(parityDecision(confirmedLatencyRegression), "below-cpp");

  assert.equal(parityDecision({ ...atParity(), peakRss: metric(1, 0.9) }), "inconclusive");
});

test("paired bootstrap is deterministic and uses all ten observations", () => {
  const values = [0.98, 1.02, 1.01, 0.99, 1.03, 1.00, 1.04, 0.97, 1.02, 1.01];
  const first = bootstrapInterval(values);
  assert.deepEqual(bootstrapInterval(values), first);
  assert.equal(first.pairedRatios.length, 10);
  assert.equal(first.ci95.length, 2);
  assert.ok(first.ci95[0] <= first.median && first.median <= first.ci95[1]);
});

test("producer identity parser consumes execFileSync UTF-8 output directly", () => {
  const value = parseBuildInfo('{"schema":"vj-build-info/v1","executionSolution":"native-baseline"}');
  assert.equal(value.executionSolution, "native-baseline");
});
