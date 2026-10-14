import test from "node:test";
import assert from "node:assert/strict";
import { telemetryBatch, telemetryCases, telemetryExpected, telemetryHeaders, validateTelemetryResponse } from "./telemetry_contract.mjs";

test("telemetry expectations use literal independent batch totals", () => {
  const input = JSON.parse(telemetryBatch("unit"));
  assert.equal(input.events.length, 32);
  assert.deepStrictEqual(telemetryExpected("unit").totals.map(row => row.totalDurationMs), [176, 187, 165]);
  assert.deepStrictEqual(telemetryExpected("unit").totals.map(row => row.failures), [3, 3, 2]);
  assert.equal(new Set(telemetryCases.map(row => row.name)).size, telemetryCases.length);
});

test("telemetry oracle rejects wrong totals, identifier, headers and status", () => {
  const response = { statusCode: 200, rawHeaders: Object.entries(telemetryHeaders).flat(), body: JSON.stringify(telemetryExpected("unit")) };
  validateTelemetryResponse(response, telemetryExpected("unit"));
  assert.throws(() => validateTelemetryResponse({ ...response, statusCode: 201 }, telemetryExpected("unit")));
  assert.throws(() => validateTelemetryResponse({ ...response, rawHeaders: response.rawHeaders.slice(2) }, telemetryExpected("unit")));
  assert.throws(() => validateTelemetryResponse({ ...response, rawHeaders: [...response.rawHeaders, "cache-control", "no-store"] }, telemetryExpected("unit")));
  assert.throws(() => validateTelemetryResponse(response, telemetryExpected("different")));
  const wrong = telemetryExpected("unit"); wrong.totals[0].count = 0;
  assert.throws(() => validateTelemetryResponse({ ...response, body: JSON.stringify(wrong) }, telemetryExpected("unit")));
});
