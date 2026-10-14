import assert from "node:assert/strict";

export const telemetryHeaders = {
  "content-type": "application/json; charset=utf-8",
  "cache-control": "no-store",
  "x-content-type-options": "nosniff",
};

export const telemetryEvents = Array.from({ length: 32 }, (_, index) => ({
  service: ["api", "worker", "scheduler"][index % 3],
  durationMs: String(index + 1),
  failed: index % 4 === 0,
  note: { message: 'line one\n"quoted" \\ rocket 🚀', labels: [null, true, 1.25] },
}));

export function telemetryBatch(batchId) {
  return JSON.stringify({ batchId, events: telemetryEvents, source: "automation-worker" });
}

export function telemetryExpected(batchId) {
  return {
    batchId, accepted: 32,
    totals: [
      { service: "api", count: 11, totalDurationMs: 176, failures: 3 },
      { service: "worker", count: 11, totalDurationMs: 187, failures: 3 },
      { service: "scheduler", count: 10, totalDurationMs: 165, failures: 2 },
    ],
  };
}

const singleEvent = { service: "api", durationMs: "1000000", failed: false };
const invalid = { error: "invalid_batch" };
export const telemetryCases = [
  { name: "health", method: "GET", path: "/health", body: "", status: 200,
    expected: { status: "ok", service: "telemetry-aggregate" } },
  { name: "mixed-batch", body: telemetryBatch("qualified_mixed_32"), status: 200,
    expected: telemetryExpected("qualified_mixed_32") },
  { name: "upper-bound", body: JSON.stringify({ batchId: "bound", events: [singleEvent] }), status: 200,
    expected: { batchId: "bound", accepted: 1, totals: [
      { service: "api", count: 1, totalDurationMs: 1000000, failures: 0 },
      { service: "worker", count: 0, totalDurationMs: 0, failures: 0 },
      { service: "scheduler", count: 0, totalDurationMs: 0, failures: 0 },
    ] } },
  { name: "max-events-and-id", body: JSON.stringify({ batchId: "x".repeat(64), events: Array(256).fill(singleEvent) }), status: 200,
    expected: { batchId: "x".repeat(64), accepted: 256, totals: [
      { service: "api", count: 256, totalDurationMs: 256000000, failures: 0 },
      { service: "worker", count: 0, totalDurationMs: 0, failures: 0 },
      { service: "scheduler", count: 0, totalDurationMs: 0, failures: 0 },
    ] } },
  { name: "duplicate-invalid-last", body: '{"batchId":"first","batchId":null,"events":[]}', status: 400, expected: invalid },
  { name: "duplicate-last-wins", body: '{"batchId":"wrong","batchId":"last","events":[{"service":"worker","service":"api","durationMs":"2","durationMs":"0","failed":true,"failed":false}]}', status: 200,
    expected: { batchId: "last", accepted: 1, totals: [
      { service: "api", count: 1, totalDurationMs: 0, failures: 0 },
      { service: "worker", count: 0, totalDurationMs: 0, failures: 0 },
      { service: "scheduler", count: 0, totalDurationMs: 0, failures: 0 },
    ] } },
  { name: "malformed", body: '{"batchId":"bad",', status: 400, expected: invalid },
  { name: "root-array", body: '[]', status: 400, expected: invalid },
  { name: "null", body: 'null', status: 400, expected: invalid },
  { name: "empty-events", body: '{"batchId":"empty","events":[]}', status: 400, expected: invalid },
  { name: "missing-id", body: JSON.stringify({ events: [singleEvent] }), status: 400, expected: invalid },
  { name: "long-id", body: JSON.stringify({ batchId: "x".repeat(65), events: [singleEvent] }), status: 400, expected: invalid },
  { name: "newline-id", body: JSON.stringify({ batchId: "x\n", events: [singleEvent] }), status: 400, expected: invalid },
  { name: "unicode-id", body: JSON.stringify({ batchId: "🚀", events: [singleEvent] }), status: 400, expected: invalid },
  { name: "too-many-events", body: JSON.stringify({ batchId: "many", events: Array(257).fill(singleEvent) }), status: 400, expected: invalid },
  ...[
    ["unknown-service", { ...singleEvent, service: "unknown" }],
    ["numeric-duration", { ...singleEvent, durationMs: 1 }],
    ["leading-zero", { ...singleEvent, durationMs: "01" }],
    ["newline-duration", { ...singleEvent, durationMs: "1\n" }],
    ["negative-duration", { ...singleEvent, durationMs: "-1" }],
    ["too-large-duration", { ...singleEvent, durationMs: "1000001" }],
    ["wrong-failed-type", { ...singleEvent, failed: 1 }],
    ["missing-failed", { service: "api", durationMs: "1" }],
  ].map(([name, event]) => ({ name, body: JSON.stringify({ batchId: "invalid", events: [event] }), status: 400, expected: invalid })),
  { name: "wrong-media", contentType: "application/jsonp", body: telemetryBatch("wrong_media"), status: 415,
    expected: { error: "unsupported_media_type" } },
  { name: "wrong-method", method: "GET", path: "/v1/aggregate", body: "", status: 404, expected: { error: "not_found" } },
  { name: "wrong-path", path: "/absent", body: "", status: 404, expected: { error: "not_found" } },
];

export function validateTelemetryResponse(response, expected, status = 200) {
  assert.equal(response.statusCode, status);
  assert.ok(Array.isArray(response.rawHeaders) && response.rawHeaders.length % 2 === 0);
  const headers = new Map();
  for (let index = 0; index < response.rawHeaders.length; index += 2) {
    const name = response.rawHeaders[index].toLowerCase();
    const values = headers.get(name) ?? [];
    values.push(response.rawHeaders[index + 1]);
    headers.set(name, values);
  }
  for (const [name, value] of Object.entries(telemetryHeaders)) {
    assert.deepStrictEqual(headers.get(name), [value], `Telemetry header: ${name}`);
  }
  assert.deepStrictEqual(JSON.parse(response.body), expected);
}
