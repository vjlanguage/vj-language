import assert from "node:assert/strict";
import test from "node:test";
import { setTimeout as delay } from "node:timers/promises";
import { ClientLoadDiagnostics } from "./client_load_diagnostics.mjs";

test("client diagnostic lifecycle accounts for completions and stops once", async () => {
  const diagnostic = new ClientLoadDiagnostics({ windowMs: 5 });
  try {
    diagnostic.record(2);
    diagnostic.record(4);
    await delay(12);
    diagnostic.record(8);
    const result = diagnostic.stop();
    assert.equal(result.instrumented, true);
    assert.equal(result.completedResponses, 3);
    assert.equal(result.windows.reduce((n, row) => n + row.completedResponses, 0), 3);
    assert.equal(result.droppedWindows, 0);
    assert.equal(result.droppedLatencySamples, 0);
    assert.equal(result, diagnostic.stop());
    const windows = result.windows.length;
    await delay(12);
    assert.equal(result.windows.length, windows);
    assert.throws(() => diagnostic.record(1), /already stopped/);
  } finally { diagnostic.stop(); }
});

test("client diagnostics bound samples and windows without losing total count", () => {
  const diagnostic = new ClientLoadDiagnostics({ maxWindows: 1, maxWindowSamples: 2 });
  try {
    for (const value of [1, 2, 3]) diagnostic.record(value);
    diagnostic.flush(diagnostic.started + 1);
    diagnostic.record(4);
    const result = diagnostic.stop();
    assert.equal(result.completedResponses, 4);
    assert.equal(result.windows.length, 1);
    assert.equal(result.windows[0].completedResponses, 3);
    assert.equal(result.windows[0].latencySamples, 2);
    assert.equal(result.windows[0].latencyMs.max, 2);
    assert.equal(result.droppedLatencySamples, 1);
    assert.equal(result.droppedWindows, 1);
  } finally { diagnostic.stop(); }
});

test("client GC diagnostics exclude pre-load entries and report truncation", () => {
  const diagnostic = new ClientLoadDiagnostics({ maxGcEvents: 1 });
  try {
    const entry = offset => ({ startTime: diagnostic.started + offset,
      duration: 1, detail: { kind: 1, flags: 0 } });
    diagnostic.collectGc([entry(-1), entry(0), entry(0)]);
    const result = diagnostic.stop();
    assert.equal(result.gcEvents.length, 1);
    assert.equal(result.gcEvents[0].offsetMs, 0);
    assert.equal(result.droppedGcEvents, 1);
  } finally { diagnostic.stop(); }
});

test("invalid diagnostic bounds and samples fail explicitly", () => {
  for (const field of ["windowMs", "maxWindows", "maxGcEvents", "maxWindowSamples"])
    assert.throws(() => new ClientLoadDiagnostics({ [field]: 0 }), /Invalid client diagnostic bound/);
  const diagnostic = new ClientLoadDiagnostics();
  try { assert.throws(() => diagnostic.record(NaN), /Invalid diagnostic latency/); }
  finally { diagnostic.stop(); }
});

test("request spans retain exact clocks and expose truncation", () => {
  const diagnostic = new ClientLoadDiagnostics({ captureRequestSpans: true, maxRequestSpans: 1 });
  try {
    diagnostic.record(2, { index: 0, path: "/api", startNs: 1000000000000n, endNs: 1000002000000n });
    diagnostic.record(1, { index: 1, path: "/api", startNs: 1000002000000n, endNs: 1000003000000n });
    const result = diagnostic.stop();
    assert.equal(result.requestSpanClock, "process.hrtime.bigint");
    assert.equal(result.requestSpans.length, 1);
    assert.equal(result.droppedRequestSpans, 1);
    assert.equal(result.completedResponses, 2);
    assert.equal(result.requestSpans[0].endNs, "1000002000000");
  } finally { diagnostic.stop(); }
});

test("invalid request spans and bounds are rejected", () => {
  assert.throws(() => new ClientLoadDiagnostics({ maxRequestSpans: 0 }), /Invalid request diagnostic bound/);
  const diagnostic = new ClientLoadDiagnostics({ captureRequestSpans: true });
  try {
    assert.throws(() => diagnostic.record(1), /Invalid diagnostic request span/);
    assert.throws(() => diagnostic.record(1, { index: 0, path: "/", startNs: 2n, endNs: 1n }),
      /Invalid diagnostic request span/);
    assert.throws(() => diagnostic.record(1, { index: 0, path: "/", startNs: 1n, endNs: 2n }),
      /Invalid diagnostic request span/);
    assert.equal(diagnostic.stop().completedResponses, 0);
  } finally { diagnostic.stop(); }
});
