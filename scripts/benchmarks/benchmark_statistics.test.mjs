import assert from "node:assert/strict";
import { test } from "node:test";
import { summarizePairedRatio, summarizeSamples } from "./benchmark_statistics.mjs";

test("summarizeSamples reports median, range, R-7 quartiles, and IQR", () => {
  const summary = summarizeSamples([1, 2, 3, 4, 5], { seed: 17, bootstrapSamples: 1000 });
  assert.deepEqual({
    n: summary.n,
    min: summary.min,
    q1: summary.q1,
    median: summary.median,
    q3: summary.q3,
    max: summary.max,
    iqr: summary.iqr,
  }, { n: 5, min: 1, q1: 2, median: 3, q3: 4, max: 5, iqr: 2 });
  assert.ok(summary.confidence95.low <= summary.median);
  assert.ok(summary.confidence95.high >= summary.median);
});

test("summarizeSamples filters missing and non-finite observations", () => {
  const summary = summarizeSamples([null, 1, Number.NaN, 3, Number.POSITIVE_INFINITY], {
    seed: 5,
    bootstrapSamples: 1000,
  });
  assert.equal(summary.n, 2);
  assert.equal(summary.median, 2);
});

test("bootstrap confidence interval is reproducible for a fixed seed", () => {
  const options = { seed: 12345, bootstrapSamples: 2000 };
  assert.deepEqual(
    summarizeSamples([2, 3, 7, 8, 10], options),
    summarizeSamples([2, 3, 7, 8, 10], options),
  );
});

test("summarizePairedRatio computes ratios within matched pairs", () => {
  const summary = summarizePairedRatio([100, 200], [200, 100], {
    seed: 9,
    bootstrapSamples: 1000,
  });
  assert.equal(summary.n, 2);
  assert.equal(summary.median, 1.25);
});

test("summarizePairedRatio rejects mismatched pair counts", () => {
  assert.throws(() => summarizePairedRatio([1, 2], [1]), /same number of samples/);
});
